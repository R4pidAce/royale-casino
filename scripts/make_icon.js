// Generates assets/icon.ico: a spade on a felt-green tile with a gold border. Node.js, no dependencies.
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');

function inRoundRect(u, v, r, half) {
  const x = Math.abs(u), y = Math.abs(v);
  if (x > half || y > half) return false;
  const cx = Math.max(x - (half - r), 0), cy = Math.max(y - (half - r), 0);
  return cx * cx + cy * cy <= r * r;
}

function inSpade(u, v) {
  // A heart curve flipped so the point faces up, plus a stem at the bottom.
  const x = u / 0.62;
  const y = v / 0.62 + 0.1;
  const heart = Math.pow(x * x + y * y - 1, 3) - x * x * Math.pow(y, 3) <= 0;
  const t = (v - 0.4) / 0.4;
  const stem = t >= 0 && t <= 1 && Math.abs(u) <= 0.05 + 0.2 * t;
  return heart || stem;
}

function sample(u, v) {
  if (!inRoundRect(u, v, 0.38, 0.96)) return [0, 0, 0, 0];
  if (!inRoundRect(u, v, 0.38, 0.89)) return [244, 201, 93, 255];
  if (inSpade(u, v)) return [255, 244, 214, 255];
  const k = 1 - (u * u + v * v);
  return [Math.round(18 + 20 * k), Math.round(120 + 50 * k), Math.round(66 + 30 * k), 255];
}

function render(size, ss = 3) {
  const rows = [];
  for (let py = 0; py < size; py++) {
    const row = Buffer.alloc(1 + size * 4); // leading filter byte = 0
    for (let px = 0; px < size; px++) {
      let r = 0, g = 0, b = 0, a = 0;
      for (let sy = 0; sy < ss; sy++) {
        for (let sx = 0; sx < ss; sx++) {
          const [pr, pg, pb, pa] = sample(((px * ss + sx + 0.5) / (size * ss)) * 2 - 1, ((py * ss + sy + 0.5) / (size * ss)) * 2 - 1);
          r += pr * pa; g += pg * pa; b += pb * pa; a += pa;
        }
      }
      const o = 1 + px * 4;
      if (a > 0) { row[o] = Math.round(r / a); row[o + 1] = Math.round(g / a); row[o + 2] = Math.round(b / a); }
      row[o + 3] = Math.round(a / (ss * ss));
    }
    rows.push(row);
  }
  return Buffer.concat(rows);
}

const crcTable = Array.from({ length: 256 }, (_, n) => {
  let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  return c >>> 0;
});
function crc32(buf) {
  let c = 0xffffffff;
  for (const byte of buf) c = crcTable[(c ^ byte) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

function chunk(tag, data) {
  const body = Buffer.concat([Buffer.from(tag), data]);
  const out = Buffer.alloc(8 + data.length + 4);
  out.writeUInt32BE(data.length, 0);
  body.copy(out, 4);
  out.writeUInt32BE(crc32(body), 8 + data.length);
  return out;
}

function png(size) {
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(size, 0);
  ihdr.writeUInt32BE(size, 4);
  ihdr[8] = 8; ihdr[9] = 6; // 8-bit RGBA
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk('IHDR', ihdr),
    chunk('IDAT', zlib.deflateSync(render(size), { level: 9 })),
    chunk('IEND', Buffer.alloc(0)),
  ]);
}

const sizes = [16, 32, 48, 256];
const images = sizes.map(png);
const header = Buffer.alloc(6);
header.writeUInt16LE(1, 2); // type: icon
header.writeUInt16LE(sizes.length, 4);
let offset = 6 + 16 * sizes.length;
const entries = sizes.map((s, i) => {
  const e = Buffer.alloc(16);
  e[0] = s % 256; e[1] = s % 256;
  e.writeUInt16LE(1, 4); e.writeUInt16LE(32, 6);
  e.writeUInt32LE(images[i].length, 8); e.writeUInt32LE(offset, 12);
  offset += images[i].length;
  return e;
});

const out = path.join(__dirname, '..', 'assets', 'icon.ico');
fs.mkdirSync(path.dirname(out), { recursive: true });
fs.writeFileSync(out, Buffer.concat([header, ...entries, ...images]));
console.log('wrote', path.normalize(out));
