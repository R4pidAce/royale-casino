import { $, bank } from './ui.js';
import { sound } from './sound.js';
import lobby from './games/lobby.js';
import blackjack from './games/blackjack.js';
import roulette from './games/roulette.js';
import poker from './games/poker.js';

const routes = { lobby, blackjack, roulette, poker };
const mounted = new Set();
let current = null;

function routeFromHash() {
  const name = location.hash.replace(/^#\/?/, '');
  return routes[name] ? name : 'lobby';
}

function navigate() {
  const name = routeFromHash();
  const next = routes[name];
  if (current === next) return;

  if (current) {
    current.leave?.();
    $('view-' + current.id).hidden = true;
  }
  bank.hide();

  const view = $('view-' + next.id);
  if (!mounted.has(next)) {
    mounted.add(next);
    next.mount(view);
  }
  view.hidden = false;
  view.classList.remove('enter');
  void view.offsetWidth;
  view.classList.add('enter');
  current = next;
  next.enter?.();

  document.querySelectorAll('.tab').forEach((tab) => {
    const active = tab.dataset.route === name;
    tab.classList.toggle('active', active);
    if (active) tab.setAttribute('aria-current', 'page');
    else tab.removeAttribute('aria-current');
  });
  document.body.dataset.route = name;
}

function bindSound() {
  const btn = $('btnSound');
  const sync = () => {
    btn.setAttribute('aria-pressed', String(sound.enabled));
    btn.textContent = sound.enabled ? '🔊' : '🔇';
  };
  btn.addEventListener('click', () => {
    sound.toggle();
    sync();
  });
  sync();
}

bindSound();
window.addEventListener('hashchange', navigate);
window.addEventListener('keydown', (e) => {
  if (e.target instanceof HTMLInputElement || e.target instanceof HTMLSelectElement || e.target instanceof HTMLTextAreaElement) return;
  if (e.ctrlKey || e.metaKey) return;
  if (e.key.toLowerCase() === 'm' && !e.altKey) $('btnSound').click();
  if (e.altKey && /^[1-4]$/.test(e.key)) location.hash = '#/' + ['lobby', 'blackjack', 'roulette', 'poker'][Number(e.key) - 1];
});

navigate();
