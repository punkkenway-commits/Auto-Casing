#include "SgModels.h"

#include <memory>

#include "SgNoise.h"

namespace sg {

namespace palette {
const Color ivory = hexColor(0xEDE3CF), saffron = hexColor(0xF09A1E), teal = hexColor(0x1F6F73), deepTeal = hexColor(0x123F48),
	vermilion = hexColor(0xD23F27), slate = hexColor(0x2C313D), iron = hexColor(0x3B3F46), gunmetal = hexColor(0x5A5D63),
	canvas = hexColor(0xE2D5B8), leaf = hexColor(0x5C7F39), sand = hexColor(0xC7AE84), lamp = hexColor(0xFFDCA0),
	black = hexColor(0x15171B), rust = hexColor(0x7A4630), concrete = hexColor(0x8E8A82);
}
using namespace palette;

namespace {

const Vec3 kUp(0.0f, 0.0f, 1.0f);

Paint skin(const Color& c, float rough = 0.38f) { return {c, 0.15f, rough, 0.0f, Detail::Panels}; }
Paint metalPaint(const Color& c, float rough = 0.35f) { return {c, 0.9f, rough}; }
Paint matte(const Color& c, float rough = 0.8f) { return {c, 0.0f, rough}; }
Paint light(const Color& c, float power) { return {c, 0.0f, 0.5f, power}; }
Paint glass(const Color& c) { return {c, 0.0f, 0.06f, 0.0f, Detail::Glass}; }
PaintFn flat(const Paint& p) { return [p](const Vec3&, const Vec3&) { return p; }; }

// Tail fins stand on an edge, so their thickness runs sideways.
void fin(MeshBuilder& b, const WingStation& root, const WingStation& tip, const PaintFn& paint) {
	const Vec3 span = normalize(tip.le - root.le);
	b.wing({root, tip}, 5, 7, paint, normalize(cross(Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, span.y, span.z)), Vec3(0.0f, 1.0f, 0.0f)));
}

template <typename Fn>
void bothSides(MeshBuilder& b, Fn&& fn) {
	b.mirror(false);
	fn(1.0f);
	b.mirror(true);
	fn(-1.0f);
	b.mirror(false);
}

void nozzle(MeshBuilder& b, const Vec3& p, float r, float len) {
	b.tube(p + Vec3(0.35f, 0.0f, 0.0f), p - Vec3(len * 0.55f, 0.0f, 0.0f), r * 1.06f, r, 18, metalPaint(gunmetal, 0.4f), false, false);
	b.tube(p - Vec3(len * 0.55f, 0.0f, 0.0f), p - Vec3(len, 0.0f, 0.0f), r, r * 0.84f, 18, metalPaint(hexColor(0x8A6F5C), 0.3f), false, false);
	b.tube(p - Vec3(len, 0.0f, 0.0f), p - Vec3(len * 0.2f, 0.0f, 0.0f), r * 0.8f, r * 0.62f, 18, matte(black), false, false);
	b.tube(p - Vec3(len * 0.22f, 0.0f, 0.0f), p - Vec3(len * 0.2f, 0.0f, 0.0f), r * 0.6f, r * 0.6f, 18, light(hexColor(0xFF8A3C), 1.6f), true, true);
}

void smallMissile(MeshBuilder& b, const Vec3& nose, float len, float r, const Color& body, const Color& tip) {
	b.tube(nose, nose - Vec3(len * 0.16f, 0.0f, 0.0f), r * 0.15f, r, 8, matte(tip, 0.4f));
	b.tube(nose - Vec3(len * 0.16f, 0.0f, 0.0f), nose - Vec3(len, 0.0f, 0.0f), r, r, 8, skin(body, 0.5f));
	for (int i = 0; i < 4; ++i) {
		const float a = kPi * 0.25f + kPi * 0.5f * static_cast<float>(i);
		const Vec3 d(0.0f, std::cos(a), std::sin(a));
		const Vec3 side(0.0f, -d.z, d.y);
		const Vec3 x0 = nose - Vec3(len * 0.8f, 0.0f, 0.0f) + d * r, x1 = nose - Vec3(len, 0.0f, 0.0f) + d * r;
		for (float s : {-1.0f, 1.0f}) b.quad(x0, x1, x1 + d * (r * 2.4f), x0 + d * (r * 2.4f) - Vec3(len * 0.09f, 0.0f, 0.0f), side * s, matte(slate, 0.5f));
	}
}

// ---- Lantern Flight -------------------------------------------------------------------------

void buildTern(MeshBuilder& b, ModelInfo& m) {
	const PaintFn hull = [](const Vec3& p, const Vec3& n) {
		if (p.x > 6.7f) return matte(slate, 0.45f);
		if (p.x < 1.75f && p.x > 0.95f) return skin(saffron);
		if (p.x < 0.8f && p.x > 0.6f) return skin(saffron);
		if (p.x < 5.4f && p.x > 4.2f && n.z > 0.5f) return matte(slate, 0.55f); // anti-glare panel
		return skin(n.z < -0.35f ? hexColor(0xB9BFC2) : ivory);
	};
	b.loft({{7.7f, 0.0f, -0.10f, 0.03f, 0.03f, 0.03f, 2.0f}, {6.6f, 0.0f, -0.07f, 0.27f, 0.22f, 0.22f, 2.0f}, {5.0f, 0.0f, 0.0f, 0.52f, 0.43f, 0.42f, 2.2f},
		{3.2f, 0.0f, 0.03f, 0.72f, 0.60f, 0.56f, 2.4f}, {1.4f, 0.0f, 0.05f, 0.98f, 0.74f, 0.66f, 2.8f}, {-1.0f, 0.0f, 0.05f, 1.16f, 0.72f, 0.70f, 3.0f},
		{-3.4f, 0.0f, 0.05f, 1.02f, 0.66f, 0.66f, 2.7f}, {-5.3f, 0.0f, 0.05f, 0.76f, 0.61f, 0.60f, 2.2f}, {-6.4f, 0.0f, 0.05f, 0.62f, 0.56f, 0.56f, 2.0f}}, 5, 24, hull);
	b.loft({{4.75f, 0.0f, 0.34f, 0.05f, 0.03f, 0.1f, 2.0f}, {4.0f, 0.0f, 0.42f, 0.34f, 0.34f, 0.2f, 2.0f}, {2.8f, 0.0f, 0.50f, 0.45f, 0.62f, 0.2f, 2.0f},
		{1.4f, 0.0f, 0.55f, 0.42f, 0.55f, 0.2f, 2.0f}, {-0.2f, 0.0f, 0.58f, 0.20f, 0.20f, 0.2f, 2.0f}}, 4, 16, flat(glass(hexColor(0x2A3A44))));
	// Dorsal spine behind the canopy.
	b.loft({{0.5f, 0.0f, 0.55f, 0.30f, 0.32f, 0.2f, 2.0f}, {-1.8f, 0.0f, 0.55f, 0.32f, 0.36f, 0.2f, 2.2f}, {-5.2f, 0.0f, 0.45f, 0.14f, 0.24f, 0.2f, 2.0f}}, 3, 10, flat(skin(ivory)));
	bothSides(b, [&](float) {
		b.loft({{2.5f, 1.02f, 0.0f, 0.36f, 0.46f, 0.46f, 5.0f}, {0.6f, 1.14f, 0.0f, 0.38f, 0.50f, 0.50f, 4.0f}, {-2.4f, 0.96f, 0.0f, 0.34f, 0.46f, 0.46f, 3.0f}, {-4.8f, 0.60f, 0.0f, 0.20f, 0.34f, 0.34f, 2.4f}},
			4, 14, [](const Vec3& p, const Vec3& n) { return p.x > 2.45f ? matte(black) : skin(n.z < -0.35f ? hexColor(0xB9BFC2) : (p.x < 1.75f && p.x > 0.95f ? saffron : ivory)); });
		const PaintFn wingPaint = [](const Vec3& p, const Vec3& n) {
			if (p.y > 4.3f) return skin(teal);
			if (p.y > 4.0f) return skin(saffron);
			return skin(n.z < 0.0f ? hexColor(0xB9BFC2) : ivory);
		};
		b.wing({{{1.9f, 0.9f, -0.05f}, 6.3f, 0.05f}, {{-0.5f, 2.6f, -0.08f}, 4.1f, 0.045f}, {{-2.85f, 4.95f, -0.12f}, 1.55f, 0.04f}}, 6, 9, wingPaint);
		b.wing({{{4.35f, 0.62f, 0.16f}, 1.55f, 0.06f}, {{3.1f, 2.45f, 0.30f}, 0.5f, 0.05f}}, 4, 7, [](const Vec3& p, const Vec3&) { return skin(p.y > 1.95f ? saffron : ivory); });
		fin(b, {{-2.3f, 0.82f, 0.45f}, 3.2f, 0.05f}, {{-4.9f, 1.85f, 2.55f}, 1.15f, 0.045f}, [](const Vec3& p, const Vec3&) {
			if (p.z > 2.0f) return skin(teal);
			return skin(p.z > 1.75f ? saffron : ivory);
		});
		b.tube({-2.5f, 4.98f, -0.12f}, {-4.5f, 4.98f, -0.12f}, 0.05f, 0.05f, 6, matte(slate));
		smallMissile(b, {-1.75f, 5.1f, -0.12f}, 2.5f, 0.075f, ivory, vermilion);
		b.box({-0.8f, 2.55f, -0.38f}, {0.7f, 0.05f, 0.2f}, matte(slate));
		smallMissile(b, {0.7f, 2.55f, -0.62f}, 2.9f, 0.09f, ivory, vermilion);
	});
	nozzle(b, {-6.35f, 0.0f, 0.05f}, 0.56f, 1.0f);
	m.nozzles = {{-7.2f, 0.0f, 0.05f}};
	m.nozzleRadius = 0.5f;
	m.wingtips = {{-4.4f, 5.1f, -0.12f}, {-4.4f, -5.1f, -0.12f}};
	m.rails = {{0.4f, 2.55f, -0.7f}, {0.4f, -2.55f, -0.7f}};
	m.gun = {5.2f, 0.45f, -0.15f};
	m.eye = {2.9f, 0.0f, 0.92f};
}

void buildShrike(MeshBuilder& b, ModelInfo& m) {
	const PaintFn hull = [](const Vec3& p, const Vec3& n) {
		if (p.x > 7.6f) return matte(slate, 0.45f);
		if (n.z < -0.25f) return skin(hexColor(0xCFC8B8));
		if (p.x < -3.2f && p.x > -3.6f) return skin(saffron);
		return skin(deepTeal, 0.32f);
	};
	b.loft({{8.6f, 0.0f, -0.18f, 0.03f, 0.03f, 0.03f, 2.0f}, {7.2f, 0.0f, -0.12f, 0.30f, 0.24f, 0.24f, 2.0f}, {5.2f, 0.0f, 0.0f, 0.58f, 0.48f, 0.45f, 2.2f},
		{3.0f, 0.0f, 0.06f, 0.85f, 0.66f, 0.55f, 2.6f}, {0.6f, 0.0f, 0.06f, 1.30f, 0.74f, 0.66f, 3.2f}, {-2.4f, 0.0f, 0.05f, 1.42f, 0.70f, 0.68f, 3.4f},
		{-5.0f, 0.0f, 0.05f, 1.22f, 0.62f, 0.62f, 3.0f}, {-6.6f, 0.0f, 0.05f, 1.05f, 0.50f, 0.50f, 2.8f}}, 5, 26, hull);
	b.loft({{5.4f, 0.0f, 0.36f, 0.05f, 0.03f, 0.1f, 2.0f}, {4.4f, 0.0f, 0.48f, 0.38f, 0.36f, 0.2f, 2.0f}, {3.0f, 0.0f, 0.56f, 0.48f, 0.64f, 0.2f, 2.0f},
		{1.6f, 0.0f, 0.60f, 0.42f, 0.52f, 0.2f, 2.0f}, {0.0f, 0.0f, 0.62f, 0.18f, 0.18f, 0.2f, 2.0f}}, 4, 16, flat(glass(hexColor(0x4A3A22))));
	b.loft({{0.9f, 0.0f, 0.60f, 0.26f, 0.34f, 0.2f, 2.0f}, {-2.5f, 0.0f, 0.62f, 0.30f, 0.36f, 0.2f, 2.2f}, {-6.2f, 0.0f, 0.42f, 0.10f, 0.20f, 0.2f, 2.0f}}, 3, 10, flat(skin(deepTeal, 0.32f)));
	bothSides(b, [&](float) {
		const PaintFn wingPaint = [](const Vec3& p, const Vec3& n) {
			if (p.y > 4.85f) return skin(vermilion);
			return skin(n.z < 0.0f ? hexColor(0xCFC8B8) : deepTeal, 0.32f);
		};
		// Forward-swept main wing with a long root strake.
		b.wing({{{4.6f, 0.62f, 0.12f}, 6.2f, 0.03f}, {{1.5f, 1.55f, 0.08f}, 5.2f, 0.045f}}, 2, 9, wingPaint);
		b.wing({{{1.5f, 1.55f, 0.08f}, 5.2f, 0.045f}, {{1.35f, 2.6f, 0.08f}, 3.5f, 0.05f}, {{2.55f, 5.5f, 0.12f}, 1.45f, 0.04f}}, 6, 9, wingPaint);
		b.wing({{{-3.9f, 1.15f, 0.0f}, 2.5f, 0.05f}, {{-5.7f, 3.1f, -0.05f}, 0.95f, 0.045f}}, 4, 7, [](const Vec3& p, const Vec3&) { return skin(p.y > 2.65f ? vermilion : deepTeal, 0.32f); });
		b.loft({{2.4f, 0.98f, -0.46f, 0.42f, 0.36f, 0.36f, 5.0f}, {0.4f, 0.95f, -0.42f, 0.46f, 0.40f, 0.40f, 4.0f}, {-3.4f, 0.72f, -0.25f, 0.46f, 0.36f, 0.36f, 3.0f}},
			4, 14, [](const Vec3& p, const Vec3&) { return p.x > 2.35f ? matte(black) : skin(hexColor(0xCFC8B8)); });
		fin(b, {{-4.4f, 0.95f, -0.45f}, 1.9f, 0.05f}, {{-5.6f, 1.45f, -1.45f}, 0.9f, 0.05f}, flat(skin(deepTeal, 0.32f)));
		b.box({-0.3f, 3.1f, -0.22f}, {0.6f, 0.05f, 0.18f}, matte(slate));
		smallMissile(b, {1.2f, 3.1f, -0.44f}, 2.9f, 0.09f, ivory, vermilion);
		nozzle(b, {-6.5f, 0.52f, 0.05f}, 0.47f, 0.9f);
	});
	fin(b, {{-2.6f, 0.0f, 0.7f}, 3.7f, 0.05f}, {{-5.9f, 0.0f, 3.35f}, 1.35f, 0.045f}, [](const Vec3& p, const Vec3&) {
		if (p.z > 2.75f) return skin(vermilion);
		return p.z > 2.5f ? skin(ivory) : skin(deepTeal, 0.32f);
	});
	m.nozzles = {{-7.3f, 0.52f, 0.05f}, {-7.3f, -0.52f, 0.05f}};
	m.nozzleRadius = 0.42f;
	m.wingtips = {{1.2f, 5.5f, 0.12f}, {1.2f, -5.5f, 0.12f}};
	m.rails = {{0.8f, 3.1f, -0.5f}, {0.8f, -3.1f, -0.5f}};
	m.gun = {6.0f, 0.5f, -0.1f};
	m.eye = {3.1f, 0.0f, 1.02f};
}

void buildHeron(MeshBuilder& b, ModelInfo& m) {
	const Color body = hexColor(0xD9C9A3), dark = hexColor(0x6A6B4E);
	const PaintFn hull = [=](const Vec3& p, const Vec3& n) {
		if (p.x > 9.6f) return matte(slate, 0.45f);
		if (n.z < -0.25f) return skin(hexColor(0xA9A48F), 0.5f);
		if (p.x < 3.1f && p.x > 2.1f) return skin(saffron, 0.45f);
		return skin(fbm2(p.x * 0.22f, p.y * 0.3f + p.z, 2, 5) > 0.02f ? body : dark, 0.5f);
	};
	b.loft({{11.0f, 0.0f, -0.15f, 0.05f, 0.05f, 0.05f, 2.0f}, {9.4f, 0.0f, -0.08f, 0.42f, 0.36f, 0.36f, 2.0f}, {7.0f, 0.0f, 0.05f, 0.74f, 0.64f, 0.60f, 2.2f},
		{4.0f, 0.0f, 0.12f, 0.98f, 0.84f, 0.70f, 2.6f}, {0.5f, 0.0f, 0.12f, 1.30f, 0.86f, 0.62f, 3.0f}, {-4.0f, 0.0f, 0.12f, 1.25f, 0.70f, 0.46f, 3.0f}, {-8.6f, 0.0f, 0.12f, 0.70f, 0.30f, 0.22f, 3.0f}}, 5, 26, hull);
	b.loft({{7.7f, 0.0f, 0.50f, 0.06f, 0.03f, 0.1f, 2.0f}, {6.8f, 0.0f, 0.64f, 0.44f, 0.40f, 0.2f, 2.0f}, {5.4f, 0.0f, 0.74f, 0.55f, 0.66f, 0.2f, 2.0f},
		{3.4f, 0.0f, 0.80f, 0.54f, 0.68f, 0.2f, 2.0f}, {1.2f, 0.0f, 0.84f, 0.22f, 0.22f, 0.2f, 2.0f}}, 4, 16, flat(glass(hexColor(0x2B3B2E))));
	bothSides(b, [&](float) {
		b.loft({{3.6f, 2.15f, -0.32f, 0.66f, 0.62f, 0.62f, 5.0f}, {1.0f, 2.2f, -0.28f, 0.72f, 0.68f, 0.68f, 4.0f}, {-4.0f, 2.2f, -0.12f, 0.80f, 0.72f, 0.72f, 3.0f}, {-8.6f, 2.2f, 0.0f, 0.68f, 0.66f, 0.66f, 2.2f}},
			5, 18, [=](const Vec3& p, const Vec3& n) {
				if (p.x > 3.55f) return matte(black);
				if (p.x < 3.1f && p.x > 2.1f) return skin(saffron, 0.45f);
				return skin(n.z < -0.25f ? hexColor(0xA9A48F) : (fbm2(p.x * 0.22f, p.y * 0.3f + p.z, 2, 5) > 0.02f ? body : dark), 0.5f);
			});
		const PaintFn wingPaint = [=](const Vec3& p, const Vec3& n) {
			if (p.y > 6.7f) return skin(saffron, 0.45f);
			return skin(n.z < 0.0f ? hexColor(0xA9A48F) : (fbm2(p.x * 0.22f, p.y * 0.3f, 2, 5) > 0.02f ? body : dark), 0.5f);
		};
		b.wing({{{6.4f, 0.8f, 0.12f}, 13.0f, 0.03f}, {{2.6f, 2.4f, 0.08f}, 9.6f, 0.04f}, {{-1.6f, 4.9f, 0.05f}, 5.4f, 0.04f}, {{-4.7f, 7.6f, 0.0f}, 1.7f, 0.035f}}, 5, 9, wingPaint);
		fin(b, {{-4.8f, 2.45f, 0.5f}, 4.0f, 0.05f}, {{-7.9f, 2.95f, 3.5f}, 1.6f, 0.045f}, [=](const Vec3& p, const Vec3&) { return skin(p.z > 2.9f ? saffron : (p.z > 2.7f ? ivory : body), 0.5f); });
		b.wing({{{-6.9f, 2.7f, -0.05f}, 2.7f, 0.05f}, {{-9.0f, 4.9f, -0.12f}, 1.1f, 0.045f}}, 4, 7, flat(skin(dark, 0.5f)));
		for (float y : {3.6f, 4.8f}) {
			b.box({-1.6f, y, -0.3f}, {0.9f, 0.06f, 0.24f}, matte(slate));
			b.loft({{0.5f, y, -0.75f, 0.03f, 0.03f, 0.03f, 2.0f}, {-0.2f, y, -0.75f, 0.2f, 0.2f, 0.2f, 2.0f}, {-2.4f, y, -0.75f, 0.2f, 0.2f, 0.2f, 2.0f}, {-3.4f, y, -0.75f, 0.08f, 0.08f, 0.08f, 2.0f}},
				3, 10, [](const Vec3& p, const Vec3&) { return p.x > -0.35f ? matte(saffron, 0.5f) : matte(hexColor(0x6A6B4E), 0.6f); });
		}
		nozzle(b, {-8.5f, 2.2f, 0.0f}, 0.64f, 1.2f);
	});
	m.nozzles = {{-9.6f, 2.2f, 0.0f}, {-9.6f, -2.2f, 0.0f}};
	m.nozzleRadius = 0.58f;
	m.wingtips = {{-6.4f, 7.6f, 0.0f}, {-6.4f, -7.6f, 0.0f}};
	m.rails = {{-0.8f, 4.8f, -0.9f}, {-0.8f, -4.8f, -0.9f}};
	m.gun = {8.6f, 0.4f, -0.3f};
	m.eye = {5.5f, 0.0f, 1.28f};
}

void buildNightjar(MeshBuilder& b, ModelInfo& m) {
	const Color hullC = hexColor(0x23262F), edge = hexColor(0x4B4A63);
	const PaintFn hull = [=](const Vec3& p, const Vec3& n) {
		if (p.x > 5.9f) return skin(edge, 0.55f);
		if (p.x < 1.0f && p.x > 0.7f && n.z > 0.0f) return skin(saffron, 0.5f);
		return skin(hullC, 0.5f);
	};
	b.loft({{7.0f, 0.0f, -0.05f, 0.04f, 0.03f, 0.03f, 2.0f}, {5.6f, 0.0f, 0.0f, 0.72f, 0.36f, 0.26f, 2.2f}, {3.4f, 0.0f, 0.05f, 1.35f, 0.72f, 0.42f, 2.2f},
		{0.8f, 0.0f, 0.05f, 1.95f, 0.92f, 0.54f, 2.2f}, {-2.2f, 0.0f, 0.05f, 2.15f, 0.80f, 0.50f, 2.2f}, {-5.2f, 0.0f, 0.02f, 1.75f, 0.32f, 0.22f, 2.4f}, {-6.3f, 0.0f, 0.0f, 1.45f, 0.10f, 0.10f, 2.6f}}, 5, 26, hull);
	b.loft({{4.5f, 0.0f, 0.42f, 0.10f, 0.05f, 0.1f, 2.0f}, {3.7f, 0.0f, 0.55f, 0.46f, 0.34f, 0.2f, 2.0f}, {2.5f, 0.0f, 0.66f, 0.55f, 0.50f, 0.2f, 2.0f}, {1.1f, 0.0f, 0.76f, 0.30f, 0.22f, 0.2f, 2.0f}},
		4, 16, flat(glass(hexColor(0x5A4320))));
	bothSides(b, [&](float) {
		const PaintFn wingPaint = [=](const Vec3& p, const Vec3& n) {
			if (p.y > 8.0f) return skin(edge, 0.5f);
			if (p.y > 5.55f && p.y < 5.8f && n.z > 0.0f) return skin(saffron, 0.5f);
			return skin(hullC, 0.5f);
		};
		b.wing({{{3.6f, 1.0f, 0.03f}, 9.2f, 0.10f}, {{1.2f, 2.8f, 0.02f}, 6.0f, 0.075f}, {{-1.9f, 5.4f, 0.0f}, 4.2f, 0.055f}, {{-5.0f, 8.4f, 0.05f}, 1.2f, 0.05f}}, 5, 10, wingPaint);
		fin(b, {{-4.3f, 2.4f, 0.12f}, 2.0f, 0.05f}, {{-5.8f, 1.65f, 1.35f}, 0.9f, 0.05f}, flat(skin(edge, 0.5f)));
		b.loft({{1.9f, 1.15f, 0.62f, 0.36f, 0.22f, 0.2f, 3.0f}, {0.3f, 1.12f, 0.70f, 0.42f, 0.30f, 0.3f, 3.0f}, {-3.6f, 0.95f, 0.35f, 0.40f, 0.20f, 0.2f, 3.0f}},
			4, 12, [=](const Vec3& p, const Vec3&) { return p.x > 1.85f ? matte(black) : skin(hullC, 0.5f); });
		b.boxTapered({-6.25f, 0.62f, 0.02f}, {0.35f, 0.5f, 0.11f}, 0.9f, 0.95f, metalPaint(gunmetal), metalPaint(gunmetal));
		b.box({-6.58f, 0.62f, 0.02f}, {0.04f, 0.42f, 0.06f}, light(hexColor(0xFF8A3C), 1.4f));
	});
	m.nozzles = {{-6.7f, 0.62f, 0.02f}, {-6.7f, -0.62f, 0.02f}};
	m.nozzleRadius = 0.32f;
	m.wingtips = {{-6.1f, 8.4f, 0.05f}, {-6.1f, -8.4f, 0.05f}};
	m.rails = {{0.0f, 1.0f, -0.7f}, {0.0f, -1.0f, -0.7f}};
	m.gun = {5.4f, 0.7f, -0.05f};
	m.eye = {2.8f, 0.0f, 1.02f};
}

void buildMagpie(MeshBuilder& b, ModelInfo& m) {
	const Color white = hexColor(0xF1F0EC), ink = hexColor(0x14161C), sheen = hexColor(0x1D3E5A);
	const PaintFn hull = [=](const Vec3& p, const Vec3& n) {
		if (p.x > 3.4f) return skin(ink, 0.22f);
		if (p.x > 3.1f) return skin(vermilion, 0.3f);
		return skin(n.z < -0.2f || p.x > -1.2f ? white : ink, 0.24f);
	};
	b.loft({{9.4f, 0.0f, -0.25f, 0.03f, 0.03f, 0.03f, 2.0f}, {7.6f, 0.0f, -0.18f, 0.24f, 0.22f, 0.20f, 2.0f}, {5.4f, 0.0f, -0.04f, 0.50f, 0.46f, 0.40f, 2.2f},
		{3.2f, 0.0f, 0.04f, 0.72f, 0.64f, 0.52f, 2.4f}, {0.6f, 0.0f, 0.05f, 1.22f, 0.70f, 0.60f, 3.4f}, {-2.6f, 0.0f, 0.05f, 1.42f, 0.62f, 0.60f, 3.8f}, {-5.6f, 0.0f, 0.02f, 1.30f, 0.46f, 0.46f, 4.0f}, {-7.2f, 0.0f, 0.0f, 1.18f, 0.34f, 0.34f, 4.0f}}, 5, 26, hull);
	b.loft({{5.7f, 0.0f, 0.30f, 0.05f, 0.03f, 0.1f, 2.0f}, {4.7f, 0.0f, 0.42f, 0.36f, 0.36f, 0.2f, 2.0f}, {3.4f, 0.0f, 0.52f, 0.46f, 0.60f, 0.2f, 2.0f}, {1.9f, 0.0f, 0.58f, 0.38f, 0.44f, 0.2f, 2.0f}, {0.4f, 0.0f, 0.62f, 0.15f, 0.12f, 0.2f, 2.0f}},
		4, 16, flat(glass(hexColor(0x5A3320))));
	bothSides(b, [&](float) {
		const PaintFn wingPaint = [=](const Vec3& p, const Vec3& n) {
			if (n.z < 0.0f) return skin(white, 0.24f);
			if (p.y > 5.1f) return skin(white, 0.24f);
			return skin(p.y > 2.7f && p.y < 3.2f ? white : (p.y > 3.2f ? sheen : ink), 0.22f);
		};
		// Gull wing: the inner panel climbs, the outer panel droops.
		b.wing({{{2.8f, 1.0f, 0.12f}, 6.4f, 0.045f}, {{0.6f, 2.7f, 0.62f}, 4.6f, 0.045f}, {{-2.2f, 5.9f, 0.10f}, 1.5f, 0.04f}}, 6, 9, wingPaint);
		b.wing({{{5.0f, 0.55f, 0.05f}, 1.6f, 0.05f}, {{3.9f, 1.9f, -0.18f}, 0.55f, 0.05f}}, 3, 7, flat(skin(ink, 0.22f)));
		fin(b, {{-3.4f, 1.2f, 0.35f}, 3.4f, 0.05f}, {{-6.7f, 2.2f, 2.45f}, 1.2f, 0.045f}, [=](const Vec3& p, const Vec3&) { return skin(p.z > 1.9f ? white : ink, 0.22f); });
		fin(b, {{-4.2f, 1.15f, -0.3f}, 2.3f, 0.05f}, {{-5.9f, 1.95f, -1.45f}, 0.9f, 0.05f}, flat(skin(white, 0.24f)));
		b.loft({{1.9f, 0.98f, -0.40f, 0.42f, 0.30f, 0.34f, 6.0f}, {-0.6f, 0.92f, -0.36f, 0.46f, 0.32f, 0.36f, 5.0f}, {-4.2f, 0.72f, -0.2f, 0.42f, 0.26f, 0.30f, 4.0f}},
			4, 14, [=](const Vec3& p, const Vec3&) { return p.x > 1.85f ? matte(black) : skin(white, 0.24f); });
		b.boxTapered({-7.45f, 0.6f, 0.0f}, {0.5f, 0.46f, 0.28f}, 0.95f, 0.95f, metalPaint(gunmetal), metalPaint(gunmetal));
		b.box({-7.93f, 0.6f, 0.0f}, {0.04f, 0.36f, 0.18f}, light(hexColor(0xFF6A5C), 1.6f));
		b.box({-0.5f, 3.4f, 0.12f}, {0.6f, 0.05f, 0.2f}, matte(slate));
		smallMissile(b, {0.9f, 3.4f, -0.1f}, 2.9f, 0.09f, white, vermilion);
	});
	m.nozzles = {{-7.95f, 0.6f, 0.0f}, {-7.95f, -0.6f, 0.0f}};
	m.nozzleRadius = 0.36f;
	m.wingtips = {{-3.6f, 5.9f, 0.1f}, {-3.6f, -5.9f, 0.1f}};
	m.rails = {{0.4f, 3.4f, -0.2f}, {0.4f, -3.4f, -0.2f}};
	m.gun = {6.4f, 0.4f, -0.1f};
	m.eye = {3.5f, 0.0f, 0.96f};
}

void buildPerennial(MeshBuilder& b, ModelInfo& m) {
	// A twin-hulled garden liner, 620 m long: two patched gas hulls, a deck slung between them.
	const PaintFn envelope = [](const Vec3& p, const Vec3& n) {
		const float rib = std::fabs(fractf(p.x / 44.0f) - 0.5f);
		const int patch = static_cast<int>(hash32(static_cast<uint32_t>(static_cast<int>(std::floor(p.x / 22.0f)) * 31 + static_cast<int>(std::floor(n.z * 3.0f)) * 7 + (p.y > 0.0f ? 3 : 0))) % 9U);
		if (p.x > 262.0f || p.x < -262.0f) return matte(teal, 0.6f);
		if (n.z < -0.55f) return matte(hexColor(0x9C9482), 0.75f);
		if (std::fabs(n.z) < 0.18f) return matte(saffron, 0.7f);
		if (patch == 0) return matte(hexColor(0xC98A4A), 0.8f);
		if (patch == 1) return matte(hexColor(0x8FA39A), 0.8f);
		return matte(rib > 0.44f ? hexColor(0xB9AB8D) : canvas, 0.75f);
	};
	bothSides(b, [&](float) {
		b.loft({{312.0f, 92.0f, 0.0f, 3.0f, 3.0f, 3.0f, 2.0f}, {286.0f, 92.0f, 0.0f, 28.0f, 26.0f, 26.0f, 2.0f}, {210.0f, 92.0f, 0.0f, 49.0f, 44.0f, 44.0f, 2.0f}, {60.0f, 92.0f, 0.0f, 55.0f, 50.0f, 50.0f, 2.0f},
			{-110.0f, 92.0f, 0.0f, 53.0f, 48.0f, 48.0f, 2.0f}, {-240.0f, 92.0f, 4.0f, 34.0f, 30.0f, 30.0f, 2.0f}, {-318.0f, 92.0f, 8.0f, 6.0f, 6.0f, 6.0f, 2.0f}}, 5, 24, envelope);
		// Greenhouses along the crown of each hull.
		for (int i = 0; i < 9; ++i) {
			const float x = 190.0f - 44.0f * static_cast<float>(i);
			b.box({x, 92.0f, 47.0f}, {18.0f, 17.0f, 4.5f}, matte(hexColor(0x6D5B45)));
			b.ellipsoid({x, 92.0f, 50.0f}, {16.0f, 14.0f, 11.0f}, 12, flat(Paint(i % 3 == 1 ? hexColor(0x9CC26A) : leaf, 0.0f, 0.15f, 0.35f)));
		}
		// Ring rotors on outriggers.
		for (float x : {180.0f, 0.0f, -180.0f}) {
			b.ring({x, 186.0f, -6.0f}, kUp, 34.0f, 3.4f, 28, 8, matte(teal, 0.5f));
			b.box({x, 152.0f, -4.0f}, {5.0f, 16.0f, 3.0f}, matte(slate));
			b.tube({x, 186.0f, -12.0f}, {x, 186.0f, 2.0f}, 5.0f, 3.5f, 10, metalPaint(gunmetal));
			for (int k = 0; k < 6; ++k) {
				const float a = kTau * static_cast<float>(k) / 6.0f;
				const Vec3 d(std::cos(a), std::sin(a), 0.0f), s(-d.y, d.x, 0.25f);
				b.quad(Vec3(x, 186.0f, -4.0f) + s * 2.0f, Vec3(x, 186.0f, -4.0f) - s * 2.0f, Vec3(x, 186.0f, -4.0f) + d * 31.0f - s * 3.0f, Vec3(x, 186.0f, -4.0f) + d * 31.0f + s * 3.0f, kUp, matte(ivory));
			}
		}
		fin(b, {{-232.0f, 92.0f, 24.0f}, 74.0f, 0.06f}, {{-280.0f, 112.0f, 104.0f}, 34.0f, 0.06f}, [](const Vec3& p, const Vec3&) { return matte(p.z > 86.0f ? saffron : (p.z > 80.0f ? ivory : teal), 0.6f); });
		b.wing({{{-236.0f, 122.0f, 6.0f}, 66.0f, 0.06f}, {{-276.0f, 196.0f, 2.0f}, 30.0f, 0.06f}}, 4, 7, flat(matte(teal, 0.6f)));
	});
	// Deck between the hulls: terraces, bridge, flight strip.
	b.boxTapered({0.0f, 0.0f, -22.0f}, {214.0f, 46.0f, 10.0f}, 1.0f, 1.0f, matte(hexColor(0x6D5B45)), matte(hexColor(0x9A8B70)));
	b.box({10.0f, 0.0f, -11.4f}, {170.0f, 11.0f, 0.7f}, matte(hexColor(0x3A3A3C)));
	for (int i = 0; i < 12; ++i) b.box({160.0f - 28.0f * static_cast<float>(i), 0.0f, -10.5f}, {7.0f, 0.8f, 0.2f}, light(lamp, 1.2f));
	Rng rng(77);
	for (int i = 0; i < 64; ++i) {
		const float x = rng.range(-200.0f, 200.0f), side = rng.chance(0.5f) ? 1.0f : -1.0f, y = side * rng.range(19.0f, 40.0f);
		const Vec3 h(rng.range(4.0f, 9.0f), rng.range(3.0f, 6.0f), rng.range(3.0f, 12.0f));
		const Color wall = rng.chance(0.3f) ? hexColor(0xB5623C) : (rng.chance(0.5f) ? canvas : hexColor(0x7F9A92));
		b.boxTapered({x, y, -12.0f + h.z}, h, 0.9f, 0.85f, Paint(wall, 0.0f, 0.8f, 0.0f, Detail::Windows), rng.chance(0.45f) ? matte(leaf) : matte(hexColor(0x6D5B45)));
	}
	b.boxTapered({196.0f, 0.0f, 8.0f}, {18.0f, 26.0f, 22.0f}, 0.6f, 0.75f, matte(ivory, 0.5f), matte(teal, 0.5f));
	b.box({208.0f, 0.0f, 20.0f}, {7.0f, 24.0f, 3.0f}, Paint(lamp, 0.0f, 0.1f, 1.2f));
	b.tube({190.0f, 0.0f, 28.0f}, {190.0f, 0.0f, 62.0f}, 1.4f, 0.5f, 6, matte(ivory));
	b.ellipsoid({190.0f, 0.0f, 64.0f}, {3.0f, 3.0f, 3.0f}, 8, flat(light(saffron, 6.0f)));
	for (float x : {-150.0f, -50.0f, 50.0f, 150.0f})
		for (float s : {-1.0f, 1.0f}) b.box({x, s * 58.0f, -10.0f}, {4.0f, 14.0f, 3.0f}, matte(slate));
	m.nozzles = {{-318.0f, 92.0f, 8.0f}, {-318.0f, -92.0f, 8.0f}};
	m.nozzleRadius = 6.0f;
	m.wingtips = {};
}

// ---- Corridor Authority ----------------------------------------------------------------------

void buildTithe(MeshBuilder& b, ModelInfo& m) {
	// Tailless drone carried inside a ring wing.
	b.loft({{3.05f, 0.0f, 0.0f, 0.24f, 0.24f, 0.24f, 2.0f}, {2.6f, 0.0f, 0.0f, 0.42f, 0.42f, 0.42f, 2.0f}, {0.8f, 0.0f, 0.0f, 0.62f, 0.60f, 0.60f, 2.4f}, {-1.6f, 0.0f, 0.0f, 0.55f, 0.52f, 0.52f, 2.2f}, {-2.9f, 0.0f, 0.0f, 0.36f, 0.36f, 0.36f, 2.0f}},
		4, 16, [](const Vec3& p, const Vec3&) { return p.x < 0.9f && p.x > 0.5f ? skin(vermilion) : skin(iron); });
	b.ellipsoid({3.05f, 0.0f, 0.0f}, {0.34f, 0.3f, 0.3f}, 10, flat(light(hexColor(0xFF3A20), 5.0f)));
	for (int i = 0; i < 28; ++i) {
		const float a0 = kTau * static_cast<float>(i) / 28.0f, a1 = kTau * static_cast<float>(i + 1) / 28.0f;
		auto pt = [](float a, float x, float r) { return Vec3(x, std::cos(a) * r, std::sin(a) * r); };
		const Vec3 mid = normalize(pt(0.5f * (a0 + a1), 0.0f, 1.0f));
		const Paint p = (i % 7) == 0 ? skin(vermilion) : skin(gunmetal);
		b.quad(pt(a0, 0.6f, 2.2f), pt(a1, 0.6f, 2.2f), pt(a1, -1.5f, 2.3f), pt(a0, -1.5f, 2.3f), mid, p);
		b.quad(pt(a0, 0.6f, 2.2f), pt(a1, 0.6f, 2.2f), pt(a1, -1.5f, 2.16f), pt(a0, -1.5f, 2.16f), -mid, skin(iron));
		b.quad(pt(a0, -1.5f, 2.3f), pt(a1, -1.5f, 2.3f), pt(a1, -1.5f, 2.16f), pt(a0, -1.5f, 2.16f), {-1.0f, 0.0f, 0.0f}, skin(iron));
	}
	for (int i = 0; i < 3; ++i) {
		const float a = kPi * 0.5f + kTau * static_cast<float>(i) / 3.0f;
		fin(b, {{0.5f, std::cos(a) * 0.5f, std::sin(a) * 0.5f}, 1.8f, 0.07f}, {{0.3f, std::cos(a) * 2.2f, std::sin(a) * 2.2f}, 1.4f, 0.06f}, flat(skin(iron)));
	}
	nozzle(b, {-2.8f, 0.0f, 0.0f}, 0.34f, 0.5f);
	m.nozzles = {{-3.3f, 0.0f, 0.0f}};
	m.nozzleRadius = 0.3f;
	m.wingtips = {{-1.5f, 2.2f, 0.0f}, {-1.5f, -2.2f, 0.0f}};
	m.gun = {3.2f, 0.0f, -0.4f};
	m.rails = {{1.0f, 0.0f, -0.8f}};
}

void buildLien(MeshBuilder& b, ModelInfo& m) {
	const Color grey = hexColor(0x6B7078), dark = hexColor(0x343841);
	const PaintFn hull = [=](const Vec3& p, const Vec3& n) {
		if (p.x > 6.0f) return matte(black, 0.5f);
		const float chevron = p.x + std::fabs(p.y) * 1.2f;
		if (chevron < 0.6f && chevron > -0.2f && n.z > 0.0f) return skin(vermilion);
		return skin(n.z < -0.2f ? hexColor(0x8E939A) : (p.x < -2.0f ? dark : grey));
	};
	b.loft({{7.2f, 0.0f, 0.02f, 0.04f, 0.04f, 0.04f, 2.0f}, {5.8f, 0.0f, 0.03f, 0.36f, 0.34f, 0.32f, 2.0f}, {3.8f, 0.0f, 0.08f, 0.62f, 0.62f, 0.60f, 2.3f}, {1.4f, 0.0f, 0.06f, 0.86f, 0.74f, 0.92f, 2.8f},
		{-1.8f, 0.0f, 0.05f, 0.94f, 0.72f, 0.82f, 2.6f}, {-4.6f, 0.0f, 0.05f, 0.76f, 0.64f, 0.64f, 2.2f}, {-6.2f, 0.0f, 0.05f, 0.60f, 0.56f, 0.56f, 2.0f}}, 5, 22, hull);
	b.loft({{4.5f, 0.0f, 0.42f, 0.05f, 0.03f, 0.1f, 2.0f}, {3.6f, 0.0f, 0.52f, 0.36f, 0.32f, 0.2f, 2.0f}, {2.3f, 0.0f, 0.60f, 0.42f, 0.48f, 0.2f, 2.0f}, {0.6f, 0.0f, 0.66f, 0.18f, 0.16f, 0.2f, 2.0f}},
		4, 14, flat(glass(hexColor(0x3A1512))));
	b.loft({{3.3f, 0.0f, -0.72f, 0.62f, 0.30f, 0.34f, 5.0f}, {1.0f, 0.0f, -0.78f, 0.66f, 0.40f, 0.36f, 4.0f}, {-2.4f, 0.0f, -0.55f, 0.55f, 0.40f, 0.30f, 3.0f}}, 4, 14,
		[=](const Vec3& p, const Vec3&) { return p.x > 3.25f ? matte(black) : skin(dark); });
	bothSides(b, [&](float) {
		b.wing({{{1.5f, 0.75f, 0.05f}, 4.4f, 0.05f}, {{-2.6f, 5.0f, -0.18f}, 1.5f, 0.045f}}, 7, 9, [=](const Vec3& p, const Vec3& n) { return skin(p.y > 4.4f ? vermilion : (n.z < 0.0f ? hexColor(0x8E939A) : grey)); });
		b.wing({{{-3.7f, 0.6f, 0.1f}, 2.1f, 0.05f}, {{-5.4f, 2.5f, 0.05f}, 0.9f, 0.045f}}, 4, 7, flat(skin(dark)));
		smallMissile(b, {-0.6f, 3.1f, -0.42f}, 2.6f, 0.08f, hexColor(0xB9BCC0), vermilion);
	});
	fin(b, {{-2.4f, 0.0f, 0.65f}, 3.3f, 0.05f}, {{-5.0f, 0.0f, 3.0f}, 1.5f, 0.05f}, [=](const Vec3& p, const Vec3&) { return skin(p.z > 2.5f ? vermilion : dark); });
	nozzle(b, {-6.1f, 0.0f, 0.05f}, 0.55f, 0.9f);
	m.nozzles = {{-6.9f, 0.0f, 0.05f}};
	m.nozzleRadius = 0.48f;
	m.wingtips = {{-4.1f, 5.0f, -0.18f}, {-4.1f, -5.0f, -0.18f}};
	m.rails = {{0.0f, 3.1f, -0.5f}, {0.0f, -3.1f, -0.5f}};
	m.gun = {5.6f, 0.4f, 0.0f};
}

void buildExcise(MeshBuilder& b, ModelInfo& m) {
	const Color steel = hexColor(0x9AA0A6), dark = hexColor(0x2A2D35);
	b.loft({{11.4f, 0.0f, 0.0f, 0.03f, 0.03f, 0.03f, 2.0f}, {9.2f, 0.0f, 0.0f, 0.26f, 0.25f, 0.25f, 2.0f}, {6.0f, 0.0f, 0.05f, 0.56f, 0.54f, 0.50f, 2.2f}, {1.5f, 0.0f, 0.05f, 0.74f, 0.72f, 0.62f, 2.6f}, {-4.0f, 0.0f, 0.05f, 0.68f, 0.62f, 0.56f, 2.6f}, {-8.0f, 0.0f, 0.05f, 0.28f, 0.28f, 0.24f, 2.2f}},
		5, 20, [=](const Vec3& p, const Vec3& n) { return p.x > 8.4f ? skin(vermilion) : skin(n.z > 0.45f && p.x > 2.0f ? dark : steel, 0.3f); });
	b.loft({{6.9f, 0.0f, 0.40f, 0.05f, 0.03f, 0.1f, 2.0f}, {5.9f, 0.0f, 0.50f, 0.32f, 0.24f, 0.2f, 2.0f}, {4.4f, 0.0f, 0.58f, 0.36f, 0.34f, 0.2f, 2.0f}, {2.4f, 0.0f, 0.66f, 0.12f, 0.10f, 0.2f, 2.0f}}, 4, 14, flat(glass(hexColor(0x3A1512))));
	bothSides(b, [&](float) {
		// Engines ride at mid-wing, the fins stand on the engines.
		b.loft({{3.4f, 2.7f, 0.0f, 0.10f, 0.10f, 0.10f, 2.0f}, {2.2f, 2.7f, 0.0f, 0.44f, 0.44f, 0.44f, 2.0f}}, 3, 16, flat(matte(black)));
		b.loft({{2.4f, 2.7f, 0.0f, 0.72f, 0.72f, 0.72f, 2.0f}, {0.0f, 2.7f, 0.0f, 0.80f, 0.80f, 0.80f, 2.0f}, {-4.0f, 2.7f, 0.0f, 0.78f, 0.78f, 0.78f, 2.0f}, {-6.8f, 2.7f, 0.0f, 0.66f, 0.66f, 0.66f, 2.0f}},
			4, 18, [=](const Vec3& p, const Vec3&) { return p.x < 1.4f && p.x > 0.8f ? skin(vermilion) : skin(p.x > 2.3f ? dark : steel, 0.3f); }, false, true);
		b.wing({{{3.6f, 0.6f, 0.0f}, 8.6f, 0.035f}, {{0.6f, 2.7f, 0.0f}, 5.8f, 0.035f}, {{-3.0f, 5.6f, 0.0f}, 2.0f, 0.03f}}, 5, 8, [=](const Vec3& p, const Vec3&) { return skin(p.y > 5.0f ? vermilion : steel, 0.3f); });
		fin(b, {{-3.4f, 2.7f, 0.7f}, 3.0f, 0.05f}, {{-6.0f, 2.35f, 2.7f}, 1.3f, 0.05f}, flat(skin(dark)));
		nozzle(b, {-6.7f, 2.7f, 0.0f}, 0.66f, 1.1f);
	});
	m.nozzles = {{-7.7f, 2.7f, 0.0f}, {-7.7f, -2.7f, 0.0f}};
	m.nozzleRadius = 0.6f;
	m.wingtips = {{-5.0f, 5.6f, 0.0f}, {-5.0f, -5.6f, 0.0f}};
	m.rails = {{1.0f, 1.4f, -0.7f}, {1.0f, -1.4f, -0.7f}};
	m.gun = {8.0f, 0.0f, -0.4f};
}

void buildEscrow(MeshBuilder& b, ModelInfo& m) {
	const Color hullC = hexColor(0x565B52), dark = hexColor(0x2F322E);
	const PaintFn p1 = [=](const Vec3& p, const Vec3& n) {
		if (p.x < 5.0f && p.x > 3.6f) return skin(vermilion, 0.55f);
		return skin(n.z < -0.2f ? hexColor(0x8A8E86) : hullC, 0.55f);
	};
	b.loft({{15.0f, 0.0f, -0.2f, 0.3f, 0.3f, 0.3f, 2.0f}, {12.5f, 0.0f, 0.0f, 1.7f, 1.5f, 1.4f, 2.2f}, {7.0f, 0.0f, 0.1f, 2.5f, 2.1f, 2.0f, 2.8f}, {-3.0f, 0.0f, 0.1f, 2.5f, 1.9f, 1.8f, 2.8f}, {-10.0f, 0.0f, 0.3f, 1.0f, 0.8f, 0.7f, 2.2f}}, 5, 20, p1);
	b.loft({{13.9f, 0.0f, 0.55f, 0.5f, 0.2f, 0.2f, 3.0f}, {12.8f, 0.0f, 1.0f, 1.15f, 0.62f, 0.3f, 3.0f}, {11.4f, 0.0f, 1.3f, 1.3f, 0.62f, 0.3f, 3.0f}, {9.6f, 0.0f, 1.5f, 1.0f, 0.4f, 0.3f, 3.0f}}, 3, 14, flat(glass(hexColor(0x3A1512))));
	bothSides(b, [&](float) {
		b.wing({{{8.0f, 1.8f, 0.5f}, 13.0f, 0.10f}, {{3.0f, 8.0f, 0.7f}, 8.5f, 0.09f}, {{-3.6f, 21.0f, 1.3f}, 3.0f, 0.07f}}, 5, 9, [=](const Vec3& p, const Vec3& n) { return skin(p.y > 19.5f ? vermilion : (n.z < 0.0f ? hexColor(0x8A8E86) : hullC), 0.55f); });
		b.loft({{2.0f, 8.0f, 0.7f, 0.9f, 0.8f, 0.8f, 2.4f}, {-8.0f, 8.0f, 0.9f, 0.7f, 0.6f, 0.6f, 2.2f}, {-18.0f, 8.0f, 1.2f, 0.3f, 0.3f, 0.3f, 2.0f}}, 4, 12, flat(skin(hullC, 0.55f)));
		fin(b, {{-13.4f, 8.0f, 1.3f}, 5.0f, 0.06f}, {{-16.6f, 8.4f, 6.4f}, 2.6f, 0.05f}, [=](const Vec3& p, const Vec3&) { return skin(p.z > 5.4f ? vermilion : dark, 0.55f); });
		for (float y : {5.2f, 12.0f}) {
			const float x0 = y < 8.0f ? 5.0f : 1.4f;
			b.loft({{x0, y, 1.9f, 0.86f, 0.8f, 0.8f, 2.4f}, {x0 - 2.4f, y, 1.9f, 0.95f, 0.88f, 0.88f, 2.2f}, {x0 - 6.0f, y, 1.8f, 0.7f, 0.66f, 0.66f, 2.0f}}, 4, 14, [=](const Vec3& p, const Vec3&) { return p.x > x0 - 0.05f ? matte(black) : skin(dark, 0.55f); });
			nozzle(b, {x0 - 5.9f, y, 1.8f}, 0.62f, 0.9f);
		}
	});
	b.wing({{{-14.6f, -8.0f, 5.9f}, 3.0f, 0.05f}, {{-14.6f, 8.0f, 5.9f}, 3.0f, 0.05f}}, 4, 7, flat(skin(hullC, 0.55f)));
	m.nozzles = {{-1.8f, 5.2f, 1.8f}, {-1.8f, -5.2f, 1.8f}, {-5.4f, 12.0f, 1.8f}, {-5.4f, -12.0f, 1.8f}};
	m.nozzleRadius = 0.56f;
	m.wingtips = {{-6.6f, 21.0f, 1.3f}, {-6.6f, -21.0f, 1.3f}};
}

void buildLedger(MeshBuilder& b, ModelInfo& m) {
	// The Authority's flying counting-house: a 520 m crescent wing around a rotating vault ring.
	const Color plate = hexColor(0x3C4048), dark = hexColor(0x22252B);
	const PaintFn hull = [=](const Vec3& p, const Vec3& n) {
		const uint32_t cell = hash32(static_cast<uint32_t>(static_cast<int>(std::floor(p.x / 13.0f)) * 91 + static_cast<int>(std::floor(p.y / 17.0f)) * 57 + (n.z > 0.0f ? 5 : 0)));
		if (cell % 23U == 0U) return Paint(hexColor(0xFFB070), 0.0f, 0.4f, 1.6f);
		return Paint(cell % 5U == 0U ? dark : (cell % 7U == 0U ? hexColor(0x4C515A) : plate), 0.5f, 0.55f, 0.0f, Detail::Panels);
	};
	b.loft({{150.0f, 0.0f, 0.0f, 4.0f, 3.0f, 3.0f, 2.0f}, {118.0f, 0.0f, 0.0f, 24.0f, 14.0f, 12.0f, 2.4f}, {60.0f, 0.0f, 0.0f, 40.0f, 24.0f, 20.0f, 3.2f}, {-20.0f, 0.0f, 0.0f, 46.0f, 26.0f, 22.0f, 3.6f}, {-90.0f, 0.0f, 2.0f, 30.0f, 18.0f, 15.0f, 3.0f}, {-128.0f, 0.0f, 4.0f, 10.0f, 7.0f, 6.0f, 2.4f}}, 5, 26, hull);
	bothSides(b, [&](float) {
		b.wing({{{92.0f, 26.0f, 0.0f}, 150.0f, 0.15f}, {{66.0f, 90.0f, 6.0f}, 104.0f, 0.14f}, {{4.0f, 176.0f, 10.0f}, 74.0f, 0.12f}, {{-84.0f, 262.0f, 2.0f}, 34.0f, 0.10f}}, 7, 12, hull);
		fin(b, {{12.0f, 98.0f, 9.0f}, 46.0f, 0.10f}, {{-24.0f, 112.0f, 68.0f}, 26.0f, 0.08f}, [=](const Vec3& p, const Vec3& n) { return p.z > 56.0f ? skin(vermilion, 0.5f) : hull(p, n); });
		for (int i = 0; i < 5; ++i) b.box({40.0f - 16.0f * static_cast<float>(i), 60.0f + 18.0f * static_cast<float>(i), 13.0f}, {9.0f, 5.0f, 5.0f}, Paint(plate, 0.5f, 0.6f, 0.0f, Detail::Windows));
		b.box({118.0f, 16.0f, 4.0f}, {12.0f, 1.0f, 3.0f}, light(hexColor(0xFF7A3C), 2.0f));
	});
	b.boxTapered({44.0f, 0.0f, 34.0f}, {30.0f, 15.0f, 16.0f}, 0.55f, 0.7f, Paint(plate, 0.4f, 0.6f, 0.0f, Detail::Windows), skin(dark));
	b.box({66.0f, 0.0f, 40.0f}, {3.0f, 11.0f, 3.0f}, light(hexColor(0xFF9A5C), 2.5f));
	// Housing of the vault ring, underneath.
	b.ring({-18.0f, 0.0f, -30.0f}, kUp, 34.0f, 7.0f, 32, 8, metalPaint(hexColor(0x6A5A48), 0.45f));
	m.radius = 270.0f;
}

void buildLedgerEngine(MeshBuilder& b, ModelInfo& m) {
	b.loft({{26.0f, 0.0f, 0.0f, 10.0f, 10.0f, 10.0f, 2.2f}, {12.0f, 0.0f, 0.0f, 12.5f, 12.0f, 12.0f, 2.2f}, {-16.0f, 0.0f, 0.0f, 11.0f, 10.5f, 10.5f, 2.0f}, {-28.0f, 0.0f, 0.0f, 8.5f, 8.5f, 8.5f, 2.0f}}, 4, 18,
		[](const Vec3& p, const Vec3&) { return p.x > 25.5f ? matte(black) : (p.x < 14.0f && p.x > 9.0f ? skin(vermilion, 0.5f) : skin(hexColor(0x4C515A), 0.5f)); });
	b.tube({-27.0f, 0.0f, 0.0f}, {-34.0f, 0.0f, 0.0f}, 8.6f, 7.2f, 18, metalPaint(gunmetal), false, false);
	b.tube({-28.5f, 0.0f, 0.0f}, {-29.0f, 0.0f, 0.0f}, 7.0f, 7.0f, 18, light(hexColor(0xFF8A3C), 4.0f));
	m.nozzles = {{-34.0f, 0.0f, 0.0f}};
	m.nozzleRadius = 7.0f;
}

void buildLedgerCore(MeshBuilder& b, ModelInfo&) {
	b.ellipsoid({0.0f, 0.0f, 0.0f}, {17.0f, 17.0f, 13.0f}, 20, [](const Vec3& p, const Vec3&) {
		return std::fabs(p.z) < 3.0f ? light(hexColor(0xFFB24A), 5.0f) : metalPaint(hexColor(0x8A744C), 0.35f);
	});
	for (int i = 0; i < 6; ++i) {
		const float a = kTau * static_cast<float>(i) / 6.0f;
		b.place({std::cos(a) * 21.0f, std::sin(a) * 21.0f, 0.0f}, yawRotation(a));
		b.box({0.0f, 0.0f, 0.0f}, {5.0f, 2.2f, 8.0f}, metalPaint(hexColor(0x5A4C3A), 0.45f));
	}
	b.place({});
}

void buildTurret(MeshBuilder& b, ModelInfo& m) {
	b.tube({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.6f}, 3.4f, 3.0f, 14, matte(iron, 0.6f));
	b.boxTapered({0.0f, 0.0f, 2.7f}, {2.6f, 2.2f, 1.3f}, 0.7f, 0.7f, skin(hexColor(0x5C6169)), skin(vermilion));
	for (float y : {-0.8f, 0.8f}) b.tube({1.5f, y, 2.9f}, {7.2f, y, 3.7f}, 0.28f, 0.2f, 8, metalPaint(slate));
	m.gun = {7.2f, 0.0f, 3.7f};
}

void buildFlak(MeshBuilder& b, ModelInfo& m) {
	b.prism({{6.0f, 0.0f}, {3.0f, 5.2f}, {-3.0f, 5.2f}, {-6.0f, 0.0f}, {-3.0f, -5.2f}, {3.0f, -5.2f}}, 0.0f, 2.4f, 0.86f, matte(concrete), matte(hexColor(0x77736B)));
	b.place({0.0f, 0.0f, 2.2f});
	buildTurret(b, m);
	b.place({});
	m.gun = {7.2f, 0.0f, 5.9f};
}

void buildSam(MeshBuilder& b, ModelInfo& m) {
	b.box({0.0f, 0.0f, 1.3f}, {6.0f, 1.9f, 0.7f}, matte(hexColor(0x5E6152)));
	b.boxTapered({4.6f, 0.0f, 2.8f}, {1.4f, 1.8f, 1.0f}, 0.75f, 0.9f, matte(hexColor(0x6E7260)), matte(hexColor(0x5E6152)));
	bothSides(b, [&](float) { for (float x : {-4.4f, -2.2f, 1.6f, 4.2f}) b.tube({x, 1.5f, 0.75f}, {x, 2.2f, 0.75f}, 0.8f, 0.8f, 12, matte(black)); });
	b.place({-1.6f, 0.0f, 3.2f}, bodyRotation(0.7f, 0.0f, 0.0f));
	for (float y : {-1.1f, 0.0f, 1.1f})
		for (float z : {0.0f, 1.05f}) {
			b.box({0.0f, y, z}, {3.6f, 0.5f, 0.48f}, matte(hexColor(0x767A66)));
			b.box({3.62f, y, z}, {0.04f, 0.4f, 0.38f}, matte(vermilion));
		}
	b.place({});
	m.rails = {{1.8f, 0.0f, 6.0f}};
}

void buildRadar(MeshBuilder& b, ModelInfo&) {
	b.boxTapered({0.0f, 0.0f, 3.0f}, {5.0f, 5.0f, 3.0f}, 0.8f, 0.8f, Paint(concrete, 0.0f, 0.8f, 0.0f, Detail::Windows), matte(slate));
	b.tube({0.0f, 0.0f, 6.0f}, {0.0f, 0.0f, 12.0f}, 1.2f, 0.9f, 10, metalPaint(gunmetal));
	b.place({0.0f, 0.0f, 14.0f}, bodyRotation(0.35f, 0.0f, 0.0f));
	const int seg = 20;
	for (int i = 0; i < seg; ++i)
		for (int r = 0; r < 3; ++r) {
			auto pt = [&](int k, int q) {
				const float a = kTau * static_cast<float>(k) / static_cast<float>(seg), rad = 7.5f * static_cast<float>(q) / 3.0f;
				return Vec3(rad * rad * 0.045f, std::cos(a) * rad, std::sin(a) * rad);
			};
			for (float s : {1.0f, -1.0f}) b.quad(pt(i, r), pt(i + 1, r), pt(i + 1, r + 1), pt(i, r + 1), {s, 0.0f, 0.0f}, s > 0.0f ? matte(ivory, 0.5f) : matte(iron));
		}
	b.tube({0.0f, 0.0f, 0.0f}, {5.0f, 0.0f, 0.0f}, 0.25f, 0.6f, 6, matte(vermilion));
	b.place({});
}

void buildCrawler(MeshBuilder& b, ModelInfo& m) {
	bothSides(b, [&](float) { b.loft({{5.4f, 2.6f, 1.0f, 0.7f, 0.5f, 0.4f, 4.0f}, {4.4f, 2.6f, 1.1f, 0.8f, 1.0f, 1.0f, 4.0f}, {-4.4f, 2.6f, 1.1f, 0.8f, 1.0f, 1.0f, 4.0f}, {-5.4f, 2.6f, 1.0f, 0.7f, 0.5f, 0.4f, 4.0f}}, 2, 12, flat(matte(black))); });
	b.boxTapered({0.0f, 0.0f, 2.0f}, {4.8f, 2.4f, 1.0f}, 0.85f, 0.9f, matte(hexColor(0x6A6250)), matte(hexColor(0x7A7260)));
	b.boxTapered({-0.4f, 0.0f, 3.7f}, {2.2f, 1.9f, 0.8f}, 0.7f, 0.7f, matte(hexColor(0x5A5344)), matte(vermilion));
	b.tube({1.4f, 0.0f, 3.8f}, {7.4f, 0.0f, 4.3f}, 0.3f, 0.24f, 8, metalPaint(slate));
	m.gun = {7.4f, 0.0f, 4.3f};
}

void trainBody(MeshBuilder& b, float half, const Color& c) {
	for (int i = 0; i < 6; ++i)
		bothSides(b, [&](float) { b.tube({-half + 4.0f + (2.0f * half - 8.0f) * static_cast<float>(i) / 5.0f, 5.0f, 3.0f}, {-half + 4.0f + (2.0f * half - 8.0f) * static_cast<float>(i) / 5.0f, 7.4f, 3.0f}, 3.0f, 3.0f, 14, matte(black)); });
	b.boxTapered({0.0f, 0.0f, 7.5f}, {half, 6.6f, 3.0f}, 1.0f, 0.94f, Paint(c, 0.3f, 0.6f, 0.0f, Detail::Panels), matte(slate));
	b.box({0.0f, 0.0f, 10.9f}, {half * 0.98f, 6.7f, 0.4f}, matte(vermilion));
}

void buildTrainEngine(MeshBuilder& b, ModelInfo&) {
	trainBody(b, 26.0f, hexColor(0x4A4E54));
	b.loft({{34.0f, 0.0f, 8.0f, 0.8f, 1.0f, 2.0f, 3.0f}, {29.0f, 0.0f, 9.0f, 5.4f, 4.4f, 5.0f, 3.4f}, {14.0f, 0.0f, 10.0f, 6.4f, 7.4f, 5.0f, 3.6f}, {-16.0f, 0.0f, 10.0f, 6.4f, 7.0f, 5.0f, 4.0f}, {-26.0f, 0.0f, 10.0f, 6.2f, 5.0f, 4.0f, 4.0f}}, 4, 18,
		[](const Vec3& p, const Vec3& n) { return p.x > 27.0f && n.z > 0.2f ? skin(vermilion, 0.5f) : skin(hexColor(0x3F434A), 0.5f); });
	b.box({24.0f, 0.0f, 14.2f}, {2.0f, 4.2f, 0.9f}, light(hexColor(0xFFC27A), 2.2f));
	for (float x : {-4.0f, -12.0f, -20.0f}) b.tube({x, 0.0f, 16.0f}, {x, 0.0f, 21.0f}, 1.6f, 1.9f, 10, metalPaint(gunmetal));
}

void buildTrainCar(MeshBuilder& b, ModelInfo&) {
	trainBody(b, 22.0f, hexColor(0x50545A));
	for (int i = 0; i < 4; ++i) b.boxTapered({-15.0f + 10.0f * static_cast<float>(i), 0.0f, 13.2f}, {4.3f, 5.4f, 2.4f}, 0.92f, 0.9f, Paint(hexColor(0x676B70), 0.2f, 0.6f, 0.0f, Detail::Panels), matte(hexColor(0x585C62)));
}

void buildSiegeCar(MeshBuilder& b, ModelInfo& m) {
	trainBody(b, 30.0f, hexColor(0x3A3D42));
	b.tube({0.0f, 0.0f, 11.0f}, {0.0f, 0.0f, 16.0f}, 8.0f, 7.0f, 20, metalPaint(iron, 0.5f));
	b.boxTapered({-3.0f, 0.0f, 19.0f}, {10.0f, 6.0f, 4.0f}, 0.8f, 0.8f, skin(hexColor(0x4C515A), 0.5f), skin(vermilion, 0.5f));
	b.tube({4.0f, 0.0f, 20.0f}, {44.0f, 0.0f, 32.0f}, 2.3f, 1.7f, 14, metalPaint(slate));
	b.tube({41.0f, 0.0f, 31.0f}, {46.0f, 0.0f, 32.6f}, 2.6f, 2.6f, 14, metalPaint(gunmetal));
	m.gun = {46.0f, 0.0f, 32.6f};
}

void shipHull(MeshBuilder& b, float len, float beam, float height, const Color& c) {
	b.loft({{len * 0.5f, 0.0f, 0.0f, beam * 0.03f, height * 1.25f, height * 0.4f, 2.0f}, {len * 0.38f, 0.0f, 0.0f, beam * 0.26f, height * 1.12f, height * 0.6f, 2.8f}, {len * 0.15f, 0.0f, 0.0f, beam * 0.48f, height, height * 0.6f, 5.0f},
		{-len * 0.35f, 0.0f, 0.0f, beam * 0.5f, height * 0.92f, height * 0.6f, 6.0f}, {-len * 0.5f, 0.0f, 0.0f, beam * 0.42f, height * 0.92f, height * 0.6f, 6.0f}}, 4, 20, [=](const Vec3& p, const Vec3& n) {
			if (n.z > 0.75f) return matte(hexColor(0x4A4540), 0.8f);
			return matte(p.z < height * 0.18f ? hexColor(0x6B2A20) : c, 0.55f);
		});
}

void buildCorvette(MeshBuilder& b, ModelInfo&) {
	const Color g = hexColor(0x7B828A);
	shipHull(b, 86.0f, 14.0f, 5.0f, g);
	b.boxTapered({4.0f, 0.0f, 8.0f}, {13.0f, 5.2f, 3.6f}, 0.8f, 0.8f, Paint(g, 0.1f, 0.6f, 0.0f, Detail::Windows), matte(slate));
	b.boxTapered({6.0f, 0.0f, 14.0f}, {6.0f, 3.8f, 2.6f}, 0.75f, 0.8f, matte(hexColor(0x8D949B)), matte(slate));
	b.box({11.2f, 0.0f, 14.4f}, {0.5f, 3.2f, 0.7f}, light(hexColor(0xFFC27A), 1.4f));
	b.boxTapered({-1.0f, 0.0f, 21.0f}, {1.4f, 1.4f, 5.0f}, 0.3f, 0.3f, matte(slate), matte(slate));
	b.box({-1.0f, 0.0f, 23.0f}, {0.4f, 4.5f, 0.4f}, matte(slate));
	b.boxTapered({-14.0f, 0.0f, 7.6f}, {5.0f, 3.6f, 3.0f}, 0.8f, 0.8f, matte(g), matte(vermilion));
}

void buildCruiser(MeshBuilder& b, ModelInfo&) {
	const Color g = hexColor(0x656C75);
	shipHull(b, 190.0f, 26.0f, 9.0f, g);
	b.boxTapered({14.0f, 0.0f, 15.0f}, {30.0f, 9.5f, 6.5f}, 0.88f, 0.8f, Paint(g, 0.1f, 0.6f, 0.0f, Detail::Windows), matte(slate));
	b.boxTapered({22.0f, 0.0f, 28.0f}, {13.0f, 7.4f, 7.0f}, 0.65f, 0.7f, Paint(hexColor(0x7B828A), 0.1f, 0.6f, 0.0f, Detail::Windows), matte(slate));
	b.box({32.0f, 0.0f, 29.0f}, {1.2f, 6.2f, 1.1f}, light(hexColor(0xFFC27A), 1.4f));
	b.boxTapered({18.0f, 0.0f, 45.0f}, {3.2f, 3.2f, 11.0f}, 0.25f, 0.25f, matte(slate), matte(vermilion));
	b.box({18.0f, 0.0f, 48.0f}, {0.8f, 10.0f, 0.6f}, matte(slate));
	b.boxTapered({-22.0f, 0.0f, 16.0f}, {9.0f, 7.0f, 7.0f}, 0.7f, 0.75f, matte(g), matte(black));
	b.boxTapered({-46.0f, 0.0f, 13.0f}, {12.0f, 8.5f, 4.5f}, 0.9f, 0.88f, matte(g), matte(slate));
	for (int i = 0; i < 10; ++i) b.box({62.0f - 3.6f * static_cast<float>(i % 5), i < 5 ? 3.0f : -3.0f, 10.0f}, {1.4f, 2.2f, 0.5f}, matte(vermilion));
	b.box({-76.0f, 0.0f, 9.0f}, {15.0f, 9.0f, 0.3f}, matte(hexColor(0x3A3A3C)));
	b.ring({-76.0f, 0.0f, 9.4f}, kUp, 6.5f, 0.25f, 24, 4, matte(ivory));
}

void buildTanker(MeshBuilder& b, ModelInfo&) {
	shipHull(b, 210.0f, 34.0f, 10.0f, hexColor(0x3F5E62));
	for (int i = 0; i < 5; ++i) b.ellipsoid({62.0f - 27.0f * static_cast<float>(i), 0.0f, 12.0f}, {12.0f, 12.0f, 12.0f}, 18, [](const Vec3& p, const Vec3&) { return matte(p.z < 15.0f && p.z > 12.0f ? vermilion : ivory, 0.45f); });
	b.boxTapered({-84.0f, 0.0f, 22.0f}, {9.0f, 13.0f, 13.0f}, 0.9f, 0.9f, Paint(ivory, 0.0f, 0.6f, 0.0f, Detail::Windows), matte(slate));
	b.box({-76.0f, 0.0f, 33.0f}, {1.0f, 12.0f, 1.3f}, light(hexColor(0xFFC27A), 1.2f));
	b.tube({-92.0f, 0.0f, 34.0f}, {-92.0f, 0.0f, 46.0f}, 3.4f, 3.0f, 14, matte(vermilion));
}

void buildClampTower(MeshBuilder& b, ModelInfo&) {
	const Paint frame = matte(hexColor(0x6B5F52), 0.7f);
	bothSides(b, [&](float) {
		for (float x : {-12.0f, 12.0f}) b.tube({x, 13.0f, 0.0f}, {x * 0.5f, 6.0f, 170.0f}, 3.4f, 2.2f, 8, frame);
	});
	for (int i = 0; i < 6; ++i) {
		const float z = 14.0f + 28.0f * static_cast<float>(i), k = 1.0f - 0.5f * z / 170.0f;
		b.box({0.0f, 0.0f, z}, {13.0f * k + 1.0f, 14.0f * k + 1.0f, 1.4f}, matte(hexColor(0x4C453C)));
	}
	b.boxTapered({0.0f, 0.0f, 182.0f}, {15.0f, 12.0f, 13.0f}, 0.85f, 0.85f, skin(iron, 0.55f), skin(vermilion, 0.5f));
	// The jaw that holds the liner's cable.
	for (float s : {-1.0f, 1.0f}) {
		b.box({24.0f, s * 9.0f, 184.0f}, {14.0f, 2.6f, 5.0f}, metalPaint(gunmetal, 0.5f));
		b.box({38.0f, s * 5.5f, 184.0f}, {3.0f, 5.0f, 5.0f}, metalPaint(gunmetal, 0.5f));
	}
	b.ellipsoid({0.0f, 0.0f, 200.0f}, {4.0f, 4.0f, 4.0f}, 10, flat(light(hexColor(0xFF3A20), 5.0f)));
}

void buildCrane(MeshBuilder& b, ModelInfo&) {
	const Paint o = matte(hexColor(0xB5512C), 0.65f);
	bothSides(b, [&](float) { for (float x : {-10.0f, 10.0f}) b.tube({x, 9.0f, 0.0f}, {x * 0.7f, 7.0f, 46.0f}, 1.2f, 1.0f, 6, o); });
	b.box({0.0f, 0.0f, 47.0f}, {9.0f, 8.5f, 1.6f}, o);
	b.box({22.0f, 0.0f, 51.0f}, {42.0f, 1.8f, 1.8f}, o);
	b.tube({0.0f, 0.0f, 50.0f}, {-4.0f, 0.0f, 72.0f}, 1.2f, 0.8f, 6, o);
	b.tube({-4.0f, 0.0f, 72.0f}, {58.0f, 0.0f, 53.0f}, 0.35f, 0.35f, 5, matte(slate));
	b.box({38.0f, 0.0f, 48.0f}, {2.5f, 2.2f, 1.6f}, matte(slate));
	b.tube({38.0f, 0.0f, 47.0f}, {38.0f, 0.0f, 24.0f}, 0.2f, 0.2f, 4, matte(slate));
}

void buildTollSpire(MeshBuilder& b, ModelInfo&) {
	// 900 m needle carrying four metering rings.
	const Color stone = hexColor(0xA49B8C);
	b.boxTapered({0.0f, 0.0f, 20.0f}, {95.0f, 95.0f, 30.0f}, 0.8f, 0.8f, Paint(concrete, 0.0f, 0.8f, 0.0f, Detail::Windows), matte(stone));
	const std::vector<Vec2> oct = {{40.0f, 16.0f}, {16.0f, 40.0f}, {-16.0f, 40.0f}, {-40.0f, 16.0f}, {-40.0f, -16.0f}, {-16.0f, -40.0f}, {16.0f, -40.0f}, {40.0f, -16.0f}};
	b.prism(oct, 48.0f, 420.0f, 0.62f, Paint(stone, 0.05f, 0.7f, 0.0f, Detail::Windows), matte(stone));
	std::vector<Vec2> upper;
	for (const Vec2& p : oct) upper.push_back(p * 0.62f);
	b.prism(upper, 420.0f, 800.0f, 0.4f, Paint(hexColor(0x8B8478), 0.1f, 0.6f, 0.0f, Detail::Windows), matte(stone));
	b.tube({0.0f, 0.0f, 800.0f}, {0.0f, 0.0f, 930.0f}, 7.0f, 0.6f, 10, metalPaint(gunmetal));
	const float rz[4] = {250.0f, 400.0f, 540.0f, 670.0f}, rr[4] = {128.0f, 108.0f, 88.0f, 68.0f};
	for (int i = 0; i < 4; ++i) {
		b.ring({0.0f, 0.0f, rz[i]}, kUp, rr[i], 5.5f, 48, 8, skin(i % 2 == 0 ? vermilion : iron, 0.5f));
		b.ring({0.0f, 0.0f, rz[i]}, kUp, rr[i] + 5.6f, 0.9f, 48, 4, light(hexColor(0xFF7A3C), 4.0f));
		for (int k = 0; k < 4; ++k) {
			const float a = kPi * 0.25f + kPi * 0.5f * static_cast<float>(k);
			b.tube({std::cos(a) * 22.0f, std::sin(a) * 22.0f, rz[i] - 14.0f}, {std::cos(a) * rr[i], std::sin(a) * rr[i], rz[i]}, 2.6f, 2.0f, 6, matte(iron));
		}
	}
}

void buildJammer(MeshBuilder& b, ModelInfo&) {
	b.boxTapered({0.0f, 0.0f, 6.0f}, {12.0f, 12.0f, 6.0f}, 0.8f, 0.8f, Paint(concrete, 0.0f, 0.8f, 0.0f, Detail::Windows), matte(slate));
	b.tube({0.0f, 0.0f, 12.0f}, {0.0f, 0.0f, 96.0f}, 3.0f, 1.2f, 8, skin(iron, 0.5f));
	for (int i = 0; i < 4; ++i) {
		const float z = 40.0f + 16.0f * static_cast<float>(i);
		b.ring({0.0f, 0.0f, z}, kUp, 13.0f - 2.0f * static_cast<float>(i), 1.1f, 20, 6, i % 2 == 0 ? light(hexColor(0x9A5CFF), 3.0f) : metalPaint(gunmetal));
		b.box({0.0f, 0.0f, z}, {12.0f - 2.0f * static_cast<float>(i), 0.6f, 0.6f}, matte(iron));
	}
	b.ellipsoid({0.0f, 0.0f, 99.0f}, {4.0f, 4.0f, 4.0f}, 12, flat(light(hexColor(0x9A5CFF), 6.0f)));
}

void buildRelay(MeshBuilder& b, ModelInfo& m) {
	b.boxTapered({0.0f, 0.0f, 9.0f}, {15.0f, 15.0f, 9.0f}, 0.85f, 0.85f, Paint(hexColor(0x8D7F6C), 0.0f, 0.8f, 0.0f, Detail::Windows), matte(slate));
	b.tube({0.0f, 0.0f, 18.0f}, {0.0f, 0.0f, 64.0f}, 4.0f, 2.8f, 10, skin(iron, 0.5f));
	for (int i = 0; i < 3; ++i) {
		const float a = kTau * static_cast<float>(i) / 3.0f;
		b.parent({std::cos(a) * 9.0f, std::sin(a) * 9.0f, 52.0f}, yawRotation(a), 1.15f);
		buildRadar(b, m);
	}
	b.parent({});
	b.ellipsoid({0.0f, 0.0f, 88.0f}, {3.0f, 3.0f, 3.0f}, 10, flat(light(hexColor(0xFF3A20), 5.0f)));
}

void buildFuelTank(MeshBuilder& b, ModelInfo&) {
	b.tube({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 20.0f}, 18.0f, 18.0f, 28, matte(ivory, 0.5f), false, true);
	b.tube({0.0f, 0.0f, 13.0f}, {0.0f, 0.0f, 16.0f}, 18.15f, 18.15f, 28, matte(vermilion, 0.5f), false, false);
	b.tube({0.0f, 0.0f, 20.0f}, {0.0f, 0.0f, 24.0f}, 18.0f, 2.0f, 28, matte(hexColor(0xB5AC98)));
	b.ring({0.0f, 0.0f, 20.0f}, kUp, 18.3f, 0.5f, 28, 4, matte(slate));
}

void buildVault(MeshBuilder& b, ModelInfo&) {
	const std::vector<Vec2> hex = {{42.0f, 0.0f}, {21.0f, 36.0f}, {-21.0f, 36.0f}, {-42.0f, 0.0f}, {-21.0f, -36.0f}, {21.0f, -36.0f}};
	b.prism(hex, 0.0f, 60.0f, 0.9f, Paint(hexColor(0x5E5A55), 0.1f, 0.6f, 0.0f, Detail::Windows), matte(slate));
	std::vector<Vec2> inner;
	for (const Vec2& p : hex) inner.push_back(p * 0.72f);
	b.prism(inner, 60.0f, 230.0f, 0.8f, Paint(hexColor(0x3E4149), 0.4f, 0.4f, 0.0f, Detail::Windows), matte(vermilion));
	b.ring({0.0f, 0.0f, 150.0f}, kUp, 40.0f, 3.0f, 36, 6, light(hexColor(0xFFB24A), 3.0f));
	b.tube({0.0f, 0.0f, 230.0f}, {0.0f, 0.0f, 280.0f}, 4.0f, 0.5f, 8, metalPaint(gunmetal));
}

void buildGovernor(MeshBuilder& b, ModelInfo&) {
	// Storm governor: a pylon with a slowly turning collar that brakes the wind.
	b.prism({{60.0f, 0.0f}, {30.0f, 52.0f}, {-30.0f, 52.0f}, {-60.0f, 0.0f}, {-30.0f, -52.0f}, {30.0f, -52.0f}}, -6.0f, 40.0f, 0.7f, Paint(concrete, 0.0f, 0.8f, 0.0f, Detail::Windows), matte(slate));
	b.tube({0.0f, 0.0f, 40.0f}, {0.0f, 0.0f, 340.0f}, 24.0f, 12.0f, 16, Paint(hexColor(0x565B63), 0.3f, 0.5f, 0.0f, Detail::Windows));
	b.ring({0.0f, 0.0f, 350.0f}, kUp, 74.0f, 11.0f, 44, 10, skin(hexColor(0x4A4E56), 0.45f));
	b.ring({0.0f, 0.0f, 350.0f}, kUp, 85.5f, 1.6f, 44, 5, light(hexColor(0x58C7FF), 5.0f));
	for (int k = 0; k < 6; ++k) {
		const float a = kTau * static_cast<float>(k) / 6.0f;
		b.tube({0.0f, 0.0f, 350.0f}, {std::cos(a) * 74.0f, std::sin(a) * 74.0f, 350.0f}, 5.0f, 3.0f, 8, metalPaint(gunmetal, 0.5f));
	}
	b.ellipsoid({0.0f, 0.0f, 362.0f}, {24.0f, 24.0f, 20.0f}, 18, [](const Vec3& p, const Vec3&) { return p.z > 368.0f ? light(hexColor(0x58C7FF), 4.0f) : skin(vermilion, 0.45f); });
}

void buildSearchlight(MeshBuilder& b, ModelInfo&) {
	b.boxTapered({0.0f, 0.0f, 8.0f}, {5.0f, 5.0f, 8.0f}, 0.7f, 0.7f, matte(concrete), matte(slate));
	b.place({0.0f, 0.0f, 19.0f}, bodyRotation(0.6f, 0.0f, 0.0f));
	b.tube({-3.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}, 2.6f, 3.4f, 16, matte(iron));
	b.tube({3.0f, 0.0f, 0.0f}, {3.1f, 0.0f, 0.0f}, 3.1f, 3.1f, 16, light(hexColor(0xFFF1CF), 9.0f));
	b.place({});
}

void buildFlame(MeshBuilder& b, ModelInfo&) {
	// Unit exhaust plume along -X. Alpha carries the fade.
	const int seg = 14, rows = 8;
	auto ringAt = [](float t) { return Vec2(-t, (0.92f + 0.35f * std::sin(t * 3.0f)) * (1.0f - t * t)); };
	for (int layer = 0; layer < 2; ++layer)
		for (int r = 0; r < rows; ++r)
			for (int i = 0; i < seg; ++i) {
				const float t0 = static_cast<float>(r) / static_cast<float>(rows), t1 = static_cast<float>(r + 1) / static_cast<float>(rows);
				const float k = layer == 0 ? 1.0f : 0.55f, len = layer == 0 ? 1.0f : 0.6f;
				const Vec2 p0 = ringAt(t0), p1 = ringAt(t1);
				const float a0 = kTau * static_cast<float>(i) / static_cast<float>(seg), a1 = kTau * static_cast<float>(i + 1) / static_cast<float>(seg);
				const Vec3 d0(0.0f, std::cos(a0), std::sin(a0)), d1(0.0f, std::cos(a1), std::sin(a1));
				const Vec3 pos[4] = {Vec3(p0.x * len, 0.0f, 0.0f) + d0 * (p0.y * k), Vec3(p0.x * len, 0.0f, 0.0f) + d1 * (p0.y * k), Vec3(p1.x * len, 0.0f, 0.0f) + d1 * (p1.y * k), Vec3(p1.x * len, 0.0f, 0.0f) + d0 * (p1.y * k)};
				const Vec3 nrm[4] = {d0, d1, d1, d0};
				Paint p = light(layer == 0 ? hexColor(0xFF7A2E) : hexColor(0xCFE2FF), layer == 0 ? 2.0f : 6.0f);
				p.c.a = (1.0f - t0) * (layer == 0 ? 0.55f : 1.0f);
				b.quadSmooth(pos, nrm, p);
			}
}

void buildHangarFloor(MeshBuilder& b, ModelInfo&) {
	std::vector<Vec2> o;
	for (int i = 0; i < 48; ++i) o.push_back(dirFromAngle(kTau * static_cast<float>(i) / 48.0f) * 17.0f);
	b.prism(o, -0.7f, 0.0f, 0.985f, matte(slate, 0.4f), Paint(hexColor(0x23272D), 0.4f, 0.16f));
	b.ring({0.0f, 0.0f, 0.0f}, kUp, 16.2f, 0.09f, 64, 4, light(saffron, 5.0f));
	b.ring({0.0f, 0.0f, 0.0f}, kUp, 12.0f, 0.04f, 64, 4, light(lamp, 1.5f));
	for (int i = 0; i < 36; ++i) {
		b.place({}, yawRotation(kTau * static_cast<float>(i) / 36.0f));
		b.box({15.2f, 0.0f, 0.01f}, {i % 3 == 0 ? 0.55f : 0.25f, 0.03f, 0.012f}, light(lamp, 1.6f));
	}
	b.place({});
	// Deck plating beyond the turntable.
	b.box({0.0f, 0.0f, -1.2f}, {120.0f, 120.0f, 0.4f}, Paint(hexColor(0x17191D), 0.3f, 0.3f));
	for (int i = 0; i < 14; ++i) {
		const float a = kTau * static_cast<float>(i) / 14.0f;
		b.boxTapered({std::cos(a) * 44.0f, std::sin(a) * 44.0f, 9.0f}, {1.4f, 1.4f, 11.0f}, 0.6f, 0.6f, matte(hexColor(0x4A3F33)), matte(slate));
		b.box({std::cos(a) * 42.8f, std::sin(a) * 42.8f, 5.0f}, {0.3f, 0.3f, 3.4f}, light(lamp, 4.0f));
	}
}

void buildLighthouse(MeshBuilder& b, ModelInfo&) {
	for (int i = 0; i < 5; ++i) {
		const float z0 = 9.0f * static_cast<float>(i), r0 = 5.0f - 0.45f * static_cast<float>(i);
		b.tube({0.0f, 0.0f, z0}, {0.0f, 0.0f, z0 + 9.0f}, r0, r0 - 0.45f, 16, matte(i % 2 == 0 ? ivory : teal, 0.6f), false, i == 4);
	}
	b.tube({0.0f, 0.0f, 45.0f}, {0.0f, 0.0f, 49.0f}, 2.2f, 2.2f, 12, light(lamp, 7.0f));
	b.tube({0.0f, 0.0f, 49.0f}, {0.0f, 0.0f, 52.5f}, 3.0f, 0.2f, 12, matte(vermilion));
}

struct CacheEntry {
	MeshData mesh;
	ModelInfo info;
};

CacheEntry& entry(ModelId id) {
	static std::unique_ptr<CacheEntry> cache[static_cast<size_t>(ModelId::Count)];
	std::unique_ptr<CacheEntry>& e = cache[static_cast<size_t>(id)];
	if (e) return *e;
	e.reset(new CacheEntry());
	MeshBuilder b(e->mesh);
	ModelInfo& m = e->info;
	m.radius = 0.0f;
	switch (id) {
	case ModelId::Tern: buildTern(b, m); break;
	case ModelId::Shrike: buildShrike(b, m); break;
	case ModelId::Heron: buildHeron(b, m); break;
	case ModelId::Nightjar: buildNightjar(b, m); break;
	case ModelId::Magpie: buildMagpie(b, m); break;
	case ModelId::Perennial: buildPerennial(b, m); break;
	case ModelId::Tithe: buildTithe(b, m); break;
	case ModelId::Lien: buildLien(b, m); break;
	case ModelId::Excise: buildExcise(b, m); break;
	case ModelId::Escrow: buildEscrow(b, m); break;
	case ModelId::Ledger: buildLedger(b, m); break;
	case ModelId::LedgerEngine: buildLedgerEngine(b, m); break;
	case ModelId::LedgerCore: buildLedgerCore(b, m); break;
	case ModelId::Turret: buildTurret(b, m); break;
	case ModelId::FlakGun: buildFlak(b, m); break;
	case ModelId::SamTruck: buildSam(b, m); break;
	case ModelId::RadarDish: buildRadar(b, m); break;
	case ModelId::Crawler: buildCrawler(b, m); break;
	case ModelId::TrainEngine: buildTrainEngine(b, m); break;
	case ModelId::TrainCar: buildTrainCar(b, m); break;
	case ModelId::SiegeCar: buildSiegeCar(b, m); break;
	case ModelId::Corvette: buildCorvette(b, m); break;
	case ModelId::Cruiser: buildCruiser(b, m); break;
	case ModelId::Tanker: buildTanker(b, m); break;
	case ModelId::ClampTower: buildClampTower(b, m); break;
	case ModelId::Crane: buildCrane(b, m); break;
	case ModelId::TollSpire: buildTollSpire(b, m); break;
	case ModelId::JammerMast: buildJammer(b, m); break;
	case ModelId::RelayTower: buildRelay(b, m); break;
	case ModelId::FuelTank: buildFuelTank(b, m); break;
	case ModelId::VaultTower: buildVault(b, m); break;
	case ModelId::Governor: buildGovernor(b, m); break;
	case ModelId::Searchlight: buildSearchlight(b, m); break;
	case ModelId::MissileDart: smallMissile(b, {1.4f, 0.0f, 0.0f}, 2.8f, 0.09f, ivory, vermilion); break;
	case ModelId::MissileVolley: smallMissile(b, {1.1f, 0.0f, 0.0f}, 2.2f, 0.08f, saffron, slate); break;
	case ModelId::MissileLance: smallMissile(b, {2.2f, 0.0f, 0.0f}, 4.4f, 0.13f, ivory, teal); break;
	case ModelId::BombHammer: smallMissile(b, {1.3f, 0.0f, 0.0f}, 2.7f, 0.22f, hexColor(0x6A6B4E), saffron); break;
	case ModelId::MissileWrit: smallMissile(b, {1.8f, 0.0f, 0.0f}, 3.6f, 0.12f, hexColor(0xB9BCC0), vermilion); break;
	case ModelId::Flame: buildFlame(b, m); break;
	case ModelId::HangarFloor: buildHangarFloor(b, m); break;
	case ModelId::Lighthouse: buildLighthouse(b, m); break;
	case ModelId::None:
	case ModelId::Count: break;
	}
	if (m.radius <= 0.0f) m.radius = e->mesh.boundingRadius();
	return *e;
}

} // namespace

const char* modelName(ModelId id) {
	static const char* names[] = {"None", "Tern", "Shrike", "Heron", "Nightjar", "Magpie", "Perennial", "Tithe", "Lien", "Excise", "Escrow", "Ledger", "LedgerEngine", "LedgerCore",
		"Turret", "FlakGun", "SamTruck", "RadarDish", "Crawler", "TrainEngine", "TrainCar", "SiegeCar", "Corvette", "Cruiser", "Tanker", "ClampTower", "Crane", "TollSpire", "JammerMast",
		"RelayTower", "FuelTank", "VaultTower", "Governor", "Searchlight", "MissileDart", "MissileVolley", "MissileLance", "BombHammer", "MissileWrit", "Flame", "HangarFloor", "Lighthouse"};
	static_assert(sizeof(names) / sizeof(names[0]) == static_cast<size_t>(ModelId::Count), "one name per model");
	return names[static_cast<size_t>(id)];
}

void buildModel(ModelId id, MeshData& out) { out = entry(id).mesh; }
const MeshData& modelMesh(ModelId id) { return entry(id).mesh; }
const ModelInfo& modelInfo(ModelId id) { return entry(id).info; }

} // namespace sg
