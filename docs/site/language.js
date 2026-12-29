const russian = document.documentElement.lang === 'ru';
const tr = (en, ru) => russian ? ru : en;
(() => {
  const url = new URL(location.href);
  const choice = url.searchParams.get('lang');
  const explicit = choice === 'en' || choice === 'ru';
  let saved;
  try {
    if (explicit) localStorage.setItem('arkos.language', choice);
    saved = localStorage.getItem('arkos.language');
  } catch { /* Static links still work with storage disabled. */ }
  const browser = /^ru(-|$)/i.test(navigator.language) ? 'ru' : 'en';
  const lang = explicit ? choice : russian ? 'ru' : saved || browser;
  if ((lang === 'ru') !== russian) {
    const target = new URL(document.querySelector(`link[hreflang="${lang === 'ru' ? 'ru' : 'en'}"]`).href);
    target.search = url.search;
    target.hash = url.hash;
    location.replace(target);
  } else if (explicit && saved === choice) {
    url.searchParams.delete('lang');
    history.replaceState(null, '', url);
  }
})();
