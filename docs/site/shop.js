const find = sel => document.querySelector(sel);
const catalog = find('#catalog');
const status = find('#shop-state');
const origins = ['desktops/v3/', catalog.dataset.url];
const hex = bytes => Array.from(bytes, byte => byte.toString(16).padStart(2, '0')).join('');
async function hash(data) {
  return hex(new Uint8Array(await crypto.subtle.digest('SHA-256', data)));
}
async function get(url, limit) {
  const res = await fetch(url, {redirect: 'error', signal: AbortSignal.timeout(9000)});
  if (!res.ok || Number(res.headers.get('content-length')) > limit) throw Error('Unavailable');
  const data = new Uint8Array(await res.arrayBuffer());
  if (data.length > limit) throw Error('Size limit');
  return data;
}
function check(items) {
  const ids = new Set();
  if (!Array.isArray(items) || items.length > 16) return false;
  for (const item of items) {
    if (!/^[a-z0-9][a-z0-9-]{0,23}$/.test(item.id) || ids.has(item.id) ||
        !/^[0-9a-f]{64}$/.test(item.sha256) || !Number.isInteger(item.bytes) || item.bytes<1 || item.bytes>16384 ||
        typeof item.name !== 'string' || item.name.length > 16 || typeof item.author !== 'string' || item.author.length > 24) return false;
    ids.add(item.id);
  }
  return ids.has('aurora') && ids.has('minimalaurora');
}
async function download(item, button) {
  button.disabled = true;
  const name = item.id + '.adesk';
  for (const origin of origins) {
    try {
      const data = await get(origin + name, item.bytes);
      if (data.length !== item.bytes || await hash(data) !== item.sha256) continue;
      const link = document.createElement('a');
      link.href = URL.createObjectURL(new Blob([data], {type:'application/octet-stream'}));
      link.download = name;
      link.click();
      setTimeout(() => URL.revokeObjectURL(link.href), 30000);
      status.textContent = `${name} · ` + tr('SHA-256 verified','SHA-256 проверена');
      button.disabled = false;
      return;
    } catch { /* Try the next origin. */ }
  }
  status.textContent = tr('Package unavailable or checksum mismatch. Reload the shop and retry.', 'Пакет недоступен или не совпадает контрольная сумма. Обновите страницу и повторите попытку.');
  button.disabled = false;
}
function render(item) {
  const row = document.createElement('div');
  const info = document.createElement('div');
  const title = document.createElement('strong');
  title.textContent = item.name + (['aurora','minimalaurora'].includes(item.id) ? ' · Old' : '');
  const description = document.createElement('small');
  const descriptions = russian ? {easywave:'Вертикальная карусель, часы и батарея', aurora:'Значки, обои и погода', minimalaurora:'Быстрый запуск без анимации',
    terminal:'Панель команд и диагностика', ember:'Секундомер и управление звуком'} :
    {easywave:'Vertical carousel, clock and battery', aurora:'Icons, wallpaper and weather', minimalaurora:'Fast launch, no animations',
    terminal:'Command palette and live diagnostics', ember:'Stopwatch and audio shortcuts'};
  if (Object.hasOwn(descriptions,item.id)) {
    const preview = document.createElement('a');
    preview.className = 'preview';
    const shot = document.createElement('img');
    shot.src = preview.href = `screenshots/lua-${item.id}.png`;
    shot.alt = tr(`Enlarge ${item.name} on a virtual CYD`, `Увеличить снимок ${item.name} на виртуальной CYD`);
    shot.width = 640; shot.height = 480;
    preview.append(shot);
    row.append(preview);
  }
  const detail = Object.hasOwn(descriptions,item.id) ? descriptions[item.id] + ' · ' : '';
  description.textContent = `${detail}${item.author} · ${item.bytes} ` + tr('B','Б');
  const source = document.createElement('a');
  source.textContent = tr('View Lua source','Код на Lua');
  source.href = `https://github.com/urlsafe/ArkOS/blob/main/desktops/${item.id}.adesk`;
  info.append(title, description, source);
  const button = document.createElement('button');
  button.textContent = '↓ .adesk';
  button.setAttribute('aria-label', tr('Download ','Скачать ') + `${item.name}.adesk`);
  button.onclick = () => download(item,button);
  row.append(info,button);
  return row;
}
async function load() {
  for (const origin of origins) {
    try {
      const items = JSON.parse(new TextDecoder().decode(await get(origin + 'catalog.json',4096)));
      if (!check(items)) continue;
      catalog.replaceChildren(...items.map(render));
      if (origin !== origins[0]) status.textContent = tr('Showing desktops from Supabase Storage.', 'Оболочки загружены из Supabase Storage.');
      return;
    } catch { /* Try the next origin. */ }
  }
  catalog.textContent = tr('The shop is temporarily unavailable. MinimalAurora is built into Installer.', 'Магазин временно недоступен. MinimalAurora встроена в Installer.');
}
load();

// The kernel acknowledges every chunk before the next write to its small UART buffer.
async function transfer(port,data) {
  await port.open({baudRate:115200});
  const writer=port.writable.getWriter(), reader=port.readable.getReader();
  let rx='';
  const write = value => writer.write(new TextEncoder().encode(value+'\n'));
  async function exchange(command,reply,init=false) {
    const end=performance.now()+(init?12000:5000);
    let timer;
    try {
      await write(command);
      if (init) timer=setInterval(()=>write(command).catch(()=>{}),450);
      const timeout=setTimeout(()=>reader.cancel().catch(()=>{}),end-performance.now());
      try {
        while (performance.now()<end) {
          const i=rx.indexOf('\n');
          if (i>=0) {
            const line=rx.slice(0,i).trim(); rx=rx.slice(i+1);
            if (line==='ARK:ERROR') throw Error(tr('Installer rejected the file. Check the package format and flash space.', 'Installer отклонил файл. Проверьте формат пакета и свободное место во flash.'));
            if (line==='ARK:'+reply) return;
          } else {
            const {done,value}=await reader.read();
            if (done) break;
            rx=(rx+new TextDecoder().decode(value)).slice(-4096);
          }
        }
        throw Error(tr('No reply. Open ArkOS-Installer, check the USB port and retry.', 'Нет ответа. Откройте ArkOS-Installer, проверьте USB-порт и повторите попытку.'));
      } finally { clearTimeout(timeout); }
    } finally { clearInterval(timer); }
  }
  try {
    await exchange('ARK:BEGIN','READY',true);
    for (let start=0;start<data.length;start+=64) await exchange('ARK:DATA:'+hex(data.slice(start,start+64)),'ACK');
    await exchange('ARK:END:'+await hash(data),'SAVED');
  } finally {
    reader.releaseLock(); writer.releaseLock(); await port.close();
  }
}
const local=find('#local'), send=find('#send'), result=find('#transfer-state');
if (!navigator.serial) result.textContent=tr('USB transfer needs Chrome or Edge on a computer.', 'Для передачи по USB нужен Chrome или Edge на компьютере.');
local.onchange=()=>{
  const file=local.files[0];
  const valid=file && file.size>0 && file.size<=16384 && file.name.endsWith('.adesk');
  send.disabled=!valid || !navigator.serial;
  if (navigator.serial) result.textContent=valid?'':tr('Choose a .adesk file up to 16 KiB.', 'Выберите файл .adesk до 16 КиБ.');
};
send.onclick=async()=>{
  send.disabled=local.disabled=true;
  try {
    const file=local.files[0];
    const port=await navigator.serial.requestPort();
    const data=new Uint8Array(await file.arrayBuffer());
    if (!new TextDecoder().decode(data).startsWith('-- ArkOS/2|')) throw Error(tr('Expected an ArkOS/2 Lua shell. Check the first line.', 'Нужна оболочка Lua формата ArkOS/2. Проверьте первую строку.'));
    result.textContent=tr('Connecting to Installer…','Подключение к Installer…');
    await transfer(port,data);
    result.textContent=tr('Saved. Your desktop is starting.', 'Сохранено. Запускается рабочий стол.');
  } catch(e) { result.textContent=e.name==='NotFoundError'?tr('No port selected.', 'Порт не выбран.'):e.message; }
  finally { send.disabled=local.disabled=false; }
};
