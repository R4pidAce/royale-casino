// Shared DOM helpers: element builder, money formatting, toast, confetti and the header balance pill.

export const $ = (id) => document.getElementById(id);

export function el(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

export function show(node, visible) {
  node.hidden = !visible;
}

// Dollars from integer cents.
export function fmt(cents) {
  const neg = cents < 0;
  const abs = Math.abs(cents);
  const dollars = Math.floor(abs / 100);
  const rem = abs % 100;
  return (neg ? '-' : '') + '$' + dollars.toLocaleString('en-US') + (rem ? '.' + String(rem).padStart(2, '0') : '');
}

// Whole poker chips.
export const fmtChips = (n) => Math.round(n).toLocaleString('en-US');

export function toast(message) {
  const t = $('toast');
  t.textContent = message;
  t.classList.add('show');
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => t.classList.remove('show'), 3200);
}

export function tween(from, to, ms, apply) {
  const start = performance.now();
  const tick = (now) => {
    const p = Math.min(1, (now - start) / ms);
    apply(Math.round(from + (to - from) * (1 - Math.pow(1 - p, 3))));
    if (p < 1) requestAnimationFrame(tick);
  };
  requestAnimationFrame(tick);
}

export function confetti(count) {
  const host = $('confetti');
  const colors = ['#22e4ff', '#8b5cff', '#ff3ea5', '#4dffb4', '#ffd166', '#ffffff'];
  for (let i = 0; i < count; i++) {
    const piece = document.createElement('i');
    piece.style.left = Math.random() * 100 + 'vw';
    piece.style.background = colors[i % colors.length];
    piece.style.boxShadow = `0 0 8px ${colors[i % colors.length]}`;
    piece.style.setProperty('--dx', (Math.random() - 0.5) * 260 + 'px');
    piece.style.setProperty('--rot', Math.random() * 900 + 'deg');
    piece.style.animationDuration = 1.6 + Math.random() * 1.6 + 's';
    piece.style.animationDelay = Math.random() * 0.4 + 's';
    host.append(piece);
    setTimeout(() => piece.remove(), 3800);
  }
}

// The balance pill in the header belongs to whichever game is on screen.
export const bank = (() => {
  let owner = null;
  let shown = 0;
  let format = fmt;
  let token = 0;
  const box = () => $('bank');
  const value = () => $('bankValue');

  return {
    show(who, label, amount, formatter = fmt) {
      owner = who;
      format = formatter;
      shown = amount;
      token++;
      $('bankLabel').textContent = label;
      value().textContent = format(amount);
      box().hidden = false;
    },
    hide() {
      owner = null;
      box().hidden = true;
    },
    set(who, amount, animate = false) {
      if (owner !== who) return;
      const mine = ++token;
      if (animate && amount !== shown) {
        tween(shown, amount, 700, (v) => {
          if (token === mine && owner === who) value().textContent = format(v);
        });
        value().classList.remove('pop');
        void value().offsetWidth;
        value().classList.add('pop');
      } else {
        value().textContent = format(amount);
      }
      shown = amount;
    },
  };
})();
