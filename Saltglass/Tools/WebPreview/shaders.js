// GLSL for the browser preview. Axes in the shaders are the game's own: X forward, Y right, Z up.
const COMMON = `#version 300 es
precision highp float; precision highp int; precision highp sampler2D;
uniform vec3 uEye, uRight, uUp, uFwd, uSunDir, uSun, uZenith, uHorizon, uFog, uWater;
uniform vec4 uProj;            // x scale, y scale, z scale, z offset
uniform float uSunPower, uHaze, uNight, uTime, uFlash, uStorm, uCover, uTop, uBase, uOutdoors;
uniform vec4 uLightA[4], uLightB[4]; // position and radius, colour and power
uniform sampler2D uNoise;
vec4 project(vec3 r) { return vec4(dot(r, uRight) * uProj.x, dot(r, uUp) * uProj.y, dot(r, uFwd) * uProj.z + uProj.w, dot(r, uFwd)); }
uniform sampler2D uSky; uniform vec3 uSH[9];
// The table of the sky (SgAtmosphere.h): real scattering of sunlight in air, once per roughness.
vec3 skyAt(vec3 d, float slice) {
	float f = length(d.xy) * max(length(uSunDir.xy), 1e-4), c = f > 1e-5 ? clamp(dot(d.xy, uSunDir.xy) / f, -1.0, 1.0) : 0.0;
	float v = clamp(0.5 + 0.5 * sign(d.z) * sqrt(abs(d.z)), 0.5 / 64.0, 63.5 / 64.0);
	return textureLod(uSky, vec2(sqrt(0.5 - 0.5 * c), (slice + v) / 6.0), 0.0).rgb;
}
vec3 sky(vec3 d) { return skyAt(d, 0.0) + vec3(0.55, 0.65, 0.85) * uFlash * (0.35 + 0.65 * max(d.z, 0.0)); }
// Image-based lighting: the sky mirrored by a surface of some roughness, and gathered by a matt one.
vec3 mirrored(vec3 d, float rough) {
	float s = clamp(rough, 0.0, 1.0) * 5.0, k = min(floor(s), 4.0);
	return mix(skyAt(d, k), skyAt(d, k + 1.0), s - k) + vec3(0.30, 0.36, 0.48) * uFlash;
}
vec3 ambient(vec3 n) {
	return max(uSH[0] + uSH[1] * n.y + uSH[2] * n.z + uSH[3] * n.x + uSH[4] * (n.x * n.y) + uSH[5] * (n.y * n.z) + uSH[6] * (3.0 * n.z * n.z - 1.0) + uSH[7] * (n.x * n.z) + uSH[8] * (n.x * n.x - n.y * n.y), vec3(0.0)) + vec3(0.35, 0.42, 0.55) * uFlash;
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
out vec3 vRel, vLocal, vN, vLN; out vec4 vCol, vMat; out vec2 vGlow; flat out vec3 vEyeL; // the eye, as the model sees it
void main() {
	${instanced ? 'vRel = iPos + turn(iRot, aPos * iScale); vN = turn(iRot, aNrm); vGlow = iGlow; vEyeL = turn(vec4(-iRot.xyz, iRot.w), -iPos) / iScale;' : 'vRel = aPos + uOffset; vN = aNrm; vGlow = vec2(1.0, 0.0); vEyeL = -uOffset;'}
	vLocal = aPos; vLN = aNrm; vCol = aCol; vMat = aMat;
	gl_Position = project(vRel);
}`;

// Sunlight, shadows, the sky as a light source, and nearby fires.
const LIGHT = `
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
vec3 light(vec3 base, float metal, float rough, float shine, vec3 n, vec3 rel) {
	vec3 V = -normalize(rel), L = uSunDir, H = normalize(L + V), F0 = mix(vec3(shine), base, metal), R = reflect(-V, n);
	float nl = max(dot(n, L), 0.0), nv = max(dot(n, V), 0.02), nh = max(dot(n, H), 0.0), a2 = pow(rough, 4.0);
	float lit = nl > 0.0 ? shade(rel, n) : 0.0;
	lit *= 1.0 - 0.72 * smoothstep(0.55, 1.0, uCover) * uOutdoors * (uEye.z < uBase ? 1.0 : 0.0); // under an overcast sky
	vec3 sun = uSun * uSunPower * 2.7 * lit;
	float d = a2 / (3.1416 * pow(nh * nh * (a2 - 1.0) + 1.0, 2.0)), g = 0.25 / mix(nl * nv, 1.0, 0.35 + 0.65 * rough);
	vec3 F = F0 + (1.0 - F0) * pow(1.0 - max(dot(H, V), 0.0), 5.0);
	// Split sum: the filtered sky, times how much of it the surface returns (a fit by B. Karis).
	vec4 r = rough * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
	float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
	vec3 back = F0 * (-1.04 * a + r.z) + (1.04 * a + r.w);
	vec3 c = base * (1.0 - metal) * (sun * nl * (1.0 - F) * 0.95 + ambient(n) * (1.0 - back)) + sun * nl * min(d * g, 60.0) * F + mirrored(R, rough) * back;
	for (int i = 0; i < 4; ++i) {
		vec3 q = uLightA[i].xyz - rel;
		float r2 = dot(q, q), fall = 1.0 / (1.0 + 9.0 * r2 / (uLightA[i].w * uLightA[i].w));
		c += (base + metal * 0.2) * uLightB[i].rgb * uLightB[i].w * fall * (0.3 + 0.7 * max(dot(n, normalize(q)), 0.0)) * 1.6;
	}
	return c;
}`;

const SURFACE_FS = COMMON + LIGHT + `
in vec3 vRel, vLocal, vN, vLN; in vec4 vCol, vMat; in vec2 vGlow; flat in vec3 vEyeL; out vec4 o;
// Interior mapping: behind each pane lies a room that is not there. The line of sight is followed to the
// wall, floor or ceiling that it meets first. p: place on the pane, d: direction (right, up, inwards).
vec3 room(vec2 p, vec3 d, vec2 cell, float on) {
	vec3 size = vec3(3.4, 3.8, 4.6), t = (vec3(d.x > 0.0 ? size.x : 0.0, d.y > 0.0 ? size.y : 0.0, size.z) - vec3(p, 0.0)) / d;
	float s = hash(cell + 17.0), k = min(t.x, min(t.y, t.z));
	vec3 q = vec3(p, 0.0) + d * k, paint = mix(mix(vec3(0.62, 0.54, 0.42), vec3(0.40, 0.50, 0.52), hash(cell + 3.0)), vec3(0.66, 0.42, 0.32), step(0.8, s));
	vec3 c = k == t.z ? paint * (0.92 - 0.55 * step(abs(q.x - 0.8 - 1.6 * s), 0.45) * step(q.y, 2.2)) : (k == t.x ? paint * 0.72 : (d.y > 0.0 ? vec3(0.80) : vec3(0.24, 0.16, 0.10)));
	// Something stands in the room: a shelf, a table, a screen.
	float z = 1.2 + 2.4 * hash(cell + 9.0), h = z / d.z; vec3 f = vec3(p, 0.0) + d * h;
	if (h < k && f.y < 0.5 + 1.5 * hash(cell + 5.0) && abs(f.x - 0.6 - 2.2 * hash(cell + 7.0)) < 0.55) { c = paint * vec3(0.30, 0.26, 0.24); q = f; }
	vec3 lampAt = q - vec3(size.x * 0.5, size.y - 0.3, size.z * 0.5);
	vec3 glow = mix(vec3(1.0, 0.66, 0.30), vec3(0.75, 0.88, 1.0), step(0.78, hash(cell + 21.0)));
	float blind = step(size.y * (0.78 - 0.45 * hash(cell + 13.0) * step(0.55, hash(cell + 11.0))), p.y); // some blinds are half down
	vec3 day = (uHorizon * 0.10 + uSun * uSunPower * 0.05) * exp(-q.z * 0.45);
	c = c * (glow * on * (0.10 + 2.3 * uNight) * 1.5 / (1.0 + 0.55 * dot(lampAt, lampAt)) + day);
	return mix(c, vec3(0.70, 0.64, 0.52) * (day * 1.4 + glow * on * (0.02 + 0.45 * uNight)), blind);
}
void main() {
	vec3 base = vCol.rgb * vCol.rgb, n = normalize(vN), rel = vRel;
	float metal = vMat.x, rough = max(vMat.y, 0.06), glow = vMat.z * 8.0, dist = length(rel);
	int kind = int(vMat.w * 255.0 + 0.5);
	vec3 emit = base * glow * vGlow.x;
	if (kind == 1) {
		vec3 q = abs(fract(vLocal * vec3(0.62, 0.9, 0.9)) - 0.5), w = fwidth(vLocal) * 1.2 + 0.012;
		float seam = min(smoothstep(0.0, w.x, 0.5 - q.x), 1.0);
		float near_ = 1.0 - smoothstep(20.0, 130.0, dist / max(1.0, uProj.y * 0.6));
		base *= mix(1.0, 0.72 + 0.28 * seam, near_ * 0.8) * (0.93 + 0.14 * texture(uNoise, vLocal.xy * 0.13 + vLocal.z * 0.1).g);
		rough = clamp(rough + (texture(uNoise, vLocal.xz * 0.21).r - 0.5) * 0.18, 0.08, 1.0);
	} else if (kind == 2) {
		bool across = abs(vLN.x) > abs(vLN.y);
		vec2 u = across ? vLocal.yz : vLocal.xz;
		if (abs(vLN.z) < 0.5) {
			vec2 at = u / vec2(3.4, 3.8), cell = floor(at), f = fract(at);
			float win = step(0.22, f.x) * step(f.x, 0.80) * step(0.28, f.y) * step(f.y, 0.78), on = step(0.52, hash(cell + floor(vCol.rg * 90.0)));
			float far_ = smoothstep(900.0, 3500.0, dist);
			vec3 flat_ = vec3(1.0, 0.66, 0.30) * mix(on, 0.45, far_) * (0.05 + 1.5 * uNight), inside_ = flat_;
			if (win > 0.5 && dist < 1500.0) {
				vec3 d = normalize(vLocal - vEyeL), in_ = -normalize(vec3(vLN.xy, 0.0));
				vec3 way = vec3(across ? d.y : d.x, d.z, max(dot(d, in_), 0.02));
				inside_ = mix(room(f * vec2(3.4, 3.8), way + vec3(1e-4), cell + floor(vCol.rg * 90.0), on), flat_, smoothstep(500.0, 1500.0, dist));
			}
			win = mix(win, 0.30, far_);
			base = mix(base, vec3(0.03, 0.05, 0.06), win * 0.8);
			rough = mix(rough, 0.12, win);
			emit += inside_ * win;
		}
	}
	else if (kind == 3) { // painted aircraft skin
		// Panels follow the frames: seams across the body, others along it, moved from strip to strip.
		vec3 w = max(fwidth(vLocal), vec3(1e-4)), a = abs(vLN);
		vec2 u = a.y > max(a.x, a.z) ? vLocal.xz : vLocal.xy, wide = a.y > max(a.x, a.z) ? w.xz : w.xy;
		float across_ = u.y / 0.80 + 0.30 * sin(u.y * 2.3), strip = floor(across_), len = 1.3 + 2.2 * hash(vec2(strip, 8.0));
		float along_ = (u.x + 3.0 * hash(vec2(strip, 3.0))) / len; along_ += 0.13 * sin(along_ * 5.1);
		vec2 at = vec2(along_, across_), cell = floor(at), f = fract(at);
		vec2 gap = min(f, 1.0 - f) * vec2(len, 0.80), line = 1.0 - smoothstep(vec2(0.004), vec2(0.010) + wide * 1.1, gap);
		vec2 fine = clamp(0.012 / wide, 0.0, 1.0); // seams fade before they get thinner than a pixel
		float seam = max(line.x * fine.x, line.y * fine.y);
		// Fasteners beside the seams, only from very close
		float close_ = 1.0 - smoothstep(0.004, 0.012, max(wide.x, wide.y));
		if (close_ > 0.0) {
			vec2 row = abs(gap - 0.035), dot_ = abs(fract(u.yx / 0.055) - 0.5) * 0.055;
			seam = max(seam, close_ * 0.55 * max(step(length(vec2(row.x, dot_.x)), 0.006), step(length(vec2(row.y, dot_.y)), 0.006)));
		}
		float tone = hash(cell + 31.0), dirt = texture(uNoise, vec2(vLocal.x * 0.05, u.y * 0.9)).r, spot = texture(uNoise, u * 0.35).g;
		base *= (1.0 - 0.34 * seam) * (0.975 + 0.05 * tone) * (0.90 + 0.20 * dirt);
		base = mix(base, base * vec3(0.80, 0.78, 0.74), smoothstep(0.55, 0.9, spot) * 0.5); // grime
		base = mix(base, vec3(dot(base, vec3(0.33))) * 1.25, smoothstep(0.62, 0.30, spot) * 0.10); // sun-bleached
		rough = clamp(rough + (spot - 0.5) * 0.22 + (tone - 0.5) * 0.08 + seam * 0.2, 0.12, 1.0);
	} else if (kind == 4) { // metal that has been hot: straw, violet and blue bands
		float t = texture(uNoise, vec2(vLocal.x * 0.32, atan(vLocal.z, vLocal.y) * 0.6)).r * 0.7 + 0.35 * fract(vLocal.x * 0.37);
		vec3 tint = mix(vec3(1.0, 0.86, 0.62), mix(vec3(0.78, 0.62, 0.80), vec3(0.58, 0.72, 0.95), smoothstep(0.55, 0.8, t)), smoothstep(0.35, 0.6, t));
		base *= mix(vec3(1.0), tint, 0.55) * (0.85 + 0.3 * texture(uNoise, vLocal.xy * vec2(0.5, 3.0)).g);
		rough = clamp(rough + (t - 0.5) * 0.25, 0.12, 1.0);
	}
	vec3 c = light(base, metal, rough, 0.04, n, rel) + emit;
	c = mix(c, vec3(2.4, 1.5, 0.8), vGlow.y * 0.65);
	o = vec4(haze(c, rel), 1.0);
}`;

// Canopies and head-up displays. The result is laid over what is behind: a little tint, then reflections.
const GLASS_FS = COMMON + LIGHT + `
in vec3 vRel, vLocal, vN, vLN; in vec4 vCol, vMat; in vec2 vGlow; flat in vec3 vEyeL; out vec4 o;
void main() {
	bool within = !gl_FrontFacing;
	vec3 n = normalize(vN) * (within ? -1.0 : 1.0), V = -normalize(vRel), R = reflect(-V, n), H = normalize(uSunDir + V);
	float F = 0.09 + 0.91 * pow(1.0 - max(dot(n, V), 0.0), 4.0), lit = shade(vRel, n);
	float a = (within ? 0.04 : 0.20) + 0.45 * F * (within ? 0.3 : 1.0);
	vec3 coat = vCol.rgb * vCol.rgb, c = coat * ambient(n) * (within ? 0.04 : 0.16);
	c += mirrored(R, 0.05) * mix(vec3(1.0), coat * 2.2, 0.5) * F * (within ? 0.25 : 1.35);
	c += uSun * uSunPower * lit * pow(max(dot(n, H), 0.0), 900.0) * (within ? 1.5 : 14.0);
	o = vec4(haze(c, vRel) , a);
}`;

// The ground: nested grids that follow the camera (SgClipmap.h), painted by mixing four materials.
const LAND_VS = COMMON + `
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec4 aMix; uniform vec3 uOffset;
out vec3 vRel, vN; out vec4 vMix;
void main() { vRel = aPos + uOffset; vN = aNrm; vMix = aMix; gl_Position = project(vRel); }`;
const LAND_FS = COMMON + LIGHT + `
in vec3 vRel, vN; in vec4 vMix; out vec4 o;
uniform sampler2D uGround, uRelief; uniform vec4 uReliefBox; uniform vec4 uLayerA[4], uLayerB[4]; uniform float uShore; // colour and roughness; second colour and style
vec4 pattern(vec2 flat_, vec2 wall, float cliff, float size) { return mix(texture(uGround, flat_ / size), texture(uGround, wall * vec2(0.55, 1.0) / size), cliff); } // walls show their bedding
void main() {
	vec3 rel = vRel, n = normalize(vN), world = rel + uEye;
	float dist = length(rel), cliff = smoothstep(0.80, 0.62, n.z), run = (world.x - world.y) * 0.7;
	vec2 wall = vec2(run, world.z);
	// What running water left behind: finer slopes than the far grids have, gullies, and fans of soil.
	vec2 uv = (world.xy - uReliefBox.xy) * uReliefBox.zw, rim = min(uv, 1.0 - uv);
	float worn = smoothstep(0.0, 0.03, min(rim.x, rim.y)), flow = 0.0;
	if (worn > 0.0) {
		vec4 m = texture(uRelief, uv);
		vec2 s = m.xy * 2.0 - 1.0;
		n = normalize(mix(n, vec3(s, sqrt(max(1.0 - dot(s, s), 0.02))), worn * smoothstep(2500.0, 7000.0, dist)));
		flow = smoothstep(0.35, 0.85, m.z) * worn;
	}
	vec4 near_ = pattern(world.xy, wall, cliff, 17.0), mid = pattern(world.xy, wall, cliff, 83.0), far_ = pattern(world.yx, wall, cliff, 410.0);
	vec4 a = texture(uNoise, world.xy / 61.0), b = texture(uNoise, world.xy / 730.0), big = texture(uNoise, world.yx / 5300.0);
	float k0 = 1.0 - smoothstep(60.0, 500.0, dist), k1 = 1.0 - smoothstep(400.0, 3500.0, dist);
	vec4 grain = 0.5 + (near_ - 0.5) * 0.45 * k0 + (mid - 0.5) * vec4(0.45, 0.7, 0.8, 0.8) * k1 + (far_ - 0.5) * vec4(0.25, 0.4, 0.5, 0.4);

	// Splatting: where two materials meet, the one that stands higher here shows.
	float tall[4], best = 0.0; vec4 pick[4];
	for (int i = 0; i < 4; ++i) {
		float style = uLayerB[i].w;
		pick[i] = style < 0.5 ? vec4(1.0, 0.0, 0.0, 0.0) : style < 1.5 ? vec4(0.0, 1.0, 0.0, 0.0) : style < 2.5 ? vec4(0.0, 0.0, 1.0, 0.0) : style < 3.5 ? vec4(0.5, 0.0, 0.0, 0.0) : vec4(0.0, 0.0, 0.0, 1.0);
		tall[i] = vMix[i] > 0.01 ? vMix[i] + (dot(pick[i], grain) - 0.5) * 0.55 * min(vMix[i] * 6.0, 1.0) : 0.0;
		best = max(best, tall[i]);
	}
	vec3 base = vec3(0.0); float rough = 0.0, all = 0.0, rock = 0.0, salt = 0.0; vec4 used = vec4(0.0);
	for (int i = 0; i < 4; ++i) {
		float w = max(tall[i] - best + 0.24, 0.0) * step(0.01, vMix[i]), style = uLayerB[i].w;
		if (w <= 0.0) continue;
		float g = style > 2.5 && style < 3.5 ? 0.5 + (grain.r - 0.5) * 0.25 : dot(pick[i], grain);
		vec3 c = mix(uLayerA[i].rgb, uLayerB[i].rgb, clamp(b.r * 0.7 + big.g * 0.6 - 0.15, 0.0, 1.0)) * (style > 3.5 ? 1.0 : 0.45 + 1.1 * g);
		base += c * w; rough += uLayerA[i].w * w; all += w; used += pick[i] * w;
		if (style > 1.5 && style < 2.5) rock += w;
		if (style > 3.5) salt += w;
	}
	base /= all; rough /= all; used /= all; rock /= all; salt /= all;
	base *= 0.80 + 0.40 * b.g;

	// Bedding planes bend gently; warm rock shows them most.
	if (rock > 0.01) {
		float warm = clamp((base.r - base.b) * 4.0, 0.15, 1.0), bed = world.z + (texture(uNoise, world.xy / 3100.0).g - 0.5) * 160.0 + (b.r - 0.5) * 22.0;
		float strata = texture(uNoise, vec2(0.31, bed / 420.0)).r * 0.6 + texture(uNoise, vec2(0.77 + run / 90000.0, bed / 130.0)).r * 0.4;
		base *= mix(1.0, 0.66 + 0.68 * strata, rock * warm * smoothstep(0.985, 0.90, n.z));
	}
	base *= 1.0 - 0.28 * flow * (1.0 - salt); // damp beds of streams
	// Bumps follow the surface: along the ground, or along and up a wall.
	vec2 e = vec2(1.0 / 170.0, 0.0);
	float gx = dot(used, pattern(world.xy + vec2(1.2, 0.0), wall + vec2(1.2, 0.0), cliff, 83.0) - mid), gy = dot(used, pattern(world.xy + vec2(0.0, 1.2), wall + vec2(0.0, 1.2), cliff, 83.0) - mid);
	vec3 along = normalize(mix(vec3(1.0, 0.0, 0.0), vec3(0.7, -0.7, 0.0), cliff)), over = mix(vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, 1.0), cliff);
	n = normalize(n - (along * gx + over * gy) * (1.9 - 1.1 * used.r - 1.6 * salt) * k1);

	float shine = 0.04;
	if (salt > 0.01) { // salt pans: plates with ridges, and brine that mirrors the sky
		float ridge = smoothstep(0.55, 0.75, mid.a), wet = smoothstep(0.38, 0.60, big.g + (b.r - 0.5) * 0.35) * (1.0 - 0.8 * ridge * k1);
		base *= mix(1.0, (0.52 + 0.16 * b.g) * (1.0 + 0.35 * ridge * k1) * mix(1.0, 0.36, wet), salt);
		rough = mix(rough, mix(0.62, 0.10, wet), salt);
		shine += 0.34 * wet * salt;
	}
	float edge = smoothstep(uShore + 1.8, uShore - 1.0, world.z); // wet sand, then the bed of the sea
	base = mix(base, vec3(0.035, 0.085, 0.076), edge * (0.35 + 0.55 * smoothstep(uShore, uShore - 6.0, world.z)));
	rough = mix(rough, 0.35, edge);
	o = vec4(haze(light(base, 0.0, max(rough, 0.06), shine, n, rel), rel), 1.0);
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
// Crepuscular rays: bright sky near the sun, smeared away from the sun. Clouds, land and aircraft in
// front of it leave gaps, which become shafts.
const RAYS_FS = `#version 300 es
precision highp float; in vec2 vUv; out vec4 o; uniform sampler2D uSrc, uDepth; uniform vec2 uSun2; uniform float uAspect, uLevel, uStage;
void main() {
	vec2 to = uSun2 - vUv;
	if (uStage < 0.5) { // what the light comes from
		vec3 c = min(texture(uSrc, vUv).rgb, vec3(uLevel * 4.0));
		float open_ = step(0.999999, texture(uDepth, vUv).r), l = max(c.r, max(c.g, c.b)), r = length(to * vec2(uAspect, 1.0));
		o = vec4(c * open_ * smoothstep(uLevel * 0.45, uLevel * 1.15, l) * exp(-r * r * 3.0), 1.0);
		return;
	}
	float n = uStage < 1.5 ? 36.0 : 10.0, reach = uStage < 1.5 ? 0.92 : 0.92 / 36.0, start = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453), w = 1.0, sum = 0.0;
	vec3 c = vec3(0.0);
	for (float i = 0.0; i < n; ++i) { c += texture(uSrc, vUv + to * reach * (i + start) / n).rgb * w; sum += w; w *= uStage < 1.5 ? 0.965 : 1.0; }
	o = vec4(c / sum, 1.0);
}`;
const FINAL_FS = `#version 300 es
precision highp float; in vec2 vUv; out vec4 o; uniform sampler2D uSrc, uB0, uB1, uB2, uRays; uniform float uExposure, uTime, uHeat, uShafts;
vec3 film(vec3 x) { x *= 0.72; return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
	vec2 uv = vUv; uv.x += sin(uv.y * 190.0 + uTime * 5.0) * sin(uv.y * 71.0 - uTime * 3.1) * 0.0009 * uHeat * smoothstep(0.62, 0.40, abs(uv.y - 0.42) * 2.0);
	vec3 c = texture(uSrc, uv).rgb + texture(uB0, uv).rgb * 0.16 + texture(uB1, uv).rgb * 0.20 + texture(uB2, uv).rgb * 0.24;
	if (uShafts > 0.0) c += texture(uRays, uv).rgb * uShafts;
	c *= uExposure;
	float peak = max(max(c.r, c.g), max(c.b, 0.0001));
	c = mix(film(c), c / peak * film(vec3(peak)), 0.38);
	c = mix(vec3(dot(c, vec3(0.30, 0.59, 0.11))), c, 1.10);
	vec2 q = vUv - 0.5; c *= 1.0 - dot(q, q) * 0.52;
	c = pow(c, vec3(1.0 / 2.2)) + (fract(sin(dot(gl_FragCoord.xy + uTime, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) * 0.012;
	o = vec4(c, 1.0);
}`;
