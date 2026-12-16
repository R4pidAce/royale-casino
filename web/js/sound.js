// Synthesised sound effects (Web Audio) - no audio assets required.

let ctx = null;
let enabled = localStorage.getItem('bj.sound') !== '0';

function audio() {
  if (!ctx) {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return null;
    ctx = new AC();
  }
  if (ctx.state === 'suspended') ctx.resume();
  return ctx;
}

function tone(freq, dur, { type = 'sine', vol = 0.14, delay = 0, slideTo = null } = {}) {
  const c = enabled && audio();
  if (!c) return;
  const t0 = c.currentTime + delay;
  const osc = c.createOscillator();
  const gain = c.createGain();
  osc.type = type;
  osc.frequency.setValueAtTime(freq, t0);
  if (slideTo) osc.frequency.exponentialRampToValueAtTime(slideTo, t0 + dur);
  gain.gain.setValueAtTime(0.0001, t0);
  gain.gain.exponentialRampToValueAtTime(vol, t0 + 0.01);
  gain.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
  osc.connect(gain).connect(c.destination);
  osc.start(t0);
  osc.stop(t0 + dur + 0.02);
}

function noise(dur, { vol = 0.12, delay = 0, freq = 3000 } = {}) {
  const c = enabled && audio();
  if (!c) return;
  const t0 = c.currentTime + delay;
  const buffer = c.createBuffer(1, Math.max(1, Math.floor(c.sampleRate * dur)), c.sampleRate);
  const data = buffer.getChannelData(0);
  for (let i = 0; i < data.length; i++) data[i] = (Math.random() * 2 - 1) * (1 - i / data.length);
  const src = c.createBufferSource();
  src.buffer = buffer;
  const filter = c.createBiquadFilter();
  filter.type = 'bandpass';
  filter.frequency.value = freq;
  const gain = c.createGain();
  gain.gain.value = vol;
  src.connect(filter).connect(gain).connect(c.destination);
  src.start(t0);
}

export const sound = {
  get enabled() { return enabled; },
  toggle() {
    enabled = !enabled;
    localStorage.setItem('bj.sound', enabled ? '1' : '0');
    return enabled;
  },
  deal() { noise(0.09, { vol: 0.16, freq: 2600 }); },
  flip() { noise(0.12, { vol: 0.14, freq: 1800 }); tone(320, 0.08, { type: 'triangle', vol: 0.05 }); },
  chip() { tone(1200, 0.05, { type: 'square', vol: 0.05 }); tone(1800, 0.04, { type: 'square', vol: 0.04, delay: 0.03 }); },
  click() { tone(500, 0.04, { type: 'triangle', vol: 0.06 }); },
  win() { [523, 659, 784].forEach((f, i) => tone(f, 0.22, { type: 'triangle', vol: 0.12, delay: i * 0.1 })); },
  blackjack() { [523, 659, 784, 1047, 1319].forEach((f, i) => tone(f, 0.3, { type: 'triangle', vol: 0.13, delay: i * 0.09 })); },
  lose() { tone(300, 0.45, { type: 'sawtooth', vol: 0.08, slideTo: 110 }); },
  push() { tone(440, 0.18, { type: 'sine', vol: 0.1 }); tone(440, 0.18, { type: 'sine', vol: 0.1, delay: 0.2 }); },
  tick(vol = 0.05) { tone(2300 + Math.random() * 300, 0.025, { type: 'square', vol }); },
  // A rattling whirr that fades as the roulette ball loses speed.
  spin(seconds = 5) {
    for (let t = 0; t < seconds; t += 0.11 + t * 0.045) noise(0.05, { vol: 0.07 * (1 - t / seconds) + 0.01, delay: t, freq: 2400 + 800 * (1 - t / seconds) });
    tone(140, seconds, { type: 'sawtooth', vol: 0.025, slideTo: 60 });
  },
  settle() { tone(180, 0.12, { type: 'triangle', vol: 0.12 }); tone(120, 0.2, { type: 'triangle', vol: 0.1, delay: 0.08 }); },
  fold() { noise(0.14, { vol: 0.1, freq: 900 }); },
  check() { tone(210, 0.06, { type: 'triangle', vol: 0.12 }); tone(210, 0.06, { type: 'triangle', vol: 0.1, delay: 0.09 }); },
  raise() { sound.chip(); tone(700, 0.08, { type: 'triangle', vol: 0.06, delay: 0.06 }); },
  allIn() { [330, 440, 554, 740].forEach((f, i) => tone(f, 0.16, { type: 'sawtooth', vol: 0.07, delay: i * 0.06 })); },
};
