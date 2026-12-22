// Draws the application icon and the installer images in code (no dependencies) and writes:
//   build/icon.ico            Windows icon, 16–256 px (used for the .exe, shortcuts and the installer)
//   build/icon.png            512 px
//   assets/icon.png           256 px window icon
//   build/installerSidebar.bmp  164×314 image on the installer's finish page (and the uninstaller's pages)
//   build/installerHeader.bmp   150×57 image in the installer's page header
// Run:  npm run icons
'use strict';
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');

const ROOT = path.join(__dirname, '..');

/* ---------------- geometry ---------------- */
function segDist(px, py, ax, ay, bx, by) {
  const dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
  let t = l2 ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  const qx = ax + t * dx - px, qy = ay + t * dy - py;
  return Math.sqrt(qx * qx + qy * qy);
}
// signed distance to a rounded rectangle (negative inside)
function rrDist(px, py, x, y, w, h, r) {
  const qx = Math.abs(px - (x + w / 2)) - (w / 2 - r), qy = Math.abs(py - (y + h / 2)) - (h / 2 - r);
  const ox = Math.max(qx, 0), oy = Math.max(qy, 0);
  return Math.sqrt(ox * ox + oy * oy) + Math.min(Math.max(qx, qy), 0) - r;
}
const hex = h => [parseInt(h.slice(1, 3), 16), parseInt(h.slice(3, 5), 16), parseInt(h.slice(5, 7), 16)];
const mix = (a, b, t) => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t];
const clamp01 = v => (v < 0 ? 0 : v > 1 ? 1 : v);

// Casing strings, each one deeper than the one around it, on a 24×24 grid: the same drawing as the logo
// inside the app. The last pair, the well itself, is amber. Small icons get fewer and thicker lines.
const CASING = [[5, 2, 5, 9.5], [19, 2, 19, 9.5], [8.2, 2, 8.2, 15.5], [15.8, 2, 15.8, 15.5], [11, 2, 11, 22], [13, 2, 13, 22]];
const CASING_S = [[4, 3, 4, 11], [20, 3, 20, 11], [12, 3, 12, 21]];
const TEAL1 = hex('#0f7488'), TEAL2 = hex('#07363f'), AMBER = hex('#f0a02b'), WHITE = [255, 255, 255];

// The logo tile: a rounded square, teal, with the white casing strings and the amber well.
// Returns a shader (x, y) → [r, g, b, a] or null outside the tile.
function logoShader(size, ox = 0, oy = 0) {
  const inset = size <= 32 ? 0 : size * 0.03;
  const x0 = ox + inset, y0 = oy + inset, w = size - 2 * inset, r = w * 0.22;
  const ring = Math.max(1, w / 64);
  const g = w * (size <= 24 ? 0.8 : size <= 48 ? 0.7 : 0.64); // small icons get a larger, bolder glyph
  const unit = g / 24, gx = x0 + (w - g) / 2, gy = y0 + (w - g) / 2;
  const small = size <= 32, half = ((small ? 3.4 : size <= 48 ? 1.5 : 1.3) * unit) / 2;
  const src = small ? CASING_S : CASING, well = small ? 1 : 2;   // how many lines at the end are the well
  const segs = src.map(([a, b, c, d], i) => [gx + a * unit, gy + b * unit, gx + c * unit, gy + d * unit, i >= src.length - well ? AMBER : WHITE]);
  return (x, y) => {
    const d = rrDist(x, y, x0, y0, w, w, r);
    if (d > 0) return null;
    for (const s of segs) if (segDist(x, y, s[0], s[1], s[2], s[3]) <= half) return [...s[4], 1];
    let c = mix(TEAL1, TEAL2, clamp01((x - x0 + (y - y0)) / (2 * w)));
    if (d > -ring) c = mix(c, WHITE, 0.14); // thin inner highlight
    return [c[0], c[1], c[2], 1];
  };
}

/* ---------------- rasteriser: SS×SS samples per pixel, straight-alpha RGBA out ---------------- */
function raster(W, H, shade, SS) {
  const px = new Uint8Array(W * H * 4), n = SS * SS;
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    let r = 0, g = 0, b = 0, a = 0;
    for (let j = 0; j < SS; j++) for (let i = 0; i < SS; i++) {
      const c = shade(x + (i + 0.5) / SS, y + (j + 0.5) / SS);
      if (!c) continue;
      r += c[0] * c[3]; g += c[1] * c[3]; b += c[2] * c[3]; a += c[3];
    }
    const o = (y * W + x) * 4;
    if (a > 0) { px[o] = Math.round(r / a); px[o + 1] = Math.round(g / a); px[o + 2] = Math.round(b / a); }
    px[o + 3] = Math.round((a / n) * 255);
  }
  return px;
}

/* ---------------- encoders ---------------- */
const CRC = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
function crc32(buf) { let c = 0xffffffff; for (const b of buf) c = CRC[(c ^ b) & 0xff] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; }
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type, 'ascii'), data]);
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td));
  return Buffer.concat([len, td, crc]);
}
function png(W, H, rgba) {
  const raw = Buffer.alloc((W * 4 + 1) * H);
  for (let y = 0; y < H; y++) { raw[y * (W * 4 + 1)] = 0; Buffer.from(rgba.buffer, y * W * 4, W * 4).copy(raw, y * (W * 4 + 1) + 1); }
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(W, 0); ihdr.writeUInt32BE(H, 4); ihdr[8] = 8; ihdr[9] = 6; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', zlib.deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]);
}
// 32-bit BGRA DIB for an .ico entry: header + bottom-up pixels + an empty AND mask (alpha does the work)
function dib(W, H, rgba) {
  const maskRow = Math.ceil(W / 32) * 4, hdr = Buffer.alloc(40);
  hdr.writeUInt32LE(40, 0); hdr.writeInt32LE(W, 4); hdr.writeInt32LE(H * 2, 8); hdr.writeUInt16LE(1, 12); hdr.writeUInt16LE(32, 14);
  hdr.writeUInt32LE(W * H * 4 + maskRow * H, 20);
  const pix = Buffer.alloc(W * H * 4);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const s = (y * W + x) * 4, d = ((H - 1 - y) * W + x) * 4;
    pix[d] = rgba[s + 2]; pix[d + 1] = rgba[s + 1]; pix[d + 2] = rgba[s]; pix[d + 3] = rgba[s + 3];
  }
  return Buffer.concat([hdr, pix, Buffer.alloc(maskRow * H)]);
}
function ico(entries) { // entries: [{size, data}]
  const head = Buffer.alloc(6 + 16 * entries.length);
  head.writeUInt16LE(0, 0); head.writeUInt16LE(1, 2); head.writeUInt16LE(entries.length, 4);
  let off = head.length;
  entries.forEach((e, i) => {
    const p = 6 + 16 * i;
    head[p] = e.size >= 256 ? 0 : e.size; head[p + 1] = e.size >= 256 ? 0 : e.size; head[p + 2] = 0; head[p + 3] = 0;
    head.writeUInt16LE(1, p + 4); head.writeUInt16LE(32, p + 6); head.writeUInt32LE(e.data.length, p + 8); head.writeUInt32LE(off, p + 12);
    off += e.data.length;
  });
  return Buffer.concat([head, ...entries.map(e => e.data)]);
}
// 24-bit bottom-up BMP (the format NSIS needs for its wizard images); the image must be opaque
function bmp24(W, H, rgba) {
  const row = Math.ceil((W * 3) / 4) * 4, size = 54 + row * H, b = Buffer.alloc(size);
  b.write('BM', 0, 'ascii'); b.writeUInt32LE(size, 2); b.writeUInt32LE(54, 10);
  b.writeUInt32LE(40, 14); b.writeInt32LE(W, 18); b.writeInt32LE(H, 22); b.writeUInt16LE(1, 26); b.writeUInt16LE(24, 28);
  b.writeUInt32LE(row * H, 34); b.writeInt32LE(2835, 38); b.writeInt32LE(2835, 42);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const s = (y * W + x) * 4, d = 54 + (H - 1 - y) * row + x * 3;
    b[d] = rgba[s + 2]; b[d + 1] = rgba[s + 1]; b[d + 2] = rgba[s];
  }
  return b;
}

/* ---------------- installer images ---------------- */
// Finish-page sidebar: dark gradient, the logo with a soft shadow, a well path drilled down
// through gently folded rock layers.
function sidebarShader(W, H) {
  const L = 72, lx = (W - L) / 2, ly = 46, logo = logoShader(L, lx, ly);
  const top = hex('#061f25'), bot = hex('#0b4552'), glowC = hex('#1f9ab8'), pathC = hex('#f0a02b');
  const layers = [0.6, 0.68, 0.75, 0.82, 0.9].map((f, i) => ({ base: H * f, amp: 3 + i * 0.9, freq: 0.034 + 0.005 * i, ph: 0.7 + i * 1.4 }));
  const curve = (k, x) => layers[k].base + layers[k].amp * Math.sin(x * layers[k].freq + layers[k].ph);
  // the well: straight down from the logo, then a smooth build to horizontal near the bottom right
  const cx = W / 2, pts = [[cx, ly + L + 12]];
  const P0 = [cx, H * 0.6], P1 = [cx, H * 0.86], P2 = [W - 22, H * 0.86];
  pts.push(P0);
  for (let i = 1; i <= 24; i++) { const t = i / 24, u = 1 - t; pts.push([u * u * P0[0] + 2 * u * t * P1[0] + t * t * P2[0], u * u * P0[1] + 2 * u * t * P1[1] + t * t * P2[1]]); }
  const end = P2;
  return (x, y) => {
    let c = mix(top, bot, clamp01(y / H));
    const gd = Math.hypot(x - cx, y - (ly + L / 2));
    c = mix(c, glowC, 0.22 * Math.exp(-gd / 70)); // soft light behind the logo
    // rock layers
    let band = -1;
    for (let k = 0; k < layers.length; k++) if (y >= curve(k, x)) band = k;
    if (band >= 0) c = mix(c, WHITE, band % 2 ? 0.075 : 0.04);
    for (let k = 0; k < layers.length; k++) if (Math.abs(y - curve(k, x)) < 0.6) c = mix(c, WHITE, 0.14);
    // well path with a faint glow and a target marker at the end
    let pd = Infinity;
    for (let i = 1; i < pts.length; i++) pd = Math.min(pd, segDist(x, y, pts[i - 1][0], pts[i - 1][1], pts[i][0], pts[i][1]));
    c = mix(c, pathC, 0.22 * Math.exp(-pd / 3.5));
    if (pd <= 1.1) c = mix(c, pathC, 0.9);
    const ed = Math.hypot(x - end[0], y - end[1]);
    if (ed <= 3.6) c = mix(c, WHITE, 0.95); else if (ed <= 5.2) c = mix(c, pathC, 0.85);
    // logo with a soft drop shadow
    const sd = rrDist(x, y, lx, ly + 4, L, L, L * 0.22);
    if (sd > 0) c = mix(c, [0, 0, 0], 0.35 * Math.exp(-sd / 6));
    const lc = logo(x, y);
    if (lc) c = lc;
    return [c[0], c[1], c[2], 1];
  };
}
// Page header: white (the header's own colour) with the logo on the right
function headerShader(W, H) {
  const L = 40, logo = logoShader(L, W - L - 12, (H - L) / 2);
  return (x, y) => logo(x, y) || [255, 255, 255, 1];
}

/* ---------------- write everything ---------------- */
function write(rel, buf) {
  const p = path.join(ROOT, rel);
  fs.mkdirSync(path.dirname(p), { recursive: true });
  fs.writeFileSync(p, buf);
  console.log(rel.padEnd(28), buf.length.toLocaleString('en'), 'bytes');
}
const icon = size => raster(size, size, logoShader(size), size <= 64 ? 8 : 4);

const sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256];
write('build/icon.ico', ico(sizes.map(s => ({ size: s, data: s === 256 ? png(s, s, icon(s)) : dib(s, s, icon(s)) }))));
write('build/icon.png', png(512, 512, icon(512)));
write('assets/icon.png', png(256, 256, icon(256)));
write('build/installerSidebar.bmp', bmp24(164, 314, raster(164, 314, sidebarShader(164, 314), 4)));
write('build/installerHeader.bmp', bmp24(150, 57, raster(150, 57, headerShader(150, 57), 6)));
