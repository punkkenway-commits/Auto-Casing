// GLSL for the browser preview. Axes in the shaders are the game's own: X forward, Y right, Z up.
const COMMON = `#version 300 es
precision highp float; precision highp int; precision highp sampler2D;
uniform vec3 uEye, uRight, uUp, uFwd, uSunDir, uSun, uZenith, uHorizon, uFog, uWater;
uniform vec4 uProj;            // x scale, y scale, z scale, z offset
uniform float uSunPower, uHaze, uNight, uTime, uFlash, uStorm, uCover, uTop, uBase, uOutdoors;
uniform vec4 uLightA[4], uLightB[4]; // position and radius, colour and power
uniform sampler2D uNoise;
vec4 project(vec3 r) { return vec4(dot(r, uRight) * uProj.x, dot(r, uUp) * uProj.y, dot(r, uFwd) * uProj.z + uProj.w, dot(r, uFwd)); }
vec3 sky(vec3 d) {
	float h = max(d.z, 0.0);
	vec3 c = mix(uHorizon, uZenith, 1.0 - exp(-h * 3.6));
	c = mix(uFog, c, smoothstep(-0.03, 0.12, d.z));
	float s = max(dot(d, uSunDir), 0.0);
	c += uSun * uSunPower * (pow(s, 5.0) * 0.16 + pow(s, 48.0) * 0.30) * (1.0 - 0.8 * uStorm);
	return c + vec3(0.55, 0.65, 0.85) * uFlash * (0.35 + 0.65 * h);
}
vec3 haze(vec3 c, vec3 rel) {
	float d = length(rel), f = 1.0 - exp(-d / uHaze);
	vec3 dir = rel / max(d, 0.001);
	return mix(c, uOutdoors > 0.5 ? sky(normalize(vec3(dir.xy, max(dir.z, 0.0) * 0.3 + 0.004))) : uFog, f);
}
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
`;

const SURFACE_VS = instanced => COMMON + `
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec4 aCol; layout(location=3) in vec4 aMat;
${instanced ? `layout(location=4) in vec3 iPos; layout(location=5) in vec4 iRot; layout(location=6) in vec3 iScale; layout(location=7) in vec2 iGlow;
vec3 turn(vec4 q, vec3 v) { vec3 t = 2.0 * cross(q.xyz, v); return v + q.w * t + cross(q.xyz, t); }` : 'uniform vec3 uOffset;'}
out vec3 vRel, vLocal, vN, vLN; out vec4 vCol, vMat; out vec2 vGlow;
void main() {
	${instanced ? 'vRel = iPos + turn(iRot, aPos * iScale); vN = turn(iRot, aNrm); vGlow = iGlow;' : 'vRel = aPos + uOffset; vN = aNrm; vGlow = vec2(1.0, 0.0);'}
	vLocal = aPos; vLN = aNrm; vCol = aCol; vMat = aMat;
	gl_Position = project(vRel);
}`;

const SURFACE_FS = COMMON + `
in vec3 vRel, vLocal, vN, vLN; in vec4 vCol, vMat; in vec2 vGlow; out vec4 o;
uniform sampler2D uShadow; uniform vec3 uShadowC, uShadowX, uShadowY; uniform vec4 uShadowZ; // centre and axes of the sun's view, half depth
float shade(vec3 rel, vec3 n) {
	vec3 q = rel + n * 0.12 - uShadowC;
	vec3 s = vec3(dot(q, uShadowX), dot(q, uShadowY), dot(q, uShadowZ.xyz) * uShadowZ.w);
	if (max(abs(s.x), abs(s.y)) > 0.97 || abs(s.z) > 0.97) return 1.0;
	float lit = 0.0;
	for (int i = 0; i < 9; ++i) {
		vec2 k = vec2(float(i % 3) - 1.0, float(i / 3) - 1.0) / 2048.0 * 1.3;
		lit += texture(uShadow, s.xy * 0.5 + 0.5 + k).r > 0.5 - 0.5 * s.z - 0.0006 ? 1.0 : 0.0;
	}
	return mix(1.0, lit / 9.0, 1.0 - smoothstep(0.80, 0.97, max(abs(s.x), abs(s.y))));
}
void main() {
	vec3 base = vCol.rgb * vCol.rgb, n = normalize(vN), rel = vRel, V = -normalize(rel);
	float metal = vMat.x, rough = max(vMat.y, 0.06), glow = vMat.z * 8.0, dist = length(rel);
	int kind = int(vMat.w * 255.0 + 0.5);
	vec3 emit = base * glow * vGlow.x;
	vec3 world = rel + uEye; float brine = 0.0;
	if (kind == 3 || kind == 4) {
		float cliff = kind == 3 ? smoothstep(0.82, 0.60, n.z) : 0.0, run = (world.x - world.y) * 0.7;
		vec2 wall = vec2(run, world.z);
		vec4 a = mix(texture(uNoise, world.xy / 61.0), texture(uNoise, wall / 61.0), cliff), b = texture(uNoise, world.xy / 730.0), c = mix(texture(uNoise, world.xy / 11.0), texture(uNoise, wall / 11.0), cliff);
		float k = 1.0 - smoothstep(300.0, 5000.0, dist);
		if (kind == 3) {
			// Bedding planes bend gently; warm rock shows them, snow and grass hardly.
			float warm = clamp((base.r - base.b) * 4.0, 0.12, 1.0);
			float bed = world.z + (texture(uNoise, world.xy / 3100.0).g - 0.5) * 160.0 + (b.r - 0.5) * 22.0;
			float strata = texture(uNoise, vec2(0.31, bed / 420.0)).r * 0.6 + texture(uNoise, vec2(0.77 + run / 90000.0, bed / 130.0)).r * 0.4;
			float gully = texture(uNoise, vec2(run / 260.0, world.z / 2600.0)).g;
			base *= mix(1.0, 0.70 + 0.60 * a.r, 0.65 * k) * (0.74 + 0.52 * b.g) * mix(1.0, 0.78 + 0.44 * c.r, 1.0 - smoothstep(60.0, 700.0, dist));
			base *= mix(1.0, (0.72 + 0.56 * strata) * (0.88 + 0.24 * gully), cliff * warm);
			// Bumps follow the surface: along the ground, or along and up a wall.
			vec2 da = vec2(0.006, 0.0);
			float bx = a.r - mix(texture(uNoise, world.xy / 61.0 + da).r, texture(uNoise, wall / 61.0 + da).r, cliff), by = a.r - mix(texture(uNoise, world.xy / 61.0 + da.yx).r, texture(uNoise, wall / 61.0 + da.yx).r, cliff);
			vec3 along = normalize(mix(vec3(1.0, 0.0, 0.0), vec3(0.7, -0.7, 0.0), cliff)), across = mix(vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, 1.0), cliff);
			n = normalize(n + (along * bx + across * by) * 3.6 * k);
		} else {
			float cells = abs(texture(uNoise, world.xy / 240.0).b - 0.5) * 2.0, ridge = 1.0 - smoothstep(0.02, 0.11, cells);
			float big = texture(uNoise, world.yx / 5300.0).g, wet = smoothstep(0.38, 0.60, big + (b.r - 0.5) * 0.35) * (1.0 - 0.8 * ridge * k);
			base *= (0.50 + 0.16 * b.g) * (1.0 + 0.35 * ridge * k) * mix(1.0, 0.36, wet);
			rough = mix(0.62, 0.10, wet);
			brine = wet;
			n = normalize(n + vec3(a.r - 0.5, c.r - 0.5, 0.0) * 0.010 * k * (1.0 - 0.7 * wet));
		}
	} else if (kind == 1) {
		vec3 q = abs(fract(vLocal * vec3(0.62, 0.9, 0.9)) - 0.5), w = fwidth(vLocal) * 1.2 + 0.012;
		float seam = min(smoothstep(0.0, w.x, 0.5 - q.x), 1.0);
		float near_ = 1.0 - smoothstep(20.0, 130.0, dist / max(1.0, uProj.y * 0.6));
		base *= mix(1.0, 0.72 + 0.28 * seam, near_ * 0.8) * (0.93 + 0.14 * texture(uNoise, vLocal.xy * 0.13 + vLocal.z * 0.1).g);
		rough = clamp(rough + (texture(uNoise, vLocal.xz * 0.21).r - 0.5) * 0.18, 0.08, 1.0);
	} else if (kind == 2) {
		vec2 u = abs(vLN.x) > abs(vLN.y) ? vLocal.yz : vLocal.xz;
		if (abs(vLN.z) < 0.5) {
			vec2 cell = u / vec2(3.4, 3.8), f = fract(cell);
			float win = step(0.22, f.x) * step(f.x, 0.80) * step(0.28, f.y) * step(f.y, 0.78), on = step(0.52, hash(floor(cell) + floor(vCol.rg * 90.0)));
			float far_ = smoothstep(900.0, 3500.0, dist);
			win = mix(win, 0.30, far_); on = mix(on, 0.45, far_);
			base = mix(base, vec3(0.03, 0.05, 0.06), win * 0.8);
			rough = mix(rough, 0.12, win);
			emit += vec3(1.0, 0.66, 0.30) * win * on * (0.05 + 1.5 * uNight);
		}
	}
	vec3 L = uSunDir, H = normalize(L + V), F0 = mix(vec3(0.04 + 0.34 * brine), base, metal), R = reflect(-V, n);
	float nl = max(dot(n, L), 0.0), nv = max(dot(n, V), 0.02), nh = max(dot(n, H), 0.0), a2 = pow(rough, 4.0);
	float lit = nl > 0.0 ? shade(rel, n) : 0.0;
	lit *= 1.0 - 0.72 * smoothstep(0.55, 1.0, uCover) * uOutdoors * (uEye.z < uBase ? 1.0 : 0.0); // under an overcast sky
	vec3 sun = uSun * uSunPower * 2.7 * lit;
	float d = a2 / (3.1416 * pow(nh * nh * (a2 - 1.0) + 1.0, 2.0)), g = 0.25 / mix(nl * nv, 1.0, 0.35 + 0.65 * rough);
	vec3 F = F0 + (1.0 - F0) * pow(1.0 - max(dot(H, V), 0.0), 5.0), Fa = F0 + (max(vec3(1.0 - rough), F0) - F0) * pow(1.0 - nv, 5.0);
	vec3 up = mix(uZenith, uHorizon, 0.45), down = uFog * 0.32;
	vec3 amb = mix(down, up, n.z * 0.5 + 0.5) * 1.05 + vec3(0.35, 0.42, 0.55) * uFlash;
	vec3 env = R.z > 0.0 ? sky(R) : mix(uFog * 0.5, sky(vec3(R.xy, 0.0)), exp(R.z * 6.0));
	env = mix(env, amb, rough * rough);
	vec3 c = base * (1.0 - metal) * (sun * nl * (1.0 - F) * 0.95 + amb) + sun * nl * min(d * g, 60.0) * F + env * Fa;
	for (int i = 0; i < 4; ++i) {
		vec3 q = uLightA[i].xyz - rel;
		float r2 = dot(q, q), fall = 1.0 / (1.0 + 9.0 * r2 / (uLightA[i].w * uLightA[i].w));
		c += (base + metal * 0.2) * uLightB[i].rgb * uLightB[i].w * fall * (0.3 + 0.7 * max(dot(n, normalize(q)), 0.0)) * 1.6;
	}
	c += emit;
	c = mix(c, vec3(2.4, 1.5, 0.8), vGlow.y * 0.65);
	o = vec4(haze(c, rel), 1.0);
}`;

const FLAME_FS = COMMON + `
in vec3 vRel, vLocal, vN, vLN; in vec4 vCol, vMat; in vec2 vGlow; out vec4 o;
void main() {
	float n = texture(uNoise, vec2(vLocal.x * 0.7 + uTime * 3.0, vLocal.y + vLocal.z)).r;
	vec3 V = normalize(-vRel); float rim = pow(abs(dot(normalize(vN), V)), 0.8), f = exp(-length(vRel) / uHaze);
	o = vec4(vCol.rgb * vCol.rgb * vMat.z * 8.0 * vCol.a * vGlow.x * rim * (0.75 + 0.5 * n) * f, 0.0);
}`;

const WATER_FS = COMMON + `
in vec3 vRel, vLocal, vN, vLN; in vec4 vCol, vMat; in vec2 vGlow; out vec4 o;
// Slopes of one wave layer. Each layer is turned by a different angle, so the tiles never line up.
vec2 wave(vec2 p, float size, float turn, vec2 drift) { float c = cos(turn), s = sin(turn); mat2 m = mat2(c, s, -s, c); return m * (texture(uNoise, m * p / size + drift * uTime / size).rg - 0.5); }
void main() {
	vec3 rel = vRel, V = -normalize(rel); vec2 p = rel.xy + uEye.xy; float dist = length(rel);
	float k0 = exp(-dist / 520.0), k1 = 1.0 / (1.0 + dist / 1900.0), k2 = exp(-dist / 2600.0), chop = 0.55 + 1.2 * uStorm;
	// Pairs of unequal sizes: their sum repeats only after many kilometres.
	vec2 a = (wave(p, 37.0, 0.4, vec2(1.0, 0.7)) + wave(p, 58.7, 2.2, vec2(-0.6, 1.1))) * 0.7, b = (wave(p, 131.0, 1.7, vec2(-1.7, 1.2)) + wave(p, 211.3, 3.6, vec2(1.3, 1.9))) * 0.7, c = wave(p, 577.0, 2.9, vec2(2.0, -1.0)), g = wave(p, 6100.0, 5.1, vec2(3.0, 2.0)), e = wave(p, 9700.0, 0.9, vec2(-2.0, 3.0));
	vec3 n = normalize(vec3((a * 0.46 * k0 + b * 0.42 * exp(-dist / 1500.0) + c * 0.20 * k2) * chop, 1.0));
	vec3 R = reflect(-V, n); R.z = abs(R.z) + 0.004;
	float F = 0.02 + 0.98 * pow(1.0 - max(dot(n, V), 0.0), 5.0), patch_ = clamp(0.5 + (g.x + e.y) * 1.6, 0.0, 1.0); // wind lanes
	float day = 0.12 + 0.88 * min(uSunPower, 1.0);
	vec3 deep = uWater * (0.75 + 0.55 * patch_) * (0.35 + 0.9 * uSunPower);
	vec3 col = mix(deep, sky(normalize(R)), clamp(F * mix(0.72, 0.95, patch_), 0.0, 1.0));
	float s = max(dot(normalize(R), uSunDir), 0.0), wide = 1.0 - k1;
	col += uSun * uSunPower * (pow(s, mix(700.0, 160.0, wide)) * mix(9.0, 1.6, wide) + pow(s, 40.0) * 0.22) * (0.6 + 0.8 * patch_) * (1.0 - 0.85 * smoothstep(0.7, 1.0, uCover));
	float crest = smoothstep(0.80 - 0.20 * uStorm, 1.0, texture(uNoise, p / 53.0 + a * 0.3).r) * smoothstep(0.35, 0.8, patch_ + 0.4 * uStorm) * k1;
	col += (uHorizon * 0.5 + uSun * uSunPower * 0.5) * crest * (0.45 + 0.6 * uStorm) * day;
	for (int i = 0; i < 4; ++i) { // fires and searchlights shine on the water
		vec3 q = uLightA[i].xyz - rel; float r2 = dot(q, q);
		col += uLightB[i].rgb * uLightB[i].w * pow(max(dot(normalize(R), normalize(q)), 0.0), 24.0) / (1.0 + 6.0 * r2 / (uLightA[i].w * uLightA[i].w)) * 0.6;
	}
	o = vec4(haze(col, rel), 1.0);
}`;

const FULL_VS = `#version 300 es
out vec2 vUv; void main() { vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0); vUv = p * 0.5 + 0.5; gl_Position = vec4(p, 1.0, 1.0); }`;

const SKY_FS = COMMON + `
in vec2 vUv; out vec4 o;
void main() {
	vec2 q = vUv * 2.0 - 1.0;
	vec3 d = normalize(uFwd + uRight * q.x / uProj.x + uUp * q.y / uProj.y), c = sky(d);
	if (uOutdoors < 0.5) { o = vec4(uFog, 1.0); return; }
	float clear_ = 1.0 - smoothstep(0.88, 1.0, uCover) * (uEye.z < uTop ? 1.0 : 0.0);
	float s = dot(d, uSunDir);
	c += uSun * (smoothstep(0.99990, 0.99996, s) * 30.0 + smoothstep(0.9990, 1.0, s) * 0.8) * clear_ * uSunPower;
	if (uNight > 0.01 && d.z > 0.0) { // stars
		vec3 g = d * 190.0, cell = floor(g); float h = fract(sin(dot(cell, vec3(12.99, 78.23, 37.72))) * 43758.55);
		c += vec3(0.85, 0.92, 1.0) * step(0.9965, h) * smoothstep(0.55, 0.0, length(fract(g) - 0.5)) * uNight * smoothstep(0.02, 0.3, d.z) * clear_ * 1.6;
	}
	if (d.z > 0.015) { // high ice cloud
		vec2 p = d.xy / (d.z + 0.10);
		float a = texture(uNoise, p * vec2(0.045, 0.16) + uTime * 0.0006).g * 0.7 + texture(uNoise, p * vec2(0.13, 0.31)).r * 0.4;
		c = mix(c, mix(uHorizon, uSun, 0.5) * (0.35 + 0.8 * uSunPower), smoothstep(0.52, 0.95, a) * 0.42 * smoothstep(0.015, 0.22, d.z) * (1.0 - uStorm));
	}
	o = vec4(c, 1.0);
}`;

// A solid layer of cloud: seen from above, below, or as a wall when the camera is inside.
const DECK_VS = COMMON + `
layout(location=0) in vec2 aPolar; out vec3 vRel; out float vH; uniform float uLevel, uSwell;
void main() {
	vec2 p = vec2(cos(aPolar.x), sin(aPolar.x)) * aPolar.y; vec2 w = p + uEye.xy;
	float h = textureLod(uNoise, w / 9100.0 + uTime * 0.0004, 0.0).g * 0.65 + textureLod(uNoise, w / 2600.0, 0.0).r * 0.35;
	vH = h; vRel = vec3(p, uLevel + (h - 0.5) * uSwell - uEye.z); gl_Position = project(vRel);
}`;
const DECK_FS = COMMON + `
in vec3 vRel; in float vH; out vec4 o; uniform float uSwell, uBelow; uniform sampler2D uDepth; uniform vec2 uPixel;
float height(vec2 w) { float b = 1.0 - abs(texture(uNoise, w.yx / 1330.0).g * 2.0 - 1.0); return texture(uNoise, w / 9100.0 + uTime * 0.0004).g * 0.65 + texture(uNoise, w / 2600.0).r * 0.35 + (b * b - 0.4) * 0.13 + (texture(uNoise, w / 470.0).r - 0.5) * 0.09; }
void main() {
	vec2 w = vRel.xy + uEye.xy; float dist = length(vRel), e = 60.0 + dist * 0.01;
	float h = height(w), dx = height(w + vec2(e, 0.0)) - h, dy = height(w + vec2(0.0, e)) - h;
	vec3 n = normalize(vec3(-vec2(dx, dy) * uSwell / e, 1.0));
	vec3 c;
	if (uBelow > 0.5) {
		float k = smoothstep(0.30, 0.75, h);
		c = mix(uZenith * 0.75, uHorizon * 0.95, k) * (0.65 + 0.45 * uSunPower) + uSun * uSunPower * 0.08 + vec3(0.6, 0.7, 0.95) * uFlash * (0.4 + 0.9 * texture(uNoise, w / 5200.0 + 0.3).b);
	} else {
		float l = clamp(dot(n, uSunDir) * 0.95 + 0.22, 0.0, 1.0), open_ = smoothstep(0.18, 0.72, h); // hollows stay blue
		c = mix(uZenith, uHorizon, 0.40 + 0.3 * open_) * (0.40 + 0.30 * open_) + uSun * uSunPower * l * mix(0.44, 0.76, open_);
	}
	float z = texelFetch(uDepth, ivec2(gl_FragCoord.xy), 0).r * 2.0 - 1.0;
	float scene = uProj.w / (z - uProj.z), here = dot(vRel, uFwd);
	float a = clamp((scene - here) / (90.0 + here * 0.02), 0.0, 1.0) * smoothstep(20.0, 260.0, dist) * smoothstep(0.0, 0.12, h - (1.0 - uCover) * 1.4);
	o = vec4(haze(c, vRel) * a, a);
}`;

const FX_VS = COMMON + `
layout(location=0) in vec3 aP; layout(location=1) in vec2 aUv; layout(location=2) in vec4 aC; layout(location=3) in vec2 aS;
out vec3 vRel; out vec2 vUv; out vec4 vC; out vec2 vS;
void main() { vRel = aP; vUv = aUv; vC = aC; vS = aS; gl_Position = project(aP); }`;
const FX_FS = COMMON + `
in vec3 vRel; in vec2 vUv; in vec4 vC; in vec2 vS; out vec4 o; uniform sampler2D uDepth;
void main() {
	int kind = int(vS.x + 0.001); float seed = fract(vS.x), r = length(vUv), a = 0.0; vec3 c = vC.rgb;
	if (kind == 0) { float n = texture(uNoise, vUv * 0.16 + seed * 9.7).r * 0.7 + texture(uNoise, vUv * 0.42 + seed * 5.1).g * 0.4; a = smoothstep(1.0, 0.30, r + (n - 0.55) * 1.0) * (1.0 - smoothstep(0.86, 1.0, r)); c *= 0.75 + 0.5 * n; }
	else if (kind == 1) a = exp(-r * r * 5.0) * (1.0 - smoothstep(0.75, 1.0, r));
	else if (kind == 2) a = exp(-pow((r - 0.84) * 13.0, 2.0));
	else if (kind == 3) { a = 1.0 - vUv.y * vUv.y; a *= a; }
	else if (kind == 4) { a = 1.0 - vUv.y * vUv.y; a *= a * smoothstep(-1.0, 0.6, vUv.x) * (1.0 - smoothstep(0.9, 1.0, vUv.x)); }
	else if (kind == 5) {
		float n = texture(uNoise, vUv * vec2(0.17, 0.12) + seed * 7.3).g * 0.62 + texture(uNoise, vUv * vec2(0.43, 0.33) + seed * 3.9).r * 0.42;
		a = smoothstep(0.98, 0.32, r + (n - 0.55) * 1.25) * (1.0 - smoothstep(0.82, 1.0, r)); a = a * a * (3.0 - 2.0 * a);
		c *= 0.80 + 0.30 * clamp(vUv.y + (n - 0.5) * 1.6, -1.0, 1.0);
	} else { float u = vUv.x * 0.5 + 0.5, w = mix(0.05, 1.0, u); a = pow(max(1.0 - abs(vUv.y) / w, 0.0), 1.5) * pow(1.0 - u, 1.4); }
	float z = texelFetch(uDepth, ivec2(gl_FragCoord.xy), 0).r * 2.0 - 1.0, scene = uProj.w / (z - uProj.z), here = dot(vRel, uFwd), soft = kind == 5 ? 220.0 : (kind == 0 ? 5.0 : 0.2);
	a *= clamp((scene - here) / soft, 0.0, 1.0) * clamp((here - 0.6) / 1.5, 0.0, 1.0) * vC.a;
	float f = 1.0 - exp(-length(vRel) / uHaze);
	if (kind != 5) c = mix(c, uFog * (1.0 - vS.y), f * (1.0 - 0.6 * vS.y));
	o = vec4(c * a, a * (1.0 - vS.y));
}`;

const SHADOW_VS = `#version 300 es
precision highp float;
layout(location=0) in vec3 aPos; layout(location=4) in vec3 iPos; layout(location=5) in vec4 iRot; layout(location=6) in vec3 iScale;
uniform vec3 uShadowC, uShadowX, uShadowY; uniform vec4 uShadowZ;
vec3 turn(vec4 q, vec3 v) { vec3 t = 2.0 * cross(q.xyz, v); return v + q.w * t + cross(q.xyz, t); }
void main() { vec3 p = iPos + turn(iRot, aPos * iScale) - uShadowC; gl_Position = vec4(dot(p, uShadowX), dot(p, uShadowY), -dot(p, uShadowZ.xyz) * uShadowZ.w, 1.0); }`;
const SHADOW_FS = `#version 300 es
precision mediump float; void main() {}`;

const BLUR_FS = `#version 300 es
precision highp float; in vec2 vUv; out vec4 o; uniform sampler2D uSrc; uniform vec2 uStep; uniform float uFirst;
void main() {
	vec3 c = vec3(0.0);
	if (uFirst > 0.5) { for (int i = 0; i < 4; ++i) { vec3 s = texture(uSrc, vUv + uStep * vec2(i % 2 == 0 ? -1.0 : 1.0, i < 2 ? -1.0 : 1.0)).rgb; s = min(s, vec3(24.0)); float l = max(s.r, max(s.g, s.b)); c += s * smoothstep(1.2, 3.2, l) * 0.25; } }
	else { float w[4] = float[4](0.30, 0.225, 0.095, 0.03); c = texture(uSrc, vUv).rgb * w[0]; for (int i = 1; i < 4; ++i) c += (texture(uSrc, vUv + uStep * float(i) * 1.4).rgb + texture(uSrc, vUv - uStep * float(i) * 1.4).rgb) * w[i]; }
	o = vec4(c, 1.0);
}`;
const FINAL_FS = `#version 300 es
precision highp float; in vec2 vUv; out vec4 o; uniform sampler2D uSrc, uB0, uB1, uB2; uniform float uExposure, uTime, uHeat;
vec3 film(vec3 x) { x *= 0.72; return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
	vec2 uv = vUv; uv.x += sin(uv.y * 190.0 + uTime * 5.0) * sin(uv.y * 71.0 - uTime * 3.1) * 0.0009 * uHeat * smoothstep(0.62, 0.40, abs(uv.y - 0.42) * 2.0);
	vec3 c = texture(uSrc, uv).rgb + texture(uB0, uv).rgb * 0.16 + texture(uB1, uv).rgb * 0.20 + texture(uB2, uv).rgb * 0.24;
	c *= uExposure;
	float peak = max(max(c.r, c.g), max(c.b, 0.0001));
	c = mix(film(c), c / peak * film(vec3(peak)), 0.38);
	c = mix(vec3(dot(c, vec3(0.30, 0.59, 0.11))), c, 1.10);
	vec2 q = vUv - 0.5; c *= 1.0 - dot(q, q) * 0.52;
	c = pow(c, vec3(1.0 / 2.2)) + (fract(sin(dot(gl_FragCoord.xy + uTime, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) * 0.012;
	o = vec4(c, 1.0);
}`;
