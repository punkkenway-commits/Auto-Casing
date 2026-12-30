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
// Air grows thinner with height, so mountains stand clear above misty valleys.
float murk(vec3 rel) {
	float d = length(rel), k = clamp(rel.z / 3600.0, -8.0, 8.0);
	return uOutdoors < 0.5 ? 1.0 - exp(-d / uHaze) : 1.0 - exp(-1.18 * d / uHaze * exp(-max(uEye.z, 0.0) / 3600.0) * (abs(k) < 1e-3 ? 1.0 : (1.0 - exp(-k)) / k));
}
vec3 haze(vec3 c, vec3 rel) {
	float d = length(rel), f = murk(rel);
	vec3 dir = rel / max(d, 0.001);
	return mix(c, uOutdoors > 0.5 ? sky(normalize(vec3(dir.xy, max(dir.z, 0.0) * 0.3 + 0.004))) : uFog, f);
}
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
// Where clouds stand, 0 to 1. The same map gives their shadows on the ground.
float weather(vec2 w) {
	w += vec2(9.0, 4.0) * uTime;
	float n = textureLod(uNoise, w / 23000.0, 0.0).g * 0.58 + textureLod(uNoise, w.yx / 7900.0 + 0.37, 0.0).r * 0.42, edge = mix(0.80, 0.18, uCover);
	return smoothstep(edge, edge + 0.20, n);
}
// Clouds between here and the sun
float clouded(vec3 rel) {
	float z = rel.z + uEye.z, mid = mix(uBase, uTop, 0.3);
	if (uOutdoors < 0.5 || uCover < 0.02 || uCover > 0.93 || z > mid) return 1.0;
	return 1.0 - 0.78 * weather(rel.xy + uEye.xy + uSunDir.xy * (mid - z) / max(uSunDir.z, 0.12));
}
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
uniform sampler2D uFarShadow; uniform vec3 uFarC; uniform vec4 uFarK; // the wide map holds the buildings: centre; scale, scale in depth, on or off, and the offset of the near map
float farShade(vec3 rel, vec3 n) {
	vec3 q = rel + n * 1.5 - uFarC, s = vec3(dot(q, uShadowX) * uFarK.x, dot(q, uShadowY) * uFarK.x, dot(q, uSunDir) * uFarK.y);
	float rim = max(abs(s.x), abs(s.y));
	if (uFarK.z < 0.5 || rim > 0.98 || abs(s.z) > 0.98) return 1.0;
	float lit = 0.0;
	for (int i = 0; i < 4; ++i) lit += texture(uFarShadow, s.xy * 0.5 + 0.5 + (vec2(float(i & 1), float(i >> 1)) - 0.5) / 2048.0 * 1.2).r > 0.5 - 0.5 * s.z - 0.0009 ? 0.25 : 0.0;
	return mix(1.0, lit, 1.0 - smoothstep(0.85, 0.98, rim));
}
// Under a roof the sky is replaced by what hangs there: rows of lamps, and daylight in the open gate.
vec3 lamps(vec3 rel, vec3 d, float rough) {
	vec3 at = rel + uEye, c = vec3(0.0);
	if (d.z > 0.02) {
		float t = (12.6 - at.z) / d.z, soft = 0.10 + rough * (0.5 + t * 0.55);
		vec2 q = at.xy + d.xy * t;
		float across_ = abs(abs(q.y) - 6.5), row = abs(fract(q.x / 8.0) - 0.5) * 8.0;
		across_ = min(across_, abs(abs(q.y) - 16.0));
		c += vec3(1.0, 0.94, 0.84) * 9.0 * smoothstep(0.45 + soft, 0.45 - soft, across_) * smoothstep(2.9 + soft, 2.9 - soft, row) * smoothstep(40.0, 30.0, abs(q.x)) / (1.0 + rough * 5.0);
	}
	if (d.x > 0.02) {
		float t = (38.0 - at.x) / d.x, soft = 0.4 + rough * t * 0.5;
		vec2 q = vec2(at.y + d.y * t, at.z + d.z * t);
		c += vec3(0.62, 0.80, 1.0) * 1.7 * smoothstep(15.0 + soft, 15.0 - soft, abs(q.x)) * smoothstep(9.5 + soft, 9.5 - soft, q.y) * smoothstep(-soft, soft, q.y);
	}
	return c;
}
float shade(vec3 rel, vec3 n) {
	vec3 q = rel + n * uFarK.w - uShadowC;
	vec3 s = vec3(dot(q, uShadowX), dot(q, uShadowY), dot(q, uShadowZ.xyz) * uShadowZ.w);
	if (max(abs(s.x), abs(s.y)) > 0.97 || abs(s.z) > 0.97) return farShade(rel, n);
	float lit = 0.0;
	for (int i = 0; i < 9; ++i) {
		vec2 k = vec2(float(i % 3) - 1.0, float(i / 3) - 1.0) / 2048.0 * 1.3;
		lit += texture(uShadow, s.xy * 0.5 + 0.5 + k).r > 0.5 - 0.5 * s.z - 0.0006 ? 1.0 : 0.0;
	}
	return min(mix(1.0, lit / 9.0, 1.0 - smoothstep(0.80, 0.97, max(abs(s.x), abs(s.y)))), farShade(rel, n));
}
vec3 light(vec3 base, float metal, float rough, float shine, vec3 n, vec3 rel, float open_) { // open_: how much of the sky is in sight
	vec3 V = -normalize(rel), L = uSunDir, H = normalize(L + V), F0 = mix(vec3(shine), base, metal), R = reflect(-V, n);
	float nl = max(dot(n, L), 0.0), nv = max(dot(n, V), 0.02), nh = max(dot(n, H), 0.0), a2 = pow(rough, 4.0);
	float lit = nl > 0.0 ? shade(rel, n) * clouded(rel) : 0.0;
	lit *= 1.0 - 0.72 * smoothstep(0.55, 1.0, uCover) * uOutdoors * (uEye.z < uBase ? 1.0 : 0.0); // under an overcast sky
	vec3 sun = uSun * uSunPower * 2.7 * lit;
	float d = a2 / (3.1416 * pow(nh * nh * (a2 - 1.0) + 1.0, 2.0)), g = 0.25 / mix(nl * nv, 1.0, 0.35 + 0.65 * rough);
	vec3 F = F0 + (1.0 - F0) * pow(1.0 - max(dot(H, V), 0.0), 5.0);
	// Split sum: the filtered sky, times how much of it the surface returns (a fit by B. Karis).
	vec4 r = rough * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
	float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
	vec3 back = F0 * (-1.04 * a + r.z) + (1.04 * a + r.w);
	vec3 c = base * (1.0 - metal) * (sun * nl * (1.0 - F) * 0.95 + ambient(n) * open_ * (1.0 - back)) + sun * nl * min(d * g, 60.0) * F + (mirrored(R, rough) + (uOutdoors < 0.5 ? lamps(rel, R, rough) : vec3(0.0))) * back * min(open_ * 1.3, 1.0);
	for (int i = 0; i < 4; ++i) {
		vec3 q = uLightA[i].xyz - rel;
		float r2 = dot(q, q), fall = 1.0 / (1.0 + 9.0 * r2 / (uLightA[i].w * uLightA[i].w));
		c += (base + metal * 0.2) * smoothstep(0.08, 0.30, rough) * uLightB[i].rgb * uLightB[i].w * fall * (0.3 + 0.7 * max(dot(n, normalize(q)), 0.0)) * 1.6;
	}
	return c;
}`;

// A 3 by 5 letter for every sign, for the displays of the cockpit.
// Order: 0-9, then A-Z
const FONT35 = [0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF, 0x7BED, 0x6BAE, 0x7927, 0x6B6E, 0x79A7, 0x79A4, 0x796F, 0x5BED, 0x7497, 0x126F, 0x5BAD, 0x4927, 0x5FED, 0x6B6D, 0x7B6F, 0x7BE4, 0x7B79, 0x7BAD, 0x79CF, 0x7492, 0x5B6F, 0x5B6A, 0x5B7D, 0x5AAD, 0x5A92, 0x72A7];
const DISPLAYS = `
uniform vec4 uGauge[4]; uniform vec4 uContact[8];
const int FONT[36] = int[36](${FONT35.join(', ')});
float sign_(vec2 p, int k) { // p: 0..1 across a letter, y down
	ivec2 q = ivec2(floor(p * vec2(3.0, 5.0)));
	if (k < 0 || q.x < 0 || q.y < 0 || q.x > 2 || q.y > 4) return 0.0;
	return float((FONT[k] >> (14 - q.y * 3 - q.x)) & 1);
}
float number(vec2 p, vec2 at, float size, float v, int digits) { // at: the left end of its middle line
	p = (p - at) / size + vec2(0.0, 0.5);
	int i = int(floor(p.x / 0.76));
	if (i < 0 || i >= digits || p.y < 0.0 || p.y > 1.0) return 0.0;
	int n = int(abs(v) + 0.5);
	for (int k = digits - 1; k > i; --k) n /= 10;
	return sign_(vec2((p.x - float(i) * 0.76) / 0.6, p.y), n % 10);
}
float words(vec2 p, vec2 at, float size, ivec4 w) {
	p = (p - at) / size + vec2(0.0, 0.5);
	int i = int(floor(p.x / 0.76));
	return i < 0 || i > 3 || p.y < 0.0 || p.y > 1.0 ? 0.0 : sign_(vec2((p.x - float(i) * 0.76) / 0.6, p.y), w[i]);
}
float ring(vec2 p, float r, float w) { return smoothstep(w, w * 0.4, abs(length(p) - r)); }
float bar(vec2 p, vec2 a, vec2 b, float w) { vec2 d = b - a, q = p - a; return smoothstep(w, w * 0.4, length(q - d * clamp(dot(q, d) / dot(d, d), 0.0, 1.0))); }
float frame_(vec2 p, vec2 c, vec2 h, float w) { vec2 q = abs(p - c) - h; return smoothstep(w, w * 0.4, abs(max(q.x, q.y))); }
float full_(vec2 p, vec2 c, vec2 h) { vec2 q = abs(p - c) - h; return step(max(q.x, q.y), 0.0); }
vec3 horizon_(vec2 p, float span) { // attitude: sky, ground and a ladder. p from the middle, y down
	float c = cos(uGauge[0].y), s = sin(uGauge[0].y); vec2 q = vec2(c * p.x + s * p.y, -s * p.x + c * p.y); // the horizon tilts against the bank
	float up_ = uGauge[0].x - q.y * span;
	vec3 k = up_ > 0.0 ? mix(vec3(0.05, 0.22, 0.42), vec3(0.02, 0.08, 0.20), clamp(up_, 0.0, 1.0)) : mix(vec3(0.20, 0.11, 0.045), vec3(0.08, 0.045, 0.02), clamp(-up_, 0.0, 1.0));
	k += vec3(0.8) * smoothstep(0.012, 0.004, abs(up_) / span);
	float step_ = 0.1745, near_ = abs(fract(up_ / step_ + 0.5) - 0.5) * step_ / span;
	return k + vec3(0.7) * smoothstep(0.008, 0.003, near_) * step(abs(q.x), 0.11) * step(0.05, abs(up_));
}
#define float2 vec2
#define float3 vec3
#define float4 vec4
#define int4 ivec4
#define lerp mix
#define frac fract
#define atan2 atan
#define Gauge uGauge
#define Contact uContact
#define Time uTime
#define Letter sign_
#define Number number
#define Words words
#define Ring ring
#define Bar bar
#define Outline frame_
#define Block full_
#define Horizon horizon_

// ---- Round instruments and the special displays of single types. The same text serves the browser and Unreal.
	float Mark(float2 M, float From, float Span, int N, float R0, float R1, float Wide) { // N + 1 strokes on a round scale
		float A = atan2(M.x, -M.y), L = length(M), T = (A - From) / Span * float(N);
		if (Span < 6.2 && T < -0.3) T += 6.2832 / Span * float(N);
		if (Span < 6.2 && T > float(N) + 0.4) T -= 6.2832 / Span * float(N);
		if (T < -0.4 || T > float(N) + 0.4) return 0.0;
		return smoothstep(Wide, Wide * 0.4, abs(frac(T + 0.5) - 0.5) / float(N) * Span * L) * step(R0, L) * step(L, R1);
	}
	float Hand(float2 M, float A, float Long, float Wide) { float2 D = float2(sin(A), -cos(A)); return Bar(M, D * -0.09, D * Long, Wide); }
	float3 Dial(float2 M, float V, int N, int Less, int Step, float From, float Span, int First) { // numbers First, First + Step ... and a white hand
		const float3 W = float3(0.80, 0.84, 0.82);
		float3 Col = float3(0.010, 0.011, 0.012) + W * (Mark(M, From, Span, N, 0.375, 0.465, 0.009) + 0.7 * Mark(M, From, Span, N * Less, 0.425, 0.465, 0.005));
		for (int I = 0; I <= N; ++I) {
			if (Span > 6.2 && I == N) continue;
			float A = From + Span * float(I) / float(N); int K = First + I * Step, Digits = K > 9 ? 2 : 1;
			Col += W * Number(M, float2(sin(A), -cos(A)) * 0.300 - float2(Digits > 1 ? 0.056 : 0.026, 0.0), 0.085, float(K), Digits);
		}
		float A = From + Span * clamp(V, 0.0, 1.02), H = Hand(M, A, 0.36, 0.016);
		return lerp(Col, W * 1.15, H) * (1.0 - smoothstep(0.052, 0.046, length(M)) * 0.9);
	}
	float3 Special(float2 P, int Kind) {
		const float3 G = float3(0.20, 0.95, 0.48), C = float3(0.28, 0.78, 0.98), A = float3(1.0, 0.66, 0.18), R = float3(1.0, 0.18, 0.12), W = float3(0.80, 0.84, 0.82);
		float3 Col = float3(0.008, 0.009, 0.010); float2 M = P - 0.5; float L = length(M), Turn = 6.2832, Rpm = 0.72 + 0.28 * Gauge[1].y;
		float Course = Gauge[0].z, Degrees = frac(Course / Turn + 1.0) * 360.0, Rise = Gauge[0].w / 3.6 * sin(Gauge[0].x);
		if (Kind == 6) { // eastern attitude director: the ball moves with pitch alone, a small aircraft on it banks
			float Up = Gauge[0].x - M.y * 1.7, Rung = abs(frac(Up / 0.1745 + 0.5) - 0.5) * 0.1745 / 1.7;
			Col = Up > 0.0 ? float3(0.10, 0.30, 0.46) : float3(0.26, 0.15, 0.07);
			Col += W * (smoothstep(0.012, 0.004, abs(Up) / 1.7) + 0.6 * smoothstep(0.007, 0.003, Rung) * step(abs(M.x), 0.09));
			float Co = cos(Gauge[0].y), Si = sin(Gauge[0].y); float2 Q = float2(Co * M.x + Si * M.y, -Si * M.x + Co * M.y);
			float Plane = max(Bar(Q, float2(-0.27, 0.0), float2(0.27, 0.0), 0.016), max(Bar(Q, float2(0.0, 0.0), float2(0.0, -0.075), 0.014), smoothstep(0.040, 0.030, length(Q))));
			Col = lerp(Col, A, Plane);
			Col = lerp(Col, float3(0.012, 0.013, 0.014), smoothstep(0.365, 0.375, L));
			Col += W * Mark(M, 0.7854, 4.7124, 18, 0.385, 0.440, 0.007);
		} else if (Kind == 7) { // compass card that turns under a fixed line, with a needle to the target
			float2 Q = float2(cos(Course) * M.x - sin(Course) * M.y, sin(Course) * M.x + cos(Course) * M.y);
			Col += W * (Mark(Q, 0.0, Turn, 12, 0.36, 0.44, 0.009) + 0.6 * Mark(Q, 0.0, Turn, 72, 0.405, 0.44, 0.005));
			for (int I = 0; I < 12; ++I) { float Z = float(I) * 0.5236 - Course; float2 At = float2(sin(Z), -cos(Z)) * 0.295; Col += W * Number(M, At - float2(I * 3 > 9 ? 0.050 : 0.024, 0.0), 0.075, float(I * 3), I * 3 > 9 ? 2 : 1); }
			for (int I = 0; I < 8; ++I) if (Contact[I].z > 2.5 && Contact[I].z < 3.5) Col = lerp(Col, G, Hand(M, atan2(Contact[I].x, Contact[I].y), 0.24, 0.014));
			Col = lerp(Col, A, max(Bar(M, float2(0.0, -0.10), float2(0.0, 0.10), 0.014), max(Bar(M, float2(-0.08, -0.01), float2(0.08, -0.01), 0.012), smoothstep(0.030, 0.018, length(M - float2(0.0, -0.465))))));
		} else if (Kind == 8) { Col = Dial(M, Gauge[0].w / 2500.0, 5, 5, 5, -2.4, 4.8, 0); // hundreds of km/h
		} else if (Kind == 9) { // altitude: hundreds of metres on the scale, a short hand for thousands, a counter
			Col = Dial(M, frac(Gauge[1].x / 1000.0), 10, 5, 1, 0.0, Turn, 0);
			Col = lerp(Col, float3(0.01, 0.01, 0.01), Block(P, float2(0.5, 0.67), float2(0.155, 0.055))) + W * Number(P, float2(0.365, 0.67), 0.075, Gauge[1].x, 5);
			Col = lerp(Col, W, Hand(M, frac(Gauge[1].x / 10000.0) * Turn, 0.21, 0.024));
		} else if (Kind == 10) { // climb: zero on the left
			Col += W * (Mark(M, -4.2708, 5.4, 6, 0.375, 0.465, 0.009) + 0.7 * Mark(M, -4.2708, 5.4, 30, 0.425, 0.465, 0.005));
			for (int I = -3; I <= 3; ++I) { float Z = -1.5708 + 0.9 * float(I); Col += W * Number(M, float2(sin(Z), -cos(Z)) * 0.300 - float2(0.026, 0.0), 0.085, float(I), 1); }
			Col = lerp(Col, W * 1.15, Hand(M, -1.5708 + clamp(Rise / 300.0, -1.0, 1.0) * 2.7, 0.36, 0.016));
		} else if (Kind == 11) { Col = Dial(M, Rpm / 1.1, 11, 2, 1, -2.4, 4.8, 0); Col = lerp(Col, A, Hand(M, -2.4 + 4.8 * (Rpm / 1.1 - 0.012 + 0.003 * sin(Time * 3.0)), 0.33, 0.009)); Col += R * 0.8 * step(abs(L - 0.478), 0.012) * step(1.8, atan2(M.x, -M.y)) * step(atan2(M.x, -M.y), 2.4);
		} else if (Kind == 12) { Col = Dial(M, 0.42 + 0.40 * Gauge[1].y, 5, 4, 2, -2.4, 4.8, 0); Col += R * 0.8 * step(abs(L - 0.478), 0.012) * step(1.7, atan2(M.x, -M.y)) * step(atan2(M.x, -M.y), 2.4);
		} else if (Kind == 13) { Col = Dial(M, 0.52 + 0.10 * Gauge[1].y + 0.004 * sin(Time * 2.3 + P.x), 4, 5, 1, -2.2, 4.4, 0); Col += G * 0.7 * step(abs(L - 0.478), 0.012) * step(abs(atan2(M.x, -M.y) - 0.3), 0.7);
		} else if (Kind == 14) { Col = Dial(M, (Gauge[3].z + 1.0) / 11.0, 11, 2, 1, -2.4, 4.8, -1); // load in g
		} else if (Kind == 15) { // western radar warner: who is near, on a green tube
			Col = float3(0.002, 0.012, 0.006) + G * (0.35 * Ring(M, 0.20, 0.008) + 0.35 * Ring(M, 0.44, 0.008) + 0.5 * Mark(M, 0.0, Turn, 12, 0.40, 0.44, 0.008) + 0.4 * (Bar(M, float2(-0.04, 0.0), float2(0.04, 0.0), 0.007) + Bar(M, float2(0.0, -0.04), float2(0.0, 0.04), 0.007)));
			for (int I = 0; I < 8; ++I) { float4 T = Contact[I]; if (T.z < 0.5 || (T.z > 1.5 && T.z < 2.5)) continue; float2 D = M - normalize(T.xy + 0.0001) * float2(1.0, -1.0) * clamp(length(T.xy) * 0.55 + 0.06, 0.08, 0.40); Col += G * (T.z > 3.5 ? step(0.4, frac(Time * 4.0)) * (Letter(D / 0.10 + 0.5, 22) + Ring(D, 0.075, 0.010)) : Letter(D / 0.10 + 0.5, 11 + I)); }
		} else if (Kind == 16) { // eastern radar warner: the outline of the aircraft, and a lamp in each direction
			float2 Q = float2(abs(M.x), M.y); float Shape = max(Bar(Q, float2(0.0, -0.22), float2(0.0, 0.18), 0.030), max(Bar(Q, float2(0.0, -0.02), float2(0.17, 0.08), 0.022), Bar(Q, float2(0.0, 0.16), float2(0.08, 0.20), 0.018)));
			Col += W * 0.28 * Shape;
			for (int I = 0; I < 10; ++I) { float Z = (float(I) + 0.5) * 0.62832; float2 D = M - float2(sin(Z), -cos(Z)) * 0.37; float On = 0.0; for (int J = 0; J < 8; ++J) if (Contact[J].z > 0.5 && !(Contact[J].z > 1.5 && Contact[J].z < 2.5) && cos(atan2(Contact[J].x, Contact[J].y) - Z) > 0.95) On = max(On, Contact[J].z > 3.5 ? 2.0 : 1.0); float Spot = smoothstep(0.042, 0.032, length(D)); Col = lerp(Col, On > 1.5 ? R * 1.4 * step(0.4, frac(Time * 5.0)) : (On > 0.5 ? A * 1.2 : A * 0.05), Spot); }
			for (int I = 0; I < 6; ++I) Col += (float(I) < 6.0 * Gauge[3].x ? R : G * 0.10) * Block(P, float2(0.20 + 0.12 * float(I), 0.955), float2(0.045, 0.018));
		} else if (Kind == 17) { // engine tapes: speed, heat and flow for two engines
			float2 Q = float2(P.x * 3.0, P.y); int I = int(floor(Q.x)); float X = frac(Q.x), V = I == 0 ? Rpm : (I == 1 ? 0.42 + 0.40 * Gauge[1].y : 0.12 + 0.75 * Gauge[1].y * Gauge[1].y), Y = (0.92 - Q.y) / 0.78;
			Col += W * (0.8 * step(abs(X - 0.5), 0.05 + 0.05 * step(frac(Y * 5.0 + 0.02), 0.04)) * step(frac(Y * 10.0 + 0.04), 0.08) * step(0.0, Y) * step(Y, 1.01));
			float Pair = max(step(abs(X - 0.30), 0.07), step(abs(X - 0.70), 0.07)) * step(0.0, Y) * step(Y, 1.0); Col += Pair * (Y < V ? W * 0.85 : float3(0.03, 0.03, 0.03));
			Col += C * 0.6 * Words(float2(X, P.y * 3.0), float2(0.16, 0.20), 0.24, I == 0 ? int4(27, 25, 22, -1) : (I == 1 ? int4(14, 16, 29, -1) : int4(15, 15, -1, -1)));
		} else if (Kind == 18) { // captions that light up when something is wrong
			float2 Q = P * float2(2.0, 6.0); int I = int(floor(Q.x)) + 2 * int(floor(Q.y)); float2 F = frac(Q);
			float On = I == 0 ? step(Gauge[1].w, 0.25) : (I == 1 ? Gauge[3].x : (I == 2 ? step(Gauge[1].w, 0.5) : (I == 3 ? step(0.02, Gauge[3].y) : (I == 4 ? step(0.02, Gauge[1].z) * step(Gauge[1].z, 0.98) : (I == 5 ? step(Gauge[1].w, 0.75) : (I == 6 ? step(Gauge[2].z, 0.5) : (I == 7 ? step(Gauge[2].x, 0.5) : 0.0)))))));
			int4 T = I == 0 ? int4(15, 18, 27, 14) : (I == 1 ? int4(22, 28, 21, -1) : (I == 2 ? int4(17, 34, 13, -1) : (I == 3 ? int4(11, 10, 34, -1) : (I == 4 ? int4(16, 14, 10, 27) : (I == 5 ? int4(14, 21, 14, 12) : (I == 6 ? int4(15, 21, 27, -1) : (I == 7 ? int4(16, 30, 23, -1) : (I == 8 ? int4(15, 30, 14, 21) : (I == 9 ? int4(24, 18, 21, -1) : (I == 10 ? int4(16, 14, 23, -1) : int4(24, 33, 34, -1)))))))))));
			float3 K = I < 2 ? R : A; float In = Block(F, float2(0.5, 0.5), float2(0.46, 0.42));
			Col = In * (K * On * 0.55 + float3(0.012, 0.013, 0.014)) + (On > 0.5 ? float3(0.0, 0.0, 0.0) - K * 0.5 : W * 0.16) * Words(F * float2(2.4, 1.0), float2(0.42, 0.5), 0.52, T);
		} else if (Kind == 19) { // clock
			Col = Dial(M, 0.0, 12, 5, 1, 0.0, Turn, 0); Col = lerp(Col, W, max(Hand(M, Time / 3600.0 * Turn + 2.1, 0.33, 0.012), Hand(M, Time / 43200.0 * Turn + 4.4, 0.21, 0.018))); Col = lerp(Col, A, Hand(M, floor(Time) / 60.0 * Turn, 0.36, 0.006));
		} else if (Kind == 20) { // a green tube that repeats the head-up display
			float Co = cos(Gauge[0].y), Si = sin(Gauge[0].y); float2 Q = float2(Co * M.x + Si * M.y, -Si * M.x + Co * M.y); Q.y -= clamp(Gauge[0].x * 0.6, -0.30, 0.30);
			float On = Bar(float2(abs(Q.x), Q.y), float2(0.09, 0.0), float2(0.30, 0.0), 0.007) + Ring(M, 0.035, 0.007) + Bar(float2(abs(M.x), M.y), float2(0.035, 0.0), float2(0.085, 0.0), 0.007) + Number(P, float2(0.06, 0.13), 0.085, Gauge[0].w, 4) + Number(P, float2(0.66, 0.13), 0.085, Gauge[1].x, 5) + Number(P, float2(0.42, 0.07), 0.065, Degrees, 3);
			for (int I = 0; I < 8; ++I) { float4 T = Contact[I]; if (T.z < 0.5 || T.y < 0.05 || (T.z > 1.5 && T.z < 2.5)) continue; float2 D = M - float2(clamp(T.x / max(T.y, 0.05) * 0.4, -0.42, 0.42), 0.36 - 0.55 * length(T.xy)); On += Outline(D, float2(0.0, 0.0), float2(0.022, 0.022), 0.007); }
			Col = float3(0.004, 0.022, 0.010) + G * min(On, 1.0) + G * 0.02 * step(0.5, frac(P.y * 60.0));
		} else if (Kind == 21) { // a wide display: the picture of the sky on two thirds of it, flight and engines beside that
			float2 Q = float2((P.x - 0.33) / 0.62, P.y - 0.5) * float2(1.30 * 0.62, 1.0); Col = float3(0.010, 0.028, 0.040);
			if (P.x < 0.66) {
				float2 Land = Q * 3.0 + float2(sin(Course), -cos(Course)) * 0.7; Col += float3(0.03, 0.05, 0.035) * smoothstep(0.1, 0.2, sin(Land.x * 2.3 + 1.7 * sin(Land.y * 1.9)) * 0.5 + 0.3 * sin(Land.y * 4.1));
				Q.y -= 0.12; for (int I = 1; I < 4; ++I) Col += C * 0.25 * Ring(Q, 0.15 * float(I), 0.004);
				Col += C * 0.22 * Bar(float2(abs(Q.x), Q.y), float2(0.0, 0.0), float2(0.34, -0.42), 0.004) + C * 0.45 * Mark(Q, -Course, Turn, 12, 0.435, 0.465, 0.005);
				Col += W * max(Bar(Q, float2(0.0, -0.028), float2(0.0, 0.026), 0.007), Bar(Q, float2(-0.024, 0.006), float2(0.024, 0.006), 0.007));
				for (int I = 0; I < 8; ++I) { float4 T = Contact[I]; if (T.z < 0.5) continue; float2 D = Q - T.xy * float2(0.46, -0.46), Way = float2(sin(T.w), -cos(T.w)); float3 K = T.z > 3.5 ? A : (T.z > 1.5 && T.z < 2.5 ? G : R); Col += K * (smoothstep(0.017, 0.010, abs(D.x) + abs(D.y)) + Bar(D, float2(0.0, 0.0), Way * 0.045, 0.004)) + W * Outline(D, float2(0.0, 0.0), float2(0.032, 0.032), 0.005) * step(2.5, T.z) * step(T.z, 3.5); }
				Col += W * Number(P, float2(0.29, 0.06), 0.055, Degrees, 3);
			} else {
				float2 S = float2((P.x - 0.66) / 0.34, P.y); Col = float3(0.006, 0.012, 0.016);
				if (S.y < 0.42) { float2 B = float2(S.x - 0.5, (S.y - 0.21) * 1.0); Col = Horizon(B * float2(1.0, 1.0), 2.2) * 0.8; Col = lerp(Col, A, max(Bar(float2(abs(B.x), B.y), float2(0.08, 0.0), float2(0.24, 0.0), 0.012), smoothstep(0.02, 0.01, length(B)))); }
				else for (int I = 0; I < 2; ++I) { float X = 0.28 + 0.44 * float(I), Y = (0.90 - S.y) / 0.36; Col += step(abs(S.x - X), 0.07) * step(0.0, Y) * step(Y, 1.0) * (Y < Rpm ? (Y > 0.94 ? A : G) * 0.7 : float3(0.02, 0.03, 0.03)); Col += W * Number(float2(S.x, S.y * 2.2), float2(X - 0.13, 0.48 * 2.2), 0.12, Rpm * 100.0, 3); }
				Col += C * 0.5 * (step(S.x, 0.012) + step(abs(S.y - 0.425), 0.004));
			}
		} else if (Kind == 22) { // lines of green text: heading and altitude, speed and load, weapons
			float2 Q = P * float2(2.6, 1.0);
			Col = float3(0.004, 0.014, 0.008) + G * (Words(Q, float2(0.10, 0.18), 0.21, int4(17, 13, 16, -1)) + Number(Q, float2(0.72, 0.18), 0.21, Degrees, 3) + Words(Q, float2(1.42, 0.18), 0.21, int4(10, 21, 29, -1)) + Number(Q, float2(1.98, 0.18), 0.21, Gauge[1].x / 100.0, 3)
				+ Words(Q, float2(0.10, 0.50), 0.21, int4(28, 25, 13, -1)) + Number(Q, float2(0.72, 0.50), 0.21, Gauge[0].w, 4) + Words(Q, float2(1.62, 0.50), 0.21, int4(16, -1, -1, -1)) + Number(Q, float2(1.98, 0.50), 0.21, max(Gauge[3].z, 0.0), 1)
				+ Words(Q, float2(0.10, 0.82), 0.21, int4(22, 28, 21, -1)) + Number(Q, float2(0.72, 0.82), 0.21, Gauge[2].x, 2) + Words(Q, float2(1.42, 0.82), 0.21, int4(15, 21, 27, -1)) + Number(Q, float2(1.98, 0.82), 0.21, Gauge[2].z, 2));
		} else { // the big round tube of a radar officer
			float2 Q = M - float2(0.0, 0.20); float Beam = abs(atan2(Q.x, -Q.y) - 1.05 * sin(Time * 1.3));
			Col = float3(0.004, 0.026, 0.014) + G * (0.28 * step(length(Q), 0.62) * smoothstep(0.10, 0.0, Beam) + 0.4 * Bar(float2(abs(Q.x), Q.y), float2(0.0, 0.0), float2(0.40, -0.23), 0.005) + 0.3 * (Ring(Q, 0.22, 0.005) + Ring(Q, 0.44, 0.005)) * step(Q.y, -abs(Q.x) * 0.57));
			Col += G * max(Bar(Q, float2(0.0, -0.02), float2(0.0, 0.02), 0.007), Bar(Q, float2(-0.02, 0.0), float2(0.02, 0.0), 0.007));
			for (int I = 0; I < 8; ++I) { float4 T = Contact[I]; if (T.z < 0.5) continue; float2 D = Q - T.xy * float2(0.62, -0.62), Way = float2(sin(T.w), -cos(T.w)); bool Friend = T.z > 1.5 && T.z < 2.5; Col += G * 1.3 * ((Friend ? Ring(D, 0.022, 0.006) * step(D.y, 0.0) : Bar(float2(abs(D.x), D.y), float2(0.0, -0.022), float2(0.022, 0.0), 0.006)) + smoothstep(0.010, 0.005, length(D)) + Bar(D, float2(0.0, 0.0), Way * 0.06, 0.004)) + G * Ring(D, 0.040, 0.006) * step(2.5, T.z) * step(T.z, 3.5); }
			Col += G * 0.8 * (Number(M, float2(-0.05, -0.43), 0.055, Degrees, 3) + Number(M, float2(-0.08, 0.42), 0.055, Gauge[1].x, 5));
		}
		return Col;
	}
vec3 display_(vec2 p, int kind) {
	if (kind > 5) return Special(p, kind) * 0.85;
	const vec3 G = vec3(0.20, 0.95, 0.48), C = vec3(0.28, 0.78, 0.98), A = vec3(1.0, 0.66, 0.18), R = vec3(1.0, 0.18, 0.12), W = vec3(0.80, 0.88, 0.90);
	vec3 c = vec3(0.004, 0.010, 0.013); vec2 m = p - 0.5;
	if (kind == 0) { // the air around
		vec2 q = p - vec2(0.5, 0.62);
		for (int i = 1; i < 4; ++i) c += C * 0.22 * ring(q, 0.18 * float(i), 0.006);
		float h = uGauge[0].z;
		for (int i = 0; i < 12; ++i) { float a = float(i) * 0.5236 - h; vec2 d = vec2(sin(a), -cos(a)); c += C * 0.5 * bar(q, d * 0.50, d * 0.54, 0.006); }
		float sweep = mod(atan(q.x, -q.y) - uTime * 2.2, 6.2832) / 6.2832;
		c += G * 0.16 * pow(sweep, 6.0) * step(length(q), 0.54);
		c += W * (bar(q, vec2(0.0, -0.030), vec2(0.0, 0.030), 0.006) + bar(q, vec2(-0.026, 0.008), vec2(0.026, 0.008), 0.006));
		for (int i = 0; i < 8; ++i) {
			vec4 t = uContact[i]; if (t.z < 0.5) continue;
			vec2 d = q - t.xy * vec2(0.54, -0.54); vec3 k = t.z > 3.5 ? A : (t.z > 1.5 && t.z < 2.5 ? G : R);
			vec2 way = vec2(sin(t.w), -cos(t.w));
			c += k * (smoothstep(0.018, 0.010, abs(d.x) + abs(d.y)) + bar(d, vec2(0.0), way * 0.045, 0.004));
			if (t.z > 2.5 && t.z < 3.5) c += W * frame_(d, vec2(0.0), vec2(0.036), 0.006) * step(0.3, fract(uTime * 2.0));
		}
		c += G * number(p, vec2(0.43, 0.055), 0.065, mod(uGauge[0].z * 57.29578 + 360.0, 360.0), 3) + W * 0.6 * words(p, vec2(0.03, 0.055), 0.05, ivec4(27, 13, 27, -1)) + A * uGauge[3].x * step(0.5, fract(uTime * 4.0)) * frame_(p, vec2(0.5), vec2(0.485), 0.02);
	} else if (kind == 1 || kind == 5) {
		c = horizon_(m, 1.5) * 0.9;
		c += A * (bar(m, vec2(-0.17, 0.0), vec2(-0.06, 0.0), 0.012) + bar(m, vec2(0.06, 0.0), vec2(0.17, 0.0), 0.012) + smoothstep(0.016, 0.008, length(m)));
		c += W * ring(m, 0.40, 0.006) * step(m.y, -0.20);
		vec2 d = vec2(sin(-uGauge[0].y), -cos(uGauge[0].y)); c += A * smoothstep(0.020, 0.012, length(m - d * 0.37));
		if (kind == 1) {
			c *= 1.0 - 0.8 * max(full_(p, vec2(0.13, 0.5), vec2(0.115, 0.06)), full_(p, vec2(0.86, 0.5), vec2(0.13, 0.06)));
			c += G * (number(p, vec2(0.03, 0.5), 0.075, uGauge[0].w, 4) + number(p, vec2(0.745, 0.5), 0.075, uGauge[1].x, 5) + frame_(p, vec2(0.13, 0.5), vec2(0.115, 0.06), 0.006) + frame_(p, vec2(0.86, 0.5), vec2(0.13, 0.06), 0.006) + number(p, vec2(0.43, 0.92), 0.075, mod(uGauge[0].z * 57.29578 + 360.0, 360.0), 3));
		} else c *= smoothstep(0.50, 0.47, length(m));
	} else if (kind == 2) { // engines and airframe
		float rpm = 0.72 + 0.28 * uGauge[1].y;
		for (int i = 0; i < 2; ++i) {
			vec2 q = p - vec2(0.27 + 0.46 * float(i), 0.30); float a = atan(q.x, -q.y), t = (a + 2.4) / 4.8, l = length(q), want = clamp(rpm + 0.004 * sin(uTime * 7.0 + float(i) * 2.0), 0.0, 1.0);
			c += (t > 0.86 ? A : G) * step(0.0, t) * step(t, 1.0) * (step(t, want) * 0.75 + 0.12) * step(0.125, l) * step(l, 0.165);
			c += W * number(p, vec2(0.205 + 0.46 * float(i), 0.30), 0.075, want * 100.0, 3) + C * 0.7 * words(p, vec2(0.215 + 0.46 * float(i), 0.42), 0.055, ivec4(27, 25, 22, -1));
		}
		c += C * 0.7 * (words(p, vec2(0.05, 0.58), 0.065, ivec4(17, 30, 21, 21)) + words(p, vec2(0.05, 0.70), 0.065, ivec4(27, 25, 22, -1)) + words(p, vec2(0.05, 0.84), 0.065, ivec4(16, 14, 10, 27)));
		c += (uGauge[1].w > 0.5 ? G : (uGauge[1].w > 0.25 ? A : R)) * full_(p, vec2(0.28 + 0.33 * uGauge[1].w, 0.58), vec2(0.33 * uGauge[1].w, 0.022)) * 0.8 + G * full_(p, vec2(0.28 + 0.33 * rpm, 0.70), vec2(0.33 * rpm, 0.022)) * 0.6;
		c += W * 0.4 * (frame_(p, vec2(0.61, 0.58), vec2(0.335, 0.027), 0.005) + frame_(p, vec2(0.61, 0.70), vec2(0.335, 0.027), 0.005));
		for (int i = 0; i < 3; ++i) c += (uGauge[1].z > 0.98 ? G : (uGauge[1].z > 0.01 ? A * step(0.5, fract(uTime * 3.0)) : vec3(0.05))) * full_(p, vec2(0.38 + 0.16 * float(i), i == 1 ? 0.82 : 0.87), vec2(0.05, 0.025)); // three greens
	} else if (kind == 3) { // weapons
		vec2 q = vec2(abs(m.x), p.y); float body = min(q.x - 0.05 * smoothstep(0.06, 0.30, q.y), 0.9 - q.y), wing_ = max(q.x - (q.y - 0.30) * 0.95, q.y - 0.66);
		float line_ = smoothstep(0.010, 0.004, abs(q.x - 0.05 * smoothstep(0.06, 0.30, q.y))) * step(0.06, q.y) * step(q.y, 0.86) + bar(q, vec2(0.05, 0.36), vec2(0.38, 0.62), 0.007) + bar(q, vec2(0.38, 0.62), vec2(0.05, 0.68), 0.007) + bar(q, vec2(0.05, 0.76), vec2(0.17, 0.86), 0.007) + bar(q, vec2(0.17, 0.86), vec2(0.05, 0.86), 0.007);
		c += C * 0.45 * min(line_, 1.0);
		for (int i = 0; i < 2; ++i) { float s = float(i) * 2.0 - 1.0; c += (uGauge[2].w > 0.5 ? A : G) * full_(p, vec2(0.5 + s * 0.24, 0.56), vec2(0.012, 0.075)) * step(float(i) + 0.5, uGauge[2].x) + G * full_(p, vec2(0.5 + s * 0.13, 0.52), vec2(0.014, 0.09)) * step(float(i) + 0.5, uGauge[2].y); }
		c += G * (number(p, vec2(0.05, 0.10), 0.085, uGauge[2].x, 2) + number(p, vec2(0.80, 0.10), 0.085, uGauge[2].y, 2)) + W * number(p, vec2(0.80, 0.92), 0.075, uGauge[2].z, 2) + C * 0.7 * words(p, vec2(0.62, 0.92), 0.05, ivec4(15, 21, 27, -1));
		c += uGauge[3].y > 0.05 ? A * words(p, vec2(0.05, 0.92), 0.06, ivec4(11, 10, 34, -1)) : G * 0.7 * words(p, vec2(0.05, 0.92), 0.06, ivec4(27, 13, 34, -1));
	} else { // the read-out over the keys
		vec2 q = p * vec2(3.0, 1.0);
		c += G * (number(q, vec2(0.12, 0.5), 0.55, mod(uGauge[0].z * 57.29578 + 360.0, 360.0), 3) + number(q, vec2(1.55, 0.5), 0.55, uGauge[1].x * 0.1, 3)) + G * 0.6 * bar(q, vec2(1.44, 0.2), vec2(1.44, 0.8), 0.03);
	}
	return c * (0.94 + 0.06 * step(0.5, fract(p.y * 120.0)));
}`;
// place: '' in the open, SEAT for the cockpit, INDOORS for the hangar, MIRROR for the hangar as its floor shows it
const SURFACE_FS = place => COMMON + LIGHT + (place === 'SEAT' || place === 'INDOORS' ? DISPLAYS : '') + (place ? '\n#define ' + place + '\n' : '') + `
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
// Tilts the normal by a height that varies over the surface.
vec3 bumped(vec3 n, vec3 rel, float h) {
	vec3 px = dFdx(rel), py = dFdy(rel), rx = cross(py, n), ry = cross(n, px); float det = dot(px, rx);
	vec3 m = abs(det) * n - sign(det) * (dFdx(h) * rx + dFdy(h) * ry); float l = dot(m, m);
	return l > 1e-24 && l < 1e24 ? m / sqrt(l) : n; // at the very rim of a shape there may be no slope to measure
}
uniform sampler2D uMirror; uniform vec2 uPixel;
void main() {
#ifdef MIRROR
	if (vRel.z + uEye.z < 0.015) discard;
#endif
	vec3 base = vCol.rgb * vCol.rgb, n = normalize(vN), rel = vRel; float open_ = 1.0;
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
		bool stealth = metal > 0.05;
		if (stealth) u.x += 0.90 * abs(vLocal.y); // every edge runs parallel to the front of the wing, and sends its echo elsewhere
		float across_ = u.y / 0.80, strip = floor(across_), len = 1.3 + 2.2 * hash(vec2(strip, 8.0));
		float along_ = (u.x + 3.0 * hash(vec2(strip, 3.0))) / len;
		if (stealth && hash(vec2(strip, floor(along_ + 0.5))) > 0.45) along_ += abs(fract(u.y / 0.40) - 0.5) * 0.16 / len; // some are cut like saw teeth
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
		// Some panels carry a hatch with rounded corners and a row of fasteners around it.
		if (hash(cell + 57.0) > 0.70) {
			vec2 room_ = vec2(len, 0.80) * 0.5, q = abs((f - 0.5) * vec2(len, 0.80)) - vec2(min(room_.x * 0.5, 0.30), 0.17);
			if (stealth) q.x += abs(fract(u.y / 0.17) - 0.5) * 0.07;
			float edge_ = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.045, w_ = max(wide.x, wide.y);
			seam = max(seam, (1.0 - smoothstep(0.003, 0.007 + w_, abs(edge_))) * min(0.008 / w_, 1.0) * 0.85);
			seam = max(seam, close_ * 0.5 * step(abs(edge_ + 0.022), 0.005) * step(fract((u.x + u.y) / 0.06), 0.2));
		}
		float tone = hash(cell + 31.0), dirt = texture(uNoise, vec2(vLocal.x * 0.05, u.y * 0.9)).r, spot = texture(uNoise, u * 0.35).g;
		base *= (1.0 - 0.34 * seam) * (0.975 + 0.05 * tone) * (0.90 + 0.20 * dirt);
		n = bumped(n, rel, -0.0035 * seam + 0.0012 * (tone - 0.5) + 0.0010 * (spot - 0.5) * close_);
		if (stealth) { // the coating is laid on in sheets, each catching the light a little differently
			float grain = texture(uNoise, u * 3.1).a - 0.5;
			rough += grain * 0.10 * close_ + (hash(cell + 77.0) - 0.5) * 0.10; metal += (hash(cell + 41.0) - 0.5) * 0.10;
			base *= 1.0 + 0.05 * grain * close_;
		}
		base = mix(base, base * vec3(0.80, 0.78, 0.74), smoothstep(0.55, 0.9, spot) * 0.5); // grime
		base = mix(base, vec3(dot(base, vec3(0.33))) * 1.25, smoothstep(0.62, 0.30, spot) * 0.10); // sun-bleached
		rough = clamp(rough + (spot - 0.5) * 0.22 + (tone - 0.5) * 0.08 + seam * 0.2, 0.12, 1.0);
	} else if (kind == 4) { // metal that has been hot: straw, violet and blue bands
		float t = texture(uNoise, vec2(vLocal.x * 0.32, atan(vLocal.z, vLocal.y) * 0.6)).r * 0.7 + 0.35 * fract(vLocal.x * 0.37);
		vec3 tint = mix(vec3(1.0, 0.90, 0.74), mix(vec3(0.82, 0.72, 0.84), vec3(0.66, 0.78, 0.95), smoothstep(0.55, 0.8, t)), smoothstep(0.35, 0.6, t));
		base = mix(vec3(dot(base, vec3(0.30, 0.59, 0.11))), base, 0.90) * mix(vec3(1.0), tint, 0.30) * (0.85 + 0.3 * texture(uNoise, vLocal.xy * vec2(0.5, 3.0)).g);
		rough = clamp(rough + (t - 0.5) * 0.25, 0.12, 1.0);
	}
	else if (kind == 7) { // a display that is switched on
#if defined(SEAT) || defined(INDOORS)
		vec2 across = dFdx(vCol.rg), down_ = dFdy(vCol.rg); int which = int(vCol.b * 32.0 + 0.5);
		vec3 seen = vec3(0.0); // four looks at each pixel keep the small letters readable
		for (int i = 0; i < 4; ++i) seen += display_(vCol.rg + across * (float(i) * 0.25 - 0.375) + down_ * (float((i * 2) % 4 + i / 2) * 0.25 - 0.375), which);
		emit = seen * 0.25 * (1.5 - 0.9 * uNight);
#else
		emit = int(vCol.b * 32.0 + 0.5) > 5 ? vec3(0.012) : vec3(0.02, 0.10, 0.09);
#endif
		base = vec3(0.006); rough = 0.10; metal = 0.0;
	}
	float shine = 0.04;
	vec3 extra = kind == 3 || kind == 4 ? base * vec3(0.10, 0.13, 0.19) * uNight * (0.5 + 0.5 * n.z) : vec3(0.0); // moonlight, so that aircraft stand out at night
	if (kind == 9) { // tarmac and concrete in the open: stones, patches, sealed cracks; paint on it wears off
		vec2 u = vLocal.xy, cell = floor(u / vec2(9.0, 5.5)), q = abs(fract(u / vec2(9.0, 5.5)) - 0.5) * vec2(9.0, 5.5); float close_ = 1.0 - smoothstep(25.0, 160.0, dist), mid_ = 1.0 - smoothstep(200.0, 1100.0, dist);
		float fine = texture(uNoise, u / 1.3).r, mid = texture(uNoise, u / 7.0).g, wide = texture(uNoise, u / 43.0).r, line_ = texture(uNoise, u.yx / 23.0).r, h = hash(cell), painted = smoothstep(0.30, 0.38, dot(base, vec3(0.3, 0.6, 0.1)));
		float edge = max(q.x - 4.5 * (0.35 + 0.5 * fract(h * 17.0)), q.y - 2.75 * (0.4 + 0.45 * fract(h * 31.0))), patch_ = step(0.86, h) * step(edge, 0.0) * (1.0 - painted), seal = step(0.86, h) * (1.0 - smoothstep(0.03, 0.07 + fwidth(u.x), abs(edge)));
		float crack = (1.0 - smoothstep(0.004, 0.009 + fwidth(line_), abs(line_ - 0.5))) * smoothstep(0.56, 0.70, wide);
		vec3 worn = vec3(0.055, 0.057, 0.062);
		base = mix(base, worn, painted * smoothstep(0.50, 0.66, fine * 0.55 + mid * 0.45) * 0.75 * mid_);
		base *= mix(1.0, (0.72 + 0.56 * mid) * (0.85 + 0.30 * wide), mid_) * (1.0 + (fine - 0.5) * 0.7 * close_) * (1.0 - 0.38 * patch_ * mid_) * (1.0 - 0.42 * max(crack, seal) * (1.0 - painted) * mid_);
		rough = clamp(rough - 0.22 * patch_ + (fine - 0.5) * 0.3 * close_ - 0.35 * crack, 0.25, 1.0);
	}
#ifdef INDOORS
	if (kind == 8) { // the painted floor of the hangar: worn, a little wet, and it mirrors what stands on it
		vec2 u = vLocal.xy, slab = abs(fract(u / 6.0) - 0.5) * 6.0, w = fwidth(u);
		float joint = 1.0 - smoothstep(0.012, 0.030 + max(w.x, w.y), 3.0 - max(slab.x, slab.y)), wear = texture(uNoise, u / 9.0).r, stain = texture(uNoise, u.yx / 23.0).g, fine = texture(uNoise, u / 1.7).r;
		base *= (0.80 + 0.35 * wear) * (1.0 - 0.45 * joint) * mix(1.0, 0.72, smoothstep(0.60, 0.85, stain));
		rough = clamp(0.20 + 0.40 * smoothstep(0.35, 0.75, wear) + 0.15 * fine - 0.18 * smoothstep(0.62, 0.8, stain), 0.06, 0.9);
		n = normalize(n + vec3(texture(uNoise, u / 2.3).rg - 0.5, 0.0) * 0.012);
		vec2 at = gl_FragCoord.xy * uPixel + n.xy * 0.35; float blur = rough * 0.020 + 0.0006; vec3 sum = vec3(0.0); float all_ = 0.0, turn_ = hash(gl_FragCoord.xy) * 6.2832;
		for (int i = 0; i < 10; ++i) { float a = float(i) * 2.39996 + turn_, q = sqrt((float(i) + 0.5) / 10.0) * blur; vec3 k = texture(uMirror, at + vec2(cos(a), sin(a) * 1.7) * q).rgb; float g = 1.0 / (1.0 + 0.5 * max(k.r, max(k.g, k.b))); sum += k * g; all_ += g; } // weights that keep single bright points from sparkling
		sum *= 10.0 / all_;
		float F = 0.05 + 0.95 * pow(1.0 - max(dot(n, -normalize(rel)), 0.0), 5.0);
		extra = sum * 0.1 * F * (1.35 - rough);
		shine = 0.0;
	}
#endif
#ifdef SEAT
	open_ = mix(0.16, 1.0, smoothstep(-0.70, -0.06, vLocal.z - vEyeL.z)); // little light reaches the floor of a cockpit
	extra += base * vec3(0.10, 0.30, 0.26) * smoothstep(0.75, 0.15, length(vLocal - vEyeL - vec3(0.55, 0.0, -0.42))) * (0.25 + uNight); // the glow of the displays
#endif
	vec3 c = light(base, metal, rough, shine, n, rel, open_) + emit + extra;
	c = mix(c, vec3(2.4, 1.5, 0.8), vGlow.y * 0.30); // struck a moment ago
	c = haze(c, rel);
	o = vec4(dot(c, c) < 1e6 ? max(c, vec3(0.0)) : vec3(0.0), 1.0);
}`;

// Canopies and head-up displays. The result is laid over what is behind: a little tint, then reflections.
const GLASS_FS = COMMON + LIGHT + `
in vec3 vRel, vLocal, vN, vLN; in vec4 vCol, vMat; in vec2 vGlow; flat in vec3 vEyeL; out vec4 o;
void main() {
	bool within = !gl_FrontFacing;
	vec3 n = normalize(vN) * (within ? -1.0 : 1.0), V = -normalize(vRel), R = reflect(-V, n), H = normalize(uSunDir + V);
	float F = 0.09 + 0.91 * pow(1.0 - max(dot(n, V), 0.0), 4.0), lit = shade(vRel, n) * clouded(vRel);
	float a = (within ? 0.04 : 0.26) + 0.45 * F * (within ? 0.3 : 1.0);
	vec3 coat = vCol.rgb * vCol.rgb, c = coat * ambient(n) * (within ? 0.04 : 0.16);
	c += mirrored(R, 0.05) * mix(vec3(1.0), coat * 2.2, 0.5) * F * (within ? 0.25 : 1.35);
	c += uSun * uSunPower * lit * pow(max(dot(n, H), 0.0), 900.0) * (within ? 1.5 : 14.0);
	if (uOutdoors < 0.5) c += lamps(vRel, R, 0.04) * F * (within ? 0.2 : 0.9);
	if (within) { // hair-fine scratches light up in a ring around the sun, and the panel shows faintly in the glass
		float s = max(dot(-V, uSunDir), 0.0), ring_ = texture(uNoise, vLocal.xz * vec2(1.1, 7.0)).a * texture(uNoise, vLocal.xy * 2.3).r;
		c += uSun * uSunPower * lit * (pow(s, 60.0) * (0.10 + 0.9 * ring_) + pow(s, 6.0) * 0.025);
	}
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
	if (uEye.z > uShore && (uShore - world.z) * dist > mix(55.0, 8.0, uNight) * max(-rel.z, 0.001)) { o = vec4(uWater * 0.3, 1.0); return; } // so much sea lies in front that nothing of the bed is seen
	if (uEye.z > uShore && world.z < uShore - 0.15 && dist > 250.0) { // under shallow water a plain bed is enough: the waves break up anything finer
		vec3 bed = vec3(0.0); float all_ = 0.0;
		for (int i = 0; i < 4; ++i) { bed += mix(uLayerA[i].rgb, uLayerB[i].rgb, 0.4) * vMix[i]; all_ += vMix[i]; }
		bed = mix(bed / max(all_, 0.01) * (0.5 + texture(uNoise, world.xy / 730.0).g), vec3(0.035, 0.085, 0.076), 0.35 + 0.55 * smoothstep(uShore, uShore - 6.0, world.z));
		o = vec4(bed * (uSun * uSunPower * 2.5 * max(dot(n, uSunDir), 0.0) * (1.0 - 0.72 * smoothstep(0.55, 1.0, uCover)) + ambient(n)), 1.0); return; // the water adds the haze and the shade of clouds
	}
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
	// Farmland on low, level ground: crops in rows, bare earth, hedges between the fields.
	float farm = used.g * smoothstep(0.970, 0.990, n.z) * smoothstep(uShore + 3.0, uShore + 8.0, world.z) * (1.0 - smoothstep(110.0, 190.0, world.z)) * smoothstep(0.44, 0.52, big.r + (b.g - 0.5) * 0.25);
	if (farm > 0.01) {
		vec2 t = vec2(world.x * 0.913 + world.y * 0.407, world.y * 0.913 - world.x * 0.407); float row = floor(t.y / 170.0); t.x += 310.0 * fract(sin(row * 78.233) * 437.585);
		vec2 field = vec2(floor(t.x / 250.0), row), side = (0.5 - abs(fract(t / vec2(250.0, 170.0)) - 0.5)) * vec2(250.0, 170.0);
		float h = fract(sin(dot(field, vec2(12.9898, 78.233))) * 43758.5453), hedge = min(side.x, side.y);
		vec3 crop = h < 0.45 ? mix(vec3(0.055, 0.105, 0.026), vec3(0.115, 0.165, 0.050), h * 2.2) : (h < 0.75 ? mix(vec3(0.36, 0.27, 0.10), vec3(0.25, 0.21, 0.09), (h - 0.45) * 3.3) : vec3(0.155, 0.100, 0.062));
		crop *= (0.80 + 0.40 * mid.g) * (1.0 + 0.22 * sin((fract(h * 7.0) > 0.5 ? t.x : t.y) * 1.9) * k0);
		crop = mix(crop, vec3(0.030, 0.055, 0.018), 1.0 - smoothstep(2.5, 5.0, hedge));
		base = mix(base, crop, farm * 0.88);
	}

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
	o = vec4(haze(light(base, 0.0, max(rough, 0.06), shine, n, rel, 1.0), rel), 1.0);
}`;

// The exhaust: a volume of burning gas, walked through from front to back inside a cylinder that is 16 nozzle
// radii long. Lengths below are in nozzle radii: x down the stream, yz across it. vGlow: how hard it burns; 1: a rocket.
const FLAME_FS = COMMON + `
in vec3 vRel, vLocal, vN, vLN; in vec4 vCol, vMat; in vec2 vGlow; flat in vec3 vEyeL; out vec4 o; uniform sampler2D uDepth; uniform vec2 uPixel;
vec3 burning(vec3 q, float burn, float rocket) {
	float s = q.x, r = length(q.yz), w = atan(q.z, q.y) / 6.28318;
	float n = textureLod(uNoise, vec2(s * 0.055 - uTime * 2.3, w * 2.0 + s * 0.02), 0.0).r, m = textureLod(uNoise, vec2(s * 0.16 - uTime * 4.1, w * 3.0), 0.0).g;
	float gas = 0.6 * n + 0.4 * m, reach = mix(mix(2.4, 11.5, burn), 13.0, rocket) * (0.86 + 0.28 * gas), u = clamp(s / reach, 0.0, 1.0), out_ = smoothstep(-0.25, 0.1, s);
	float edge = 0.86 * (1.0 - 0.80 * pow(max(u, 1e-5), 1.25)) + (gas - 0.5) * 0.26 * smoothstep(0.05, 0.7, u);
	float fade = pow(max(1.0 - u, 1e-5), 1.1) * burn, body = (1.0 - smoothstep(edge * 0.30, edge, r)) * fade, off = (r - edge * 0.90) / (0.10 + 0.16 * u), skin = exp(-off * off) * fade;
	float torn = mix(1.0, smoothstep(0.22, 0.75, gas) * 1.8, smoothstep(0.05, 0.6, u));
	vec3 c = body * mix(vec3(0.14, 0.20, 0.80), vec3(1.0, 0.34, 0.09), smoothstep(0.02, 0.42, u)) * 0.20 * torn;
	c += skin * mix(vec3(0.50, 0.20, 0.34), vec3(1.0, 0.33, 0.07), smoothstep(0.0, 0.20, u)) * 0.42 * torn;
	c += (1.0 - smoothstep(0.0, edge * 0.62, r)) * pow(max(1.0 - u, 1e-5), 2.6) * burn * vec3(1.0, 0.58, 0.28) * 0.75; // one smooth, hot core
	c = mix(c, (body * vec3(1.0, 0.62, 0.30) * 1.4 + skin * vec3(1.0, 0.40, 0.12)) * torn, rocket);
	c *= out_;
	c += (1.0 - out_) * (1.0 - smoothstep(0.75, 0.95, r)) * (0.10 + 0.9 * smoothstep(0.3, 0.8, r)) * vec3(1.0, 0.36, 0.10) * (0.05 + 0.75 * burn) * (0.6 + 0.8 * m); // fire inside the pipe
	return c;
}
void main() {
	float burn = smoothstep(0.58, 1.22, vGlow.x), rocket = step(0.5, vGlow.y);
	vec3 E = vEyeL, D = vLocal - E; // the cylinder has the nozzle's radius for its unit across, and 16 of them along
	E.x *= -16.0; D.x *= -16.0;
	float a = dot(D.yz, D.yz), b = dot(E.yz, D.yz), h = b * b - a * (dot(E.yz, E.yz) - 1.5);
	if (h <= 0.0 || a < 1e-9) discard;
	h = sqrt(h);
	float x0 = (-1.6 - E.x) / D.x, x1 = (15.9 - E.x) / D.x, t0 = max(max((-b - h) / a, min(x0, x1)), 0.0), t1 = min((-b + h) / a, max(x0, x1));
	float z = textureLod(uDepth, gl_FragCoord.xy * uPixel, 0.0).r * 2.0 - 1.0;
	t1 = min(t1, uProj.w / (z - uProj.z) / max(dot(vRel, uFwd), 0.01)); // up to the first solid thing
	if (t1 <= t0) discard;
	const int N = 30;
	float dt = (t1 - t0) / float(N), t = t0 + dt * hash(gl_FragCoord.xy + fract(uTime) * 61.0), run = dt * length(D);
	vec3 c = vec3(0.0);
	for (int i = 0; i < N; ++i, t += dt) c += burning(E + D * t, burn, rocket) * run;
	float top = max(max(c.r, c.g), c.b) + 1e-4;
	float seen = (1.0 - exp(-top * 0.8)) * exp(-length(vRel) / uHaze);
	o = vec4(pow(c / top, vec3(1.45)) * seen * (1.2 + 2.6 * max(burn, rocket)) * (0.6 + 0.9 * seen), seen * 0.92); // dense fire hides what is behind it, or it would drown in daylight
}`;

const WATER_FS = COMMON + `
in vec3 vRel, vLocal, vN, vLN; in vec4 vCol, vMat; in vec2 vGlow; out vec4 o; uniform sampler2D uDepth, uScene; uniform vec2 uPixel; uniform float uTrace;
float away(vec2 at) { float z = textureLod(uDepth, at, 0.0).r * 2.0 - 1.0; return uProj.w / (z - uProj.z); } // depth of what was drawn there
vec2 place(vec3 q) { vec4 c = project(q); return c.xy / c.w * 0.5 + 0.5; }
// Follows the mirrored line of sight over the picture until it meets something that is already drawn.
vec4 mirroredScene(vec3 from, vec3 d) {
	float t = 4.0 + length(from) * 0.004, last = 0.0, jitter = 0.75 + 0.5 * hash(gl_FragCoord.xy);
	for (int i = 0; i < 26; ++i) {
		vec3 q = from + d * t; float z = dot(q, uFwd); vec2 at = place(q);
		if (z < 1.0 || min(at.x, at.y) < 0.0 || max(at.x, at.y) > 1.0) break;
		float s = away(at);
		if (z > s && z - s < 40.0 + (t - last) * 1.6) {
			float a = last, b = t;
			for (int k = 0; k < 5; ++k) { float m = 0.5 * (a + b); vec3 e = from + d * m; if (dot(e, uFwd) > away(place(e))) b = m; else a = m; }
			at = place(from + d * b);
			vec2 rim = smoothstep(vec2(0.0), vec2(0.08), min(at, 1.0 - at));
			return vec4(textureLod(uScene, at, 0.0).rgb, rim.x * rim.y);
		}
		last = t; t *= 1.0 + 0.36 * jitter;
	}
	return vec4(0.0);
}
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
	// Near a shore the bed shows through, and the swell breaks.
	vec2 here_ = gl_FragCoord.xy * uPixel, bent = here_ + n.xy * vec2(0.05, 0.05) * exp(-dist / 400.0);
	float surface_ = dot(rel, uFwd), bed = away(bent); if (bed < surface_) { bent = here_; bed = away(here_); }
	float path = max(bed - surface_, 0.0) / max(surface_, 1.0) * dist, down = path * V.z;
	vec3 body = deep;
	if (path < 160.0) body = mix(deep, textureLod(uScene, bent, 0.0).rgb * vec3(0.72, 0.95, 0.92), exp(-path * vec3(0.16, 0.060, 0.075)));
	vec3 flat_ = normalize(vec3(n.xy * 0.35, 1.0)), way = reflect(-V, flat_); way.z = max(way.z, 0.02);
	vec3 seen_ = sky(normalize(R)); vec4 hit_ = uTrace > 0.5 ? mirroredScene(rel, normalize(way)) : vec4(0.0); seen_ = mix(seen_, hit_.rgb, hit_.a);
	float shade_ = clouded(rel), dull_ = mix(0.72, 1.0, shade_);
	vec3 col = mix(body * dull_, seen_, clamp(F * mix(0.72, 0.95, patch_), 0.0, 1.0));
	float s = max(dot(normalize(R), uSunDir), 0.0), wide = 1.0 - k1;
	col += uSun * uSunPower * (pow(s, mix(700.0, 160.0, wide)) * mix(9.0, 1.6, wide) + pow(s, 40.0) * 0.22) * (0.6 + 0.8 * patch_) * (1.0 - 0.85 * smoothstep(0.7, 1.0, uCover)) * (1.0 - hit_.a) * shade_;
	float surf = smoothstep(3.2, 0.2, down + 1.3 * sin(uTime * 0.7 + texture(uNoise, p / 190.0).r * 14.0)) * smoothstep(0.35, 0.75, texture(uNoise, p / 9.0 + a * 0.5).r + 0.25) * step(path, 160.0);
	float crest = smoothstep(0.80 - 0.20 * uStorm, 1.0, texture(uNoise, p / 53.0 + a * 0.3).r) * smoothstep(0.35, 0.8, patch_ + 0.4 * uStorm) * k1;
	col += (uHorizon * 0.5 + uSun * uSunPower * 0.5) * max(crest * (0.45 + 0.6 * uStorm), surf * 1.1) * day * dull_;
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
in vec3 vRel; in vec2 vUv; in vec4 vC; in vec2 vS; out vec4 o; uniform sampler2D uDepth, uClouds, uCloudDist; uniform vec2 uPixel; uniform float uVeil;
void main() {
	int kind = int(vS.x + 0.001); float seed = fract(vS.x), r = length(vUv), a = 0.0; vec3 c = vC.rgb;
	if (kind == 0) { vec2 w = texture(uNoise, vUv * 0.10 + seed * 3.3).rg - 0.5; float n = texture(uNoise, vUv * 0.16 + seed * 9.7 + w * 0.12).r * 0.56 + texture(uNoise, vUv * 0.42 + seed * 5.1 + w * 0.20).g * 0.34 + texture(uNoise, vUv * 1.10 + seed * 2.7 + w * 0.30).r * 0.20;
		a = smoothstep(1.0, 0.36, r + (n - 0.55) * 1.35 + 0.20 * (1.0 - clamp(vC.a, 0.0, 1.0))) * (1.0 - smoothstep(0.86, 1.0, r)); // thinning smoke breaks up from its edge c *= 0.75 + 0.5 * n;
		// Smoke is round: the side towards the sun is lit. Fire is brightest in its folds.
		vec2 e = vec2(dot(dFdx(vUv), vUv), dot(dFdy(vUv), vUv)); e = e / max(length(e), 1e-6) * min(r, 0.95);
		vec3 N = uRight * e.x + uUp * e.y - uFwd * sqrt(1.0 - dot(e, e)); float l = dot(N, uSunDir) * 0.5 + 0.5; float burn = pow(clamp(n * 1.65, 0.0, 1.7), 2.6);
		c = mix(c * (0.45 + 0.95 * l * (0.6 + 0.8 * n)), burn * max(c.r, max(c.g, c.b)) * mix(mix(vec3(1.0, 0.11, 0.010), vec3(1.0, 0.50, 0.15), clamp(burn * 0.60, 0.0, 1.0)), vec3(1.0, 0.80, 0.48), clamp(burn * 0.55 - 0.65, 0.0, 1.0)), smoothstep(0.1, 0.5, vS.y)); }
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
	if (uVeil > 0.5) { vec2 at = gl_FragCoord.xy * uPixel; float d = length(vRel); a *= 1.0 - texture(uClouds, at).a * smoothstep(0.0, 400.0, d - texture(uCloudDist, at).r); } // hidden by the clouds in front
	float f = murk(vRel);
	if (kind != 5) c = mix(c, uFog * (1.0 - vS.y), f * (1.0 - 0.6 * vS.y));
	o = vec4(c * a, a * (1.0 - vS.y));
}`;

const SHADOW_VS = `#version 300 es
precision highp float;
layout(location=0) in vec3 aPos; layout(location=4) in vec3 iPos; layout(location=5) in vec4 iRot; layout(location=6) in vec3 iScale;
uniform vec3 uShadowC, uShadowX, uShadowY; uniform vec4 uShadowZ;
vec3 turn(vec4 q, vec3 v) { vec3 t = 2.0 * cross(q.xyz, v); return v + q.w * t + cross(q.xyz, t); }
void main() { vec3 p = iPos + turn(iRot, aPos * iScale) - uShadowC; gl_Position = vec4(dot(p, uShadowX), dot(p, uShadowY), -dot(p, uShadowZ.xyz) * uShadowZ.w, 1.0); }`;
// The wide shadow map: buildings, which never move.
const FAR_SHADOW_VS = `#version 300 es
precision highp float; layout(location=0) in vec3 aPos; uniform vec3 uOffset, uShadowX, uShadowY, uSunDir; uniform vec4 uFarK;
void main() { vec3 p = aPos + uOffset; gl_Position = vec4(dot(p, uShadowX) * uFarK.x, dot(p, uShadowY) * uFarK.x, -dot(p, uSunDir) * uFarK.y, 1.0); }`;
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
// Volumetric clouds: a march through a layer of density, at reduced resolution.
const CLOUD_FS = COMMON + `
in vec2 vUv; layout(location=0) out vec4 o; layout(location=1) out vec4 oDist; uniform sampler2D uDepth; uniform highp sampler3D uShape; uniform float uSteps, uTick;
float density(vec3 p, float map, bool fine) {
	float h = (p.z - uBase) / (uTop - uBase);
	if (h <= 0.0 || h >= 1.0) return 0.0;
	// The map says how much cloud may stand here; the billows decide where it does. Thin clouds stay low.
	float tall = mix(0.35, 1.0, map * map), room_ = map * smoothstep(0.0, 0.07, h) * (1.0 - smoothstep(tall * 0.35, tall, h));
	if (room_ <= 0.02) return 0.0;
	vec3 q = p + vec3(9.0, 4.0, -1.5) * uTime;
	vec4 n = textureLod(uShape, q / vec3(3100.0, 3100.0, 2300.0), 0.0);
	float billow = clamp((n.r - 0.44) * 2.1, 0.0, 1.0), d = clamp((billow - 1.0 + room_) / (0.35 + 0.65 * room_) * 1.7, 0.0, 1.0);
	if (fine && d > 0.0) { vec4 e = textureLod(uShape, q / 640.0 + 0.3, 0.0); d = clamp(d - (1.0 - d) * (e.g * 0.45 + e.b * 0.32 + e.a * 0.23) * 0.55, 0.0, 1.0); }
	return d;
}
float lobe(float c, float g) { return (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * c, 1.5); }
void main() {
	vec2 q = vUv * 2.0 - 1.0; vec3 d = normalize(uFwd + uRight * q.x / uProj.x + uUp * q.y / uProj.y);
	float z = texture(uDepth, vUv).r * 2.0 - 1.0, wall = z > 0.999999 ? 1e6 : uProj.w / (z - uProj.z) / max(dot(d, uFwd), 0.05);
	o = vec4(0.0); oDist = vec4(60000.0);
	float a = (uBase - uEye.z) / d.z, b = (uTop - uEye.z) / d.z, t0 = max(min(a, b), 0.0), t1 = min(max(a, b), min(wall, 60000.0));
	bool within = uEye.z > uBase && uEye.z < uTop;
	if (within) t0 = 0.0;
	if (t1 <= t0 || (!within && a < 0.0 && b < 0.0)) return;
	float c = dot(d, uSunDir), glow = mix(lobe(c, 0.78), lobe(c, -0.25), 0.45) * 0.55 + 0.45;
	vec3 sun = uSun * uSunPower * 2.3, top_ = ambient(vec3(0.0, 0.0, 1.0)) * 1.05, low = mix(ambient(vec3(0.0, 0.0, -1.0)), top_, 0.45);
	float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + uTick * 0.61803), T = 1.0, sum = 0.0, far_ = 0.0, t = t0, empty = 0.0;
	vec3 L = vec3(0.0);
	float dt = 45.0 + t0 * 0.012; t += dt * jitter;
	for (float i = 0.0; i < uSteps && t < t1; ++i) {
		dt = 45.0 + t * 0.014;
		vec3 p = uEye + d * t; float map = weather(p.xy), n = map > 0.0 ? density(p, map, t < 14000.0) : 0.0;
		if (n > 0.0) {
			float tau = 0.0, s = 55.0;
			for (int k = 0; k < 4; ++k) { vec3 e = p + uSunDir * s; tau += density(e, k < 2 ? map : weather(e.xy), false) * s * (k == 0 ? 1.0 : 0.62); s *= 2.1; }
			float k = n * 0.030, step_ = 1.0 - exp(-k * dt), h = (p.z - uBase) / (uTop - uBase);
			float shade_ = exp(-tau * 0.017) * glow + 0.34 * exp(-tau * 0.0048) + 0.10; // light that has been scattered many times gets deeper
			shade_ *= mix(1.0, 1.0 - exp(-n * 9.0), 0.40);
			L += T * step_ * (sun * shade_ * 0.86 + mix(low, top_, h));
			far_ += T * step_ * t; sum += T * step_;
			T *= 1.0 - step_;
			if (T < 0.015) { T = 0.0; break; }
			t += dt;
		} else t += dt * (map > 0.0 ? 1.0 : 2.2);
	}
	if (sum < 1e-4) return;
	far_ /= sum; float cover_ = (1.0 - T) * (1.0 - smoothstep(38000.0, 58000.0, far_));
	vec3 col = haze(L / sum + vec3(0.6, 0.7, 0.95) * uFlash * 0.6, d * far_);
	o = vec4(col * cover_, cover_); oDist = vec4(far_);
}`;
// Blends the clouds of this frame with those of the frames before, moved to where they are seen now.
const CLOUD_BLEND_FS = COMMON + `
in vec2 vUv; out vec4 o; uniform sampler2D uNow, uNowDist, uBefore; uniform vec3 uEye0, uRight0, uUp0, uFwd0; uniform vec2 uLens0; uniform float uKeep;
void main() {
	vec2 q = vUv * 2.0 - 1.0; vec3 d = normalize(uFwd + uRight * q.x / uProj.x + uUp * q.y / uProj.y);
	ivec2 at = ivec2(gl_FragCoord.xy), top_ = textureSize(uNow, 0) - 1; vec4 now = texelFetch(uNow, at, 0), lo = now, hi = now, mean = vec4(0.0); float dist = 60000.0;
	for (int i = 0; i < 9; ++i) { ivec2 e = clamp(at + ivec2(i % 3 - 1, i / 3 - 1), ivec2(0), top_); vec4 c = texelFetch(uNow, e, 0); lo = min(lo, c); hi = max(hi, c); mean += c / 9.0; dist = min(dist, texelFetch(uNowDist, e, 0).r); }
	vec3 p = uEye + d * dist - uEye0; float z = dot(p, uFwd0); vec2 uv = vec2(dot(p, uRight0) * uLens0.x, dot(p, uUp0) * uLens0.y) / max(z, 0.01) * 0.5 + 0.5;
	float ok = uKeep * step(0.01, z) * step(0.0, min(uv.x, uv.y)) * step(max(uv.x, uv.y), 1.0);
	vec4 pad = (hi - lo) * 0.25;
	o = mix(mix(now, mean, 0.35), clamp(texture(uBefore, uv), lo - pad, hi + pad), 0.90 * ok);
}`;
// Lays them over the picture. Near the edges of things in front, only samples from the same depth count.
const CLOUD_OVER_FS = COMMON + `
in vec2 vUv; out vec4 o; uniform sampler2D uNow, uDepth;
float away(float z) { return z > 0.999999 ? 1e5 : uProj.w / (z * 2.0 - 1.0 - uProj.z); }
void main() {
	vec2 size = vec2(textureSize(uNow, 0)), at = vUv * size - 0.5, f = fract(at); ivec2 k = ivec2(floor(at)), top_ = textureSize(uNow, 0) - 1;
	float here = away(texelFetch(uDepth, ivec2(gl_FragCoord.xy), 0).r), all = 0.0; vec4 c = vec4(0.0);
	for (int i = 0; i < 4; ++i) {
		ivec2 e = clamp(k + ivec2(i & 1, i >> 1), ivec2(0), top_);
		float there = away(texture(uDepth, (vec2(e) + 0.5) / size).r), w = ((i & 1) == 1 ? f.x : 1.0 - f.x) * (i > 1 ? f.y : 1.0 - f.y) + 1e-3;
		w *= 1.0 / (0.02 + abs(there - here) / here); c += texelFetch(uNow, e, 0) * w; all += w;
	}
	o = c / all;
}`;
// Ambient occlusion: how much of the sky each place loses to what stands around it.
const AO_FS = `#version 300 es
precision highp float; in vec2 vUv; out vec4 o; uniform sampler2D uDepth; uniform vec4 uProj; uniform float uReach, uLimit, uTick;
// This picture is smaller than the depth, so places fall right between its pixels: take the middle of one, always the same.
vec3 at(vec2 uv) { vec2 all = vec2(textureSize(uDepth, 0)); uv = (floor(uv * all + 0.01) + 0.5) / all; float z = textureLod(uDepth, uv, 0.0).r * 2.0 - 1.0, w = uProj.w / (z - uProj.z); return vec3((uv * 2.0 - 1.0) / uProj.xy, 1.0) * w; }
void main() {
	float z = textureLod(uDepth, vUv, 0.0).r;
	if (z > 0.999999) { o = vec4(1.0); return; }
	vec2 px = 1.0 / vec2(textureSize(uDepth, 0)); vec3 p = at(vUv);
	vec3 a = at(vUv + vec2(px.x, 0.0)) - p, b = p - at(vUv - vec2(px.x, 0.0)), c = at(vUv + vec2(0.0, px.y)) - p, d = p - at(vUv - vec2(0.0, px.y));
	vec3 n = normalize(cross(abs(a.z) < abs(b.z) ? a : b, abs(c.z) < abs(d.z) ? c : d)); if (dot(n, p) > 0.0) n = -n;
	float reach = uReach * max(1.0, p.z * 0.012), r = min(reach * uProj.y * 0.5 / p.z, 0.10), sum = 0.0, turn = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) * 6.2832;
	if (r < px.y * 1.5 || p.z > uLimit) { o = vec4(1.0); return; }
	for (int i = 0; i < 12; ++i) {
		float t = (float(i) + 0.5) / 12.0, g = float(i) * 2.39996 + turn; vec3 v = at(vUv + vec2(cos(g) * uProj.x / uProj.y, sin(g)) * r * t) - p; float l2 = dot(v, v);
		sum += max(dot(v, n) / sqrt(l2 + 1e-9) - 0.08, 0.0) * smoothstep(reach * reach * 1.6, 0.0, l2);
	}
	o = vec4(clamp(1.0 - sum / 12.0 * 2.5, 0.0, 1.0));
	o = mix(vec4(1.0), o, smoothstep(uLimit, uLimit * 0.5, p.z));
}`;
const AO_OVER_FS = `#version 300 es
precision highp float; in vec2 vUv; out vec4 o; uniform sampler2D uSrc, uDepth; uniform vec4 uProj; uniform float uCut;
float away(float z) { return uProj.w / (z * 2.0 - 1.0 - uProj.z); }
void main() {
	float z = texelFetch(uDepth, ivec2(gl_FragCoord.xy), 0).r; if (z > uCut) discard;
	vec2 px = 1.0 / vec2(textureSize(uSrc, 0)), all_ = vec2(textureSize(uDepth, 0)); float here = away(z), sum = 0.0, all = 0.0;
	for (int i = 0; i < 16; ++i) { vec2 uv = vUv + (vec2(float(i & 3), float(i >> 2)) - 1.5) * px; float w = 1.0 / (0.02 + abs(away(textureLod(uDepth, (floor(uv * all_ + 0.01) + 0.5) / all_, 0.0).r) - here) / here); sum += textureLod(uSrc, uv, 0.0).r * w; all += w; }
	float k = sum / all; o = vec4(mix(vec3(0.02, 0.025, 0.03), vec3(1.0), k), 1.0);
}`;
// The camera's own effects: streaks when it turns or rushes on, and air that shimmers behind hot nozzles.
const LENS_FS = COMMON + `
in vec2 vUv; out vec4 o; uniform sampler2D uSrc, uDepth, uSeat; uniform vec3 uEye0, uRight0, uUp0, uFwd0; uniform vec2 uLens0; uniform float uBlur, uNear; uniform vec4 uJet[6], uJetK[6];
void main() {
	vec2 uv = vUv; float aspect = uProj.y / uProj.x;
	float z = texture(uDepth, uv).r * 2.0 - 1.0, w = uProj.w / (z - uProj.z);
	for (int i = 0; i < 6; ++i) { // a cone of hot gas: from, to; widths, strength, depth
		if (uJetK[i].z <= 0.0) continue;
		vec2 a = uJet[i].xy * vec2(aspect, 1.0), b = uJet[i].zw * vec2(aspect, 1.0), p = vUv * vec2(aspect, 1.0), d = b - a; float t = clamp(dot(p - a, d) / max(dot(d, d), 1e-6), 0.0, 1.0);
		float r = mix(uJetK[i].x, uJetK[i].y, t), k = smoothstep(1.0, 0.2, length(p - a - d * t) / r) * (1.0 - t * t) * smoothstep(0.0, 0.10, t) * step(uJetK[i].w - 1.0, w);
		vec2 s = texture(uNoise, p * 0.16 / r * vec2(0.45) + vec2(0.0, uTime * 1.9)).rg - 0.5;
		uv += s * k * uJetK[i].z * min(r, 0.12) * 0.26;
	}
	vec3 c = texture(uSrc, uv).rgb;
	if (uBlur > 0.0 && w > uNear && texture(uSeat, vUv).r > 0.999999) {
		w = min(w, 60000.0);
		vec3 p = uEye - uEye0 + (uFwd + uRight * (vUv.x * 2.0 - 1.0) / uProj.x + uUp * (vUv.y * 2.0 - 1.0) / uProj.y) * w; float z0 = dot(p, uFwd0);
		vec2 v = z0 > 0.1 ? (vUv - (vec2(dot(p, uRight0) * uLens0.x, dot(p, uUp0) * uLens0.y) / z0 * 0.5 + 0.5)) * uBlur : vec2(0.0); float l = length(v); v *= min(1.0, 0.030 / max(l, 1e-5));
		if (l > 0.0010) {
			float all = 1.0, j = hash(gl_FragCoord.xy + uTime) - 0.5;
			for (int i = 0; i < 9; ++i) {
				vec2 at = uv + v * ((float(i) + 0.5 + j) / 9.0 - 0.5); float zz = texture(uDepth, at).r * 2.0 - 1.0, ok = step(uNear, uProj.w / (zz - uProj.z)) * step(0.999999, texture(uSeat, at).r);
				c += min(texture(uSrc, at).rgb, vec3(16.0)) * ok; all += ok;
			}
			c /= all;
		}
	}
	o = vec4(c, 1.0);
}`;
const FINAL_FS = `#version 300 es
precision highp float; in vec2 vUv; out vec4 o; uniform sampler2D uSrc, uB0, uB1, uB2, uRays; uniform float uExposure, uTime, uHeat, uShafts;
// The film curve of the Academy (ACES), in the fit by S. Hill.
vec3 film(vec3 x) {
	const mat3 A = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777), B = mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602);
	x = A * x * 1.02; x = (x * (x + 0.0245786) - 0.000090537) / (x * (0.983729 * x + 0.4329510) + 0.238081);
	return clamp(B * x, 0.0, 1.0);
}
void main() {
	vec2 uv = vUv; uv.x += sin(uv.y * 190.0 + uTime * 5.0) * sin(uv.y * 71.0 - uTime * 3.1) * 0.0009 * uHeat * smoothstep(0.62, 0.40, abs(uv.y - 0.42) * 2.0);
	vec3 c = texture(uSrc, uv).rgb + texture(uB0, uv).rgb * 0.16 + texture(uB1, uv).rgb * 0.20 + texture(uB2, uv).rgb * 0.24;
	if (uShafts > 0.0) c += texture(uRays, uv).rgb * uShafts;
	c *= uExposure;
	float peak = max(max(c.r, c.g), max(c.b, 0.0001));
	c = mix(film(c), c / peak * film(vec3(peak)), 0.30);
	c = mix(vec3(dot(c, vec3(0.30, 0.59, 0.11))), c, 1.06);
	vec2 q = vUv - 0.5; c *= 1.0 - dot(q, q) * 0.52;
	c = pow(c, vec3(1.0 / 2.2)) + (fract(sin(dot(gl_FragCoord.xy + uTime, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) * 0.012;
	o = vec4(c, 1.0);
}`;

// Smooths what is left of jagged edges and glitter, and sharpens the rest a little (after T. Lottes, FXAA).
const EDGE_FS = `#version 300 es
precision highp float; in vec2 vUv; out vec4 o; uniform sampler2D uSrc; uniform vec2 uPixel;
float l(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
	vec3 m = texture(uSrc, vUv).rgb, a = texture(uSrc, vUv + vec2(-0.5, -0.5) * uPixel).rgb, b = texture(uSrc, vUv + vec2(0.5, -0.5) * uPixel).rgb, c = texture(uSrc, vUv + vec2(-0.5, 0.5) * uPixel).rgb, d = texture(uSrc, vUv + vec2(0.5, 0.5) * uPixel).rgb;
	float A = l(a), B = l(b), C = l(c), D = l(d), M = l(m), lo = min(M, min(min(A, B), min(C, D))), hi = max(M, max(max(A, B), max(C, D)));
	if (hi - lo < max(0.045, hi * 0.13)) { o = vec4(clamp(m + (m - (a + b + c + d) * 0.25) * 0.55, 0.0, 1.0), 1.0); return; }
	vec2 way = vec2(-((A + B) - (C + D)), (A + C) - (B + D)); way = clamp(way / (min(abs(way.x), abs(way.y)) + max((A + B + C + D) * 0.031, 0.008)), -8.0, 8.0) * uPixel;
	vec3 p = 0.5 * (texture(uSrc, vUv + way * (1.0 / 3.0 - 0.5)).rgb + texture(uSrc, vUv + way * (2.0 / 3.0 - 0.5)).rgb), q = p * 0.5 + 0.25 * (texture(uSrc, vUv - way * 0.5).rgb + texture(uSrc, vUv + way * 0.5).rgb);
	o = vec4(l(q) < lo || l(q) > hi ? p : q, 1.0);
}`;
