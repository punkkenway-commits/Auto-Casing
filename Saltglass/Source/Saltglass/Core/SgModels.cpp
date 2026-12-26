#include "SgModels.h"

#include <memory>

#include "SgAircraft.h"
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
	static std::unique_ptr<CacheEntry> cache[static_cast<size_t>(kModelTotal)];
	std::unique_ptr<CacheEntry>& e = cache[static_cast<size_t>(id)];
	if (e) return *e;
	const int extra = static_cast<int>(id) - static_cast<int>(ModelId::Count);
	const ModelId craft = extra >= 0 ? static_cast<ModelId>(static_cast<int>(ModelId::F16C) + extra / (kPartsEach + 1)) : id;
	if (isAircraft(craft)) { // the airframe, its light version and its moving parts are made together
		AircraftMeshes made;
		buildAircraft(craft, made);
		const int first = static_cast<int>(ModelId::Count) + (static_cast<int>(craft) - static_cast<int>(ModelId::F16C)) * (kPartsEach + 1);
		made.info.distant = static_cast<ModelId>(first);
		for (size_t i = 0; i < made.info.parts.size(); ++i) made.info.parts[i].model = static_cast<ModelId>(first + 1 + static_cast<int>(i));
		for (int i = 0; i <= kPartsEach; ++i) {
			CacheEntry* part = new CacheEntry();
			if (i == 0) part->mesh = std::move(made.distant);
			else if (static_cast<size_t>(i) <= made.parts.size()) part->mesh = std::move(made.parts[static_cast<size_t>(i - 1)]);
			part->info.radius = part->mesh.boundingRadius();
			cache[first + i].reset(part);
		}
		CacheEntry* whole = new CacheEntry();
		whole->mesh = std::move(made.body);
		whole->info = std::move(made.info);
		cache[static_cast<size_t>(craft)].reset(whole);
		return *cache[static_cast<size_t>(id)];
	}
	e.reset(new CacheEntry());
	MeshBuilder b(e->mesh);
	ModelInfo& m = e->info;
	m.radius = 0.0f;
	switch (id) {
	case ModelId::Perennial: buildPerennial(b, m); break;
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
	case ModelId::Aim9: buildStore(b, Store::Aim9, {}); break;
	case ModelId::Aim120: buildStore(b, Store::Aim120, {}); break;
	case ModelId::Meteor: buildStore(b, Store::Meteor, {}); break;
	case ModelId::R73: buildStore(b, Store::R73, {}); break;
	case ModelId::R77: buildStore(b, Store::R77, {}); break;
	case ModelId::R33: buildStore(b, Store::R33, {}); break;
	case ModelId::Gbu31: buildStore(b, Store::Jdam, {}); break;
	case ModelId::MissileWrit: smallMissile(b, {1.8f, 0.0f, 0.0f}, 3.6f, 0.12f, hexColor(0xB9BCC0), vermilion); break;
	case ModelId::Flame: buildFlame(b, m); break;
	case ModelId::HangarFloor: buildHangarFloor(b, m); break;
	case ModelId::Lighthouse: buildLighthouse(b, m); break;
	default: break; // aircraft were made above
	}
	if (m.radius <= 0.0f) m.radius = e->mesh.boundingRadius();
	return *e;
}

} // namespace

const char* modelName(ModelId id) {
	static const char* names[] = {"None", "F16C", "Typhoon", "F15E", "F22A", "Su57", "S70", "MiG29", "MiG31", "Tu95", "Su35", "Perennial", "Ledger", "LedgerEngine", "LedgerCore",
		"Turret", "FlakGun", "SamTruck", "RadarDish", "Crawler", "TrainEngine", "TrainCar", "SiegeCar", "Corvette", "Cruiser", "Tanker", "ClampTower", "Crane", "TollSpire", "JammerMast",
		"RelayTower", "FuelTank", "VaultTower", "Governor", "Searchlight", "Aim9", "Aim120", "Meteor", "R73", "R77", "R33", "Gbu31", "MissileWrit", "Flame", "HangarFloor", "Lighthouse"};
	static_assert(sizeof(names) / sizeof(names[0]) == static_cast<size_t>(ModelId::Count), "one name per model");
	return id < ModelId::Count ? names[static_cast<size_t>(id)] : "Part of an aircraft";
}

void buildModel(ModelId id, MeshData& out) { out = entry(id).mesh; }
const MeshData& modelMesh(ModelId id) { return entry(id).mesh; }
const ModelInfo& modelInfo(ModelId id) { return entry(id).info; }

} // namespace sg
