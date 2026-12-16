// Cards and chips used by several games.
import { el, fmt } from './ui.js';

const SUITS = { S: '♠', H: '♥', D: '♦', C: '♣' };
const COURT = new Set(['J', 'Q', 'K']);

/**
 * Builds a playing-card element.
 * opts: { deal: bool, flip: bool, delay: ms, flipDelay: ms }
 * A card of the form { hidden: true } is rendered face down.
 */
export function cardEl(card, opts = {}) {
  const root = el('div', 'card');
  const inner = el('div', 'inner');
  const face = el('div', 'face');
  const back = el('div', 'back');

  if (card.hidden) {
    root.classList.add('hidden');
  } else {
    const suit = SUITS[card.s];
    if (card.s === 'H' || card.s === 'D') root.classList.add('red');

    for (const pos of ['tl', 'br']) {
      const corner = el('div', 'corner ' + pos);
      corner.append(el('span', null, card.r), el('small', null, suit));
      face.append(corner);
    }

    const pip = el('div', 'pip');
    if (COURT.has(card.r)) {
      pip.classList.add('court');
      const stack = el('span');
      stack.append(document.createTextNode(card.r), el('small', null, suit));
      pip.append(stack);
    } else {
      pip.textContent = suit;
    }
    face.append(pip);
    root.setAttribute('aria-label', `${card.r} of ${suit}`);
  }

  inner.append(face, back);
  root.append(inner);

  if (opts.deal) root.classList.add('deal');
  if (opts.flip) root.classList.add('flip');
  if (opts.delay) root.style.setProperty('--d', opts.delay + 'ms');
  if (opts.flipDelay !== undefined) root.style.setProperty('--fd', opts.flipDelay + 'ms');
  return root;
}

// A clickable neon chip worth `value` cents.
export function chipEl(value, onClick) {
  const btn = el('button', 'chip c' + value / 100);
  btn.type = 'button';
  btn.dataset.value = value;
  btn.setAttribute('aria-label', 'Chip ' + fmt(value));
  btn.append(el('span', null, fmt(value)));
  btn.addEventListener('click', () => onClick(value));
  return btn;
}
