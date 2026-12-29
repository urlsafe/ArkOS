const board = document.querySelector('#board');
const confirm = document.querySelector('#confirm');
const action = document.querySelector('#flasher');
const state = document.querySelector('#flash-state');
const hint = document.querySelector('#advice');
const initial = hint.innerHTML;
let available = false;
function update() {
  const id = board.value;
  action.querySelector('button').disabled = !id || !available || !confirm.checked;
  action.toggleAttribute('inert', !id || !confirm.checked);
}
function choose() {
  confirm.checked = false;
  const id = board.value;
  document.querySelector('#chosen').hidden = !id;
  hint.innerHTML = initial;
  if (id === 's3-16mb-ili9341') hint.innerHTML = tr('Requires the <a href="hardware.html">external ILI9341 and XPT2046 wiring</a>. Integrated S3 displays may be incompatible.', 'Нужны <a href="hardware.ru.html">внешние ILI9341 и XPT2046</a>. Встроенные дисплеи S3 могут быть несовместимы.');
  if (id) {
    action.setAttribute('manifest', `firmware/${id}.json`);
    document.querySelector('#binary').href = `firmware/ArkOS-Installer-${id}.bin`;
    document.querySelector('#checksum').textContent = 'SHA-256: ' + board.selectedOptions[0].dataset.sha;
  }
  update();
}
board.onchange = choose;
confirm.onchange = update;
choose();
if (board.options.length < 2) {
  board.disabled = true;
  state.textContent = tr('This documentation build has no firmware. Run tools/images.py before building the site.', 'В этой сборке сайта нет прошивок. Запустите tools/images.py перед сборкой сайта.');
} else {
  try {
    await import('https://unpkg.com/esp-web-tools@10.5.2/dist/web/install-button.js?module');
    await customElements.whenDefined('esp-web-install-button');
    available = true;
    update();
  } catch {
    state.textContent = tr('The USB installer could not load. Download the full .bin and flash it at 0x0.', 'Не удалось загрузить USB-установщик. Скачайте полный .bin и запишите его по адресу 0x0.');
  }
}
