const one = selector => document.querySelector(selector);
function keepSection() {
  for (const link of document.querySelectorAll('.languages a')) link.hash = location.hash;
}
keepSection();
window.addEventListener('hashchange', keepSection);
const menu = one('.menu');
if (menu) menu.onclick = () => {
  const open = one('nav').classList.toggle('open');
  menu.setAttribute('aria-expanded', String(open));
  menu.textContent = open ? tr('Close','Закрыть') : tr('Menu','Меню');
};
// Preserve links to README sections from the original single-page overview.
const overview = tr('overview.html','overview.ru.html');
if (one('.home') && sections.some(row => row[2] === overview + location.hash)) {
  location.replace(overview + location.hash);
}
const dialog = one('dialog'), query = one('#query'), results = one('#results');
function find() {
  const terms = query.value.trim().toLowerCase().split(/\s+/);
  const matches = sections.filter(row => terms.every(term => row[3].includes(term)))
    .sort((a,b) => Number(b[1].toLowerCase().includes(terms[0])) - Number(a[1].toLowerCase().includes(terms[0])));
  results.replaceChildren();
  for (const [page,heading,href] of matches) {
    const a = document.createElement('a');
    a.href = href;
    a.textContent = heading;
    const group = document.createElement('small');
    group.textContent = page;
    a.append(group);
    a.onclick = () => dialog.close();
    results.append(a);
  }
  if (!matches.length) results.textContent = tr('No results. Try a board name or service.', 'Ничего не найдено. Введите название платы или службы.');
  results.scrollTop = 0;
}
one('#search').onclick = () => {
  dialog.showModal();
  query.focus();
  query.select();
  find();
};
query.oninput = find;
query.onkeydown = event => {
  if (event.key === 'Enter') {
    event.preventDefault();
    results.querySelector('a')?.click();
  }
};
document.addEventListener('keydown', event => {
  if (event.key === '/' && !dialog.open && !event.ctrlKey && !event.altKey && !event.metaKey) {
    event.preventDefault();
    one('#search').click();
  }
  if (event.key === 'Escape' && menu?.getAttribute('aria-expanded') === 'true') menu.click();
});
if (navigator.clipboard) document.querySelectorAll('.codehilite').forEach(box => {
  const button = document.createElement('button');
  const copy = tr('Copy','Копировать');
  button.textContent = copy;
  button.onclick = async () => {
    try {
      await navigator.clipboard.writeText(box.querySelector('code').textContent);
      button.textContent = tr('Copied','Скопировано');
    } catch { button.textContent = tr('Select to copy','Выделите текст'); }
    setTimeout(() => { button.textContent = copy; }, 1800);
  };
  box.append(button);
});
