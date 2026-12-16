import { get, post } from '../api.js';
import { chipEl } from '../cards.js';
import { sound } from '../sound.js';
import { $, bank, confetti, el, fmt, toast } from '../ui.js';

const TEMPLATE = `
<div class="view-bar">
  <div class="view-title"><span class="glyph">◎</span> Roulette <small>European · single zero · straight up pays 35 to 1</small></div>
  <div class="view-tools">
    <button class="tool" id="rlBtnPanel" aria-pressed="true" title="Statistics panel">Stats</button>
    <button class="tool" id="rlBtnReset" title="Start a new session">New game</button>
  </div>
</div>

<div class="rl-layout" id="rlLayout">
  <section class="rl-main">
    <div class="rl-stage hud">
      <div class="rl-wheel-wrap" id="rlWheelWrap">
        <canvas id="rlWheel" aria-label="Roulette wheel"></canvas>
        <div class="rl-hub" id="rlHub" hidden></div>
      </div>
      <div class="rl-banner" id="rlBanner" role="status" aria-live="polite">Place your bets</div>
      <div class="rl-recent" id="rlRecent" aria-label="Recent numbers"></div>
    </div>

    <div class="rl-play hud">
      <div class="rl-board" id="rlBoard"></div>
      <div class="rl-controls">
        <div class="rl-chips" id="rlChips"></div>
        <div class="rl-total"><span class="k">Total bet</span><span class="v" id="rlTotal">$0</span></div>
        <div class="rl-buttons">
          <button class="btn ghost" id="rlUndo" title="Undo (Backspace)">Undo</button>
          <button class="btn ghost" id="rlClear" title="Clear all bets (Delete)">Clear</button>
          <button class="btn ghost" id="rlRebet">Rebet</button>
          <button class="btn ghost" id="rlDouble">×2</button>
          <button class="btn primary big" id="rlSpin">Spin <kbd>↵</kbd></button>
        </div>
      </div>
      <p class="rl-tip muted small">Click a number or a line between numbers to place a chip. Right-click removes one. Hover to see the odds.</p>
    </div>
  </section>

  <aside class="panel" id="rlPanel">
    <section class="card-panel hud">
      <h2>Session</h2>
      <dl class="stats" id="rlStats"></dl>
    </section>
    <section class="card-panel hud">
      <h2>Colours</h2>
      <div class="rl-dist" id="rlDist"></div>
    </section>
    <section class="card-panel hud">
      <h2>Hot &amp; cold</h2>
      <div class="rl-hotcold" id="rlHotCold"><p class="muted small">Spin a few times to see the numbers that come up most and least.</p></div>
    </section>
    <section class="card-panel hud">
      <h2>Payouts</h2>
      <dl class="stats rl-payouts">
        <dt>Straight up (1 number)</dt><dd>35 : 1</dd>
        <dt>Split (2)</dt><dd>17 : 1</dd>
        <dt>Street / trio (3)</dt><dd>11 : 1</dd>
        <dt>Corner (4)</dt><dd>8 : 1</dd>
        <dt>Six line (6)</dt><dd>5 : 1</dd>
        <dt>Dozen / column (12)</dt><dd>2 : 1</dd>
        <dt>Red, black, odd, even, low, high</dt><dd>1 : 1</dd>
      </dl>
      <p class="muted small">The single zero gives the house a 2.7% edge on every bet.</p>
    </section>
  </aside>
</div>

<dialog id="rlSettings">
  <form method="dialog" id="rlSettingsForm">
    <h2>New roulette game</h2>
    <p class="muted small">This resets your balance and statistics.</p>
    <label>Starting balance
      <select name="bankroll">
        <option value="50000">$500</option>
        <option value="100000" selected>$1,000</option>
        <option value="500000">$5,000</option>
        <option value="1000000">$10,000</option>
      </select>
    </label>
    <div class="dialog-actions">
      <button class="btn ghost" value="cancel" formnovalidate>Cancel</button>
      <button class="btn primary" value="ok">Start new game</button>
    </div>
  </form>
</dialog>
`;

const OWNER = 'roulette';
const CHIP_VALUES = [100, 500, 2500, 10000, 50000];
const TAU = Math.PI * 2;
const mod = (a, n) => ((a % n) + n) % n;

let R = null; // latest server state
let active = false;
let panelOn = localStorage.getItem('rl.panel') !== '0';
let selectedChip = 500;
let spinning = false;

// bets on the table: key -> { numbers, amount }
const bets = new Map();
let undoStack = [];
let lastBets = [];
let resolved = false; // true while the previous result is still shown on the table

/* ------------------------------------------------------------------ */
/* wheel                                                               */
/* ------------------------------------------------------------------ */

let canvas, g, staticImg, size = 0, dpr = 1;
let order = [];
let SEG = TAU / 37;
let wheelAngle = 0;
let restRel = null; // ball position relative to the wheel when it is resting in a pocket
let flight = null; // { theta, r } while the ball is in motion
let lastFrame = 0;
let looping = false;

const isRed = (n) => R && R.reds.includes(n);
const colorOf = (n) => (n === 0 ? 'green' : isRed(n) ? 'red' : 'black');

function buildStatic() {
  const off = document.createElement('canvas');
  off.width = off.height = Math.round(size * dpr);
  const c = off.getContext('2d');
  c.scale(dpr, dpr);
  const cx = size / 2, cy = size / 2, Rr = size / 2 - 3;

  const rim = c.createRadialGradient(cx, cy, Rr * 0.8, cx, cy, Rr);
  rim.addColorStop(0, '#0a1230');
  rim.addColorStop(0.75, '#18265a');
  rim.addColorStop(1, '#0a1028');
  c.beginPath(); c.arc(cx, cy, Rr, 0, TAU); c.fillStyle = rim; c.fill();
  c.lineWidth = 2; c.strokeStyle = 'rgba(34,228,255,0.9)'; c.shadowColor = '#22e4ff'; c.shadowBlur = 14; c.stroke(); c.shadowBlur = 0;

  const outer = Rr * 0.86, inner = Rr * 0.62;
  for (let i = 0; i < 37; i++) {
    const n = order[i];
    const a0 = i * SEG - SEG / 2 - Math.PI / 2, a1 = a0 + SEG;
    c.beginPath(); c.arc(cx, cy, outer, a0, a1); c.arc(cx, cy, inner, a1, a0, true); c.closePath();
    c.fillStyle = n === 0 ? '#0fae75' : isRed(n) ? '#d4235f' : '#0d1530';
    c.fill();
    c.lineWidth = 1; c.strokeStyle = 'rgba(150,200,255,0.28)'; c.stroke();
  }
  c.font = `700 ${size * 0.04}px Bahnschrift, "Segoe UI", sans-serif`;
  c.textAlign = 'center'; c.textBaseline = 'middle';
  for (let i = 0; i < 37; i++) {
    c.save(); c.translate(cx, cy); c.rotate(i * SEG);
    c.fillStyle = '#fff'; c.shadowColor = 'rgba(0,0,0,0.7)'; c.shadowBlur = 3;
    c.fillText(String(order[i]), 0, -Rr * 0.745);
    c.restore();
  }

  const turret = c.createRadialGradient(cx, cy, 0, cx, cy, inner);
  turret.addColorStop(0, '#1b2a5c'); turret.addColorStop(0.55, '#0e1738'); turret.addColorStop(1, '#070c20');
  c.beginPath(); c.arc(cx, cy, inner, 0, TAU); c.fillStyle = turret; c.fill();
  c.lineWidth = 2; c.strokeStyle = 'rgba(139,92,255,0.85)'; c.shadowColor = '#8b5cff'; c.shadowBlur = 10; c.stroke(); c.shadowBlur = 0;

  c.strokeStyle = 'rgba(34,228,255,0.55)'; c.lineWidth = 2;
  for (let k = 0; k < 4; k++) {
    const a = (k * Math.PI) / 2 + Math.PI / 4;
    c.beginPath(); c.moveTo(cx + Math.cos(a) * inner * 0.3, cy + Math.sin(a) * inner * 0.3); c.lineTo(cx + Math.cos(a) * inner * 0.92, cy + Math.sin(a) * inner * 0.92); c.stroke();
  }
  c.beginPath(); c.arc(cx, cy, inner * 0.3, 0, TAU);
  c.strokeStyle = 'rgba(34,228,255,0.8)'; c.stroke();
  staticImg = off;
}

function draw() {
  if (!g || !staticImg) return;
  const cx = size / 2, cy = size / 2;
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, size, size);
  g.save(); g.translate(cx, cy); g.rotate(wheelAngle); g.drawImage(staticImg, -size / 2, -size / 2, size, size); g.restore();

  // fixed marker at the top
  g.beginPath(); g.moveTo(cx - 8, 1); g.lineTo(cx + 8, 1); g.lineTo(cx, 17); g.closePath();
  g.fillStyle = '#22e4ff'; g.shadowColor = '#22e4ff'; g.shadowBlur = 12; g.fill(); g.shadowBlur = 0;

  const ball = flight || (restRel !== null ? { theta: wheelAngle + restRel, r: (size / 2 - 3) * 0.745 } : null);
  if (ball) {
    const x = cx + Math.sin(ball.theta) * ball.r, y = cy - Math.cos(ball.theta) * ball.r;
    const rad = size * 0.019;
    const grad = g.createRadialGradient(x - rad * 0.3, y - rad * 0.3, 1, x, y, rad);
    grad.addColorStop(0, '#fff'); grad.addColorStop(1, '#bcd7ff');
    g.beginPath(); g.arc(x, y, rad, 0, TAU); g.fillStyle = grad;
    g.shadowColor = 'rgba(255,255,255,0.9)'; g.shadowBlur = 10; g.fill(); g.shadowBlur = 0;
  }
}

function idleLoop(now) {
  if (!active) { lastFrame = 0; looping = false; return; }
  if (!spinning) {
    const dt = lastFrame ? Math.min(64, now - lastFrame) : 16;
    wheelAngle = mod(wheelAngle + dt * 0.00007, TAU);
    draw();
  }
  lastFrame = now;
  requestAnimationFrame(idleLoop);
}

function resizeWheel() {
  const wrap = $('rlWheelWrap');
  if (!wrap || !order.length) return;
  const w = Math.floor(wrap.getBoundingClientRect().width);
  if (w < 50 || (w === size && staticImg)) return;
  size = w;
  dpr = window.devicePixelRatio || 1;
  canvas.width = Math.round(size * dpr);
  canvas.height = Math.round(size * dpr);
  canvas.style.height = size + 'px';
  buildStatic();
  draw();
}

const easeOutCubic = (t) => 1 - Math.pow(1 - t, 3);
const smooth = (t) => t * t * (3 - 2 * t);

// Animates the wheel and ball so that the ball lands in the pocket of `number`.
function animateSpin(number) {
  return new Promise((resolve) => {
    const k = order.indexOf(number);
    const T = 6400;
    const startW = wheelAngle;
    const finalW = startW + 3 * TAU + mod(-k * SEG - startW, TAU);
    const startB = Math.random() * TAU;
    const finalB = startB - (7 * TAU + mod(startB, TAU));
    const trackR = (size / 2 - 3) * 0.93, pocketR = (size / 2 - 3) * 0.745;
    const t0 = performance.now();
    let lastPocket = -1;

    sound.spin(T / 1000 - 0.4);
    const step = (now) => {
      const t = Math.min(1, (now - t0) / T);
      wheelAngle = startW + (finalW - startW) * easeOutCubic(t);
      const theta = startB + (finalB - startB) * (1 - Math.pow(1 - t, 3.4));
      let r = trackR;
      if (t > 0.6) {
        const u = (t - 0.6) / 0.4;
        r = trackR + (pocketR - trackR) * smooth(Math.min(1, u * 1.15));
        if (u > 0.55 && u < 1) r += Math.sin(u * 46) * (1 - u) * size * 0.012;
      }
      flight = { theta, r };
      if (t > 0.62) {
        const pocket = Math.floor(mod(theta - wheelAngle + SEG / 2, TAU) / SEG);
        if (pocket !== lastPocket) { lastPocket = pocket; if (t < 0.985) sound.tick(0.045); }
      }
      draw();
      if (t < 1) { requestAnimationFrame(step); return; }
      flight = null;
      restRel = k * SEG;
      wheelAngle = mod(wheelAngle, TAU);
      sound.settle();
      draw();
      resolve();
    };
    requestAnimationFrame(step);
  });
}

/* ------------------------------------------------------------------ */
/* betting table                                                       */
/* ------------------------------------------------------------------ */

const betKey = (nums) => [...nums].sort((a, b) => a - b).join(',');
const cellNumber = (c, r) => c * 3 + 3 - r; // column 0-11, row 0 (top) - 2

function betName(nums) {
  const n = nums.length;
  if (n === 1) return 'Straight up';
  if (n === 2) return 'Split';
  if (n === 3) return nums.includes(0) ? 'Trio' : 'Street';
  if (n === 4) return nums.includes(0) ? 'First four' : 'Corner';
  if (n === 6) return 'Six line';
  if (n === 12) return 'Dozen / column';
  return 'Even money';
}

function buildBoard() {
  const board = $('rlBoard');
  board.replaceChildren();

  const spot = (tag, cls, nums, label, title) => {
    const node = el(tag, cls);
    node.type = tag === 'button' ? 'button' : undefined;
    node.dataset.nums = nums.join(',');
    node.dataset.key = betKey(nums);
    if (label !== undefined) node.append(el('span', null, label));
    node.title = title || `${betName(nums)} · pays ${36 / nums.length - 1} to 1`;
    return node;
  };

  const zero = spot('button', 'rl-cell zero green', [0], '0', 'Zero · pays 35 to 1');
  zero.dataset.n = 0;

  const numbers = el('div', 'rl-numbers');
  for (let r = 0; r < 3; r++) {
    for (let c = 0; c < 12; c++) {
      const n = cellNumber(c, r);
      const cell = spot('button', 'rl-cell ' + colorOf(n), [n], String(n), `${n} · pays 35 to 1`);
      cell.dataset.n = n;
      numbers.append(cell);
    }
  }

  const hot = (nums, x, y, cls) => {
    const h = spot('button', 'rl-hot ' + cls, nums, undefined);
    h.style.left = x * 100 + '%';
    h.style.top = y * 100 + '%';
    numbers.append(h);
  };
  for (let c = 0; c < 12; c++) {
    for (let r = 0; r < 3; r++) {
      const n = cellNumber(c, r);
      if (c < 11) hot([n, n + 3], (c + 1) / 12, (r + 0.5) / 3, 'split');
      if (r > 0) hot([n, n + 1], (c + 0.5) / 12, r / 3, 'split');
      if (c < 11 && r > 0) hot([n, n + 1, n + 3, n + 4], (c + 1) / 12, r / 3, 'corner');
    }
    hot([3 * c + 1, 3 * c + 2, 3 * c + 3], (c + 0.5) / 12, 1, 'street');
    if (c < 11) hot([3 * c + 1, 3 * c + 2, 3 * c + 3, 3 * c + 4, 3 * c + 5, 3 * c + 6], (c + 1) / 12, 1, 'line');
  }
  hot([0, 3], 0, 0.5 / 3, 'split');
  hot([0, 2], 0, 1.5 / 3, 'split');
  hot([0, 1], 0, 2.5 / 3, 'split');
  hot([0, 2, 3], 0, 1 / 3, 'corner');
  hot([0, 1, 2], 0, 2 / 3, 'corner');
  hot([0, 1, 2, 3], 0, 1, 'corner');

  const cols = el('div', 'rl-cols');
  for (const m of [0, 2, 1]) { // top row holds 3,6,9... (n % 3 === 0)
    const nums = [];
    for (let n = 1; n <= 36; n++) if (n % 3 === m) nums.push(n);
    cols.append(spot('button', 'rl-cell outside', nums, '2 : 1'));
  }

  const dozens = el('div', 'rl-dozens');
  ['1st 12', '2nd 12', '3rd 12'].forEach((label, d) => {
    dozens.append(spot('button', 'rl-cell outside', Array.from({ length: 12 }, (_, i) => d * 12 + i + 1), label));
  });

  const range = (a, b) => Array.from({ length: b - a + 1 }, (_, i) => a + i);
  const all = range(1, 36);
  const even = el('div', 'rl-even');
  [
    ['1 – 18', range(1, 18), ''],
    ['Even', all.filter((n) => n % 2 === 0), ''],
    ['Red', all.filter(isRed), 'red-bet'],
    ['Black', all.filter((n) => !isRed(n)), 'black-bet'],
    ['Odd', all.filter((n) => n % 2 === 1), ''],
    ['19 – 36', range(19, 36), ''],
  ].forEach(([label, nums, cls]) => even.append(spot('button', 'rl-cell outside ' + cls, nums, label)));

  board.append(zero, numbers, cols, el('div'), dozens, el('div'), el('div'), even, el('div'));
}

const totalBet = () => [...bets.values()].reduce((s, b) => s + b.amount, 0);
// Once a spin has resolved the bets are only on display, the server already settled them.
const available = () => (R ? R.bankroll - (resolved ? 0 : totalBet()) : 0);

function shortMoney(cents) {
  const d = cents / 100;
  if (d >= 1000) return (d / 1000).toFixed(d % 1000 ? 1 : 0) + 'k';
  return Number.isInteger(d) ? String(d) : d.toFixed(2);
}

function markerTier(amount) {
  if (amount >= 50000) return 'c500';
  if (amount >= 10000) return 'c100';
  if (amount >= 2500) return 'c25';
  if (amount >= 500) return 'c5';
  return 'c1';
}

function renderMarkers() {
  const board = $('rlBoard');
  board.querySelectorAll('.rl-marker').forEach((m) => m.remove());
  for (const [key, b] of bets) {
    const host = board.querySelector(`[data-key="${key}"]`);
    if (!host) continue;
    const m = el('span', 'rl-marker ' + markerTier(b.amount), shortMoney(b.amount));
    host.append(m);
  }
  $('rlTotal').textContent = fmt(totalBet());
  if (R && !spinning) bank.set(OWNER, available(), false);
  updateControls();
}

function clearResultVisuals() {
  if (!resolved) return;
  resolved = false;
  bets.clear();
  undoStack = [];
  $('rlBoard').querySelectorAll('.win, .winning-number').forEach((n) => n.classList.remove('win', 'winning-number'));
  setBanner('Place your bets', '');
}

function addBet(nums, amount) {
  if (spinning || !R) return;
  clearResultVisuals();
  const key = betKey(nums);
  const current = bets.get(key)?.amount || 0;
  if (current + amount > R.maxBet) { toast('Maximum bet per spot is ' + fmt(R.maxBet)); return; }
  if (totalBet() + amount > R.bankroll) { toast('Not enough chips'); return; }
  bets.set(key, { numbers: nums, amount: current + amount });
  undoStack.push({ key, amount });
  sound.chip();
  renderMarkers();
}

function removeBet(nums) {
  if (spinning || resolved) return;
  const key = betKey(nums);
  const b = bets.get(key);
  if (!b) return;
  b.amount -= Math.min(selectedChip, b.amount);
  if (b.amount <= 0) bets.delete(key);
  sound.click();
  renderMarkers();
}

function undo() {
  if (spinning) return;
  clearResultVisuals();
  const last = undoStack.pop();
  if (!last) return;
  const b = bets.get(last.key);
  if (b) {
    b.amount -= Math.min(last.amount, b.amount);
    if (b.amount <= 0) bets.delete(last.key);
  }
  sound.click();
  renderMarkers();
}

function clearBets() {
  if (spinning) return;
  resolved = false;
  bets.clear();
  undoStack = [];
  $('rlBoard').querySelectorAll('.win, .winning-number').forEach((n) => n.classList.remove('win', 'winning-number'));
  if (R) setBanner(R.bankroll < R.minBet ? 'Out of chips — start a new game' : 'Place your bets', '');
  renderMarkers();
}

function rebet() {
  if (spinning || !lastBets.length) return;
  clearResultVisuals();
  const total = lastBets.reduce((s, b) => s + b.amount, 0);
  if (total > R.bankroll) { toast('Not enough chips to repeat your last bets'); return; }
  bets.clear();
  undoStack = [];
  for (const b of lastBets) {
    bets.set(betKey(b.numbers), { numbers: b.numbers, amount: b.amount });
    undoStack.push({ key: betKey(b.numbers), amount: b.amount });
  }
  sound.chip();
  renderMarkers();
}

function doubleBets() {
  if (spinning || !bets.size) return;
  if (totalBet() * 2 > R.bankroll) { toast('Not enough chips to double'); return; }
  for (const b of bets.values()) if (b.amount * 2 > R.maxBet) { toast('Maximum bet per spot is ' + fmt(R.maxBet)); return; }
  for (const [key, b] of bets) {
    undoStack.push({ key, amount: b.amount });
    b.amount *= 2;
  }
  sound.chip();
  renderMarkers();
}

function setBanner(text, kind) {
  const b = $('rlBanner');
  b.className = 'rl-banner ' + kind;
  b.textContent = text;
}

function updateControls() {
  const has = bets.size > 0;
  $('rlSpin').disabled = spinning || !has;
  $('rlUndo').disabled = spinning || !undoStack.length;
  $('rlClear').disabled = spinning || (!has && !resolved);
  $('rlRebet').disabled = spinning || !lastBets.length;
  $('rlDouble').disabled = spinning || !has || resolved;
  document.querySelectorAll('#rlChips .chip').forEach((chip) => {
    chip.disabled = spinning;
    chip.classList.toggle('selected', Number(chip.dataset.value) === selectedChip);
  });
}

/* ------------------------------------------------------------------ */
/* spinning                                                            */
/* ------------------------------------------------------------------ */

function encodeBets() {
  return [...bets.values()].map((b) => `${b.numbers.join(',')}:${b.amount}`).join(';');
}

async function spin() {
  if (spinning || !bets.size || !R) return;
  const placed = [...bets.values()].map((b) => ({ numbers: [...b.numbers], amount: b.amount }));
  let next;
  try {
    spinning = true;
    updateControls();
    next = await post('roulette/spin', { bets: encodeBets() });
  } catch (err) {
    spinning = false;
    toast(err.message);
    updateControls();
    return;
  }

  lastBets = placed;
  setBanner('No more bets…', 'spin');
  $('rlHub').hidden = true;
  restRel = null;
  bank.set(OWNER, next.bankroll - next.last.returned, false);
  await animateSpin(next.last.number);

  R = next;
  spinning = false;
  resolved = true;
  showResult(next);
  updateSide();
  updateControls();
}

function showResult(s) {
  const last = s.last;
  const n = last.number;
  const hub = $('rlHub');
  hub.hidden = false;
  hub.className = 'rl-hub ' + colorOf(n);
  hub.textContent = String(n);

  const board = $('rlBoard');
  board.querySelector(`.rl-cell[data-n="${n}"]`)?.classList.add('winning-number');
  last.bets.forEach((b) => {
    if (!b.won) return;
    board.querySelectorAll(`[data-key="${betKey(b.numbers)}"]`).forEach((node) => node.classList.add('win'));
  });
  board.querySelectorAll('.rl-marker').forEach((m) => {
    if (!m.parentElement.classList.contains('win')) m.classList.add('lost');
  });

  const net = last.net;
  const label = `${n} ${colorOf(n).toUpperCase()}`;
  if (net > 0) {
    setBanner(`${label} — you win ${fmt(net)}`, 'win');
    sound.win();
    if (last.bets.some((b) => b.won && b.numbers.length === 1) || net >= last.staked * 5) { confetti(60); sound.blackjack(); }
  } else if (net === 0 && last.returned > 0) {
    setBanner(`${label} — you break even`, 'push');
    sound.push();
  } else {
    setBanner(`${label} — you lose ${fmt(last.staked)}`, 'lose');
    sound.lose();
  }
  bank.set(OWNER, s.bankroll, true);
}

/* ------------------------------------------------------------------ */
/* side panel                                                          */
/* ------------------------------------------------------------------ */

function chipNumber(n, cls = '') {
  return el('span', `rl-num ${colorOf(n)} ${cls}`.trim(), String(n));
}

function updateSide() {
  if (!R) return;
  const st = R.stats;
  const rows = [
    ['Spins', st.spins],
    ['Total wagered', fmt(st.wagered)],
    ['Net result', fmt(st.net), st.net > 0 ? 'pos' : st.net < 0 ? 'neg' : ''],
    ['Biggest win', fmt(st.biggestWin)],
    ['Return to player', st.wagered ? ((1 + st.net / st.wagered) * 100).toFixed(1) + '%' : '–'],
  ];
  const dl = $('rlStats');
  dl.replaceChildren();
  for (const [k, v, cls] of rows) dl.append(el('dt', null, k), el('dd', cls || null, String(v)));

  const recent = $('rlRecent');
  recent.replaceChildren();
  [...R.history].reverse().slice(0, 14).forEach((n, i) => recent.append(chipNumber(n, i === 0 ? 'latest' : '')));

  const dist = $('rlDist');
  dist.replaceChildren();
  const total = Math.max(1, st.spins);
  [['Red', st.reds, 'red'], ['Black', st.blacks, 'black'], ['Green', st.greens, 'green']].forEach(([label, count, cls]) => {
    const row = el('div', 'rl-dist-row');
    const bar = el('div', 'rl-bar');
    const fill = el('div', 'rl-bar-fill ' + cls);
    fill.style.width = (count / total) * 100 + '%';
    bar.append(fill);
    row.append(el('span', 'k', label), bar, el('span', 'v', `${count} · ${Math.round((count / total) * 100)}%`));
    dist.append(row);
  });

  const hc = $('rlHotCold');
  if (st.spins >= 5) {
    hc.replaceChildren();
    const ranked = R.counts.map((count, n) => ({ n, count }));
    const hot = [...ranked].sort((a, b) => b.count - a.count || a.n - b.n).slice(0, 5);
    const cold = [...ranked].sort((a, b) => a.count - b.count || a.n - b.n).slice(0, 5);
    const group = (title, items) => {
      const box = el('div', 'rl-hc');
      box.append(el('span', 'k', title));
      const list = el('div', 'rl-hc-list');
      items.forEach((i) => {
        const item = el('span', 'rl-hc-item');
        item.append(chipNumber(i.n), el('small', null, '×' + i.count));
        list.append(item);
      });
      box.append(list);
      return box;
    };
    hc.append(group('Hot', hot), group('Cold', cold));
  }
}

/* ------------------------------------------------------------------ */
/* wiring                                                              */
/* ------------------------------------------------------------------ */

function bindEvents() {
  const board = $('rlBoard');
  board.addEventListener('click', (e) => {
    const t = e.target.closest('[data-nums]');
    if (t) addBet(t.dataset.nums.split(',').map(Number), selectedChip);
  });
  board.addEventListener('contextmenu', (e) => {
    const t = e.target.closest('[data-nums]');
    if (!t) return;
    e.preventDefault();
    removeBet(t.dataset.nums.split(',').map(Number));
  });
  const highlight = (nums) => board.querySelectorAll('.rl-cell[data-n]').forEach((c) => c.classList.toggle('hl', nums.includes(Number(c.dataset.n))));
  board.addEventListener('mouseover', (e) => {
    const t = e.target.closest('[data-nums]');
    highlight(t ? t.dataset.nums.split(',').map(Number) : []);
  });
  board.addEventListener('mouseleave', () => highlight([]));

  const tray = $('rlChips');
  CHIP_VALUES.forEach((v) => tray.append(chipEl(v, (value) => { selectedChip = value; sound.click(); updateControls(); })));

  $('rlUndo').addEventListener('click', undo);
  $('rlClear').addEventListener('click', clearBets);
  $('rlRebet').addEventListener('click', rebet);
  $('rlDouble').addEventListener('click', doubleBets);
  $('rlSpin').addEventListener('click', spin);

  const layout = $('rlLayout');
  layout.classList.toggle('no-panel', !panelOn);
  $('rlBtnPanel').setAttribute('aria-pressed', String(panelOn));
  $('rlBtnPanel').addEventListener('click', () => {
    panelOn = !panelOn;
    localStorage.setItem('rl.panel', panelOn ? '1' : '0');
    layout.classList.toggle('no-panel', !panelOn);
    $('rlBtnPanel').setAttribute('aria-pressed', String(panelOn));
    requestAnimationFrame(resizeWheel);
  });

  const dlg = $('rlSettings');
  $('rlBtnReset').addEventListener('click', () => { if (!spinning) dlg.showModal(); });
  dlg.addEventListener('close', async () => {
    if (dlg.returnValue !== 'ok') return;
    try {
      R = await post('roulette/reset', { bankroll: new FormData($('rlSettingsForm')).get('bankroll') });
      bets.clear(); undoStack = []; lastBets = []; resolved = false; restRel = null;
      $('rlHub').hidden = true;
      $('rlBoard').querySelectorAll('.win, .winning-number').forEach((n) => n.classList.remove('win', 'winning-number'));
      setBanner('Place your bets', '');
      bank.show(OWNER, 'Balance', R.bankroll);
      renderMarkers();
      updateSide();
    } catch (err) {
      toast(err.message);
    }
  });

  window.addEventListener('keydown', (e) => {
    if (!active || dlg.open || e.ctrlKey || e.metaKey || e.altKey) return;
    if (e.target instanceof HTMLSelectElement || e.target instanceof HTMLInputElement) return;
    if (e.key === 'Enter') { e.preventDefault(); spin(); }
    else if (e.key === 'Backspace') { e.preventDefault(); undo(); }
    else if (e.key === 'Delete') clearBets();
    else if (/^[1-5]$/.test(e.key)) { selectedChip = CHIP_VALUES[Number(e.key) - 1]; updateControls(); }
  });

  new ResizeObserver(() => { if (active) resizeWheel(); }).observe($('rlWheelWrap'));
}

async function init() {
  try {
    R = await get('roulette/state');
    order = R.wheel;
    SEG = TAU / order.length;
    buildBoard();
    if (active) bank.show(OWNER, 'Balance', R.bankroll);
    staticImg = null;
    resizeWheel();
    updateSide();
    renderMarkers();
    if (R.last.number >= 0) {
      const hub = $('rlHub');
      hub.hidden = false;
      hub.className = 'rl-hub ' + colorOf(R.last.number);
      hub.textContent = String(R.last.number);
      restRel = order.indexOf(R.last.number) * SEG;
    }
  } catch (err) {
    setBanner('Cannot reach the game server.', 'lose');
    toast(err.message);
  }
}

export default {
  id: 'roulette',
  mount(root) {
    root.innerHTML = TEMPLATE;
    canvas = $('rlWheel');
    g = canvas.getContext('2d');
    bindEvents();
    init();
  },
  enter() {
    active = true;
    if (R) bank.show(OWNER, 'Balance', available());
    requestAnimationFrame(() => {
      resizeWheel();
      if (!looping) { looping = true; requestAnimationFrame(idleLoop); }
    });
  },
  leave() {
    active = false;
  },
};
