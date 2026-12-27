const one = selector => document.querySelector(selector);
const menu = one('.menu');
menu.onclick = () => {
  const open = one('nav').classList.toggle('open');
  menu.setAttribute('aria-expanded', String(open));
  menu.textContent = open ? 'Close' : 'Menu';
};
document.querySelectorAll('[data-screen]').forEach(button => {
  button.onclick = () => {
    one('[aria-pressed=true]').setAttribute('aria-pressed', 'false');
    button.setAttribute('aria-pressed', 'true');
    one('#lcd').src = `screenshots/${button.dataset.screen}.png`;
    one('#lcd').alt = `${button.textContent} on a CYD display`;
  };
});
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
  if (!matches.length) results.textContent = 'No results. Try a board name or service.';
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
  if (event.key === 'Escape' && one('nav').classList.contains('open')) menu.click();
});
if (navigator.clipboard) document.querySelectorAll('.codehilite').forEach(box => {
  const button = document.createElement('button');
  button.textContent = 'Copy';
  button.onclick = async () => {
    try {
      await navigator.clipboard.writeText(box.querySelector('code').textContent);
      button.textContent = 'Copied';
    } catch { button.textContent = 'Select to copy'; }
    setTimeout(() => { button.textContent = 'Copy'; }, 1800);
  };
  box.append(button);
});
