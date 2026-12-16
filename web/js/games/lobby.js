import { get } from '../api.js';
import { cardEl } from '../cards.js';
import { $, el, fmt, fmtChips } from '../ui.js';

const TEMPLATE = `
<div class="lobby">
  <header class="lobby-hero">
    <p class="eyebrow">Welcome to the</p>
    <h1>ROYALE <span>CASINO</span></h1>
    <p class="tagline">Pick a table. Every game runs on a native C++ engine, and every chip is play money.</p>
  </header>

  <div class="lobby-grid">
    <a class="game-card hud" href="#/blackjack" style="--accent: var(--cyan)">
      <div class="art art-bj" id="artBj"></div>
      <div class="body">
        <h2>Blackjack</h2>
        <p>Beat the dealer to 21. Split, double, surrender, take insurance and count cards with Hi-Lo.</p>
        <ul class="tags"><li>6-deck shoe</li><li>3 : 2</li><li>Strategy hints</li></ul>
        <div class="meta"><div><span>Balance</span><b id="lbBjBank">–</b></div><div><span>Rounds</span><b id="lbBjStat">–</b></div></div>
        <span class="play">Play blackjack <i>→</i></span>
      </div>
    </a>

    <a class="game-card hud" href="#/roulette" style="--accent: var(--magenta)">
      <div class="art art-rl"><div class="mini-wheel"><div class="mini-ball"></div></div></div>
      <div class="body">
        <h2>Roulette</h2>
        <p>European single-zero wheel with the full betting table: straight, split, street, corner, dozens and more.</p>
        <ul class="tags"><li>35 : 1</li><li>All bet types</li><li>Hot &amp; cold</li></ul>
        <div class="meta"><div><span>Balance</span><b id="lbRlBank">–</b></div><div><span>Spins</span><b id="lbRlStat">–</b></div></div>
        <span class="play">Play roulette <i>→</i></span>
      </div>
    </a>

    <a class="game-card hud" href="#/poker" style="--accent: var(--violet)">
      <div class="art art-pk" id="artPk"></div>
      <div class="body">
        <h2>Texas Hold'em</h2>
        <p>No-limit poker against AI opponents that estimate their odds by simulation. Bluff, raise and go all-in.</p>
        <ul class="tags"><li>Vs 1–4 bots</li><li>Side pots</li><li>Win odds</li></ul>
        <div class="meta"><div><span>Chips</span><b id="lbPkBank">–</b></div><div><span>Hands</span><b id="lbPkStat">–</b></div></div>
        <span class="play">Play poker <i>→</i></span>
      </div>
    </a>
  </div>

  <p class="lobby-foot"><kbd>Alt</kbd>+<kbd>1</kbd>–<kbd>4</kbd> switch tables · <kbd>M</kbd> sound on / off</p>
</div>
`;

function buildArt() {
  const bj = $('artBj');
  [{ r: 'A', s: 'S' }, { r: 'K', s: 'H' }].forEach((c, i) => {
    const wrap = el('div', 'fan-card');
    wrap.style.setProperty('--i', i);
    wrap.append(cardEl(c));
    bj.append(wrap);
  });

  const pk = $('artPk');
  [{ r: 'A', s: 'S' }, { r: 'K', s: 'S' }, { r: 'Q', s: 'S' }, { r: 'J', s: 'S' }, { r: '10', s: 'S' }].forEach((c, i) => {
    const wrap = el('div', 'fan-card fan5');
    wrap.style.setProperty('--i', i);
    wrap.append(cardEl(c));
    pk.append(wrap);
  });
  const chips = el('div', 'art-chips');
  ['c5', 'c25', 'c100', 'c500'].forEach((c) => chips.append(el('span', 'chip ' + c)));
  pk.append(chips);
}

function tilt(node) {
  node.addEventListener('mousemove', (e) => {
    const r = node.getBoundingClientRect();
    node.style.setProperty('--ry', ((e.clientX - r.left) / r.width - 0.5) * 8 + 'deg');
    node.style.setProperty('--rx', (0.5 - (e.clientY - r.top) / r.height) * 6 + 'deg');
  });
  node.addEventListener('mouseleave', () => {
    node.style.setProperty('--rx', '0deg');
    node.style.setProperty('--ry', '0deg');
  });
}

async function refresh() {
  const [bj, rl, pk] = await Promise.allSettled([get('state'), get('roulette/state'), get('poker/state')]);
  if (bj.status === 'fulfilled') {
    $('lbBjBank').textContent = fmt(bj.value.bankroll);
    $('lbBjStat').textContent = bj.value.stats.rounds;
  }
  if (rl.status === 'fulfilled') {
    $('lbRlBank').textContent = fmt(rl.value.bankroll);
    $('lbRlStat').textContent = rl.value.stats.spins;
  }
  if (pk.status === 'fulfilled') {
    $('lbPkBank').textContent = fmtChips(pk.value.seats[0].stack);
    $('lbPkStat').textContent = pk.value.stats.hands;
  }
}

export default {
  id: 'lobby',
  mount(root) {
    root.innerHTML = TEMPLATE;
    buildArt();
    root.querySelectorAll('.game-card').forEach(tilt);
  },
  enter() {
    refresh();
  },
};
