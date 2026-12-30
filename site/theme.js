// Light, dark or whatever the device uses. Runs before the page is drawn, so
// it never flashes the wrong one.
(() => {
  const choices = ['auto', 'light', 'dark'];
  const page = document.documentElement;
  let theme = 'auto';
  try {
    theme = localStorage.getItem('theme') ?? 'auto';
  } catch { /* storage is off: the choice lasts until the page closes */ }
  if (!choices.includes(theme)) theme = 'auto';
  page.dataset.theme = theme;

  document.addEventListener('DOMContentLoaded', () => {
    const button = document.querySelector('#theme');
    const show = () => { button.lastChild.textContent = theme; };
    button.hidden = false;
    show();
    button.addEventListener('click', () => {
      theme = choices[(choices.indexOf(theme) + 1) % choices.length];
      page.dataset.theme = theme;
      show();
      try {
        localStorage.setItem('theme', theme);
      } catch { /* as above */ }
    });
  });
})();
