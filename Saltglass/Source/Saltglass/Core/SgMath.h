// SALTGLASS core - vector maths, colour and random numbers.
//
// Everything under Core/ is plain C++17 with no engine dependency, no exceptions and no RTTI, so the
// same files compile inside Unreal, inside the headless tests and inside the browser preview.
//
// Axes match Unreal: X forward, Y right, Z up (left-handed). Distances are metres (Unreal uses cm).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace sg {

constexpr float kPi = 3.14159265358979f;
constexpr float kTau = kPi * 2.0f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr float kGravity = 9.81f;

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float saturate(float v) { return clampf(v, 0.0f, 1.0f); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float invLerp(float a, float b, float v) { return a == b ? 0.0f : saturate((v - a) / (b - a)); }
inline float smooth01(float t) { t = saturate(t); return t * t * (3.0f - 2.0f * t); }
inline float smoothstep(float a, float b, float v) { return smooth01(invLerp(a, b, v)); }
inline float signf(float v) { return v < 0.0f ? -1.0f : 1.0f; }
inline float fractf(float v) { return v - std::floor(v); }
// Move towards a target by at most maxDelta.
inline float approach(float cur, float target, float maxDelta) {
	return cur < target ? std::min(cur + maxDelta, target) : std::max(cur - maxDelta, target);
}
// Frame-rate independent exponential smoothing.
inline float damp(float cur, float target, float lambda, float dt) { return lerpf(cur, target, 1.0f - std::exp(-lambda * dt)); }
inline float wrapPi(float a) {
	a = std::fmod(a + kPi, kTau);
	return a < 0.0f ? a + kPi : a - kPi;
}

struct Vec2 {
	float x = 0.0f, y = 0.0f;
	Vec2() = default;
	Vec2(float ax, float ay) : x(ax), y(ay) {}
	Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
	Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
	Vec2 operator*(float s) const { return {x * s, y * s}; }
};
inline float dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
inline float length(const Vec2& a) { return std::sqrt(dot(a, a)); }
inline Vec2 lerp(const Vec2& a, const Vec2& b, float t) { return a + (b - a) * t; }
inline Vec2 normalize(const Vec2& a) { const float l = length(a); return l > 1e-6f ? a * (1.0f / l) : Vec2(1.0f, 0.0f); }
inline Vec2 dirFromAngle(float a) { return {std::cos(a), std::sin(a)}; }

struct Vec3 {
	float x = 0.0f, y = 0.0f, z = 0.0f;
	Vec3() = default;
	Vec3(float ax, float ay, float az) : x(ax), y(ay), z(az) {}
	Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
	Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
	Vec3 operator-() const { return {-x, -y, -z}; }
	Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
	Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
	Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
	Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
	Vec2 xy() const { return {x, y}; }
};
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Vec3 mul(const Vec3& a, const Vec3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline float lengthSq(const Vec3& a) { return dot(a, a); }
inline float length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline float distance(const Vec3& a, const Vec3& b) { return length(a - b); }
inline Vec3 normalize(const Vec3& a, const Vec3& fallback = Vec3(1.0f, 0.0f, 0.0f)) {
	const float l = length(a);
	return l > 1e-6f ? a * (1.0f / l) : fallback;
}
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline float angleBetween(const Vec3& a, const Vec3& b) { return std::acos(clampf(dot(normalize(a), normalize(b)), -1.0f, 1.0f)); }
// Closest distance from point p to the segment a-b.
inline float distToSegment(const Vec3& p, const Vec3& a, const Vec3& b) {
	const Vec3 ab = b - a;
	const float d = lengthSq(ab);
	const float t = d > 1e-8f ? saturate(dot(p - a, ab) / d) : 0.0f;
	return distance(p, a + ab * t);
}

// Same algebra as Unreal's FQuat, so components copy straight across.
struct Quat {
	float x = 0.0f, y = 0.0f, z = 0.0f, w = 1.0f;
	Quat() = default;
	Quat(float ax, float ay, float az, float aw) : x(ax), y(ay), z(az), w(aw) {}
	Quat operator*(const Quat& b) const {
		return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
			w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
	}
	Quat conj() const { return {-x, -y, -z, w}; }
	Vec3 rotate(const Vec3& v) const {
		const Vec3 q(x, y, z);
		const Vec3 t = cross(q, v) * 2.0f;
		return v + t * w + cross(q, t);
	}
	Vec3 unrotate(const Vec3& v) const { return conj().rotate(v); }
	Vec3 forward() const { return rotate({1.0f, 0.0f, 0.0f}); }
	Vec3 right() const { return rotate({0.0f, 1.0f, 0.0f}); }
	Vec3 up() const { return rotate({0.0f, 0.0f, 1.0f}); }
};
inline Quat normalize(const Quat& q) {
	const float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
	if (l < 1e-8f) return Quat();
	const float s = 1.0f / l;
	return {q.x * s, q.y * s, q.z * s, q.w * s};
}
inline Quat axisAngle(const Vec3& axis, float angle) {
	const float s = std::sin(angle * 0.5f);
	return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle * 0.5f)};
}
// Orthonormal basis (columns forward, right, up) to quaternion.
inline Quat fromBasis(const Vec3& f, const Vec3& r, const Vec3& u) {
	const float tr = f.x + r.y + u.z;
	Quat q;
	if (tr > 0.0f) {
		const float s = std::sqrt(tr + 1.0f) * 2.0f;
		q = {(r.z - u.y) / s, (u.x - f.z) / s, (f.y - r.x) / s, 0.25f * s};
	} else if (f.x > r.y && f.x > u.z) {
		const float s = std::sqrt(1.0f + f.x - r.y - u.z) * 2.0f;
		q = {0.25f * s, (r.x + f.y) / s, (u.x + f.z) / s, (r.z - u.y) / s};
	} else if (r.y > u.z) {
		const float s = std::sqrt(1.0f + r.y - f.x - u.z) * 2.0f;
		q = {(r.x + f.y) / s, 0.25f * s, (u.y + r.z) / s, (u.x - f.z) / s};
	} else {
		const float s = std::sqrt(1.0f + u.z - f.x - r.y) * 2.0f;
		q = {(u.x + f.z) / s, (u.y + r.z) / s, 0.25f * s, (f.y - r.x) / s};
	}
	return normalize(q);
}
inline Quat lookRotation(const Vec3& dir, const Vec3& upHint = Vec3(0.0f, 0.0f, 1.0f)) {
	const Vec3 f = normalize(dir);
	Vec3 r = cross(upHint, f);
	if (lengthSq(r) < 1e-8f) r = cross(Vec3(0.0f, 1.0f, 0.0f), f);
	r = normalize(r, Vec3(0.0f, 1.0f, 0.0f));
	return fromBasis(f, r, cross(f, r));
}
// Heading in radians, 0 along +X, positive to the right.
inline Quat yawRotation(float yaw) { return axisAngle({0.0f, 0.0f, 1.0f}, yaw); }
// Body-axis step. Positive values mean: nose up, right wing down, nose right.
inline Quat bodyRotation(float pitchUp, float rollRight, float yawRight) {
	const Vec3 v(-rollRight, -pitchUp, yawRight);
	const float a = length(v);
	return a < 1e-7f ? Quat() : axisAngle(v * (1.0f / a), a);
}
inline Quat slerp(const Quat& a, Quat b, float t) {
	float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
	if (d < 0.0f) { b = {-b.x, -b.y, -b.z, -b.w}; d = -d; }
	if (d > 0.9995f) return normalize(Quat(lerpf(a.x, b.x, t), lerpf(a.y, b.y, t), lerpf(a.z, b.z, t), lerpf(a.w, b.w, t)));
	const float th = std::acos(clampf(d, -1.0f, 1.0f));
	const float s = std::sin(th), wa = std::sin((1.0f - t) * th) / s, wb = std::sin(t * th) / s;
	return {a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
}
inline Vec3 rotateTowards(const Vec3& from, const Vec3& to, float maxAngle) {
	const float ang = angleBetween(from, to);
	if (ang <= maxAngle || ang < 1e-5f) return to;
	Vec3 axis = cross(from, to);
	if (lengthSq(axis) < 1e-10f) axis = cross(from, Vec3(0.0f, 0.0f, 1.0f));
	return axisAngle(normalize(axis, Vec3(0.0f, 0.0f, 1.0f)), maxAngle).rotate(from);
}

// Linear-space colour.
struct Color {
	float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
	Color() = default;
	Color(float ar, float ag, float ab, float aa = 1.0f) : r(ar), g(ag), b(ab), a(aa) {}
	Color operator*(float s) const { return {r * s, g * s, b * s, a}; }
	Color operator*(const Color& o) const { return {r * o.r, g * o.g, b * o.b, a}; }
	Color operator+(const Color& o) const { return {r + o.r, g + o.g, b + o.b, a}; }
	Color alpha(float na) const { return {r, g, b, na}; }
	Color fade(float k) const { return {r, g, b, a * k}; }
};
inline Color lerp(const Color& a, const Color& b, float t) {
	return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t), lerpf(a.a, b.a, t)};
}
inline float srgbToLinear(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
inline Color hexColor(uint32_t rgb, float a = 1.0f) {
	return {srgbToLinear(static_cast<float>((rgb >> 16) & 255) / 255.0f), srgbToLinear(static_cast<float>((rgb >> 8) & 255) / 255.0f),
		srgbToLinear(static_cast<float>(rgb & 255) / 255.0f), a};
}

inline uint32_t hash32(uint32_t v) {
	v ^= v >> 16; v *= 0x7feb352dU;
	v ^= v >> 15; v *= 0x846ca68bU;
	return v ^ (v >> 16);
}

// Small deterministic generator (PCG32).
struct Rng {
	uint64_t state = 0x853c49e6748fea9bULL;
	explicit Rng(uint32_t seed = 1) { state = (static_cast<uint64_t>(hash32(seed)) << 32) ^ hash32(seed + 0x9e3779b9U) ^ 0x5851f42d4c957f2dULL; next(); }
	uint32_t next() {
		const uint64_t old = state;
		state = old * 6364136223846793005ULL + 1442695040888963407ULL;
		const uint32_t xs = static_cast<uint32_t>(((old >> 18) ^ old) >> 27);
		const uint32_t rot = static_cast<uint32_t>(old >> 59);
		return (xs >> rot) | (xs << ((32U - rot) & 31U));
	}
	float unit() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
	float range(float a, float b) { return a + (b - a) * unit(); }
	float bipolar() { return unit() * 2.0f - 1.0f; }
	int irange(int a, int bInclusive) { return a + static_cast<int>(next() % static_cast<uint32_t>(bInclusive - a + 1)); }
	bool chance(float p) { return unit() < p; }
	Vec3 inSphere() {
		for (int i = 0; i < 8; ++i) {
			const Vec3 v(bipolar(), bipolar(), bipolar());
			if (lengthSq(v) <= 1.0f) return v;
		}
		return {0.0f, 0.0f, 0.0f};
	}
};

// A smooth curve through p1 and p2.
inline float catmull(float p0, float p1, float p2, float p3, float t) {
	return 0.5f * ((2.0f * p1) + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t);
}

} // namespace sg
