const find = sel => document.querySelector(sel);
const catalog = find('#catalog');
const status = find('#shop-state');
const origins = [catalog.dataset.url, 'desktops/'];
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
      status.textContent = `${name} · SHA-256 verified`;
      button.disabled = false;
      return;
    } catch { /* Try the Pages mirror. */ }
  }
  status.textContent = 'Package unavailable or checksum mismatch. Reload the shop and retry.';
  button.disabled = false;
}
function render(item) {
  const row = document.createElement('div');
  const info = document.createElement('div');
  const title = document.createElement('strong');
  title.textContent = item.name;
  const description = document.createElement('small');
  const descriptions = {aurora:'Icons, wallpaper and weather', minimalaurora:'Fast launch, no animations',
    terminal:'Command palette and live diagnostics', ember:'Stopwatch and audio shortcuts'};
  if (Object.hasOwn(descriptions,item.id)) {
    const preview = document.createElement('a');
    preview.className = 'preview';
    const shot = document.createElement('img');
    shot.src = preview.href = `screenshots/lua-${item.id}.png`;
    shot.alt = `Enlarge ${item.name} on a virtual CYD`;
    shot.width = 640; shot.height = 480;
    preview.append(shot);
    row.append(preview);
  }
  const detail = Object.hasOwn(descriptions,item.id) ? descriptions[item.id] + ' · ' : '';
  description.textContent = `${detail}${item.author} · ${item.bytes} B`;
  const source = document.createElement('a');
  source.textContent = 'View Lua source';
  source.href = `https://github.com/urlsafe/ArkOS/blob/main/desktops/${item.id}.adesk`;
  info.append(title, description, source);
  const button = document.createElement('button');
  button.textContent = '↓ .adesk';
  button.setAttribute('aria-label', `Download ${item.name}.adesk`);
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
      if (origin !== origins[0]) status.textContent = 'Showing the GitHub Pages mirror.';
      return;
    } catch { /* The public mirror works when the free project is paused. */ }
  }
  catalog.textContent = 'The shop is temporarily unavailable. MinimalAurora is built into Installer.';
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
            if (line==='ARK:ERROR') throw Error('Installer rejected the file. Check the package format and flash space.');
            if (line==='ARK:'+reply) return;
          } else {
            const {done,value}=await reader.read();
            if (done) break;
            rx=(rx+new TextDecoder().decode(value)).slice(-4096);
          }
        }
        throw Error('No reply. Open ArkOS-Installer, check the USB port and retry.');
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
if (!navigator.serial) result.textContent='USB transfer needs Chrome or Edge on a computer.';
local.onchange=()=>{
  const file=local.files[0];
  const valid=file && file.size>0 && file.size<=16384 && file.name.endsWith('.adesk');
  send.disabled=!valid || !navigator.serial;
  if (navigator.serial) result.textContent=valid?'':'Choose a .adesk file up to 16 KiB.';
};
send.onclick=async()=>{
  send.disabled=local.disabled=true;
  try {
    const file=local.files[0];
    const port=await navigator.serial.requestPort();
    const data=new Uint8Array(await file.arrayBuffer());
    if (!new TextDecoder().decode(data).startsWith('-- ArkOS/2|')) throw Error('Expected an ArkOS/2 Lua shell. Check the first line.');
    result.textContent='Connecting to Installer…';
    await transfer(port,data);
    result.textContent='Saved. Your desktop is starting.';
  } catch(e) { result.textContent=e.name==='NotFoundError'?'No port selected.':e.message; }
  finally { send.disabled=local.disabled=false; }
};
