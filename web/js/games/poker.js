import { get, post } from '../api.js';
import { cardEl } from '../cards.js';
import { sound } from '../sound.js';
import { $, bank, confetti, el, fmtChips, show, toast } from '../ui.js';

const TEMPLATE = `
<div class="view-bar">
  <div class="view-title"><span class="glyph">♦</span> Texas Hold'em <small id="pkBlinds">No-limit · you vs the bots</small></div>
  <div class="view-tools">
    <button class="tool" id="pkBtnOdds" aria-pressed="true" title="Show win probability">Odds</button>
    <button class="tool" id="pkBtnPanel" aria-pressed="true" title="Info panel">Info</button>
    <button class="tool" id="pkBtnNew" title="Start a new game">New game</button>
  </div>
</div>

<div class="pk-layout" id="pkLayout">
  <section class="pk-main">
    <div class="pk-table" id="pkTable">
      <div class="pk-felt"></div>
      <div class="pk-center">
        <div class="pk-pot" id="pkPot"><span class="mini-chip"></span><span class="k">POT</span><span class="v" id="pkPotVal">0</span></div>
        <div class="pk-board cards" id="pkBoard"></div>
        <div class="pk-banner" id="pkBanner" role="status" aria-live="polite"></div>
      </div>
      <div class="pk-seats" id="pkSeats"></div>
      <div class="pk-overlay" id="pkOver" hidden>
        <div class="pk-over-title" id="pkOverTitle"></div>
        <div class="pk-over-sub" id="pkOverSub"></div>
        <button class="btn primary big" id="pkOverNew">Play again</button>
      </div>
    </div>

    <div class="pk-actions hud" id="pkActions">
      <div class="pk-msg" id="pkMsg"></div>

      <div class="pk-controls" id="pkControls" hidden>
        <button class="btn danger action" id="pkFold"><b>Fold</b><kbd>F</kbd></button>
        <button class="btn action" id="pkCall"><b>Check</b><kbd>C</kbd></button>
        <div class="pk-raise" id="pkRaiseBox">
          <div class="pk-quick">
            <button class="tool" data-q="min">Min</button>
            <button class="tool" data-q="0.5">1/2 pot</button>
            <button class="tool" data-q="0.75">3/4 pot</button>
            <button class="tool" data-q="1">Pot</button>
            <button class="tool" data-q="max">All-in <kbd>A</kbd></button>
          </div>
          <div class="pk-slider">
            <input type="range" id="pkSlider" aria-label="Raise amount">
            <input type="number" id="pkAmount" aria-label="Raise to">
          </div>
        </div>
        <button class="btn primary action" id="pkRaise"><b id="pkRaiseLabel">Raise</b><kbd>R</kbd></button>
      </div>

      <div class="pk-next" id="pkNext" hidden>
        <button class="btn primary big" id="pkDeal">Deal next hand <kbd>↵</kbd></button>
      </div>
    </div>
  </section>

  <aside class="panel" id="pkPanel">
    <section class="card-panel hud">
      <h2>Win probability</h2>
      <div class="pk-equity"><span class="pk-eq-val" id="pkEq">–</span><span class="pk-eq-hand" id="pkEqHand"></span></div>
      <div class="meter"><div class="meter-fill" id="pkEqBar"></div></div>
      <p class="muted small" id="pkEqNote">Chance to win against random hands.</p>
    </section>

    <section class="card-panel hud">
      <h2>Table log</h2>
      <div class="pk-log" id="pkLog"></div>
    </section>

    <section class="card-panel hud">
      <h2>Session</h2>
      <dl class="stats" id="pkStats"></dl>
    </section>

    <section class="card-panel hud">
      <h2>Hand rankings</h2>
      <ol class="pk-ranks">
        <li>Royal Flush</li><li>Straight Flush</li><li>Four of a Kind</li><li>Full House</li><li>Flush</li>
        <li>Straight</li><li>Three of a Kind</li><li>Two Pair</li><li>Pair</li><li>High Card</li>
      </ol>
      <p class="small muted"><kbd>F</kbd> fold · <kbd>C</kbd> check/call · <kbd>R</kbd> raise · <kbd>A</kbd> all-in · <kbd>↵</kbd> deal</p>
    </section>
  </aside>
</div>

<dialog id="pkSettings">
  <form method="dialog" id="pkSettingsForm">
    <h2>New poker game</h2>
    <p class="muted small">Everyone starts with the same number of chips. Last player standing wins.</p>
    <label>Opponents
      <select name="bots"><option value="1">1 bot (heads-up)</option><option value="2">2 bots</option><option value="3" selected>3 bots</option><option value="4">4 bots</option></select>
    </label>
    <label>Starting chips
      <select name="stack">
        <option value="2000">2,000 chips (blinds 10 / 20)</option>
        <option value="5000">5,000 chips (blinds 25 / 50)</option>
        <option value="10000" selected>10,000 chips (blinds 50 / 100)</option>
        <option value="50000">50,000 chips (blinds 250 / 500)</option>
      </select>
    </label>
    <div class="dialog-actions">
      <button class="btn ghost" value="cancel" formnovalidate>Cancel</button>
      <button class="btn primary" value="ok">Start new game</button>
    </div>
  </form>
</dialog>
`;

const OWNER = 'poker';
const IN_PLAY = ['preflop', 'flop', 'turn', 'river'];
const HUMAN_POS = [50, 80];
const SEAT_POS = {
  1: [[50, 19]],
  2: [[24, 27], [76, 27]],
  3: [[10, 54], [50, 18], [90, 54]],
  4: [[9, 62], [31, 19], [69, 19], [91, 62]],
};
const COLORS = { YOU: '#ffd166', NOVA: '#22e4ff', ATLAS: '#ff3ea5', ECHO: '#8b5cff', VEGA: '#4dffb4' };

let S = null; // latest server state
let prev = null; // state that was rendered before S
let active = false;
let busy = false; // a human request is in flight
let stepTimer = null;
let oddsOn = localStorage.getItem('pk.odds') !== '0';
let panelOn = localStorage.getItem('pk.panel') !== '0';
let raiseAmount = 0;
let raiseFor = '';
let lastNet = 0;

const inPlay = (s) => IN_PLAY.includes(s.phase);
const botTurn = (s) => inPlay(s) && !s.humanTurn && s.toAct >= 0;

/* ------------------------------------------------------------------ */
/* rendering                                                           */
/* ------------------------------------------------------------------ */

function buildSeat(seat, i, s, ctx) {
  const n = s.seats.length;
  const pos = seat.human ? HUMAN_POS : SEAT_POS[n - 1][i - 1];
  const showdown = s.phase === 'showdown';
  const node = el('div', 'pk-seat');
  node.style.left = pos[0] + '%';
  node.style.top = pos[1] + '%';
  node.style.setProperty('--c', COLORS[seat.name] || '#22e4ff');
  if (seat.human) node.classList.add('human');
  if (seat.folded && !seat.out) node.classList.add('folded');
  if (seat.out) node.classList.add('out');
  if (inPlay(s) && s.toAct === i) node.classList.add('active');
  if (showdown && seat.won > 0) node.classList.add('winner');

  // hole cards
  const cards = el('div', 'cards spread pk-cards');
  const before = ctx.sameHand ? prev.seats[i] : null;
  (seat.cards || []).forEach((c, k) => {
    const wasHidden = before && before.cards && before.cards[k] && before.cards[k].hidden;
    if (!ctx.sameHand) {
      const delay = (k * n + i) * 140;
      cards.append(cardEl(c, { deal: true, delay }));
      ctx.sounds.push([delay, 'deal']);
    } else if (wasHidden && !c.hidden) {
      const delay = 150 * i;
      cards.append(cardEl(c, { flip: true, flipDelay: delay }));
      ctx.sounds.push([delay, 'flip']);
    } else {
      cards.append(cardEl(c));
    }
  });

  const plate = el('div', 'pk-plate');
  const avatar = el('div', 'pk-avatar', seat.name[0]);
  const info = el('div', 'pk-info');
  info.append(el('span', 'pk-name', seat.human ? 'You' : seat.name), el('span', 'pk-stack', fmtChips(seat.stack)));
  plate.append(avatar, info);
  const badges = el('div', 'pk-badges');
  if (seat.dealer && s.phase !== 'idle') badges.append(el('span', 'pk-badge dealer', 'D'));
  if (inPlay(s) || showdown) {
    if (s.sbSeat === i) badges.append(el('span', 'pk-badge', 'SB'));
    if (s.bbSeat === i) badges.append(el('span', 'pk-badge', 'BB'));
  }
  if (badges.children.length) plate.append(badges);
  if (seat.allIn && !seat.revealed) plate.append(el('span', 'pk-allin', 'ALL-IN'));
  if (seat.out) plate.append(el('span', 'pk-allin out', 'OUT'));

  node.append(cards, plate);

  if (seat.hand) node.append(el('div', 'pk-handname', seat.hand));
  else if (seat.lastAction && !seat.out && !showdown && !/^(SB|BB)\b/.test(seat.lastAction)) {
    const kind = /^fold/i.test(seat.lastAction) ? 'fold' : /^check/i.test(seat.lastAction) ? 'check'
      : /^all-in/i.test(seat.lastAction) ? 'allin' : /^(call)/i.test(seat.lastAction) ? 'call' : 'raise';
    node.append(el('div', 'pk-act ' + kind, seat.lastAction));
  } else if (botTurn(s) && s.toAct === i && !seat.human) {
    node.append(el('div', 'pk-act thinking', '···'));
  }
  if (showdown && seat.won > 0) node.append(el('div', 'pk-win', '+' + fmtChips(seat.won)));
  return node;
}

function buildBet(seat, i, s) {
  const pos = seat.human ? HUMAN_POS : SEAT_POS[s.seats.length - 1][i - 1];
  const cx = 50, cy = 46;
  const t = seat.human ? 0.5 : 0.42;
  const bet = el('div', 'pk-bet');
  if (!seat.human && pos[1] < 30) {
    // Top seats: keep the chip beside the name plate so it never lands on the pot counter.
    bet.style.left = pos[0] + (pos[0] >= 50 ? -14 : 14) + '%';
    bet.style.top = pos[1] + 13 + '%';
  } else {
    bet.style.left = pos[0] + (cx - pos[0]) * t + '%';
    bet.style.top = pos[1] + (cy - pos[1]) * t + '%';
  }
  bet.append(el('span', 'mini-chip'), document.createTextNode(fmtChips(seat.bet)));
  return bet;
}

function render(s) {
  const sameHand = !!prev && prev.hand === s.hand && s.hand > 0;
  const ctx = { sameHand, sounds: [] };

  // seats and bets
  const seats = $('pkSeats');
  seats.replaceChildren();
  s.seats.forEach((seat, i) => {
    if (seat.bet > 0 && inPlay(s)) seats.append(buildBet(seat, i, s));
  });
  s.seats.forEach((seat, i) => seats.append(buildSeat(seat, i, s, ctx)));

  // board
  const board = $('pkBoard');
  board.replaceChildren();
  const prevLen = sameHand ? prev.board.length : 0;
  for (let i = 0; i < 5; i++) {
    const slot = el('div', 'pk-slot');
    if (i < s.board.length) {
      const fresh = i >= prevLen;
      const delay = (i - prevLen) * 220;
      slot.classList.add('filled');
      slot.append(cardEl(s.board[i], fresh ? { deal: true, delay } : {}));
      if (fresh) ctx.sounds.push([delay, 'deal']);
    }
    board.append(slot);
  }

  const potVal = $('pkPotVal');
  // The pot has been paid out once the hand is over.
  const potText = fmtChips(s.phase === 'showdown' ? 0 : s.pot);
  if (potVal.textContent !== potText) {
    potVal.textContent = potText;
    potVal.classList.remove('pop'); void potVal.offsetWidth; potVal.classList.add('pop');
  }
  $('pkBlinds').textContent = `Blinds ${fmtChips(s.smallBlind)} / ${fmtChips(s.bigBlind)} · hand #${s.hand} · no-limit`;

  ctx.sounds.forEach(([delay, name]) => setTimeout(() => (active ? sound[name]() : 0), delay));
  playLogSounds(s);

  const showdownNow = s.phase === 'showdown' && !(prev && prev.phase === 'showdown' && prev.hand === s.hand);
  const me = s.seats[0];
  bank.set(OWNER, me.stack, showdownNow);

  banner(s, showdownNow);
  if (!inPlay(s)) lastNet = me.stack - s.startStack;
  updatePanel(s);
  updateControls();

  const over = $('pkOver');
  over.hidden = !(s.gameOver && s.phase !== 'idle');
  if (s.gameOver) {
    $('pkOverTitle').textContent = s.humanWonGame ? 'You cleared the table' : 'You are out of chips';
    $('pkOverSub').textContent = s.humanWonGame ? 'Every opponent has been eliminated.' : 'Better luck next time — start a new game to try again.';
    over.className = 'pk-overlay ' + (s.humanWonGame ? 'won' : 'lost');
    if (showdownNow && s.humanWonGame) confetti(90);
  }

  prev = s;
}

let seenLog = 0;
function playLogSounds(s) {
  if (!active) { seenLog = s.logCount; return; }
  const fresh = Math.min(s.log.length, Math.max(0, s.logCount - seenLog));
  seenLog = s.logCount;
  s.log.slice(s.log.length - fresh).forEach((line, i) => {
    let name = null;
    if (/all-in/i.test(line)) name = 'allIn';
    else if (/\bfolds?\b/i.test(line)) name = 'fold';
    else if (/\bchecks?\b/i.test(line)) name = 'check';
    else if (/\b(raises?|bets?)\b/i.test(line)) name = 'raise';
    else if (/\bcalls?\b/i.test(line)) name = 'chip';
    if (name) setTimeout(() => sound[name](), i * 120);
  });
}

function banner(s, showdownNow) {
  const b = $('pkBanner');
  b.className = 'pk-banner';
  b.textContent = '';
  if (s.phase !== 'showdown') return;

  const winners = s.seats.filter((x) => x.won > 0);
  const total = winners.reduce((sum, x) => sum + x.won, 0);
  const names = winners.map((x) => (x.human ? 'You' : x.name)).join(' & ');
  const hand = winners.find((x) => x.hand)?.hand;
  const me = s.seats[0];
  if (me.won > 0) {
    b.classList.add('win');
    b.textContent = `${names} win${names === 'You' ? '' : 's'} ${fmtChips(total)}${hand ? ' · ' + hand : ''}`;
    if (showdownNow) { sound.win(); if (s.humanNet >= s.bigBlind * 20) confetti(60); }
  } else {
    b.classList.add(me.folded ? 'push' : 'lose');
    b.textContent = `${names} win${names.includes('&') ? '' : 's'} ${fmtChips(total)}${hand ? ' · ' + hand : ''}`;
    if (showdownNow && !me.folded) sound.lose();
  }
}

function updatePanel(s) {
  const eq = $('pkEq');
  const bar = $('pkEqBar');
  if (oddsOn && s.equity !== null) {
    const pct = Math.round(s.equity * 100);
    eq.textContent = pct + '%';
    bar.style.width = pct + '%';
  } else {
    eq.textContent = oddsOn ? '–' : 'Hidden';
    bar.style.width = '0%';
  }
  $('pkEqHand').textContent = s.handName || '';
  $('pkEqNote').textContent = oddsOn
    ? `Chance to win against ${Math.max(1, s.seats.filter((x) => !x.folded && !x.human).length)} random hand${s.seats.filter((x) => !x.folded && !x.human).length === 1 ? '' : 's'}.`
    : 'Odds are hidden — press the Odds button to show them.';

  const log = $('pkLog');
  log.replaceChildren();
  s.log.slice(-24).forEach((line) => log.append(el('div', 'pk-line' + (line.startsWith('---') ? ' sep' : ''), line.replace(/^---\s*|\s*---$/g, ''))));
  log.scrollTop = log.scrollHeight;

  const st = s.stats;
  const rows = [
    ['Hands played', st.hands],
    ['Hands won', `${st.handsWon}${st.hands ? ` (${Math.round((st.handsWon / st.hands) * 100)}%)` : ''}`],
    ['Best hand', st.bestHand || '–'],
    ['Biggest win', fmtChips(st.biggestWin)],
    ['Net chips', (lastNet > 0 ? '+' : '') + fmtChips(lastNet), lastNet > 0 ? 'pos' : lastNet < 0 ? 'neg' : ''],
  ];
  const dl = $('pkStats');
  dl.replaceChildren();
  for (const [k, v, cls] of rows) dl.append(el('dt', null, k), el('dd', cls || null, String(v)));
}

/* ------------------------------------------------------------------ */
/* controls                                                            */
/* ------------------------------------------------------------------ */

function updateControls() {
  const s = S;
  if (!s) return;
  const playing = inPlay(s);
  const A = s.actions;
  const myTurn = !!A && !busy;

  show($('pkControls'), playing);
  show($('pkNext'), !playing && !s.gameOver);
  $('pkDeal').firstChild.textContent = s.phase === 'idle' ? 'Deal first hand ' : 'Deal next hand ';
  $('pkDeal').disabled = busy;

  let msg = '';
  if (s.gameOver) msg = s.humanWonGame ? 'You win the game!' : 'Game over';
  else if (s.phase === 'idle') msg = 'Welcome to the table. Deal the first hand when you are ready.';
  else if (s.phase === 'showdown') msg = 'Hand complete.';
  else if (s.humanTurn) msg = A.check ? 'Your turn — check or bet.' : `Your turn — ${fmtChips(A.call)} to call.`;
  else if (s.toAct >= 0) msg = `${s.seats[s.toAct].name} is thinking…`;
  $('pkMsg').textContent = msg;

  $('pkFold').disabled = !myTurn;
  const call = $('pkCall');
  call.disabled = !myTurn;
  call.firstElementChild.textContent = !A ? 'Check' : A.check ? 'Check' : A.call >= s.seats[0].stack ? `Call ${fmtChips(A.call)} · all-in` : `Call ${fmtChips(A.call)}`;

  const canRaise = !!A && A.canRaise;
  $('pkRaiseBox').classList.toggle('off', !canRaise);
  $('pkRaise').disabled = !myTurn || !canRaise;
  $('pkSlider').disabled = !myTurn || !canRaise;
  $('pkAmount').disabled = !myTurn || !canRaise;
  document.querySelectorAll('.pk-quick .tool').forEach((b) => (b.disabled = !myTurn || !canRaise));

  if (canRaise) {
    const key = `${s.hand}:${s.phase}:${s.currentBet}`;
    if (key !== raiseFor) { raiseFor = key; raiseAmount = A.minRaise; }
    raiseAmount = Math.min(Math.max(raiseAmount, A.minRaise), A.maxRaise);
    $('pkSlider').min = $('pkAmount').min = A.minRaise;
    $('pkSlider').max = $('pkAmount').max = A.maxRaise;
    syncRaise();
  } else {
    $('pkRaiseLabel').textContent = 'Raise';
  }
}

function syncRaise() {
  const A = S && S.actions;
  if (!A) return;
  $('pkSlider').value = raiseAmount;
  if (document.activeElement !== $('pkAmount')) $('pkAmount').value = raiseAmount;
  $('pkRaiseLabel').textContent = raiseAmount >= A.maxRaise ? `All-in ${fmtChips(raiseAmount)}` : `${A.raiseLabel} ${fmtChips(raiseAmount)}`;
}

function quickBet(q) {
  const A = S.actions;
  if (!A) return;
  const me = S.seats[0];
  const toCall = S.currentBet - me.bet;
  let target;
  if (q === 'min') target = A.minRaise;
  else if (q === 'max') target = A.maxRaise;
  else target = Math.round(S.currentBet + Number(q) * (S.pot + toCall));
  raiseAmount = Math.min(Math.max(target, A.minRaise), A.maxRaise);
  sound.click();
  syncRaise();
}

async function act(type, amount) {
  if (busy || !S || !S.humanTurn) return;
  busy = true;
  clearTimeout(stepTimer);
  updateControls();
  try {
    if (type === 'raise' && amount >= S.actions.maxRaise) sound.allIn();
    apply(await post('poker/action', { type, amount: amount || 0 }));
  } catch (err) {
    toast(err.message);
    try { apply(await get('poker/state')); } catch { /* keep the old state */ }
  } finally {
    busy = false;
    updateControls();
  }
}

async function dealHand() {
  if (busy || !S || inPlay(S) || S.gameOver) return;
  busy = true;
  updateControls();
  try {
    prev = null;
    apply(await post('poker/deal'));
  } catch (err) {
    toast(err.message);
  } finally {
    busy = false;
    updateControls();
  }
}

function apply(next) {
  const boardBefore = S ? S.board.length : 0;
  const handBefore = S ? S.hand : 0;
  S = next;
  render(S);
  schedule(S.board.length !== boardBefore || S.hand !== handBefore);
}

// Bots act one at a time with a short pause so the table is easy to follow.
function schedule(extraPause = false) {
  clearTimeout(stepTimer);
  if (!active || !S || !botTurn(S)) return;
  const delay = 850 + Math.random() * 700 + (extraPause ? 700 : 0);
  stepTimer = setTimeout(async () => {
    if (!active || !S || !botTurn(S)) return;
    try {
      apply(await post('poker/step'));
    } catch (err) {
      toast(err.message);
    }
  }, delay);
}

/* ------------------------------------------------------------------ */
/* wiring                                                              */
/* ------------------------------------------------------------------ */

function bindEvents() {
  $('pkFold').addEventListener('click', () => act('fold'));
  $('pkCall').addEventListener('click', () => act(S.actions && S.actions.check ? 'check' : 'call'));
  $('pkRaise').addEventListener('click', () => act('raise', raiseAmount));
  $('pkDeal').addEventListener('click', dealHand);
  $('pkOverNew').addEventListener('click', () => $('pkSettings').showModal());
  document.querySelectorAll('.pk-quick .tool').forEach((b) => b.addEventListener('click', () => quickBet(b.dataset.q)));

  $('pkSlider').addEventListener('input', (e) => { raiseAmount = Number(e.target.value); syncRaise(); });
  $('pkAmount').addEventListener('input', (e) => {
    const A = S && S.actions;
    if (!A) return;
    raiseAmount = Math.min(Math.max(Math.round(Number(e.target.value) || A.minRaise), A.minRaise), A.maxRaise);
    $('pkSlider').value = raiseAmount;
    $('pkRaiseLabel').textContent = raiseAmount >= A.maxRaise ? `All-in ${fmtChips(raiseAmount)}` : `${A.raiseLabel} ${fmtChips(raiseAmount)}`;
  });
  $('pkAmount').addEventListener('change', () => { $('pkAmount').value = raiseAmount; });

  $('pkBtnOdds').setAttribute('aria-pressed', String(oddsOn));
  $('pkBtnOdds').addEventListener('click', () => {
    oddsOn = !oddsOn;
    localStorage.setItem('pk.odds', oddsOn ? '1' : '0');
    $('pkBtnOdds').setAttribute('aria-pressed', String(oddsOn));
    if (S) updatePanel(S);
  });

  const layout = $('pkLayout');
  layout.classList.toggle('no-panel', !panelOn);
  $('pkBtnPanel').setAttribute('aria-pressed', String(panelOn));
  $('pkBtnPanel').addEventListener('click', () => {
    panelOn = !panelOn;
    localStorage.setItem('pk.panel', panelOn ? '1' : '0');
    layout.classList.toggle('no-panel', !panelOn);
    $('pkBtnPanel').setAttribute('aria-pressed', String(panelOn));
  });

  const dlg = $('pkSettings');
  $('pkBtnNew').addEventListener('click', () => dlg.showModal());
  dlg.addEventListener('close', async () => {
    if (dlg.returnValue !== 'ok') return;
    const data = Object.fromEntries(new FormData($('pkSettingsForm')).entries());
    clearTimeout(stepTimer);
    try {
      prev = null;
      seenLog = 0;
      const s = await post('poker/new', data);
      bank.show(OWNER, 'Chips', s.seats[0].stack, fmtChips);
      raiseFor = '';
      lastNet = 0;
      apply(s);
    } catch (err) {
      toast(err.message);
    }
  });

  window.addEventListener('keydown', (e) => {
    if (!active || !S || dlg.open || e.ctrlKey || e.metaKey || e.altKey) return;
    if (e.target instanceof HTMLSelectElement || e.target instanceof HTMLInputElement) return;
    const key = e.key.toLowerCase();
    if (key === 'enter') { e.preventDefault(); dealHand(); }
    else if (!S.humanTurn || busy) return;
    else if (key === 'f') act('fold');
    else if (key === 'c') act(S.actions.check ? 'check' : 'call');
    else if (key === 'r' && S.actions.canRaise) act('raise', raiseAmount);
    else if (key === 'a' && S.actions.canRaise) act('raise', S.actions.maxRaise);
  });
}

async function init() {
  try {
    const s = await get('poker/state');
    seenLog = s.logCount;
    S = s;
    if (active) bank.show(OWNER, 'Chips', s.seats[0].stack, fmtChips);
    render(s);
    schedule();
  } catch (err) {
    $('pkMsg').textContent = 'Cannot reach the game server.';
    toast(err.message);
  }
}

export default {
  id: 'poker',
  mount(root) {
    root.innerHTML = TEMPLATE;
    bindEvents();
    init();
  },
  enter() {
    active = true;
    if (S) {
      bank.show(OWNER, 'Chips', S.seats[0].stack, fmtChips);
      schedule();
    }
  },
  leave() {
    active = false;
    clearTimeout(stepTimer);
  },
};
