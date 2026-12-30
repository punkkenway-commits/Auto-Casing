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

// The hangar deck of the Perennial. +X looks out through the open gate. The lamps hang where the reflection
// in the shaders expects them: rows at y = 6.5 and 16 on both sides, 8 m apart, 12.6 m up.
void buildHangarFloor(MeshBuilder& b, MeshData& mesh) {
	const Paint wall(hexColor(0x8F948F), 0.1f, 0.62f, 0.0f, Detail::Panels), low(hexColor(0x1D4A50), 0.1f, 0.5f, 0.0f, Detail::Panels), roof(hexColor(0x3A3F42), 0.2f, 0.7f, 0.0f, Detail::Panels);
	const Paint steel = metalPaint(hexColor(0x6A6E72), 0.5f), beam(hexColor(0x5B6A6C), 0.3f, 0.5f), dark(hexColor(0x1B1E22), 0.3f, 0.5f), yellow(hexColor(0xE0A21A), 0.0f, 0.5f);
	const float back = -42.0f, gate = 38.0f, side = 25.0f;
	auto bar = [&](const Vec3& p, const Vec3& q, float r, const Paint& c, int segs = 8) { b.tube(p, q, r, r, segs, c); };
	// A rolled steel beam: two flanges and a web.
	auto girder = [&](const Vec3& centre, const Vec3& half, bool upright, const Paint& c) {
		const float t = 0.035f;
		if (upright) {
			b.box(centre + Vec3(0.0f, half.y - t, 0.0f), {half.x, t, half.z}, c);
			b.box(centre - Vec3(0.0f, half.y - t, 0.0f), {half.x, t, half.z}, c);
			b.box(centre, {t * 0.7f, half.y - 2.0f * t, half.z}, c);
		} else {
			b.box(centre + Vec3(0.0f, 0.0f, half.z - t), {half.x, half.y, t}, c);
			b.box(centre - Vec3(0.0f, 0.0f, half.z - t), {half.x, half.y, t}, c);
			if (half.x > half.y) b.box(centre, {half.x, t * 0.7f, half.z - 2.0f * t}, c);
			else b.box(centre, {t * 0.7f, half.y, half.z - 2.0f * t}, c);
		}
	};

	// The floor, in slabs small enough for the light at their corners, and what is painted on it
	const Paint slab(hexColor(0x6F7272), 0.0f, 0.3f, 0.0f, Detail::Floor), stripe(hexColor(0xD9A425), 0.0f, 0.3f, 0.0f, Detail::Floor), chalk(hexColor(0xC8C8C0), 0.0f, 0.3f, 0.0f, Detail::Floor), black_(hexColor(0x202325), 0.0f, 0.3f, 0.0f, Detail::Floor);
	auto paintOn = [&](float x0, float yLow, float x1, float yHigh, const Paint& c) { b.quad({x0, yLow, 0.004f}, {x1, yLow, 0.004f}, {x1, yHigh, 0.004f}, {x0, yHigh, 0.004f}, kUp, c); };
	for (int i = 0; i < 13; ++i)
		for (int j = 0; j < 5; ++j) b.quad({back + 8.0f * static_cast<float>(i), -side + 10.0f * static_cast<float>(j), 0.0f}, {back + 8.0f * static_cast<float>(i + 1), -side + 10.0f * static_cast<float>(j), 0.0f}, {back + 8.0f * static_cast<float>(i + 1), -side + 10.0f * static_cast<float>(j + 1), 0.0f}, {back + 8.0f * static_cast<float>(i), -side + 10.0f * static_cast<float>(j + 1), 0.0f}, kUp, slab);
	paintOn(14.5f, -0.12f, 60.0f, 0.12f, stripe);
	paintOn(back + 3.0f, -0.12f, -14.5f, 0.12f, stripe);
	for (float s : {-1.0f, 1.0f}) {
		paintOn(back + 3.0f, s * 18.6f - 0.06f, gate, s * 18.6f + 0.06f, chalk); // the walkway along the wall
		for (int i = 0; i < 26; ++i) { // hatching along the threshold
			const float yLow = s * (0.4f + 0.56f * static_cast<float>(i));
			b.quad({gate - 1.6f, yLow, 0.004f}, {gate - 1.6f, yLow + 0.28f, 0.004f}, {gate - 0.7f, yLow + 0.63f, 0.004f}, {gate - 0.7f, yLow + 0.35f, 0.004f}, kUp, i % 2 ? stripe : black_);
		}
	}
	const int around = 120;
	for (int i = 0; i < around; ++i) { // the turntable: a steel rim, a ring of paint, bearings
		const Vec2 d0 = dirFromAngle(kTau * static_cast<float>(i) / static_cast<float>(around)), d1 = dirFromAngle(kTau * static_cast<float>(i + 1) / static_cast<float>(around));
		auto flatRing = [&](float r0, float r1, float z, const Paint& c) { b.quad({d0.x * r0, d0.y * r0, z}, {d0.x * r1, d0.y * r1, z}, {d1.x * r1, d1.y * r1, z}, {d1.x * r0, d1.y * r0, z}, kUp, c); };
		flatRing(13.55f, 13.95f, 0.012f, metalPaint(hexColor(0x54585B), 0.4f));
		if (i % 4 < 2) flatRing(14.1f, 14.45f, 0.005f, stripe);
		if (i % 5 == 0) {
			b.place({}, yawRotation(kTau * static_cast<float>(i) / static_cast<float>(around)));
			b.box({13.75f, 0.0f, 0.016f}, {0.13f, 0.05f, 0.014f}, steel);
			if (i % 10 == 0) b.box({14.75f, 0.0f, 0.02f}, {0.09f, 0.09f, 0.022f}, light(lamp, 3.0f)); // lamps let into the deck
			b.place({});
		}
	}

	// Walls: a painted lower band, sheet above, columns every 8 m, rails between them
	for (float s : {-1.0f, 1.0f}) {
		const Vec3 in(0.0f, -s, 0.0f);
		auto panel = [&](float x0, float x1, float z0, float z1, const Paint& c) { b.quad({x0, s * side, z0}, {x1, s * side, z0}, {x1, s * side, z1}, {x0, s * side, z1}, in, c); };
		for (int i = 0; i < 10; ++i) {
			const float x0 = back + 8.0f * static_cast<float>(i), x1 = x0 + 8.0f;
			panel(x0, x1, 0.0f, 2.6f, low);
			panel(x0, x1, 2.6f, 2.75f, matte(saffron, 0.5f));
			panel(x0, x1, 2.75f, 9.2f, wall);
			panel(x0, x1, 9.2f, 10.8f, Paint(hexColor(0x9FC4D6), 0.0f, 0.2f, 0.55f)); // a band of windows below the roof
			panel(x0, x1, 10.8f, 14.2f, wall);
			for (int k = 1; k < 8; ++k) b.box({x0 + static_cast<float>(k), s * (side - 0.04f), 10.0f}, {0.035f, 0.05f, 0.8f}, beam);
			girder({x0, s * (side - 0.32f), 6.6f}, {0.20f, 0.30f, 6.6f}, true, beam);
			b.box({x0, s * (side - 0.32f), 0.12f}, {0.42f, 0.46f, 0.12f}, steel); // foot plate with its bolts
			for (float u : {-0.33f, 0.33f}) for (float v : {-0.37f, 0.37f}) bar({x0 + u, s * (side - 0.32f) + v, 0.24f}, {x0 + u, s * (side - 0.32f) + v, 0.32f}, 0.035f, steel, 6);
			for (int k = 0; k < 23; ++k) b.box({x0 + 0.5f + 0.33f * static_cast<float>(k), s * (side - 0.03f), 5.95f}, {0.045f, 0.04f, 3.15f}, wall); // ribs of the sheet
			for (float z : {4.6f, 7.6f}) girder({x0 + 4.0f, s * (side - 0.16f), z}, {3.8f, 0.10f, 0.12f}, false, beam);
			b.boxTapered({x0 + 4.0f, s * (side - 0.42f), 3.45f}, {0.55f, 0.16f, 0.10f}, 0.8f, 0.7f, dark, dark); // work lamp
			b.box({x0 + 4.0f, s * (side - 0.42f), 3.33f}, {0.48f, 0.12f, 0.02f}, light(hexColor(0xFFD9A0), 5.0f));
		}
		bar({back, s * (side - 0.35f), 8.4f}, {gate, s * (side - 0.35f), 8.4f}, 0.14f, Paint(hexColor(0x9A3B22), 0.2f, 0.45f), 12); // water for fires
		bar({back, s * (side - 0.72f), 8.5f}, {gate, s * (side - 0.72f), 8.5f}, 0.09f, metalPaint(hexColor(0x9AA0A2), 0.35f), 10);
		bar({back, s * (side - 0.30f), 3.05f}, {gate, s * (side - 0.30f), 3.05f}, 0.05f, metalPaint(hexColor(0xB08A48), 0.35f), 8);
		b.box({(back + gate) * 0.5f, s * (side - 0.55f), 9.0f}, {(gate - back) * 0.5f, 0.28f, 0.03f}, steel); // tray full of cables
		for (int k = 0; k < 4; ++k) bar({back, s * (side - 0.38f - 0.11f * static_cast<float>(k)), 9.08f}, {gate, s * (side - 0.38f - 0.11f * static_cast<float>(k)), 9.08f}, 0.045f, dark, 6);
		for (int i = 0; i < 19; ++i) b.box({back + 2.0f + 4.2f * static_cast<float>(i), s * (side - 0.5f), 8.72f}, {0.03f, 0.35f, 0.30f}, steel);
	}

	// Roof: trusses, purlins and sheet
	for (float s : {-1.0f, 1.0f}) b.quad({back, 0.0f, 17.2f}, {gate, 0.0f, 17.2f}, {gate, s * side, 14.2f}, {back, s * side, 14.2f}, {0.0f, -s * 0.1f, -1.0f}, roof);
	const int bays = 10;
	for (int i = 0; i <= 10; ++i) {
		const float x = back + 8.0f * static_cast<float>(i);
		if (x > gate + 0.1f) continue;
		auto top = [&](float y) { return Vec3(x, y, 17.0f - 3.0f * std::fabs(y) / side); };
		auto bottom = [&](float y) { return Vec3(x, y, 13.2f); };
		b.box(bottom(0.0f), {0.10f, side, 0.10f}, beam);
		for (float s : {-1.0f, 1.0f})
			for (int k = 0; k < bays; ++k) {
				const float yLow = s * side * static_cast<float>(k) / static_cast<float>(bays), yHigh = s * side * static_cast<float>(k + 1) / static_cast<float>(bays);
				bar(top(yLow), top(yHigh), 0.11f, beam);
				bar(bottom(yLow), top(yLow), 0.06f, beam, 6);
				bar(k % 2 ? top(yLow) : bottom(yLow), k % 2 ? bottom(yHigh) : top(yHigh), 0.055f, beam, 6);
			}
	}
	for (int k = -5; k <= 5; ++k) b.box({(back + gate) * 0.5f, static_cast<float>(k) * 4.8f, 16.85f - 3.0f * std::fabs(static_cast<float>(k) * 4.8f) / side}, {(gate - back) * 0.5f, 0.06f, 0.10f}, beam);
	for (float y : {-16.0f, -6.5f, 6.5f, 16.0f})
		for (int i = -5; i < 4; ++i) { // lamps on rods, with a reflector above two tubes of light
			const float x = 4.0f + 8.0f * static_cast<float>(i);
			b.boxTapered({x, y, 12.80f}, {2.9f, 0.46f, 0.13f}, 0.98f, 0.5f, dark, dark);
			b.box({x, y, 12.64f}, {2.8f, 0.36f, 0.02f}, light(hexColor(0xFFEBD0), 8.0f));
			for (float u : {-2.2f, 2.2f}) bar({x + u, y, 12.9f}, {x + u, y, 13.3f}, 0.025f, steel, 6);
			for (int k = 0; k < 7; ++k) b.box({x - 2.4f + 0.8f * static_cast<float>(k), y, 12.60f}, {0.012f, 0.36f, 0.03f}, steel);
		}
	// The crane on its rails
	for (float s : {-1.0f, 1.0f}) girder({(back + gate) * 0.5f, s * 21.5f, 11.4f}, {(gate - back) * 0.5f, 0.18f, 0.28f}, false, yellow);
	for (float u : {-0.8f, 0.8f}) girder({-24.0f + u, 0.0f, 11.8f}, {0.16f, 21.5f, 0.42f}, false, yellow);
	b.box({-24.0f, 9.5f, 12.05f}, {1.1f, 0.8f, 0.35f}, dark);
	for (float u : {-0.12f, 0.12f}) bar({-24.0f + u, 9.5f, 11.8f}, {-24.0f + u, 9.5f, 8.1f}, 0.018f, steel, 5);
	b.box({-24.0f, 9.5f, 7.9f}, {0.22f, 0.12f, 0.24f}, yellow);
	b.ring({-24.0f, 9.5f, 7.45f}, {1.0f, 0.0f, 0.0f}, 0.17f, 0.045f, 16, 8, steel);

	// The gate: leaves pushed aside, a portal with stripes, the apron and the morning beyond
	for (float s : {-1.0f, 1.0f}) {
		for (int k = 0; k < 2; ++k) {
			const float x = gate + 0.5f + 0.5f * static_cast<float>(k), yLow = s * (15.2f + 4.0f * static_cast<float>(k));
			b.box({x, yLow + s * 3.2f, 4.9f}, {0.10f, 3.2f, 4.9f}, wall);
			for (int q = 0; q < 6; ++q) b.box({x - 0.14f, yLow + s * 3.2f, 0.8f + 1.65f * static_cast<float>(q)}, {0.06f, 3.15f, 0.07f}, beam);
			for (int q = 0; q < 5; ++q) b.box({x - 0.14f, yLow + s * (0.15f + 1.5f * static_cast<float>(q)), 4.9f}, {0.06f, 0.06f, 4.8f}, beam);
		}
		for (int q = 0; q < 12; ++q) b.box({gate, s * 15.3f, 0.4f + 0.8f * static_cast<float>(q)}, {0.32f, 0.28f, 0.4f}, q % 2 ? yellow : dark);
		b.quad({gate, s * 15.6f, 0.0f}, {gate, s * side, 0.0f}, {gate, s * side, 14.2f}, {gate, s * 15.6f, 14.2f}, {-1.0f, 0.0f, 0.0f}, wall);
	}
	b.quad({gate, -15.6f, 9.8f}, {gate, 15.6f, 9.8f}, {gate, 25.0f, 14.2f}, {gate, -25.0f, 14.2f}, {-1.0f, 0.0f, 0.0f}, wall);
	b.tri({gate, -25.0f, 14.2f}, {gate, 25.0f, 14.2f}, {gate, 0.0f, 17.2f}, {-1.0f, 0.0f, 0.0f}, wall);
	b.box({gate, 0.0f, 9.9f}, {0.34f, 15.6f, 0.30f}, yellow);
	for (float y : {-9.0f, 9.0f}) b.box({gate - 0.35f, y, 10.6f}, {0.12f, 0.9f, 0.22f}, light(hexColor(0xFF6A3A), 3.0f));
	const Color dawn[5] = {hexColor(0xFFD2A0), hexColor(0xF3C6A8), hexColor(0xB9C7D2), hexColor(0x86AFC9), hexColor(0x5E93B8)};
	for (int k = 0; k < 4; ++k) { // the sky outside glows by itself; its bands melt into each other
		const float z0 = 1.2f + 5.5f * static_cast<float>(k), z1 = z0 + 5.5f, x = gate + 40.0f;
		const Paint p0(dawn[k], 0.0f, 1.0f, 1.5f), p1(dawn[k + 1], 0.0f, 1.0f, 1.5f), paints[4] = {p0, p0, p1, p1};
		const Vec3 at[4] = {{x, 70.0f, z0}, {x, -70.0f, z0}, {x, -70.0f, z1}, {x, 70.0f, z1}}, face(-1.0f, 0.0f, 0.0f), faces[4] = {face, face, face, face};
		b.patch(at, faces, paints);
	}
	b.box({gate + 39.5f, 0.0f, 0.4f}, {0.2f, 70.0f, 0.9f}, light(hexColor(0x9FB4BE), 0.7f)); // a bank of cloud on the horizon

	// The back wall with a gallery, stairs and an office behind glass
	b.quad({back, -side, 0.0f}, {back, side, 0.0f}, {back, side, 2.6f}, {back, -side, 2.6f}, {1.0f, 0.0f, 0.0f}, low);
	b.quad({back, -side, 2.6f}, {back, side, 2.6f}, {back, side, 14.2f}, {back, -side, 14.2f}, {1.0f, 0.0f, 0.0f}, wall);
	b.tri({back, -side, 14.2f}, {back, side, 14.2f}, {back, 0.0f, 17.2f}, {1.0f, 0.0f, 0.0f}, wall);
	b.box({back + 1.5f, 0.0f, 4.9f}, {1.5f, side, 0.10f}, steel);
	for (int k = 0; k <= 25; ++k) bar({back + 2.95f, -side + 2.0f * static_cast<float>(k), 5.0f}, {back + 2.95f, -side + 2.0f * static_cast<float>(k), 6.1f}, 0.03f, yellow, 6);
	for (float z : {5.55f, 6.1f}) bar({back + 2.95f, -side, z}, {back + 2.95f, side, z}, 0.035f, yellow, 6);
	b.box({back + 0.25f, 8.0f, 7.2f}, {0.25f, 6.0f, 1.5f}, dark);
	for (int k = 0; k < 6; ++k) b.box({back + 0.52f, 3.0f + 2.0f * static_cast<float>(k), 7.2f}, {0.02f, 0.93f, 1.35f}, light(hexColor(0xFFCF8A), 1.5f));
	for (int k = 0; k < 18; ++k) b.box({back + 4.3f, -20.0f + 0.30f * static_cast<float>(k), 0.27f * static_cast<float>(k) + 0.2f}, {0.8f, 0.17f, 0.025f}, steel);
	for (float u : {-0.82f, 0.82f}) bar({back + 4.3f + u, -20.2f, 0.1f}, {back + 4.3f + u, -14.7f, 4.95f}, 0.07f, yellow);
	for (float u : {-0.82f, 0.82f}) bar({back + 4.3f + u, -20.2f, 1.1f}, {back + 4.3f + u, -14.7f, 5.95f}, 0.03f, yellow, 6);

	// Work in progress along the walls. Everything stands clear of the turntable.
	auto wheel = [&](const Vec3& at, float r, float w) {
		b.tube(at - Vec3(0.0f, w, 0.0f), at + Vec3(0.0f, w, 0.0f), r, r, 18, matte(hexColor(0x17181A), 0.9f));
		b.tube(at - Vec3(0.0f, w * 1.06f, 0.0f), at + Vec3(0.0f, w * 1.06f, 0.0f), r * 0.55f, r * 0.55f, 14, metalPaint(hexColor(0x8C9092), 0.4f));
	};
	auto cabinet = [&](const Vec3& at, const Color& c) {
		const Paint body(c, 0.2f, 0.35f);
		b.box(at + Vec3(0.0f, 0.0f, 0.62f), {0.75f, 0.34f, 0.50f}, body);
		b.box(at + Vec3(0.0f, 0.0f, 1.14f), {0.78f, 0.37f, 0.025f}, dark);
		for (float s : {-1.0f, 1.0f})
			for (int k = 0; k < 5; ++k) {
				b.box(at + Vec3(0.0f, s * 0.35f, 0.24f + 0.19f * static_cast<float>(k)), {0.70f, 0.012f, 0.082f}, body);
				b.box(at + Vec3(0.0f, s * 0.375f, 0.29f + 0.19f * static_cast<float>(k)), {0.60f, 0.014f, 0.012f}, steel);
			}
		for (float u : {-0.6f, 0.6f}) for (float v : {-0.25f, 0.25f}) wheel(at + Vec3(u, v, 0.07f), 0.07f, 0.025f);
		b.box(at + Vec3(-0.35f, 0.05f, 1.20f), {0.18f, 0.10f, 0.04f}, matte(vermilion, 0.5f));
		bar(at + Vec3(0.1f, -0.1f, 1.18f), at + Vec3(0.45f, 0.12f, 1.18f), 0.014f, metalPaint(hexColor(0xC0C4C6), 0.25f), 6);
	};
	auto trolley = [&](const Vec3& at, ModelId load, int n, float gap) { // missiles waiting on a loading cart
		b.box(at + Vec3(0.0f, 0.0f, 0.50f), {1.65f, 0.55f, 0.05f}, yellow);
		for (float u : {-1.2f, 1.2f}) {
			for (float v : {-0.6f, 0.6f}) wheel(at + Vec3(u, v, 0.24f), 0.24f, 0.07f);
			bar(at + Vec3(u, -0.6f, 0.24f), at + Vec3(u, 0.6f, 0.24f), 0.035f, steel);
			b.box(at + Vec3(u * 0.8f, 0.0f, 0.62f), {0.06f, 0.56f, 0.08f}, dark);
		}
		bar(at + Vec3(1.6f, 0.0f, 0.5f), at + Vec3(2.7f, 0.0f, 0.95f), 0.03f, yellow, 8);
		bar(at + Vec3(2.7f, -0.25f, 0.95f), at + Vec3(2.7f, 0.25f, 0.95f), 0.025f, dark, 8);
		const float r = 0.10f;
		for (int k = 0; k < n; ++k) mesh.append(modelMesh(load), at + Vec3(0.0f, (static_cast<float>(k) - 0.5f * static_cast<float>(n - 1)) * gap, 0.74f + r), Quat(), 1.0f);
	};
	auto drum = [&](const Vec3& at, const Color& c) {
		const Paint p(c, 0.2f, 0.4f);
		b.tube(at, at + Vec3(0.0f, 0.0f, 0.88f), 0.29f, 0.29f, 20, p);
		for (float z : {0.02f, 0.30f, 0.58f, 0.86f}) b.ring(at + Vec3(0.0f, 0.0f, z), kUp, 0.29f, 0.016f, 20, 6, p);
	};
	auto crate = [&](const Vec3& at, const Vec3& h) {
		const Paint wood = matte(hexColor(0x8A6B42), 0.85f), edge = matte(hexColor(0x6B5232), 0.85f);
		b.box(at + Vec3(0.0f, 0.0f, h.z), h, wood);
		for (float u : {-1.0f, 1.0f}) for (float v : {-1.0f, 1.0f}) b.box(at + Vec3(u * h.x, v * h.y, h.z), {0.05f, 0.05f, h.z + 0.02f}, edge);
		for (float z : {0.05f, 2.0f * h.z - 0.05f}) for (float v : {-1.0f, 1.0f}) { b.box(at + Vec3(0.0f, v * h.y, z), {h.x, 0.04f, 0.05f}, edge); b.box(at + Vec3(v * h.x, 0.0f, z), {0.04f, h.y, 0.05f}, edge); }
	};
	for (int i = 0; i < 5; ++i) cabinet({-30.0f + 4.4f * static_cast<float>(i), 22.6f, 0.0f}, i % 2 ? hexColor(0xA5331F) : hexColor(0x1F5C63));
	for (int i = 0; i < 3; ++i) cabinet({8.0f + 5.2f * static_cast<float>(i), -22.6f, 0.0f}, hexColor(0x1F5C63));
	trolley({15.5f, 18.0f, 0.0f}, ModelId::Aim120, 3, 0.36f);
	trolley({21.5f, 18.2f, 0.0f}, ModelId::Aim9, 4, 0.28f);
	trolley({-16.0f, -19.0f, 0.0f}, ModelId::Aim120, 2, 0.46f);
	for (int i = 0; i < 7; ++i) drum({27.0f + 0.7f * static_cast<float>(i % 4), 22.4f - 0.68f * static_cast<float>(i / 4), 0.0f}, i % 3 == 0 ? hexColor(0xC9541F) : hexColor(0x2D5964));
	crate({-10.5f, 22.6f, 0.0f}, {1.1f, 0.8f, 0.6f});
	crate({-8.0f, 22.8f, 0.0f}, {0.9f, 0.7f, 0.5f});
	crate({-10.3f, 22.7f, 1.2f}, {0.8f, 0.6f, 0.4f});
	crate({30.0f, -22.0f, 0.0f}, {1.3f, 1.0f, 0.8f});
	{ // an electric tug
		const Vec3 at(26.0f, -16.5f, 0.0f);
		const Paint body(hexColor(0xD9A425), 0.1f, 0.35f);
		b.boxTapered(at + Vec3(0.0f, 0.0f, 0.66f), {1.75f, 0.85f, 0.34f}, 0.96f, 0.92f, body, body);
		b.boxTapered(at + Vec3(1.05f, 0.0f, 1.10f), {0.62f, 0.78f, 0.14f}, 0.85f, 0.9f, body, body);
		b.box(at + Vec3(-0.35f, 0.0f, 1.18f), {0.10f, 0.5f, 0.30f}, matte(black, 0.8f));
		b.box(at + Vec3(-0.05f, 0.0f, 1.05f), {0.28f, 0.5f, 0.07f}, matte(black, 0.8f));
		b.ring(at + Vec3(0.42f, 0.0f, 1.42f), normalize(Vec3(-0.6f, 0.0f, 0.8f)), 0.17f, 0.018f, 20, 6, matte(black, 0.5f));
		bar(at + Vec3(0.42f, 0.0f, 1.42f), at + Vec3(0.62f, 0.0f, 1.10f), 0.025f, dark);
		for (float u : {-1.1f, 1.1f}) for (float v : {-0.78f, 0.78f}) wheel(at + Vec3(u, v, 0.38f), 0.38f, 0.13f);
		for (float v : {-0.6f, 0.6f}) b.box(at + Vec3(1.77f, v, 0.78f), {0.02f, 0.12f, 0.08f}, light(lamp, 4.0f));
		bar(at + Vec3(-0.9f, 0.6f, 1.0f), at + Vec3(-0.9f, 0.6f, 1.95f), 0.02f, steel, 6);
		b.tube(at + Vec3(-0.9f, 0.6f, 1.95f), at + Vec3(-0.9f, 0.6f, 2.10f), 0.07f, 0.06f, 12, light(hexColor(0xFF9A2A), 4.0f));
	}
	{ // a platform with steps for the cockpit
		const Vec3 at(3.0f, -19.6f, 0.0f);
		b.box(at + Vec3(0.0f, 0.0f, 2.6f), {0.9f, 0.7f, 0.05f}, steel);
		for (float u : {-0.85f, 0.85f}) for (float v : {-0.65f, 0.65f}) { bar(at + Vec3(u, v, 0.2f), at + Vec3(u, v, 3.6f), 0.035f, yellow); wheel(at + Vec3(u, v, 0.12f), 0.12f, 0.035f); }
		for (float z : {3.1f, 3.6f}) { bar(at + Vec3(-0.85f, -0.65f, z), at + Vec3(0.85f, -0.65f, z), 0.028f, yellow, 6); bar(at + Vec3(0.85f, -0.65f, z), at + Vec3(0.85f, 0.65f, z), 0.028f, yellow, 6); }
		for (int k = 0; k < 10; ++k) b.box(at + Vec3(-1.05f - 0.22f * static_cast<float>(9 - k), 0.0f, 0.26f * static_cast<float>(k) + 0.24f), {0.14f, 0.55f, 0.02f}, steel);
		for (float v : {-0.56f, 0.56f}) bar(at + Vec3(-3.15f, v, 0.12f), at + Vec3(-0.9f, v, 2.6f), 0.045f, yellow);
	}
	for (float x : {-18.0f, 6.0f, 30.0f}) for (float s : {-1.0f, 1.0f}) { // extinguishers and hoses at the columns
		const Vec3 at(x + 0.7f, s * (side - 0.35f), 0.9f);
		b.tube(at, at + Vec3(0.0f, 0.0f, 0.50f), 0.10f, 0.10f, 14, matte(vermilion, 0.35f));
		b.tube(at + Vec3(0.0f, 0.0f, 0.50f), at + Vec3(0.0f, 0.0f, 0.62f), 0.06f, 0.03f, 10, dark);
		const Vec3 reel(x + 1.8f, s * (side - 0.42f), 1.55f);
		for (int k = 0; k < 5; ++k) b.ring(reel + Vec3(0.0f, (static_cast<float>(k) - 2.0f) * 0.055f, 0.0f), {0.0f, 1.0f, 0.0f}, 0.34f, 0.03f, 22, 6, matte(vermilion, 0.6f));
		b.tube(reel - Vec3(0.0f, 0.18f, 0.0f), reel + Vec3(0.0f, 0.18f, 0.0f), 0.12f, 0.12f, 12, steel);
	}
	for (float s : {-1.0f, 1.0f}) for (int k = 0; k < 3; ++k) { // banners of the liner: a lantern in a ring
		const Vec3 at(-22.0f + 24.0f * static_cast<float>(k), s * (side - 0.30f), 6.0f);
		const float w = 0.9f;
		b.quad(at + Vec3(-w, 0.0f, 1.45f), at + Vec3(w, 0.0f, 1.45f), at + Vec3(w, 0.0f, -1.5f), at + Vec3(-w, 0.0f, -1.5f), {0.0f, -s, 0.0f}, matte(teal, 0.9f));
		b.tri(at + Vec3(-w, 0.0f, -1.5f), at + Vec3(w, 0.0f, -1.5f), at + Vec3(0.0f, 0.0f, -2.2f), {0.0f, -s, 0.0f}, matte(teal, 0.9f));
		b.ring(at + Vec3(0.0f, -s * 0.03f, 0.2f), {0.0f, 1.0f, 0.0f}, 0.58f, 0.035f, 32, 6, matte(saffron, 0.6f));
		b.boxTapered(at + Vec3(0.0f, -s * 0.03f, 0.15f), {0.20f, 0.02f, 0.28f}, 0.7f, 1.0f, matte(saffron, 0.6f), matte(saffron, 0.6f));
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
	case ModelId::R60: buildStore(b, Store::R60, {}); break;
	case ModelId::Fab500: buildStore(b, Store::Fab500, {}); break;
	case ModelId::Kab500: buildStore(b, Store::Kab500, {}); break;
	case ModelId::Kh101: buildStore(b, Store::Kh101, {}); break;
	case ModelId::Aim54: buildStore(b, Store::Aim54, {}); break;
	case ModelId::Kh31: buildStore(b, Store::Kh31, {}); break;
	case ModelId::R3: buildStore(b, Store::R3, {}); break;
	case ModelId::R24: buildStore(b, Store::R24, {}); break;
	case ModelId::R40: buildStore(b, Store::R40, {}); break;
	case ModelId::Magic: buildStore(b, Store::Magic, {}); break;
	case ModelId::Super530: buildStore(b, Store::Super530, {}); break;
	case ModelId::Mica: buildStore(b, Store::Mica, {}); break;
	case ModelId::Aim7: buildStore(b, Store::Aim7, {}); break;
	case ModelId::Agm65: buildStore(b, Store::Agm65, {}); break;
	case ModelId::MissileWrit: smallMissile(b, {1.8f, 0.0f, 0.0f}, 3.6f, 0.12f, hexColor(0xB9BCC0), vermilion); break;
	case ModelId::Flame: buildFlame(b, m); break;
	case ModelId::HangarFloor: buildHangarFloor(b, e->mesh); break;
	case ModelId::Lighthouse: buildLighthouse(b, m); break;
	default: break; // aircraft were made above
	}
	if (m.radius <= 0.0f) m.radius = e->mesh.boundingRadius();
	return *e;
}

} // namespace

bool Pose::place(const ModelPart& p, Vec3& pos, Quat& rot, Vec3& scale) const {
	pos = p.hinge;
	scale = Vec3(1.0f, 1.0f, 1.0f);
	float angle = p.pitch * stick.x + p.roll * stick.y + p.yaw * stick.z;
	switch (p.drive) {
	case Drive::Propeller: angle = std::fmod(turn * p.roll, kTau); break;
	// The doors open first and close last.
	case Drive::Leg:
		if (gear < 0.12f) return false;
		angle = p.swing * (1.0f - smooth01((gear - 0.12f) / 0.88f));
		break;
	case Drive::LegWell:
		if (gear <= 0.0f) return false;
		break;
	case Drive::LegDoor: angle = p.swing * smooth01(gear / 0.35f); break;
	case Drive::BayDoor: angle = p.swing * smooth01(bay); break;
	case Drive::SideWell:
		if (side <= 0.0f) return false;
		break;
	case Drive::SideDoor: angle = p.swing * smooth01(side); break;
	case Drive::Nozzle: { // half open at idle, narrow at cruise, wide with the afterburner lit
		const float open = throttle > 0.0f ? smooth01(throttle) : -0.5f * throttle;
		angle += p.swing * open;
		scale.y = scale.z = 1.0f + p.grow * open;
		break;
	}
	case Drive::Stick: rot = axisAngle({0.0f, 1.0f, 0.0f}, -p.pitch * stick.x) * axisAngle({1.0f, 0.0f, 0.0f}, p.roll * stick.y); return true;
	case Drive::Lever: angle = p.swing * throttle; break;
	case Drive::Sweep: angle = p.swing * sweep; break;
	default: break;
	}
	rot = axisAngle(p.axis, angle);
	return true;
}

const char* modelName(ModelId id) {
	static const char* names[] = {"None", "F16C", "Typhoon", "F15E", "F22A", "Su57", "S70", "MiG29", "MiG31", "Tu95", "Su35", "Su25", "B2", "F14", "Su34", "MiG25", "MiG23", "MirageF1", "MiG21", "Su24", "Mirage2000", "Rafale", "F18", "F35", "A10", "F4", "Gripen",
		"Perennial", "Ledger", "LedgerEngine", "LedgerCore",
		"Turret", "FlakGun", "SamTruck", "RadarDish", "Crawler", "TrainEngine", "TrainCar", "SiegeCar", "Corvette", "Cruiser", "Tanker", "ClampTower", "Crane", "TollSpire", "JammerMast",
		"RelayTower", "FuelTank", "VaultTower", "Governor", "Searchlight", "Aim9", "Aim120", "Meteor", "R73", "R77", "R33", "Gbu31", "R60", "Fab500", "Kab500", "Kh101", "Aim54", "Kh31", "R3", "R24", "R40", "Magic", "Super530", "Mica", "Aim7", "Agm65", "MissileWrit", "Flame", "HangarFloor", "Lighthouse"};
	static_assert(sizeof(names) / sizeof(names[0]) == static_cast<size_t>(ModelId::Count), "one name per model");
	return id < ModelId::Count ? names[static_cast<size_t>(id)] : "Part of an aircraft";
}

void buildModel(ModelId id, MeshData& out) { out = entry(id).mesh; }
const MeshData& modelMesh(ModelId id) { return entry(id).mesh; }
const ModelInfo& modelInfo(ModelId id) { return entry(id).info; }

} // namespace sg
