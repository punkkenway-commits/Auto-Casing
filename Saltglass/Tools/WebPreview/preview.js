// Browser front end: loads the WebAssembly core, feeds it input and draws what it asks for.
'use strict';
const KEYS = { ArrowUp: 0, ArrowDown: 1, ArrowLeft: 2, ArrowRight: 3, KeyW: 4, KeyA: 5, KeyS: 6, KeyD: 7, KeyQ: 8, KeyE: 9, KeyR: 10, KeyF: 11, KeyC: 12, KeyV: 13, KeyX: 14, KeyZ: 15, KeyT: 16, KeyP: 17, KeyG: 18, KeyB: 19, Space: 20, ShiftLeft: 21, ShiftRight: 21, Tab: 22, Enter: 23, NumpadEnter: 23, Escape: 24, Backspace: 25 };
const MOUSE = [26, 28, 27]; // left, middle, right
const PAD = [29, 30, 31, 32, 33, 34, -1, -1, 36, 35, 37, 38, 39, 40, 41, 42]; // standard gamepad buttons
const FONTS = ['400 {}px B612, sans-serif', '700 {}px B612, sans-serif', '400 {}px "B612 Mono", monospace', '400 {}px Marcellus, serif', '500 {}px "Alegreya Sans", sans-serif'];
const view = document.getElementById('view'), hud = document.getElementById('hud'), note = document.getElementById('note');
const gl = view.getContext('webgl2', { antialias: false, alpha: false, powerPreference: 'high-performance' }), ink = hud.getContext('2d');
const full = document.getElementById('full'), tools = document.getElementById('tools'), build = document.getElementById('build'), SAVE = 'saltglass.save';
let core, mem = {}, frame, clock = 0, scene = null, serial = -1, quality = 1, slowFrames = 0;
// From the best picture to the lightest: what is drawn, and at which share of the resolution.
const LADDER = [[2, 1], [2, 0.85], [1, 0.85], [1, 0.7], [0, 0.7], [0, 0.55]];
let fell = 0, rung = matchMedia?.('(pointer: coarse)').matches ? 2 : 0, tier = 2;

function fresh() { // typed views are lost whenever the wasm memory grows
	const b = core.memory.buffer;
	if (mem.f32 && mem.f32.buffer === b) return mem;
	return mem = { f32: new Float32Array(b), u32: new Uint32Array(b), u8: new Uint8Array(b) };
}

function words(p) { const b = fresh().u8; let e = p; while (b[e]) ++e; return String.fromCharCode(...b.subarray(p, e)); } // a C string

// ---- GL helpers
function program(vs, fs) {
	const p = gl.createProgram();
	for (const [type, src] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
		const s = gl.createShader(type);
		gl.shaderSource(s, src);
		gl.compileShader(s);
		if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s) + src.split('\n').map((l, i) => i + 1 + ': ' + l).join('\n'));
		gl.attachShader(p, s);
	}
	gl.linkProgram(p);
	if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
	const u = {};
	for (let i = 0; i < gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS); ++i) {
		const n = gl.getActiveUniform(p, i).name.replace('[0]', '');
		u[n] = gl.getUniformLocation(p, n);
	}
	return { p, u };
}
function texture(w, h, internal, format, type, filter, data = null) {
	const t = gl.createTexture();
	gl.bindTexture(gl.TEXTURE_2D, t);
	gl.texImage2D(gl.TEXTURE_2D, 0, internal, w, h, 0, format, type, data);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, filter);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filter);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
	return t;
}
function target(color, depth) {
	const f = gl.createFramebuffer();
	gl.bindFramebuffer(gl.FRAMEBUFFER, f);
	if (color) gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, color, 0);
	if (depth) gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, depth, 0);
	return f;
}

// Tileable noise used by every material: two fractal channels, a cell pattern and white noise.
function noiseTexture() {
	const N = 256, data = new Uint8Array(N * N * 4), rnd = (x, y, s) => { let h = Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(s, 1442695041); h = Math.imul(h ^ (h >>> 13), 1274126177); return ((h ^ (h >>> 16)) >>> 0) / 4294967296; };
	const value = (x, y, cells, s) => {
		x *= cells / N; y *= cells / N;
		const i = Math.floor(x), j = Math.floor(y), fx = x - i, fy = y - j, u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy), a = (p, q) => rnd(p % cells, q % cells, s);
		return (a(i, j) * (1 - u) + a(i + 1, j) * u) * (1 - v) + (a(i, j + 1) * (1 - u) + a(i + 1, j + 1) * u) * v;
	};
	const pts = []; for (let i = 0; i < 90; ++i) pts.push([rnd(i, 1, 9) * N, rnd(i, 2, 9) * N]);
	for (let y = 0; y < N; ++y) for (let x = 0; x < N; ++x) {
		let r = 0, g = 0, a = 0.5;
		for (let o = 0; o < 5; ++o, a *= 0.5) { r += a * value(x, y, 8 << o, o); if (o < 4) g += a * 1.03 * value(x, y, 4 << o, o + 20); }
		let d1 = 1e9, d2 = 1e9;
		for (const p of pts) { let dx = Math.abs(p[0] - x), dy = Math.abs(p[1] - y); dx = Math.min(dx, N - dx); dy = Math.min(dy, N - dy); const d = dx * dx + dy * dy; if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d; }
		const k = (y * N + x) * 4, stretch = v => Math.max(0, Math.min(255, ((v - 0.5) * 1.9 + 0.5) * 255));
		data[k] = stretch(r / 0.97); data[k + 1] = stretch(g / 0.966); data[k + 2] = 127 + Math.min(127, (Math.sqrt(d2) - Math.sqrt(d1)) * 11); data[k + 3] = rnd(x, y, 77) * 255;
	}
	const t = texture(N, N, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, gl.LINEAR, data);
	gl.generateMipmap(gl.TEXTURE_2D);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.REPEAT);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.REPEAT);
	const aniso = gl.getExtension('EXT_texture_filter_anisotropic');
	if (aniso) gl.texParameterf(gl.TEXTURE_2D, aniso.TEXTURE_MAX_ANISOTROPY_EXT, 4);
	return t;
}

// The inside of a cloud: billows in the first channel, finer cells in the others. It repeats in all three directions.
function cloudShape() {
	const N = 48, data = new Uint8Array(N * N * N * 4), rnd = (x, y, z, s) => { let h = Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(z, 2147483647) + Math.imul(s, 1442695041); h = Math.imul(h ^ (h >>> 13), 1274126177); return ((h ^ (h >>> 16)) >>> 0) / 4294967296; };
	const cells = (n, s) => { // distance to the nearest of one point per cell
		const pts = new Float32Array(n * n * n * 3), out = new Float32Array(N * N * N);
		for (let z = 0, k = 0; z < n; ++z) for (let y = 0; y < n; ++y) for (let x = 0; x < n; ++x, k += 3) { pts[k] = rnd(x, y, z, s); pts[k + 1] = rnd(x, y, z, s + 1); pts[k + 2] = rnd(x, y, z, s + 2); }
		for (let z = 0, k = 0; z < N; ++z) for (let y = 0; y < N; ++y) for (let x = 0; x < N; ++x, ++k) {
			const px = x * n / N, py = y * n / N, pz = z * n / N, ix = Math.floor(px), iy = Math.floor(py), iz = Math.floor(pz);
			let best = 9;
			for (let c = -1; c < 2; ++c) for (let b = -1; b < 2; ++b) for (let a = -1; a < 2; ++a) {
				const q = (((iz + c + n) % n * n + (iy + b + n) % n) * n + (ix + a + n) % n) * 3, dx = ix + a + pts[q] - px, dy = iy + b + pts[q + 1] - py, dz = iz + c + pts[q + 2] - pz, d = dx * dx + dy * dy + dz * dz;
				if (d < best) best = d;
			}
			out[k] = 1 - Math.min(Math.sqrt(best), 1);
		}
		return out;
	};
	const smooth = n => { const out = new Float32Array(N * N * N), f = t => t * t * (3 - 2 * t); for (let z = 0, k = 0; z < N; ++z) for (let y = 0; y < N; ++y) for (let x = 0; x < N; ++x, ++k) { const px = x * n / N, py = y * n / N, pz = z * n / N, i = Math.floor(px), j = Math.floor(py), l = Math.floor(pz), u = f(px - i), v = f(py - j), w = f(pz - l), r = (a, b, c) => rnd((i + a) % n, (j + b) % n, (l + c) % n, 90 + n), m = (a, b, t) => a + (b - a) * t; out[k] = m(m(m(r(0, 0, 0), r(1, 0, 0), u), m(r(0, 1, 0), r(1, 1, 0), u), v), m(m(r(0, 0, 1), r(1, 0, 1), u), m(r(0, 1, 1), r(1, 1, 1), u), v), w); } return out; };
	const big = cells(4, 1), mid = cells(8, 11), fine = cells(16, 21), n1 = smooth(4), n2 = smooth(8), n3 = smooth(16), byte = v => Math.max(0, Math.min(255, v * 255));
	for (let k = 0; k < N * N * N; ++k) { data[k * 4] = byte(0.10 + 0.55 * (big[k] * 0.65 + mid[k] * 0.35) + 0.62 * (n1[k] * 0.55 + n2[k] * 0.30 + n3[k] * 0.15)); data[k * 4 + 1] = byte(1.25 * big[k]); data[k * 4 + 2] = byte(1.25 * mid[k]); data[k * 4 + 3] = byte(1.25 * fine[k]); }
	const t = gl.createTexture();
	gl.bindTexture(gl.TEXTURE_3D, t);
	gl.texImage3D(gl.TEXTURE_3D, 0, gl.RGBA8, N, N, N, 0, gl.RGBA, gl.UNSIGNED_BYTE, data);
	gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_MIN_FILTER, gl.LINEAR); gl.texParameteri(gl.TEXTURE_3D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
	for (const k of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T, gl.TEXTURE_WRAP_R]) gl.texParameteri(gl.TEXTURE_3D, k, gl.REPEAT);
	gl.bindTexture(gl.TEXTURE_3D, null);
	return t;
}

// Close-up patterns of the ground, from the core.
function groundPatterns() {
	const N = 512, at = core.sg_ground(N), t = texture(N, N, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, gl.LINEAR, fresh().u8.subarray(at, at + N * N * 4));
	gl.generateMipmap(gl.TEXTURE_2D);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.REPEAT);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.REPEAT);
	const aniso = gl.getExtension('EXT_texture_filter_anisotropic');
	if (aniso) gl.texParameterf(gl.TEXTURE_2D, aniso.TEXTURE_MAX_ANISOTROPY_EXT, 8);
	return t;
}
// The land is a nest of grids around the camera; the core moves them and fills in what comes into view.
function buildLand() {
	const weave = finest => {
		const at = core.sg_land_weave(finest) >> 2, m = fresh(), [index, count, blocks, n] = m.u32.subarray(at, at + 4), ib = gl.createBuffer();
		gl.bindVertexArray(null);
		gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib);
		gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, m.u32.subarray(index >> 2, (index >> 2) + count), gl.STATIC_DRAW);
		return { ib, blocks: Array.from({ length: n }, (_, i) => Array.from(new Int32Array(m.u8.buffer, blocks + i * 24, 6))) };
	};
	const full = weave(1), ring = weave(0);
	G.land = Array.from({ length: core.sg_land_levels() }, (_, l) => {
		const level = { vao: gl.createVertexArray(), vb: gl.createBuffer(), blocks: (l ? ring : full).blocks, serial: -1 };
		gl.bindVertexArray(level.vao);
		gl.bindBuffer(gl.ARRAY_BUFFER, level.vb);
		gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 20, 0);
		gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.BYTE, true, 20, 12);
		gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 20, 16);
		gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, (l ? ring : full).ib);
		return level;
	});
	gl.bindVertexArray(null);
}
function moveLand() {
	const at = core.sg_land() >> 2, info = fresh().f32.slice(at, at + G.land.length * 6);
	G.land.forEach((level, l) => {
		const [number, cell, x, y, low, high] = info.subarray(l * 6, l * 6 + 6);
		Object.assign(level, { cell, x, y, low, high });
		if (level.serial === number) return;
		level.serial = number;
		const from = core.sg_land_verts(l) >> 2, m = fresh(), [verts, count] = m.u32.subarray(from, from + 2);
		gl.bindBuffer(gl.ARRAY_BUFFER, level.vb);
		gl.bufferData(gl.ARRAY_BUFFER, m.u8.subarray(verts, verts + count * 20), gl.DYNAMIC_DRAW);
	});
}

const SHADOW = 2048, QUADS = 7000;
const G = {};
function setup() {
	const half = gl.getExtension('EXT_color_buffer_float') || gl.getExtension('EXT_color_buffer_half_float');
	gl.getExtension('OES_texture_float_linear');
	G.hdr = half ? [gl.RGBA16F, gl.RGBA, gl.HALF_FLOAT] : [gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE];
	G.solid = program(SURFACE_VS(false), SURFACE_FS(''));
	G.copies = program(SURFACE_VS(true), SURFACE_FS(''));
	G.seat = program(SURFACE_VS(true), SURFACE_FS('SEAT'));
	G.room = program(SURFACE_VS(true), SURFACE_FS('INDOORS'));
	G.twin = program(SURFACE_VS(true), SURFACE_FS('MIRROR'));
	G.farShadow = program(FAR_SHADOW_VS, SHADOW_FS);
	G.ao = program(FULL_VS, AO_FS);
	G.aoOver = program(FULL_VS, AO_OVER_FS);
	G.lens = program(FULL_VS, LENS_FS);
	G.edge = program(FULL_VS, EDGE_FS);
	G.volume = half; // clouds need targets that can hold distances
	if (half) { G.march = program(FULL_VS, CLOUD_FS); G.settle = program(FULL_VS, CLOUD_BLEND_FS); G.cloudOver = program(FULL_VS, CLOUD_OVER_FS); G.shape = cloudShape(); }
	G.nothing = texture(1, 1, gl.DEPTH_COMPONENT24, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, gl.NEAREST, new Uint32Array([0xffffffff])); // depth of an empty picture
	G.glass = program(SURFACE_VS(true), GLASS_FS);
	G.landPaint = program(LAND_VS, LAND_FS);
	G.rays = program(FULL_VS, RAYS_FS);
	G.flame = program(SURFACE_VS(true), FLAME_FS);
	G.water = program(SURFACE_VS(false), WATER_FS);
	G.dome = program(FULL_VS, SKY_FS);
	G.deck = program(DECK_VS, DECK_FS);
	G.fx = program(FX_VS, FX_FS);
	G.shadow = program(SHADOW_VS, SHADOW_FS);
	G.blur = program(FULL_VS, BLUR_FS);
	G.final = program(FULL_VS, FINAL_FS);
	G.noise = noiseTexture();
	G.ground = groundPatterns();
	G.sky = texture(64, 384, gl.RGBA16F, gl.RGBA, gl.FLOAT, gl.LINEAR);
	G.skySerial = -1;
	buildLand();
	G.shadowTex = texture(SHADOW, SHADOW, gl.DEPTH_COMPONENT24, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, gl.NEAREST);
	G.shadowFbo = target(null, G.shadowTex);
	gl.drawBuffers([gl.NONE]);
	G.farTex = texture(SHADOW, SHADOW, gl.DEPTH_COMPONENT24, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, gl.NEAREST);
	G.farFbo = target(null, G.farTex);
	gl.drawBuffers([gl.NONE]);
	G.empty = gl.createVertexArray();
	G.copyBuffer = gl.createBuffer();
	G.twinBuffer = gl.createBuffer();

	// Effects: a growing vertex buffer and a fixed quad index
	G.fxVao = gl.createVertexArray();
	G.fxBuffer = gl.createBuffer();
	gl.bindVertexArray(G.fxVao);
	gl.bindBuffer(gl.ARRAY_BUFFER, G.fxBuffer);
	[[3, 0], [2, 12], [4, 20], [2, 36]].forEach(([n, at], i) => { gl.enableVertexAttribArray(i); gl.vertexAttribPointer(i, n, gl.FLOAT, false, 44, at); });
	const quads = new Uint16Array(QUADS * 6);
	for (let i = 0; i < QUADS; ++i) quads.set([0, 1, 2, 0, 2, 3].map(k => k + i * 4), i * 6);
	gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, gl.createBuffer());
	gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, quads, gl.STATIC_DRAW);

	// Cloud deck: rings that widen towards the horizon
	const rings = 90, segs = 128, pts = new Float32Array((rings + 1) * (segs + 1) * 2), idx = new Uint32Array(rings * segs * 6);
	for (let r = 0, k = 0; r <= rings; ++r) for (let s = 0; s <= segs; ++s) { const t = r / rings; pts[k++] = s / segs * Math.PI * 2; pts[k++] = 30 + 1700 * t + 88000 * t * t * t * t; }
	for (let r = 0, k = 0; r < rings; ++r) for (let s = 0; s < segs; ++s) { const a = r * (segs + 1) + s, b = a + segs + 1; idx.set([a, b, a + 1, a + 1, b, b + 1], k); k += 6; }
	G.deckVao = gl.createVertexArray();
	G.deckCount = idx.length;
	gl.bindVertexArray(G.deckVao);
	gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
	gl.bufferData(gl.ARRAY_BUFFER, pts, gl.STATIC_DRAW);
	gl.enableVertexAttribArray(0);
	gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
	gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, gl.createBuffer());
	gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, idx, gl.STATIC_DRAW);
	gl.bindVertexArray(null);

	G.models = [];
	for (let i = 0; i < core.sg_model_count(); ++i) G.models.push(upload(core.sg_model(i)));
}
function upload(ptr) {
	const m = fresh(), at = ptr >> 2, [vp, vn, ip, count] = m.u32.subarray(at, at + 4);
	if (!count) return null;
	const mesh = { x: m.f32[at + 4], y: m.f32[at + 5], z: m.f32[at + 6], radius: m.f32[at + 7], count, solid: m.u32[at + 8], vao: gl.createVertexArray(), vb: gl.createBuffer(), ib: gl.createBuffer() };
	gl.bindVertexArray(mesh.vao);
	gl.bindBuffer(gl.ARRAY_BUFFER, mesh.vb);
	gl.bufferData(gl.ARRAY_BUFFER, m.u8.subarray(vp, vp + vn * 24), gl.STATIC_DRAW);
	gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 24, 0);
	gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.BYTE, true, 24, 12);
	gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 24, 16);
	gl.enableVertexAttribArray(3); gl.vertexAttribPointer(3, 4, gl.UNSIGNED_BYTE, true, 24, 20);
	gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, mesh.ib);
	gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, m.u32.subarray(ip >> 2, (ip >> 2) + count), gl.STATIC_DRAW);
	gl.bindVertexArray(null);
	return mesh;
}
function buildScene() {
	if (scene) for (const m of [...scene.chunks, scene.water]) if (m) { gl.deleteVertexArray(m.vao); gl.deleteBuffer(m.vb); gl.deleteBuffer(m.ib); }
	scene = { chunks: [], water: null };
	// The materials of the ground, and the map that running water left on it
	const at = core.sg_paint() >> 2, paint = fresh().f32.slice(at, at + 40), [nx, ny] = paint.subarray(33, 35), map = core.sg_relief();
	if (G.relief) gl.deleteTexture(G.relief);
	G.relief = map ? texture(nx, ny, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, gl.LINEAR, fresh().u8.subarray(map, map + nx * ny * 4)) : texture(1, 1, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, gl.LINEAR, new Uint8Array([128, 128, 0, 128]));
	scene.a = Float32Array.from({ length: 16 }, (_, i) => paint[(i >> 2) * 8 + (i & 3)]);
	scene.b = Float32Array.from({ length: 16 }, (_, i) => paint[(i >> 2) * 8 + 4 + (i & 3)]);
	scene.shore = paint[32];
	scene.box = map ? [paint[35], paint[36], 1 / paint[37], 1 / paint[38]] : [1e9, 1e9, 1, 1];
	for (let i = 0; i < core.sg_chunk_count(); ++i) { const c = upload(core.sg_chunk(i)); if (c) { c.near = core.sg_chunk_seen(i); c.lies = core.sg_chunk_lies(i); } scene.chunks.push(c); }
	scene.water = upload(core.sg_water());
	G.farAt = null;
}

// Phones drop the graphics context of a page in the background. Everything on it can be built again.
let lost = false;
view.addEventListener('webglcontextlost', e => { e.preventDefault(); lost = true; if (core && frame) core.sg_suspend(); });
view.addEventListener('webglcontextrestored', () => { for (const k in G) delete G[k]; scene = null; serial = -1; setup(); lost = false; });

// ---- Screen-sized targets
function resize() {
	const ratio = Math.min(devicePixelRatio || 1, 2), w = Math.max(2, Math.round(innerWidth * ratio)), h = Math.max(2, Math.round(innerHeight * ratio));
	if (hud.width !== w || hud.height !== h) { hud.width = w; hud.height = h; }
	const vw = Math.max(2, Math.round(w * quality)), vh = Math.max(2, Math.round(h * quality));
	core.sg_cloud_sprites(tier > 0 && G.volume ? 0 : 1);
	if (view.width === vw && view.height === vh && G.color) return;
	view.width = vw; view.height = vh;
	for (const k of ['color', 'depth', 'seatDepth', 'sharp', 'flat']) if (G[k]) gl.deleteTexture(G[k]);
	for (const k of ['msColor', 'msDepth']) if (G[k]) gl.deleteRenderbuffer(G[k]);
	for (const k of ['fbo', 'msFbo', 'seatFbo', 'sharpFbo', 'flatFbo']) if (G[k]) gl.deleteFramebuffer(G[k]);
	const drop = s => { gl.deleteTexture(s.tex); if (s.dist) gl.deleteTexture(s.dist); if (s.depth) gl.deleteRenderbuffer(s.depth); gl.deleteFramebuffer(s.fbo); };
	const screen = (w, h, format = G.hdr) => { const tex = texture(w, h, ...format, gl.LINEAR); return { tex, fbo: target(tex), w, h }; }, part = k => [Math.max(1, Math.round(vw / k)), Math.max(1, Math.round(vh / k))];
	for (const b of G.bloom || []) b.sides.forEach(drop);
	for (const s of [...(G.raySides || []), ...(G.cloudSides || []), G.cloudNow, G.shade, G.mirror]) if (s) drop(s);
	G.color = texture(vw, vh, ...G.hdr, gl.LINEAR);
	G.depth = texture(vw, vh, gl.DEPTH_COMPONENT24, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, gl.NEAREST);
	G.fbo = target(G.color, G.depth);
	G.seatDepth = texture(vw, vh, gl.DEPTH_COMPONENT24, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, gl.NEAREST);
	G.seatFbo = target(null, G.seatDepth);
	gl.drawBuffers([gl.NONE]);
	G.sharp = texture(vw, vh, ...G.hdr, gl.LINEAR); G.sharpFbo = target(G.sharp);
	G.flat = texture(vw, vh, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, gl.LINEAR); G.flatFbo = target(G.flat);
	G.msFbo = gl.createFramebuffer();
	G.msColor = gl.createRenderbuffer();
	G.msDepth = gl.createRenderbuffer();
	const samples = Math.min(tier > 0 ? 4 : 2, gl.getParameter(gl.MAX_SAMPLES));
	gl.bindFramebuffer(gl.FRAMEBUFFER, G.msFbo);
	gl.bindRenderbuffer(gl.RENDERBUFFER, G.msColor);
	gl.renderbufferStorageMultisample(gl.RENDERBUFFER, samples, G.hdr[0], vw, vh);
	gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.RENDERBUFFER, G.msColor);
	gl.bindRenderbuffer(gl.RENDERBUFFER, G.msDepth);
	gl.renderbufferStorageMultisample(gl.RENDERBUFFER, samples, gl.DEPTH_COMPONENT24, vw, vh);
	gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, G.msDepth);
	G.raySides = [0, 1].map(() => screen(...part(4)));
	G.shade = screen(...part(2), [gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE]);
	G.cloudSides = G.cloudNow = null; G.cloudAge = 0;
	if (tier > 0 && G.volume) {
		const size = part(tier > 1 ? 2.5 : 4);
		G.cloudSides = [0, 1].map(() => screen(...size));
		G.cloudNow = screen(...size);
		G.cloudNow.dist = texture(...size, ...G.hdr, gl.NEAREST);
		gl.bindFramebuffer(gl.FRAMEBUFFER, G.cloudNow.fbo);
		gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT1, gl.TEXTURE_2D, G.cloudNow.dist, 0);
		gl.drawBuffers([gl.COLOR_ATTACHMENT0, gl.COLOR_ATTACHMENT1]);
	}
	G.mirror = screen(...part(tier > 0 ? 1.5 : 2.5));
	G.mirror.depth = gl.createRenderbuffer();
	gl.bindRenderbuffer(gl.RENDERBUFFER, G.mirror.depth);
	gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, G.mirror.w, G.mirror.h);
	gl.bindFramebuffer(gl.FRAMEBUFFER, G.mirror.fbo);
	gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, G.mirror.depth);
	G.bloom = [4, 12, 36].map(k => { const [w, h] = part(k); return { w, h, sides: [0, 1].map(() => screen(w, h)) }; });
}
function settings() { // which tier and resolution to draw with
	const pick = frame ? fresh().u32[(frame >> 2) + 136] : 0, [t, q] = pick ? [[2, 1], [1, 0.85], [0, 0.7]][pick - 1] : LADDER[rung];
	quality = q;
	if (t !== tier) { tier = t; if (G.color) view.width = 0; } // makes resize() build everything again
}

// ---- Drawing the world
function turn(q, v) { const [x, y, z, w] = q, t = [2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])]; return [v[0] + w * t[0] + y * t[2] - z * t[1], v[1] + w * t[1] + z * t[0] - x * t[2], v[2] + w * t[2] + x * t[1] - y * t[0]]; }
function draw() {
	if (scene && fresh().u32[(frame >> 2) + 41]) moveLand(); // may make the memory grow, so it comes first
	const m = fresh(), f = m.f32.subarray(frame >> 2, (frame >> 2) + 138), u = m.u32.subarray(frame >> 2, (frame >> 2) + 138);
	const eye = f.slice(0, 3), rot = f.slice(3, 7), fov = f[7], outdoors = u[41], nose = u[45] === 1, seat = u[45] === 2 /* the pilot's, in the hangar */, time = f[37];
	const fwd = turn(rot, [1, 0, 0]), right = turn(rot, [0, 1, 0]), up = turn(rot, [0, 0, 1]);
	const ys = 1 / Math.tan(fov / 2), xs = ys * view.height / view.width, n = nose ? 1.0 : (outdoors ? 1.6 : seat ? 0.07 : 0.4), far = outdoors ? 150000 : 600;
	const proj = [xs, ys, (far + n) / (far - n), -2 * far * n / (far - n)];
	const [cover, base, top] = [f[19], f[23], f[27]];
	const sun = f.slice(8, 11), half = nose || seat ? 2.3 : (outdoors ? 46 : 27), centre = fwd.map(v => v * (nose || seat ? 0 : (outdoors ? 24 : 21)));
	let sx = [-sun[1], sun[0], 0]; const l = Math.hypot(...sx) || 1; sx = sx.map(v => v / l);
	const sy = [sun[1] * sx[2] - sun[2] * sx[1], sun[2] * sx[0] - sun[0] * sx[2], sun[0] * sx[1] - sun[1] * sx[0]];
	const lightAt = core.sg_sky() >> 2, light = fresh().f32.slice(lightAt, lightAt + 29);
	gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, G.sky);
	if (G.skySerial !== light[0]) {
		G.skySerial = light[0];
		const table = core.sg_sky_table() >> 2;
		gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 64, 384, gl.RGBA, gl.FLOAT, fresh().f32.subarray(table, table + 64 * 384 * 4));
	}
	// The wide shadow map is drawn again only when the camera has moved on or the sun has.
	const WIDE = 1500, DEEP = 2600, city = outdoors && scene && scene.chunks.length > 0 && tier > 0;
	const farWant = [eye[0] + fwd[0] * 900, eye[1] + fwd[1] * 900, 0], farOld = G.farAt;
	const farNew = city && (!farOld || Math.hypot(farWant[0] - farOld.at[0], farWant[1] - farOld.at[1]) > 260 || farOld.sun[0] * sun[0] + farOld.sun[1] * sun[1] + farOld.sun[2] * sun[2] < 0.99999);
	if (farNew) G.farAt = { at: farWant, sun };
	const farC = G.farAt ? G.farAt.at.map((v, i) => v - eye[i]) : [0, 0, 0];
	const nearby = [xs, ys, (60 + 0.05) / (60 - 0.05), -2 * 60 * 0.05 / (60 - 0.05)]; // for the cockpit around the camera
	const use = (prog, lens = proj) => {
		const q = prog.u;
		gl.useProgram(prog.p);
		gl.uniform3fv(q.uEye, eye); gl.uniform3fv(q.uRight, right); gl.uniform3fv(q.uUp, up); gl.uniform3fv(q.uFwd, fwd); gl.uniform4fv(q.uProj, lens);
		gl.uniform3fv(q.uSunDir, sun); gl.uniform1f(q.uSunPower, f[11]); gl.uniform3fv(q.uSun, f.subarray(12, 15)); gl.uniform1f(q.uHaze, f[15]);
		gl.uniform3fv(q.uZenith, f.subarray(16, 19)); gl.uniform1f(q.uCover, cover); gl.uniform3fv(q.uHorizon, f.subarray(20, 23)); gl.uniform1f(q.uBase, base);
		gl.uniform3fv(q.uFog, f.subarray(24, 27)); gl.uniform1f(q.uTop, top); gl.uniform3fv(q.uWater, f.subarray(28, 31)); gl.uniform1f(q.uNight, f[31]);
		gl.uniform1f(q.uStorm, f[33]); gl.uniform1f(q.uFlash, f[36]); gl.uniform1f(q.uTime, time); gl.uniform1f(q.uOutdoors, outdoors);
		const a = new Float32Array(16), b = new Float32Array(16);
		for (let i = 0; i < 4; ++i) { a.set(f.subarray(56 + i * 8, 60 + i * 8), i * 4); b.set(f.subarray(60 + i * 8, 64 + i * 8), i * 4); }
		gl.uniform4fv(q.uLightA, a); gl.uniform4fv(q.uLightB, b);
		gl.uniform1i(q.uNoise, 0); gl.uniform1i(q.uShadow, 1); gl.uniform1i(q.uDepth, 2); gl.uniform1i(q.uSky, 3); gl.uniform3fv(q.uSH, light.subarray(2));
		gl.uniform3fv(q.uShadowC, centre); gl.uniform3fv(q.uShadowX, sx.map(v => v / half)); gl.uniform3fv(q.uShadowY, sy.map(v => v / half)); gl.uniform4f(q.uShadowZ, sun[0], sun[1], sun[2], nose || seat ? 1 / 9 : 1 / 160);
		gl.uniform3fv(q.uFarC, farC); gl.uniform4f(q.uFarK, half / WIDE, 1 / DEEP, city ? 1 : 0, nose || seat ? 0.012 : (outdoors ? 0.12 : 0.05)); gl.uniform1i(q.uFarShadow, 6);
		gl.uniform2f(q.uPixel, 1 / view.width, 1 / view.height); gl.uniform1i(q.uMirror, 7); gl.uniform1i(q.uScene, 7);
		if (q.uGauge) { gl.uniform4fv(q.uGauge, f.subarray(88, 104)); gl.uniform4fv(q.uContact, f.subarray(104, 136)); }
		return q;
	};
	// Copies of models, sorted into runs that share a mesh
	const count = u[49], src = m.f32.subarray(u[48] >> 2, (u[48] >> 2) + count * 14), order = [...Array(count).keys()].sort((a, b) => src[a * 14 + 13] - src[b * 14 + 13] || src[a * 14] - src[b * 14]), data = new Float32Array(count * 12), runs = [];
	order.forEach((o, i) => {
		const id = src[o * 14], inside = src[o * 14 + 13] > 0;
		data.set(src.subarray(o * 14 + 1, o * 14 + 13), i * 12);
		if (!runs.length || runs[runs.length - 1].id !== id || runs[runs.length - 1].inside !== inside) runs.push({ id, first: i, n: 0, inside });
		runs[runs.length - 1].n++;
	});
	gl.bindBuffer(gl.ARRAY_BUFFER, G.copyBuffer);
	gl.bufferData(gl.ARRAY_BUFFER, data, gl.STREAM_DRAW);
	const FLAME = core.sg_flame(), copies = (r, glass, from = G.copyBuffer) => {
		const mesh = G.models[r.id];
		if (!mesh || (glass && mesh.solid === mesh.count)) return;
		gl.bindVertexArray(mesh.vao);
		gl.bindBuffer(gl.ARRAY_BUFFER, from);
		[[3, 0], [4, 12], [3, 28], [2, 40]].forEach(([k, at], i) => { gl.enableVertexAttribArray(4 + i); gl.vertexAttribPointer(4 + i, k, gl.FLOAT, false, 48, r.first * 48 + at); gl.vertexAttribDivisor(4 + i, 1); });
		gl.drawElementsInstanced(gl.TRIANGLES, glass ? mesh.count - mesh.solid : mesh.solid, gl.UNSIGNED_INT, glass ? mesh.solid * 4 : 0, r.n);
	};
	gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, G.noise);
	gl.enable(gl.DEPTH_TEST); gl.depthMask(true); gl.enable(gl.CULL_FACE); gl.disable(gl.BLEND);

	gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, null);
	gl.bindFramebuffer(gl.FRAMEBUFFER, G.shadowFbo);
	gl.viewport(0, 0, SHADOW, SHADOW);
	gl.clear(gl.DEPTH_BUFFER_BIT);
	gl.disable(gl.CULL_FACE);
	use(G.shadow);
	for (const r of runs) if (r.id !== FLAME && G.models[r.id] && G.models[r.id].radius < 40) copies(r);
	gl.activeTexture(gl.TEXTURE6); gl.bindTexture(gl.TEXTURE_2D, null);
	if (farNew) {
		gl.bindFramebuffer(gl.FRAMEBUFFER, G.farFbo);
		gl.clear(gl.DEPTH_BUFFER_BIT);
		const q = use(G.farShadow);
		for (const c of scene.chunks) {
			if (!c || c.lies || Math.hypot(c.x - farWant[0], c.y - farWant[1]) > WIDE * 1.5 + c.radius) continue;
			gl.uniform3f(q.uOffset, c.x - eye[0], c.y - eye[1], c.z - eye[2]);
			gl.bindVertexArray(c.vao);
			gl.drawElements(gl.TRIANGLES, c.count, gl.UNSIGNED_INT, 0);
		}
	}
	gl.bindTexture(gl.TEXTURE_2D, G.farTex);
	gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, G.shadowTex);
	gl.activeTexture(gl.TEXTURE0);
	gl.enable(gl.CULL_FACE);
	// The hangar as its floor sees it: the camera below the floor, looking up.
	if (!outdoors) {
		const twin = data.slice(), flip = v => new Float32Array([v[0], v[1], -v[2]]), M = G.mirror;
		for (let i = 0; i < count; ++i) twin[i * 12 + 2] += 2 * eye[2];
		gl.bindBuffer(gl.ARRAY_BUFFER, G.twinBuffer);
		gl.bufferData(gl.ARRAY_BUFFER, twin, gl.STREAM_DRAW);
		gl.activeTexture(gl.TEXTURE7); gl.bindTexture(gl.TEXTURE_2D, null); gl.activeTexture(gl.TEXTURE0);
		gl.bindFramebuffer(gl.FRAMEBUFFER, M.fbo);
		gl.viewport(0, 0, M.w, M.h);
		gl.clearColor(...f.subarray(24, 27), 1);
		gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
		const q = use(G.twin), up2 = [0, 0, 2 * eye[2]];
		gl.uniform3f(q.uEye, eye[0], eye[1], -eye[2]); gl.uniform3fv(q.uRight, flip(right)); gl.uniform3fv(q.uUp, flip(up)); gl.uniform3fv(q.uFwd, flip(fwd));
		gl.uniform3fv(q.uShadowC, centre.map((v, i) => v + up2[i]));
		const at = new Float32Array(16); for (let i = 0; i < 4; ++i) { at.set(f.subarray(56 + i * 8, 60 + i * 8), i * 4); at[i * 4 + 2] += 2 * eye[2]; }
		gl.uniform4fv(q.uLightA, at);
		gl.frontFace(gl.CW);
		for (const r of runs) if (r.id !== FLAME) copies(r, false, G.twinBuffer);
		gl.frontFace(gl.CCW);
		gl.activeTexture(gl.TEXTURE7); gl.bindTexture(gl.TEXTURE_2D, M.tex); gl.activeTexture(gl.TEXTURE0);
	}

	gl.bindFramebuffer(gl.FRAMEBUFFER, G.msFbo);
	gl.viewport(0, 0, view.width, view.height);
	gl.clear(gl.DEPTH_BUFFER_BIT);
	use(outdoors ? G.copies : G.room);
	for (const r of runs) if (r.id !== FLAME && !r.inside) copies(r);
	if (outdoors && scene) {
		const q = use(G.solid), tanX = 1 / xs, tanY = 1 / ys, seen = (x, y, z, rad) => {
			const d = x * fwd[0] + y * fwd[1] + z * fwd[2], a = Math.abs(x * right[0] + y * right[1] + z * right[2]), b = Math.abs(x * up[0] + y * up[1] + z * up[2]);
			return d > -rad && a - Math.max(d, 0) * tanX < rad * 1.6 && b - Math.max(d, 0) * tanY < rad * 1.6;
		};
		for (const c of scene.chunks) {
			if (!c) continue;
			const x = c.x - eye[0], y = c.y - eye[1], z = c.z - eye[2];
			if (!seen(x, y, z, c.radius) || (c.near && Math.hypot(x, y, z) > c.near + c.radius)) continue;
			gl.uniform3f(q.uOffset, x, y, z);
			gl.bindVertexArray(c.vao);
			if (c.lies === 2) { gl.enable(gl.POLYGON_OFFSET_FILL); gl.polygonOffset(-1.5, -4); } // paint wins over what it lies on
			gl.drawElements(gl.TRIANGLES, c.count, gl.UNSIGNED_INT, 0);
			if (c.lies === 2) gl.disable(gl.POLYGON_OFFSET_FILL);
		}
		// A block is out of view when all its corners are beyond one side of the picture.
		const g = use(G.landPaint), hidden = (x0, y0, x1, y1, low, high) => {
			let out = 31;
			for (let i = 0; i < 8; ++i) {
				const x = i & 1 ? x1 : x0, y = i & 2 ? y1 : y0, z = i & 4 ? high : low, d = x * fwd[0] + y * fwd[1] + z * fwd[2], a = x * right[0] + y * right[1] + z * right[2], b = x * up[0] + y * up[1] + z * up[2];
				out &= (d < 0 ? 1 : 0) | (a > d * tanX ? 2 : 0) | (-a > d * tanX ? 4 : 0) | (b > d * tanY ? 8 : 0) | (-b > d * tanY ? 16 : 0);
			}
			return out !== 0;
		};
		gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, G.ground); gl.uniform1i(g.uGround, 4);
		gl.activeTexture(gl.TEXTURE5); gl.bindTexture(gl.TEXTURE_2D, G.relief); gl.uniform1i(g.uRelief, 5);
		gl.uniform4fv(g.uReliefBox, scene.box); gl.uniform4fv(g.uLayerA, scene.a); gl.uniform4fv(g.uLayerB, scene.b); gl.uniform1f(g.uShore, scene.shore);
		gl.enable(gl.POLYGON_OFFSET_FILL); gl.polygonOffset(0.5, 2); // roads lie on the ground, not in it
		for (const l of G.land) {
			if (l.high < scene.shore - 1) continue; // all of it under water
			const x = l.x - eye[0], y = l.y - eye[1], z = -eye[2];
			gl.uniform3f(g.uOffset, x, y, z);
			gl.bindVertexArray(l.vao);
			for (let i = 0; i < l.blocks.length; ++i) { // neighbours in the buffer are drawn in one go
				const gone = b => hidden(x + b[2] * l.cell, y + b[3] * l.cell, x + b[4] * l.cell, y + b[5] * l.cell, z + l.low, z + l.high);
				if (gone(l.blocks[i])) continue;
				const [first] = l.blocks[i]; let n = l.blocks[i][1];
				while (i + 1 < l.blocks.length && !gone(l.blocks[i + 1])) n += l.blocks[++i][1];
				gl.drawElements(gl.TRIANGLES, n, gl.UNSIGNED_INT, first * 4);
			}
		}
		gl.disable(gl.POLYGON_OFFSET_FILL);
	}
	gl.depthFunc(gl.LEQUAL);
	gl.disable(gl.CULL_FACE);
	use(G.dome);
	gl.bindVertexArray(G.empty);
	gl.drawArrays(gl.TRIANGLES, 0, 3);

	// Copies of what is drawn so far: depth for soft edges, colour for what the water shows
	const resolve = (what, to = G.fbo) => {
		gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, null);
		gl.activeTexture(gl.TEXTURE7); gl.bindTexture(gl.TEXTURE_2D, null);
		gl.bindFramebuffer(gl.READ_FRAMEBUFFER, G.msFbo);
		gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, to);
		gl.blitFramebuffer(0, 0, view.width, view.height, 0, 0, view.width, view.height, what, gl.NEAREST);
		gl.bindFramebuffer(gl.FRAMEBUFFER, G.msFbo);
		gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, to === G.fbo ? G.depth : G.seatDepth);
		gl.activeTexture(gl.TEXTURE0);
	};
	const screenful = () => { gl.bindVertexArray(G.empty); gl.drawArrays(gl.TRIANGLES, 0, 3); };
	// Darkens corners and joints. Works on the depth that was copied last.
	const occlude = (reach, limit, lens, cut) => {
		if (tier < 1) return;
		gl.disable(gl.DEPTH_TEST); gl.depthMask(false); gl.disable(gl.CULL_FACE); gl.disable(gl.BLEND);
		gl.bindFramebuffer(gl.FRAMEBUFFER, G.shade.fbo);
		gl.viewport(0, 0, G.shade.w, G.shade.h);
		let q = G.ao.u;
		gl.useProgram(G.ao.p);
		gl.uniform1i(q.uDepth, 2); gl.uniform4fv(q.uProj, lens); gl.uniform1f(q.uReach, reach); gl.uniform1f(q.uLimit, limit);
		screenful();
		gl.bindFramebuffer(gl.FRAMEBUFFER, G.msFbo);
		gl.viewport(0, 0, view.width, view.height);
		gl.enable(gl.BLEND); gl.blendFunc(gl.DST_COLOR, gl.ZERO);
		q = G.aoOver.u;
		gl.useProgram(G.aoOver.p);
		gl.activeTexture(gl.TEXTURE7); gl.bindTexture(gl.TEXTURE_2D, G.shade.tex);
		gl.uniform1i(q.uSrc, 7); gl.uniform1i(q.uDepth, 2); gl.uniform4fv(q.uProj, lens); gl.uniform1f(q.uCut, cut);
		screenful();
		gl.bindTexture(gl.TEXTURE_2D, null);
		gl.activeTexture(gl.TEXTURE0);
		gl.disable(gl.BLEND); gl.enable(gl.DEPTH_TEST);
	};
	resolve(gl.DEPTH_BUFFER_BIT);
	occlude(outdoors ? 1.4 : 0.9, outdoors ? 1600 : 200, proj, 0.999999);
	if (outdoors && scene?.water) {
		resolve(gl.COLOR_BUFFER_BIT);
		gl.enable(gl.DEPTH_TEST); gl.depthMask(true); gl.enable(gl.CULL_FACE);
		const w = use(G.water);
		gl.activeTexture(gl.TEXTURE7); gl.bindTexture(gl.TEXTURE_2D, G.color); gl.activeTexture(gl.TEXTURE0);
		gl.uniform1f(w.uTrace, tier > 1 ? 1 : 0);
		gl.uniform3f(w.uOffset, -eye[0], -eye[1], -eye[2]);
		gl.bindVertexArray(scene.water.vao);
		gl.drawElements(gl.TRIANGLES, scene.water.count, gl.UNSIGNED_INT, 0);
		gl.disable(gl.CULL_FACE);
		resolve(gl.DEPTH_BUFFER_BIT);
	}
	// Clouds: marched at a lower resolution, settled over several frames, laid over the picture
	const past = G.past, lensAt = q => { gl.uniform3fv(q.uEye0, past.eye); gl.uniform3fv(q.uRight0, past.right); gl.uniform3fv(q.uUp0, past.up); gl.uniform3fv(q.uFwd0, past.fwd); gl.uniform2f(q.uLens0, past.xs, past.ys); };
	const jump = !past || past.serial !== serial || Math.hypot(eye[0] - past.eye[0], eye[1] - past.eye[1], eye[2] - past.eye[2]) > 120 || fwd[0] * past.fwd[0] + fwd[1] * past.fwd[1] + fwd[2] * past.fwd[2] < 0.93;
	const billows = outdoors && G.cloudNow && cover > 0.02 && cover <= 0.93;
	if (billows) {
		const N = G.cloudNow, [older, newer] = G.cloudSides;
		gl.disable(gl.DEPTH_TEST); gl.depthMask(false); gl.disable(gl.BLEND);
		gl.bindFramebuffer(gl.FRAMEBUFFER, N.fbo);
		gl.viewport(0, 0, N.w, N.h);
		let q = use(G.march);
		gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, null); gl.bindTexture(gl.TEXTURE_3D, G.shape);
		gl.uniform1i(q.uShape, 4); gl.uniform1f(q.uSteps, tier > 1 ? 80 : 52); gl.uniform1f(q.uTick, jump ? 0 : ++G.cloudAge % 64);
		screenful();
		gl.bindTexture(gl.TEXTURE_3D, null);
		gl.bindTexture(gl.TEXTURE_2D, N.tex);
		gl.activeTexture(gl.TEXTURE5); gl.bindTexture(gl.TEXTURE_2D, N.dist);
		gl.activeTexture(gl.TEXTURE7); gl.bindTexture(gl.TEXTURE_2D, older.tex);
		gl.bindFramebuffer(gl.FRAMEBUFFER, newer.fbo);
		q = use(G.settle);
		gl.uniform1i(q.uNow, 4); gl.uniform1i(q.uNowDist, 5); gl.uniform1i(q.uBefore, 7); gl.uniform1f(q.uKeep, jump ? 0 : 1);
		if (past) lensAt(q);
		screenful();
		gl.bindTexture(gl.TEXTURE_2D, null);
		G.cloudSides = [newer, older];
		gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, newer.tex);
		gl.bindFramebuffer(gl.FRAMEBUFFER, G.msFbo);
		gl.viewport(0, 0, view.width, view.height);
		gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
		q = use(G.cloudOver);
		gl.uniform1i(q.uNow, 4);
		screenful();
		gl.activeTexture(gl.TEXTURE0);
		gl.enable(gl.DEPTH_TEST);
	}
	gl.depthMask(false);
	gl.enable(gl.BLEND);
	gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
	if (outdoors && cover > 0.93) {
		const q = use(G.deck), below = eye[2] < (base + top) / 2;
		gl.uniform1f(q.uLevel, below ? base : top); gl.uniform1f(q.uSwell, below ? 260 : 520); gl.uniform1f(q.uBelow, below ? 1 : 0);
		gl.bindVertexArray(G.deckVao);
		gl.drawElements(gl.TRIANGLES, G.deckCount, gl.UNSIGNED_INT, 0);
	}
	// Glass: tinted, then mirroring the sky; first the far side of a canopy, then the near one
	const panes = (inside, lens) => {
		use(G.glass, lens);
		gl.enable(gl.CULL_FACE);
		for (const face of inside ? [gl.FRONT] : [gl.FRONT, gl.BACK]) { gl.cullFace(face); for (const r of runs) if (r.id !== FLAME && r.inside === inside) copies(r, true); }
		gl.cullFace(gl.BACK);
		gl.disable(gl.CULL_FACE);
	};
	panes(false);
	const quads = u[51];
	if (quads) {
		const q = use(G.fx);
		gl.uniform1i(q.uClouds, 4); gl.uniform1i(q.uCloudDist, 5); gl.uniform1f(q.uVeil, billows ? 1 : 0); // still bound from the clouds
		gl.bindVertexArray(G.fxVao);
		gl.bindBuffer(gl.ARRAY_BUFFER, G.fxBuffer);
		gl.bufferData(gl.ARRAY_BUFFER, m.u8.subarray(u[50], u[50] + quads * 176), gl.STREAM_DRAW);
		gl.drawElements(gl.TRIANGLES, quads * 6, gl.UNSIGNED_SHORT, 0);
	}
	gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
	use(G.flame);
	for (const r of runs) if (r.id === FLAME) copies(r);
	if (nose) { // the cockpit, in a depth range of its own
		gl.disable(gl.BLEND); gl.depthMask(true); gl.enable(gl.CULL_FACE);
		gl.clear(gl.DEPTH_BUFFER_BIT);
		use(G.seat, nearby);
		for (const r of runs) if (r.inside) copies(r);
		resolve(gl.DEPTH_BUFFER_BIT, G.seatFbo);
		occlude(0.11, 8, nearby, 0.999999);
		gl.disable(gl.CULL_FACE); gl.depthMask(false); gl.enable(gl.BLEND);
		gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
		panes(true, nearby);
	}
	gl.disable(gl.BLEND);
	gl.disable(gl.DEPTH_TEST);

	// The finished picture: resolve, the lens, rays, bloom, tone curve, edges
	for (const k of [gl.TEXTURE4, gl.TEXTURE5, gl.TEXTURE7]) { gl.activeTexture(k); gl.bindTexture(gl.TEXTURE_2D, null); }
	resolve(gl.COLOR_BUFFER_BIT);
	gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, null);
	gl.bindVertexArray(G.empty);
	// Hot gas behind the nearest nozzles, as cones in the picture
	const jets = [], K = new Float32Array(24), J = new Float32Array(24);
	if (tier > 0 && outdoors) for (let i = 0; i < count; ++i) {
		const o = i * 14;
		if (src[o] !== FLAME) continue;
		const at = [src[o + 1], src[o + 2], src[o + 3]], back = turn([src[o + 4], src[o + 5], src[o + 6], src[o + 7]], [-1, 0, 0]), long = (9 + 10 * Math.min(1, src[o + 11])) * src[o + 9], wide = src[o + 9];
		const flat = p => { const z = p[0] * fwd[0] + p[1] * fwd[1] + p[2] * fwd[2]; return [0.5 + 0.5 * xs * (p[0] * right[0] + p[1] * right[1] + p[2] * right[2]) / z, 0.5 + 0.5 * ys * (p[0] * up[0] + p[1] * up[1] + p[2] * up[2]) / z, z]; };
		const a = flat(at), b = flat(at.map((v, k) => v + back[k] * long));
		if (a[2] > 1.5 && b[2] > 1.5 && a[2] < 260) jets.push({ a, b, r0: wide * 1.25 * ys / 2 / a[2], r1: wide * 3.4 * ys / 2 / b[2], k: Math.min(1, src[o + 11]) * Math.min(1, 60 / a[2]), z: Math.min(a[2], b[2]) });
	}
	jets.sort((a, b) => a.z - b.z).slice(0, 6).forEach((q, i) => { J.set([q.a[0], q.a[1], q.b[0], q.b[1]], i * 4); K.set([q.r0, q.r1, q.k, q.z], i * 4); });
	const smear = tier > 1 && u[137] && outdoors && !jump ? Math.min(1, 0.0167 / Math.max(time - past.time, 0.004)) * 0.55 : 0;
	let picture = G.color;
	if (smear > 0 || jets.length) {
		gl.bindFramebuffer(gl.FRAMEBUFFER, G.sharpFbo);
		const q = use(G.lens);
		gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, G.depth);
		gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, G.color);
		gl.activeTexture(gl.TEXTURE5); gl.bindTexture(gl.TEXTURE_2D, nose ? G.seatDepth : G.nothing);
		gl.uniform1i(q.uSrc, 4); gl.uniform1i(q.uSeat, 5); gl.uniform1f(q.uBlur, smear); gl.uniform1f(q.uNear, nose ? 0 : Math.max(42, f[103] + 25)); gl.uniform4fv(q.uJet, J); gl.uniform4fv(q.uJetK, K);
		if (past) lensAt(q);
		gl.drawArrays(gl.TRIANGLES, 0, 3);
		for (const k of [gl.TEXTURE2, gl.TEXTURE4, gl.TEXTURE5]) { gl.activeTexture(k); gl.bindTexture(gl.TEXTURE_2D, null); }
		picture = G.sharp;
	}
	G.past = { eye, right, up, fwd, xs, ys, time, serial };
	gl.bindVertexArray(G.empty);
	const ahead = fwd[0] * sun[0] + fwd[1] * sun[1] + fwd[2] * sun[2], sx2 = 0.5 + 0.5 * xs * (right[0] * sun[0] + right[1] * sun[1] + right[2] * sun[2]) / Math.max(ahead, 0.01), sy2 = 0.5 + 0.5 * ys * (up[0] * sun[0] + up[1] * sun[1] + up[2] * sun[2]) / Math.max(ahead, 0.01);
	const off = Math.hypot(Math.max(0, -sx2, sx2 - 1), Math.max(0, -sy2, sy2 - 1)); // how far the sun is outside the picture
	const veil = cover > 0.93 && eye[2] < top ? 0 : 1, shafts = outdoors && ahead > 0.05 ? veil * (1 - f[33]) * Math.max(0, 1 - off / 0.45) * Math.min(1, ahead * 3) * 0.9 : 0;
	if (shafts > 0) {
		const [a, b] = G.raySides, r = G.rays.u;
		gl.useProgram(G.rays.p);
		gl.viewport(0, 0, a.w, a.h);
		gl.uniform1i(r.uSrc, 0); gl.uniform1i(r.uDepth, 2); gl.uniform2f(r.uSun2, sx2, sy2); gl.uniform1f(r.uAspect, view.width / view.height); gl.uniform1f(r.uLevel, Math.max(f[12], f[13], f[14]) * f[11] * 0.95);
		gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, G.depth);
		gl.activeTexture(gl.TEXTURE0);
		[[picture, a], [a.tex, b], [b.tex, a]].forEach(([from, to], i) => { gl.bindFramebuffer(gl.FRAMEBUFFER, to.fbo); gl.bindTexture(gl.TEXTURE_2D, from); gl.uniform1f(r.uStage, i); gl.drawArrays(gl.TRIANGLES, 0, 3); });
		gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, null);
	}
	gl.activeTexture(gl.TEXTURE0);
	gl.useProgram(G.blur.p);
	gl.uniform1i(G.blur.u.uSrc, 0);
	const pass = (fbo, w, h, tex, x, y, first) => { gl.bindFramebuffer(gl.FRAMEBUFFER, fbo); gl.viewport(0, 0, w, h); gl.bindTexture(gl.TEXTURE_2D, tex); gl.uniform2f(G.blur.u.uStep, x, y); gl.uniform1f(G.blur.u.uFirst, first); gl.drawArrays(gl.TRIANGLES, 0, 3); };
	let last = picture, lw = view.width, lh = view.height;
	for (const b of G.bloom) {
		if (last === picture) pass(b.sides[0].fbo, b.w, b.h, last, 1.0 / lw, 1.0 / lh, 1); else pass(b.sides[0].fbo, b.w, b.h, last, 1 / lw, 0, 0);
		for (let i = 0; i < 2; ++i) { pass(b.sides[1].fbo, b.w, b.h, b.sides[0].tex, 1 / b.w, 0, 0); pass(b.sides[0].fbo, b.w, b.h, b.sides[1].tex, 0, 1 / b.h, 0); }
		last = b.sides[0].tex; lw = b.w; lh = b.h;
	}
	gl.bindFramebuffer(gl.FRAMEBUFFER, G.flatFbo);
	gl.viewport(0, 0, view.width, view.height);
	gl.useProgram(G.final.p);
	[picture, ...G.bloom.map(b => b.sides[0].tex)].forEach((t, i) => { gl.activeTexture(gl.TEXTURE0 + i); gl.bindTexture(gl.TEXTURE_2D, t); gl.uniform1i(G.final.u[['uSrc', 'uB0', 'uB1', 'uB2'][i]], i); });
	gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, G.raySides[0].tex); gl.uniform1i(G.final.u.uRays, 4); gl.uniform1f(G.final.u.uShafts, shafts);
	gl.uniform1f(G.final.u.uExposure, f[35]); gl.uniform1f(G.final.u.uTime, time % 100); gl.uniform1f(G.final.u.uHeat, nose ? 0 : f[34]); // the cockpit does not waver
	gl.drawArrays(gl.TRIANGLES, 0, 3);
	for (let i = 1; i < 5; ++i) { gl.activeTexture(gl.TEXTURE0 + i); gl.bindTexture(gl.TEXTURE_2D, null); }
	gl.bindFramebuffer(gl.FRAMEBUFFER, null);
	gl.useProgram(G.edge.p);
	gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, G.flat);
	gl.uniform1i(G.edge.u.uSrc, 0); gl.uniform2f(G.edge.u.uPixel, 1 / view.width, 1 / view.height);
	gl.drawArrays(gl.TRIANGLES, 0, 3);
}

// ---- Replaying the 2D draw list
const channel = v => Math.round(255 * (v <= 0.0031308 ? v * 12.92 : 1.055 * Math.pow(v, 1 / 2.4) - 0.055));
function drawInk() {
	const m = fresh(), at = frame >> 2, k = hud.width / m.f32[at + 38], cmds = m.u32[at + 52] >> 2, n = m.u32[at + 53], pts = m.u32[at + 54] >> 2, text = m.u32[at + 55];
	ink.setTransform(1, 0, 0, 1, 0, 0);
	ink.clearRect(0, 0, hud.width, hud.height);
	ink.setTransform(k, 0, 0, k, 0, 0);
	ink.lineJoin = 'round';
	ink.textBaseline = 'middle';
	const P = m.f32;
	for (let i = 0; i < n; ++i) {
		const c = cmds + i * 11, type = m.u32[c], first = m.u32[c + 1], count = m.u32[c + 2], size = P[c + 4], css = `rgba(${channel(P[c + 7])},${channel(P[c + 8])},${channel(P[c + 9])},${P[c + 10].toFixed(3)})`;
		if (type === 2) {
			const style = m.u32[c + 3];
			ink.font = FONTS[style & 255].replace('{}', size.toFixed(1));
			ink.textAlign = ['left', 'center', 'right'][style >> 8 & 255];
			const words = String.fromCharCode(...m.u8.subarray(text + first, text + first + count)), halo = style >> 16;
			if (halo) {
				ink.strokeStyle = `rgba(${halo === 1 ? '11,24,30' : '236,224,200'},${((halo === 1 ? 0.5 * P[c + 10] : 0.8) * P[c + 10]).toFixed(3)})`;
				ink.lineWidth = Math.max(2.4, size * 0.15);
				ink.strokeText(words, P[c + 5], P[c + 6]);
			}
			ink.fillStyle = css;
			ink.fillText(words, P[c + 5], P[c + 6]);
			continue;
		}
		let q = pts + first * 2;
		if (type === 3) { // a rectangle or an ellipse that melts away
			const x0 = P[q], y0 = P[q + 1], x1 = P[q + 2], y1 = P[q + 3], to = m.u32[c + 3], w = x1 - x0, h = y1 - y0;
			ink.save();
			let g;
			if (to === 4) { ink.translate((x0 + x1) / 2, (y0 + y1) / 2); ink.scale(1, h / w); g = ink.createRadialGradient(0, 0, 0, 0, 0, w / 2); }
			else g = ink.createLinearGradient(...[[x0, 0, x1, 0], [x1, 0, x0, 0], [0, y0, 0, y1], [0, y1, 0, y0]][to]);
			for (let s = 0; s <= 8; ++s) { const t = s / 8; g.addColorStop(t, css.replace(/[\d.]+\)$/, (P[c + 10] * (1 - t * t * (3 - 2 * t))).toFixed(4) + ')')); }
			ink.fillStyle = g;
			if (to === 4) ink.fillRect(-w / 2, -w / 2, w, w); else ink.fillRect(x0, y0, w, h);
			ink.restore();
			continue;
		}
		ink.beginPath();
		if (type === 0) {
			ink.moveTo(P[q], P[q + 1]);
			for (let j = 1; j < count; ++j) ink.lineTo(P[q + j * 2], P[q + j * 2 + 1]);
			ink.lineWidth = size;
			ink.strokeStyle = css;
			ink.stroke();
		} else {
			for (let j = 0; j < count; j += 3, q += 6) { ink.moveTo(P[q], P[q + 1]); ink.lineTo(P[q + 2], P[q + 3]); ink.lineTo(P[q + 4], P[q + 5]); ink.closePath(); }
			ink.fillStyle = css;
			ink.fill();
		}
	}
}

// ---- Input
const held = new Uint8Array(64), tapped = new Uint8Array(64), touches = new Map(), mouse = { dx: 0, dy: 0, x: 0.5, y: 0.5, used: false };
let keyCount = 43;
const wants = () => frame && fresh().u32[(frame >> 2) + 44];
function hold(k, on) { if (k === undefined || k < 0) return; held[k] = on ? 1 : 0; if (on) tapped[k] = 1; }
addEventListener('keydown', e => { if (KEYS[e.code] === undefined || e.metaKey || e.ctrlKey) return; if (e.code !== 'Tab' || wants()) e.preventDefault(); if (!e.repeat) hold(KEYS[e.code], true); wake(); });
addEventListener('keyup', e => hold(KEYS[e.code], false));
addEventListener('blur', () => { held.fill(0); touches.clear(); if (core && frame) core.sg_suspend(); });
document.addEventListener('visibilitychange', () => { if (document.hidden && core && frame) core.sg_suspend(); });
hud.addEventListener('contextmenu', e => e.preventDefault());
hud.addEventListener('pointerdown', e => {
	e.preventDefault(); hud.focus();
	if (e.pointerType === 'touch') touches.set(e.pointerId, [e.clientX / innerWidth, e.clientY / innerHeight]);
	else { hold(MOUSE[e.button], true); mouse.used = true; mouse.x = e.clientX / innerWidth; mouse.y = e.clientY / innerHeight; grab(); }
	wake();
});
hud.addEventListener('pointermove', e => {
	if (e.pointerType === 'touch') { if (touches.has(e.pointerId)) touches.set(e.pointerId, [e.clientX / innerWidth, e.clientY / innerHeight]); return; }
	mouse.used = true;
	if (Math.abs(e.movementX) < 250 && Math.abs(e.movementY) < 250) { mouse.dx += e.movementX; mouse.dy += e.movementY; } // browsers now and then report a wild jump
	if (document.pointerLockElement !== hud) { mouse.x = e.clientX / innerWidth; mouse.y = e.clientY / innerHeight; }
});
for (const n of ['pointerup', 'pointercancel']) addEventListener(n, e => { if (e.pointerType === 'touch') touches.delete(e.pointerId); else hold(MOUSE[e.button], false); wake(); });
document.addEventListener('pointerlockchange', () => { if (document.pointerLockElement !== hud && wants()) core.sg_suspend(); });
let steering = false;
function grab() { // hides the pointer while it steers; without permission the game still follows plain movement
	if (!wants() || !mouse.used || document.pointerLockElement === hud || !hud.requestPointerLock) return;
	try { hud.requestPointerLock()?.catch?.(() => {}); } catch { /* not allowed here */ }
}
function lock() {
	const on = !!wants();
	if (on && !steering && navigator.userActivation?.isActive) grab(); // the click that started the sortie still counts
	if (!on && document.pointerLockElement === hud) document.exitPointerLock();
	steering = on;
	hud.style.cursor = on ? 'none' : 'default';
}
function sendInput() {
	const a = fresh().f32, at = core.sg_inputs() >> 2;
	for (let i = 0; i < keyCount; ++i) a[at + i] = held[i] | tapped[i];
	tapped.fill(0);
	const x = at + keyCount, pad = [...(navigator.getGamepads?.() || [])].find(p => p && p.connected && p.mapping === 'standard');
	a.fill(0, x, x + 6);
	if (pad) {
		a[x] = pad.axes[0]; a[x + 1] = -pad.axes[1]; a[x + 2] = pad.axes[2]; a[x + 3] = -pad.axes[3]; a[x + 4] = pad.buttons[6].value; a[x + 5] = pad.buttons[7].value;
		PAD.forEach((k, i) => { if (k >= 0 && pad.buttons[i]?.pressed) a[at + k] = 1; });
	}
	a[x + 6] = mouse.dx; a[x + 7] = mouse.dy; a[x + 8] = mouse.x; a[x + 9] = mouse.y; mouse.dx = mouse.dy = 0;
	let i = 0;
	for (const [id, p] of touches) { if (i >= 10) break; a[x + 11 + i * 3] = id % 100000; a[x + 12 + i * 3] = p[0]; a[x + 13 + i * 3] = p[1]; ++i; }
	a[x + 10] = i;
}

// ---- Sound: short buffers scheduled back to back
let audio = null, playhead = 0, ahead = 0.1; // seconds of sound kept in stock
function openAudio() { try { audio = new (window.AudioContext || window.webkitAudioContext)({ latencyHint: 'interactive' }); core.sg_audio_prepare(audio.sampleRate); } catch { audio = null; } }
function wake() { if (audio && audio.state !== 'running') audio.resume().catch(() => {}); }
function pump() {
	if (!audio || audio.state !== 'running') return;
	if (playhead < audio.currentTime + 0.01) { // ran dry: a slow machine needs a larger stock
		if (playhead > 0) ahead = Math.min(ahead + 0.08, 0.45);
		playhead = audio.currentTime + 0.04;
	}
	ahead = Math.max(0.1, ahead - 0.00005);
	for (let i = 0; playhead < audio.currentTime + ahead && i < 24; ++i) {
		const n = 1024, at = core.sg_audio(n) >> 2, src = fresh().f32, b = audio.createBuffer(2, n, audio.sampleRate), l = b.getChannelData(0), r = b.getChannelData(1);
		for (let k = 0; k < n; ++k) { l[k] = src[at + k * 2]; r[k] = src[at + k * 2 + 1]; }
		const node = audio.createBufferSource();
		node.buffer = b;
		node.connect(audio.destination);
		node.start(playhead);
		playhead += n / audio.sampleRate;
	}
}

// ---- Main loop
function step(dt) {
	sendInput();
	settings();
	if (!lost) resize();
	frame = core.sg_frame(dt, hud.width / hud.height, innerHeight);
	const at = frame >> 2, wanted = fresh().u32[at + 42];
	if (wanted !== serial && !lost) { serial = wanted; buildScene(); }
	const u = fresh().u32; // only now: building a scene can grow the memory, which empties older views
	build.hidden = u[at + 47] !== 0; // the date of this version, on the title screen only
	if (u[at + 43]) try { localStorage.setItem(SAVE, words(core.sg_save_buffer())); } catch { /* private window: progress lasts until the page closes */ }
	if (u[at + 40] && !lost) draw();
	drawInk();
	tools.hidden = !(u[at + 47] === 0 || (u[at + 47] === 5 && !u[at + 44])); // title and pause only
	lock();
	pump();
}
function loop(now) {
	const dt = Math.min((now - clock) / 1000, 0.1);
	clock = now;
	if (!SG.manual) {
		step(dt);
		// Draw less on slow machines, more again when there is room.
		slowFrames += dt > 0.024 ? 1 : (dt < 0.0175 ? -0.25 : 0);
		if (slowFrames > 40 && rung < LADDER.length - 1) { ++rung; slowFrames = 0; ++fell; }
		if (slowFrames < -240 * (1 + fell) && rung > 0) { --rung; slowFrames = 0; } // each step down makes the next try upwards rarer
		slowFrames = Math.max(-2400, Math.min(slowFrames, 60));
	}
	requestAnimationFrame(loop);
}
// For automated runs: advance the game without drawing.
function fast(dt) { sendInput(); frame = core.sg_frame(dt, hud.width / hud.height, innerHeight); }
const SG = window.SG = { manual: false, step, fast, get core() { return core; }, get frame() { return frame; } };
async function boot(old) {
	if (!gl) throw new Error('This browser has no WebGL 2.');
	const bytes = Uint8Array.from(atob(WASM), c => c.charCodeAt(0)), zero = () => 0;
	const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: { fd_close: zero, fd_seek: zero, fd_write: zero } });
	core = instance.exports;
	core._initialize();
	keyCount = core.sg_key_count();
	let saved = old.save || '';
	try { saved = saved || localStorage.getItem(SAVE) || ''; } catch { /* no storage */ }
	new TextEncoder().encodeInto(saved.slice(0, 500), fresh().u8.subarray(core.sg_save_buffer()));
	core.sg_start();
	if (old.flight?.[0] >= 0) { core.sg_resume(...old.flight); core.sg_suspend(); }
	await Promise.all(FONTS.map(f => document.fonts.load(f.replace('{}', 32), 'Salt').catch(() => {})));
	setup();
	openAudio();
	note.remove();
	SG.ready = true;
	clock = performance.now();
	requestAnimationFrame(loop);
}
// When the page is updated under a player, the campaign and the sortie carry on from the last checkpoint.
const hot = window.claude?.hot, start = old => boot(old || {}).catch(e => { note.textContent = 'The game could not start here. ' + e.message.split('\n')[0]; console.error(e); });
hot?.snapshot(() => { if (!SG.ready) return {}; const at = core.sg_flight() >> 2; return { save: words(core.sg_save()), flight: [...fresh().u32.subarray(at, at + 3)].map(v => v | 0) }; });
if (hot?.ready) hot.ready(start); else start(hot?.data);
full.addEventListener('click', () => { const d = document.documentElement; if (document.fullscreenElement) document.exitFullscreen(); else d.requestFullscreen?.().catch(() => {}); hud.focus(); });
