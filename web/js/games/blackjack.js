import { get, post } from '../api.js';
import { cardEl, chipEl } from '../cards.js';
import { sound } from '../sound.js';
import { $, bank, confetti, el, fmt, show, toast } from '../ui.js';

const TEMPLATE = `
<div class="view-bar">
  <div class="view-title"><span class="glyph">♠</span> Blackjack <small id="rulesRibbon"></small></div>
  <div class="view-tools">
    <button class="tool" id="btnHints" aria-pressed="false" title="Basic-strategy hints (T)">Hints</button>
    <button class="tool" id="btnPanel" aria-pressed="true" title="Statistics panel">Stats</button>
    <button class="tool" id="btnSettings" title="Table rules and new game">Rules</button>
  </div>
</div>

<div class="bj-layout" id="bjLayout">
  <section class="table" id="table">
    <div class="shoe" aria-hidden="true">
      <div class="shoe-stack"></div>
      <div class="shoe-label" id="shoeLabel">Shoe</div>
    </div>

    <div class="zone dealer-zone">
      <div class="zone-label">Dealer <span class="total-badge" id="dealerTotal"></span></div>
      <div class="cards" id="dealerCards"></div>
    </div>

    <svg class="table-arc" viewBox="0 0 1000 56" aria-hidden="true">
      <defs><path id="bjArc" d="M 100 50 Q 500 -12 900 50"/></defs>
      <text><textPath href="#bjArc" startOffset="50%" text-anchor="middle" id="arcText"></textPath></text>
    </svg>

    <div class="banner" id="banner" role="status" aria-live="polite"></div>

    <div class="zone player-zone"><div class="hands" id="hands"></div></div>

    <div class="hint" id="hint" aria-live="polite"></div>

    <div class="dock">
      <div class="bet-panel" id="betPanel">
        <div class="bet-spot" id="betSpot"><span class="bet-spot-label">BET</span><span class="bet-amount" id="betAmount">$0</span></div>
        <div class="chip-tray" id="chipTray"></div>
        <div class="bet-buttons">
          <button class="btn ghost" id="btnClear">Clear</button>
          <button class="btn ghost" id="btnRebet">Rebet</button>
          <button class="btn primary big" id="btnDeal">Deal <kbd>↵</kbd></button>
        </div>
      </div>

      <div class="insurance-panel" id="insurancePanel" hidden>
        <div class="insurance-text">Dealer shows an Ace. Insurance costs <strong id="insuranceCost">$0</strong>.</div>
        <button class="btn gold" id="btnInsYes">Take insurance</button>
        <button class="btn ghost" id="btnInsNo">No thanks</button>
      </div>

      <div class="action-panel" id="actionPanel" hidden>
        <button class="btn action" data-action="hit"><b>Hit</b><kbd>H</kbd></button>
        <button class="btn action" data-action="stand"><b>Stand</b><kbd>S</kbd></button>
        <button class="btn action" data-action="double"><b>Double</b><kbd>D</kbd></button>
        <button class="btn action" data-action="split"><b>Split</b><kbd>P</kbd></button>
        <button class="btn action" data-action="surrender"><b>Surrender</b><kbd>R</kbd></button>
      </div>

      <div class="next-panel" id="nextPanel" hidden>
        <button class="btn ghost" id="btnChangeBet">Change bet</button>
        <button class="btn primary big" id="btnAgain">Deal again <kbd>↵</kbd></button>
        <button class="btn gold big" id="btnNewGame" hidden>Start new game</button>
      </div>
    </div>
  </section>

  <aside class="panel" id="panel">
    <section class="card-panel hud">
      <h2>Session</h2>
      <dl class="stats" id="stats"></dl>
      <svg class="spark" id="spark" viewBox="0 0 240 60" preserveAspectRatio="none" aria-label="Balance history"></svg>
    </section>

    <section class="card-panel hud">
      <h2>Card counting <label class="switch"><input type="checkbox" id="toggleCount"><span></span></label></h2>
      <div class="count-grid" id="countGrid">
        <div><span class="k">Running</span><span class="v" id="runCount">–</span></div>
        <div><span class="k">True</span><span class="v" id="trueCount">–</span></div>
        <div><span class="k">Decks left</span><span class="v" id="decksLeft">–</span></div>
      </div>
      <div class="meter"><div class="meter-fill" id="shoeMeter"></div></div>
      <p class="muted small">Hi-Lo system. The hole card is counted once revealed.</p>
    </section>

    <section class="card-panel hud">
      <h2>Strategy simulator</h2>
      <p class="muted small">Plays perfect basic strategy with the current rules using the C++ engine.</p>
      <button class="btn ghost wide" id="btnSim">Simulate 200,000 rounds</button>
      <div class="sim-result" id="simResult"></div>
    </section>

    <section class="card-panel hud">
      <h2>Shortcuts</h2>
      <p class="small"><kbd>↵</kbd> deal · <kbd>H</kbd> hit · <kbd>S</kbd> stand · <kbd>D</kbd> double · <kbd>P</kbd> split · <kbd>R</kbd> surrender · <kbd>T</kbd> hints</p>
    </section>
  </aside>
</div>

<dialog id="settings">
  <form method="dialog" id="settingsForm">
    <h2>New blackjack game</h2>
    <p class="muted small">Starting a new game resets your balance, the shoe and your statistics.</p>
    <label>Starting balance
      <select name="bankroll">
        <option value="50000">$500</option>
        <option value="100000" selected>$1,000</option>
        <option value="500000">$5,000</option>
        <option value="1000000">$10,000</option>
      </select>
    </label>
    <label>Decks
      <select name="decks"><option>1</option><option>2</option><option>4</option><option selected>6</option><option>8</option></select>
    </label>
    <label>Dealer on soft 17
      <select name="h17"><option value="0" selected>Stands (S17)</option><option value="1">Hits (H17)</option></select>
    </label>
    <label>Blackjack pays
      <select name="bjpays"><option value="3:2" selected>3 to 2</option><option value="6:5">6 to 5</option></select>
    </label>
    <label>Late surrender
      <select name="surrender"><option value="1" selected>Allowed</option><option value="0">Not allowed</option></select>
    </label>
    <label>Double after split
      <select name="das"><option value="1" selected>Allowed</option><option value="0">Not allowed</option></select>
    </label>
    <label>Insurance
      <select name="insurance"><option value="1" selected>Offered</option><option value="0">Not offered</option></select>
    </label>
    <div class="dialog-actions">
      <button class="btn ghost" value="cancel" formnovalidate>Cancel</button>
      <button class="btn primary" value="ok">Start new game</button>
    </div>
  </form>
</dialog>
`;

const OWNER = 'blackjack';
const CHIPS = [500, 2500, 10000, 50000];
const STEP = 230; // ms between cards in the opening deal

let S = null; // latest server state
let prev = null; // previously rendered state
let busy = false; // true while animations/requests are running
let active = false;
let pendingBet = 0;
let hintsOn = localStorage.getItem('bj.hints') === '1';
let countOn = localStorage.getItem('bj.count') === '1';
let panelOn = localStorage.getItem('bj.panel') !== '0';
let history = [];
let renderToken = 0;
let displayedBank = 0;

/* ------------------------------------------------------------------ */
/* helpers                                                             */
/* ------------------------------------------------------------------ */

function setBankroll(value, animate) {
  bank.set(OWNER, value, animate);
  displayedBank = value;
}

function betCap() {
  return S ? Math.min(S.rules.maxBet, S.bankroll) : 0;
}

/* ------------------------------------------------------------------ */
/* rendering                                                           */
/* ------------------------------------------------------------------ */

function rulesRibbon(r) {
  const parts = [
    `Blackjack pays ${r.bjPayout === 1.2 ? '6 to 5' : '3 to 2'}`,
    `Dealer ${r.h17 ? 'hits' : 'stands on'} soft 17`,
    `${r.decks} deck${r.decks > 1 ? 's' : ''}`,
  ];
  if (r.insurance) parts.push('Insurance 2 to 1');
  parts.push(r.surrender ? 'Late surrender' : 'No surrender');
  return parts.join(' · ');
}

function handBadge(h) {
  if (h.blackjack) return { text: 'Blackjack', cls: 'bj' };
  if (h.bust) return { text: 'Bust', cls: 'bust' };
  return { text: (h.soft ? 'Soft ' : '') + h.total, cls: '' };
}

function render(s) {
  const sameRound = !!prev && prev.round === s.round;
  const token = ++renderToken;
  const ctx = { end: 0, playerNew: 0 };
  const track = (delay, flipped) => {
    ctx.end = Math.max(ctx.end, delay + 620);
    setTimeout(() => (active ? (flipped ? sound.flip() : sound.deal()) : 0), delay);
  };

  const splitJustHappened = sameRound && s.hands.length > prev.hands.length;
  const handsBox = $('hands');
  handsBox.replaceChildren();
  s.hands.forEach((h, i) => {
    const wrap = el('div', 'hand');
    wrap.dataset.index = i;
    if (s.phase === 'player' && s.active === i) wrap.classList.add('active');

    let prevCount;
    if (!sameRound) prevCount = 0;
    else if (splitJustHappened) prevCount = i === prev.active || i === prev.active + 1 ? 1 : h.cards.length;
    else prevCount = prev.hands[i] ? prev.hands[i].cards.length : h.cards.length;

    const cards = el('div', 'cards');
    h.cards.forEach((c, k) => {
      if (k < prevCount) {
        cards.append(cardEl(c));
        return;
      }
      const delay = sameRound ? (k - prevCount) * 260 : k * 2 * STEP;
      cards.append(cardEl(c, { deal: true, delay }));
      track(delay);
      ctx.playerNew++;
    });

    const meta = el('div', 'hand-meta');
    const badge = handBadge(h);
    meta.append(el('span', 'total-badge ' + badge.cls, badge.text));
    const bet = el('span', 'hand-bet');
    bet.append(el('span', 'mini-chip'), document.createTextNode(fmt(h.bet) + (h.doubled ? ' (doubled)' : '')));
    meta.append(bet);
    wrap.append(cards, meta);
    handsBox.append(wrap);
  });

  // Dealer
  const dealerBox = $('dealerCards');
  dealerBox.replaceChildren();
  const prevDealerCount = sameRound ? prev.dealer.cards.length : 0;
  const prevHidden = sameRound && !!prev.dealer.cards[1] && !!prev.dealer.cards[1].hidden;
  const base = ctx.playerNew > 0 && sameRound ? 520 : 0;
  s.dealer.cards.forEach((c, i) => {
    if (sameRound && i < prevDealerCount) {
      if (i === 1 && prevHidden && s.dealer.revealed) {
        dealerBox.append(cardEl(c, { flip: true, flipDelay: base }));
        track(base, true);
      } else {
        dealerBox.append(cardEl(c));
      }
      return;
    }
    if (!sameRound) {
      const delay = (i * 2 + 1) * STEP;
      if (i === 1 && s.dealer.revealed) {
        // Dealer blackjack: deal face down, then turn it over.
        dealerBox.append(cardEl(c, { deal: true, flip: true, delay, flipDelay: delay + 600 }));
        track(delay);
        track(delay + 600, true);
      } else {
        dealerBox.append(cardEl(c, { deal: true, delay }));
        track(delay);
      }
      return;
    }
    const delay = base + (prevHidden ? 650 : 0) + (i - prevDealerCount) * 520;
    dealerBox.append(cardEl(c, { deal: true, delay }));
    track(delay);
  });

  // Labels that don't depend on the outcome
  const settledNow = s.phase === 'settled' && !(sameRound && prev.phase === 'settled');
  const total = $('dealerTotal');
  total.className = 'total-badge';
  total.textContent = s.dealer.cards.length ? (s.dealer.showing === 11 ? 'A' : String(s.dealer.showing)) : '';
  if (s.dealer.revealed && !settledNow) setDealerTotal(s);
  if (s.phase === 'settled' && !settledNow) showResults(s, true);

  const ribbon = rulesRibbon(s.rules);
  $('rulesRibbon').textContent = ribbon;
  $('arcText').textContent = `BLACKJACK PAYS ${s.rules.bjPayout === 1.2 ? '6 TO 5' : '3 TO 2'} · DEALER ${s.rules.h17 ? 'HITS' : 'STANDS ON'} SOFT 17`;
  $('shoeLabel').textContent = `Shoe · ${s.shoe.left} cards`;
  $('shoeMeter').style.width = ((1 - s.shoe.left / s.shoe.total) * 100).toFixed(1) + '%';

  S = s;
  prev = s;

  if (settledNow) {
    const payouts = s.hands.reduce((sum, h) => sum + h.payout, 0) + s.insurance.payout;
    setBankroll(s.bankroll - payouts, false);
    setBanner('Dealer plays…', 'info');
    const wait = ctx.end + 250;
    busy = true;
    setTimeout(() => {
      if (token !== renderToken) return;
      showResults(s);
      busy = false;
      updateDock();
    }, wait);
  } else {
    setBanner(s.message, 'info');
    setBankroll(s.bankroll, false);
    updateSide(s);
    busy = true;
    setTimeout(() => {
      if (token !== renderToken) return;
      busy = false;
      updateDock();
    }, ctx.end);
  }
  updateDock();
}

function setDealerTotal(s) {
  const t = $('dealerTotal');
  t.className = 'total-badge';
  if (s.dealer.blackjack) { t.textContent = 'Blackjack'; t.classList.add('bj'); }
  else if (s.dealer.bust) { t.textContent = 'Bust'; t.classList.add('bust'); }
  else t.textContent = (s.dealer.soft ? 'Soft ' : '') + s.dealer.total;
}

function setBanner(text, kind) {
  const b = $('banner');
  b.className = 'banner ' + kind;
  b.textContent = text;
}

const OUTCOME_TEXT = { blackjack: 'Blackjack', win: 'Win', push: 'Push', lose: 'Lose', bust: 'Bust', surrender: 'Surrender' };

function showResults(s, quiet = false) {
  setDealerTotal(s);

  s.hands.forEach((h, i) => {
    const wrap = $('hands').children[i];
    if (!wrap || !h.outcome) return;
    const net = h.payout - h.bet;
    let text = OUTCOME_TEXT[h.outcome];
    if (h.outcome === 'win' || h.outcome === 'blackjack') text += ' +' + fmt(net);
    wrap.append(el('div', 'outcome ' + h.outcome, text));
  });

  const single = s.hands.length === 1 ? s.hands[0] : null;
  let kind = 'push';
  if (s.roundNet > 0) kind = single && single.outcome === 'blackjack' ? 'blackjack' : 'win';
  else if (s.roundNet < 0) kind = 'lose';
  setBanner(s.message, kind);
  if (quiet) {
    setBankroll(s.bankroll, false);
    updateSide(s);
    return;
  }

  setBankroll(s.bankroll, true);
  if (kind === 'blackjack') { sound.blackjack(); confetti(70); }
  else if (kind === 'win') { sound.win(); if (s.roundNet >= 5 * s.lastBet) confetti(40); }
  else if (kind === 'lose') sound.lose();
  else sound.push();

  history.push(s.bankroll);
  updateSide(s);
}

function updateSide(s) {
  const st = s.stats;
  const hands = st.handsWon + st.handsLost + st.handsPushed;
  const rows = [
    ['Rounds', st.rounds],
    ['Hands W / L / P', `${st.handsWon} / ${st.handsLost} / ${st.handsPushed}`],
    ['Win rate', hands ? Math.round((st.handsWon / hands) * 100) + '%' : '–'],
    ['Blackjacks', st.blackjacks],
    ['Net result', fmt(st.net), st.net > 0 ? 'pos' : st.net < 0 ? 'neg' : ''],
    ['Biggest win', fmt(st.biggestWin)],
    ['Best win streak', st.bestWinStreak],
    ['Peak balance', fmt(st.peakBankroll)],
  ];
  const dl = $('stats');
  dl.replaceChildren();
  for (const [k, v, cls] of rows) dl.append(el('dt', null, k), el('dd', cls || null, String(v)));

  drawSpark();

  $('runCount').textContent = (s.shoe.runningCount > 0 ? '+' : '') + s.shoe.runningCount;
  $('trueCount').textContent = (s.shoe.trueCount > 0 ? '+' : '') + s.shoe.trueCount.toFixed(1);
  $('decksLeft').textContent = s.shoe.decksLeft.toFixed(1);
  $('countGrid').classList.toggle('masked', !countOn);
}

function drawSpark() {
  const svg = $('spark');
  svg.replaceChildren();
  const pts = history.slice(-120);
  if (pts.length < 2) return;
  const min = Math.min(...pts), max = Math.max(...pts);
  const span = Math.max(1, max - min);
  const ns = 'http://www.w3.org/2000/svg';
  const baseline = document.createElementNS(ns, 'line');
  const by = 56 - ((pts[0] - min) / span) * 52;
  baseline.setAttribute('x1', 0); baseline.setAttribute('x2', 240);
  baseline.setAttribute('y1', by); baseline.setAttribute('y2', by);
  const line = document.createElementNS(ns, 'polyline');
  line.setAttribute('points', pts.map((v, i) => `${(i / (pts.length - 1)) * 240},${56 - ((v - min) / span) * 52}`).join(' '));
  svg.append(baseline, line);
}

/* ------------------------------------------------------------------ */
/* controls                                                            */
/* ------------------------------------------------------------------ */

function updateDock() {
  const s = S;
  if (!s) return;
  const a = s.actions;
  const broke = s.phase === 'betting' && !a.bet;
  const outOfChips = s.bankroll < s.rules.minBet;

  show($('betPanel'), s.phase === 'betting' && !broke);
  show($('insurancePanel'), s.phase === 'insurance');
  show($('actionPanel'), s.phase === 'player');
  show($('nextPanel'), s.phase === 'settled' || broke);

  const cap = betCap();
  pendingBet = Math.min(pendingBet, cap);
  $('betAmount').textContent = fmt(pendingBet);
  $('betSpot').classList.toggle('has-bet', pendingBet > 0);
  $('btnDeal').disabled = busy || pendingBet < s.rules.minBet;
  $('btnClear').disabled = busy || pendingBet === 0;
  $('btnRebet').disabled = busy || !s.lastBet || s.lastBet > cap || s.lastBet < s.rules.minBet;
  document.querySelectorAll('#chipTray .chip').forEach((chip, i) => {
    chip.disabled = busy || pendingBet + CHIPS[i] > cap;
  });

  $('insuranceCost').textContent = fmt(Math.floor(s.hands[0] ? s.hands[0].bet / 2 : 0));
  $('btnInsYes').disabled = busy || !s.insurance.affordable;
  $('btnInsNo').disabled = busy;

  const hint = hintsOn && !busy && s.hint ? s.hint : null;
  for (const btn of document.querySelectorAll('#actionPanel .btn.action')) {
    const name = btn.dataset.action;
    btn.disabled = busy || !a[name];
    btn.classList.toggle('recommended', !!hint && hint.action === name && !btn.disabled);
  }
  $('hint').replaceChildren();
  if (hint) {
    $('hint').append(document.createTextNode('Basic strategy: '), el('b', null, hint.action), document.createTextNode(' — ' + hint.reason));
  }

  $('btnChangeBet').hidden = broke;
  $('btnAgain').hidden = outOfChips;
  $('btnNewGame').hidden = !outOfChips;
  $('btnChangeBet').disabled = busy;
  $('btnAgain').disabled = busy || outOfChips;
}

async function act(fn) {
  if (busy) return;
  busy = true;
  updateDock();
  try {
    applyState(await fn());
  } catch (err) {
    toast(err.message);
    try {
      applyState(await get('state'));
    } catch {
      busy = false;
      updateDock();
    }
  }
}

function applyState(s) {
  // Leaving a finished round: forget it so the next deal animates from scratch.
  if (s.phase === 'betting') prev = null;
  render(s);
}

function addChip(value) {
  if (busy || pendingBet + value > betCap()) return;
  pendingBet += value;
  sound.chip();
  updateDock();
}

const deal = () => {
  if (!S || S.phase !== 'betting' || pendingBet < S.rules.minBet) return;
  localStorage.setItem('bj.bet', String(pendingBet));
  act(() => post('bet', { amount: pendingBet }));
};

const dealAgain = () => {
  if (!S || S.phase !== 'settled' || S.bankroll < S.rules.minBet) return;
  const amount = Math.min(S.lastBet, betCap());
  pendingBet = amount;
  act(async () => {
    await post('next');
    return post('bet', { amount });
  });
};

const changeBet = () => {
  if (!S || S.phase !== 'settled') return;
  act(async () => {
    const s = await post('next');
    pendingBet = Math.min(S.lastBet, Math.min(s.rules.maxBet, s.bankroll));
    return s;
  });
};

function bindEvents() {
  const tray = $('chipTray');
  CHIPS.forEach((v) => tray.append(chipEl(v, addChip)));

  $('btnClear').addEventListener('click', () => { pendingBet = 0; updateDock(); });
  $('btnRebet').addEventListener('click', () => { pendingBet = Math.min(S.lastBet, betCap()); sound.chip(); updateDock(); });
  $('btnDeal').addEventListener('click', deal);
  $('btnAgain').addEventListener('click', dealAgain);
  $('btnChangeBet').addEventListener('click', changeBet);
  $('btnInsYes').addEventListener('click', () => act(() => post('insurance', { take: 1 })));
  $('btnInsNo').addEventListener('click', () => act(() => post('insurance', { take: 0 })));
  document.querySelectorAll('#actionPanel .btn.action').forEach((btn) =>
    btn.addEventListener('click', () => act(() => post(btn.dataset.action))));

  $('btnHints').setAttribute('aria-pressed', String(hintsOn));
  $('btnHints').addEventListener('click', () => {
    hintsOn = !hintsOn;
    localStorage.setItem('bj.hints', hintsOn ? '1' : '0');
    $('btnHints').setAttribute('aria-pressed', String(hintsOn));
    updateDock();
  });

  const layout = $('bjLayout');
  layout.classList.toggle('no-panel', !panelOn);
  $('btnPanel').setAttribute('aria-pressed', String(panelOn));
  $('btnPanel').addEventListener('click', () => {
    panelOn = !panelOn;
    localStorage.setItem('bj.panel', panelOn ? '1' : '0');
    layout.classList.toggle('no-panel', !panelOn);
    $('btnPanel').setAttribute('aria-pressed', String(panelOn));
  });

  $('toggleCount').checked = countOn;
  $('toggleCount').addEventListener('change', (e) => {
    countOn = e.target.checked;
    localStorage.setItem('bj.count', countOn ? '1' : '0');
    $('countGrid').classList.toggle('masked', !countOn);
  });

  const dlg = $('settings');
  const form = $('settingsForm');
  const openSettings = () => {
    const r = S.rules;
    form.decks.value = String(r.decks);
    form.h17.value = r.h17 ? '1' : '0';
    form.bjpays.value = r.bjPayout === 1.2 ? '6:5' : '3:2';
    form.surrender.value = r.surrender ? '1' : '0';
    form.das.value = r.das ? '1' : '0';
    form.insurance.value = r.insurance ? '1' : '0';
    dlg.showModal();
  };
  $('btnSettings').addEventListener('click', openSettings);
  $('btnNewGame').addEventListener('click', openSettings);
  dlg.addEventListener('close', () => {
    if (dlg.returnValue !== 'ok') return;
    const data = Object.fromEntries(new FormData(form).entries());
    history = [];
    prev = null;
    act(async () => {
      const s = await post('reset', data);
      history = [s.bankroll];
      displayedBank = s.bankroll;
      bank.show(OWNER, 'Balance', s.bankroll);
      pendingBet = Math.min(2500, Math.min(s.rules.maxBet, s.bankroll));
      return s;
    });
  });

  $('btnSim').addEventListener('click', async () => {
    const btn = $('btnSim');
    btn.disabled = true;
    btn.textContent = 'Simulating…';
    try {
      const r = S.rules;
      const res = await get('simulate', {
        rounds: 200000, decks: r.decks, h17: r.h17 ? 1 : 0, das: r.das ? 1 : 0,
        surrender: r.surrender ? 1 : 0, bjpays: r.bjPayout === 1.2 ? '6:5' : '3:2',
      });
      const out = $('simResult');
      out.replaceChildren();
      out.append(
        el('div', null, `${res.rounds.toLocaleString()} rounds in ${Math.round(res.millis)} ms`),
        el('div', null, `House edge: ${(res.houseEdge * 100).toFixed(2)}% (player return ${(res.returnToPlayer * 100).toFixed(2)}%)`),
        el('div', null, `Won ${res.handsWon.toLocaleString()} · lost ${res.handsLost.toLocaleString()} · pushed ${res.handsPushed.toLocaleString()}`),
      );
    } catch (err) {
      toast(err.message);
    } finally {
      btn.disabled = false;
      btn.textContent = 'Simulate 200,000 rounds';
    }
  });

  window.addEventListener('keydown', (e) => {
    if (!active || !S || dlg.open || e.ctrlKey || e.metaKey || e.altKey) return;
    if (e.target instanceof HTMLSelectElement || e.target instanceof HTMLInputElement) return;
    const key = e.key.toLowerCase();
    const map = { h: 'hit', s: 'stand', d: 'double', p: 'split', r: 'surrender' };
    if (key === 'enter') {
      e.preventDefault();
      if (S.phase === 'betting') deal();
      else if (S.phase === 'settled') dealAgain();
    } else if (map[key] && S.phase === 'player' && S.actions[map[key]] && !busy) {
      act(() => post(map[key]));
    } else if (key === 't') $('btnHints').click();
  });
}

/* ------------------------------------------------------------------ */
/* module interface                                                    */
/* ------------------------------------------------------------------ */

async function init() {
  try {
    const s = await get('state');
    history = [s.bankroll];
    displayedBank = s.bankroll;
    if (active) bank.show(OWNER, 'Balance', s.bankroll);
    const saved = parseInt(localStorage.getItem('bj.bet') || '2500', 10);
    pendingBet = Math.max(s.rules.minBet, Math.min(saved, s.rules.maxBet, s.bankroll));
    if (s.bankroll < s.rules.minBet) pendingBet = 0;
    render(s);
  } catch (err) {
    setBanner('Cannot reach the game server.', 'lose');
    toast(err.message);
  }
}

export default {
  id: 'blackjack',
  mount(root) {
    root.innerHTML = TEMPLATE;
    bindEvents();
    init();
  },
  enter() {
    active = true;
    bank.show(OWNER, 'Balance', displayedBank);
  },
  leave() {
    active = false;
  },
};
