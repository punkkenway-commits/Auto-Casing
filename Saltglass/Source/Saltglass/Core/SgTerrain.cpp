#include "SgTerrain.h"

namespace sg {

// Landscapes are flown again and again, so the last one that was worn down is kept.
static bool sameLand(const TerrainDesc& a, const TerrainDesc& b) {
	if (a.biome != b.biome || a.seed != b.seed || a.flats.size() != b.flats.size() || a.canyon.size() != b.canyon.size()) return false;
	for (size_t i = 0; i < a.flats.size(); ++i) {
		const FlatZone &p = a.flats[i], &q = b.flats[i];
		if (p.c.x != q.c.x || p.c.y != q.c.y || p.radius != q.radius || p.falloff != q.falloff || p.height != q.height) return false;
	}
	for (size_t i = 0; i < a.canyon.size(); ++i)
		if (a.canyon[i].x != b.canyon[i].x || a.canyon[i].y != b.canyon[i].y || a.canyon[i].z != b.canyon[i].z) return false;
	return true;
}

void Terrain::setup(const TerrainDesc& d) {
	td = d;
	waterOn = d.biome != Biome::SaltFlat && d.biome != Biome::CloudPeaks;
	waterZ = d.biome == Biome::Canyon ? 48.0f : 0.0f;
	struct Kept { TerrainDesc land; std::shared_ptr<const Relief> worn; uint32_t number = 0; };
	static Kept kept;
	if (kept.number == 0 || !sameLand(kept.land, d)) kept = {d, erode(), kept.number + 1U};
	worn = kept.worn;
	number = kept.number;
}

std::shared_ptr<const Relief> Terrain::erode() const {
	struct Plan { int nx, ny; float cell, cx, cy, drops, capacity; };
	Plan p;
	switch (td.biome) {
	case Biome::Coast: p = {640, 576, 52.0f, 0.0f, 9000.0f, 0.40f, 3.2f}; break;
	case Biome::CloudPeaks: p = {640, 576, 54.0f, 4500.0f, 0.0f, 0.42f, 3.0f}; break;
	case Biome::SaltFlat: p = {512, 512, 58.0f, 0.0f, 0.0f, 0.40f, 2.6f}; break;
	case Biome::Canyon: p = {1152, 352, 36.0f, 0.0f, 0.0f, 0.40f, 2.2f}; break;
	case Biome::Archipelago: p = {576, 576, 56.0f, 0.0f, 0.0f, 0.45f, 3.2f}; break;
	default: return nullptr; // flat glass and open sea
	}
	auto r = std::make_shared<Relief>();
	r->nx = p.nx;
	r->ny = p.ny;
	r->cell = p.cell;
	r->x0 = p.cx - 0.5f * p.cell * static_cast<float>(p.nx);
	r->y0 = p.cy - 0.5f * p.cell * static_cast<float>(p.ny);
	const size_t points = static_cast<size_t>(p.nx) * static_cast<size_t>(p.ny);
	auto placeX = [&](int i) { return r->x0 + static_cast<float>(i) * p.cell; };
	auto placeY = [&](int j) { return r->y0 + static_cast<float>(j) * p.cell; };

	std::vector<float> raw(points);
	for (int j = 0; j < p.ny; ++j)
		for (int i = 0; i < p.nx; ++i) raw[static_cast<size_t>(j * p.nx + i)] = rawHeight(placeX(i), placeY(j));
	HeightGrid g;
	g.nx = p.nx;
	g.ny = p.ny;
	g.cell = p.cell;
	g.h = raw;
	RainRules rules;
	rules.drops = static_cast<int>(static_cast<float>(points) * p.drops);
	rules.life = 40;
	rules.take = 0.30f;
	rules.capacity = p.capacity;
	rules.seed = td.seed * 7919U + 5U;
	if (waterOn) rules.seaLevel = waterZ;
	rainOn(g, rules);

	// Keep what the sorties rely on: the river stays open, the salt stays flat, and the marks fade out at the edge.
	r->change.resize(points);
	for (int j = 0; j < p.ny; ++j)
		for (int i = 0; i < p.nx; ++i) {
			const size_t k = static_cast<size_t>(j * p.nx + i);
			const float x = placeX(i), y = placeY(j);
			const float edge = static_cast<float>(std::min(std::min(i, p.nx - 1 - i), std::min(j, p.ny - 1 - j))) * p.cell;
			float d = 320.0f * std::tanh((g.h[k] - raw[k]) / 320.0f);
			if (td.biome == Biome::Canyon) d *= d > 0.0f ? smoothstep(40.0f, 420.0f, canyonDistance(x, y)) : smoothstep(-20.0f, 90.0f, canyonDistance(x, y));
			if (td.biome == Biome::SaltFlat) d = smoothstep(3200.0f, 5200.0f, std::fabs(y)) * (d > 0.0f ? d : d * smoothstep(4.0f, 30.0f, raw[k]));
			r->change[k] = d * smoothstep(p.cell * 3.0f, p.cell * 40.0f, edge);
		}

	// The map the ground is painted by.
	std::vector<float> top(points);
	for (int j = 0; j < p.ny; ++j)
		for (int i = 0; i < p.nx; ++i) {
			const size_t k = static_cast<size_t>(j * p.nx + i);
			top[k] = levelled(placeX(i), placeY(j), raw[k] + r->change[k]);
		}
	r->map.resize(points * 4);
	auto byte = [](float v) { return static_cast<uint8_t>(saturate(v) * 255.0f + 0.5f); };
	for (int j = 0; j < p.ny; ++j)
		for (int i = 0; i < p.nx; ++i) {
			auto at = [&](int u, int v) { return top[static_cast<size_t>(std::min(std::max(v, 0), p.ny - 1) * p.nx + std::min(std::max(u, 0), p.nx - 1))]; };
			const Vec3 n = normalize(Vec3(at(i - 1, j) - at(i + 1, j), at(i, j - 1) - at(i, j + 1), 2.0f * p.cell));
			const size_t k = static_cast<size_t>(j * p.nx + i);
			uint8_t* m = &r->map[k * 4];
			m[0] = byte(n.x * 0.5f + 0.5f);
			m[1] = byte(n.y * 0.5f + 0.5f);
			m[2] = byte(std::log(1.0f + g.flow[k]) * 0.16f);
			m[3] = byte(0.5f + g.silt[k] / 60.0f);
		}
	return r;
}

float Terrain::canyonDistance(float x, float y) const {
	float best = 1e9f;
	const Vec2 p(x, y);
	for (size_t i = 0; i + 1 < td.canyon.size(); ++i) {
		const Vec2 a(td.canyon[i].x, td.canyon[i].y), b(td.canyon[i + 1].x, td.canyon[i + 1].y);
		const Vec2 ab = b - a;
		const float t = saturate(dot(p - a, ab) / std::max(dot(ab, ab), 1.0f));
		best = std::min(best, length(p - (a + ab * t)) - lerpf(td.canyon[i].z, td.canyon[i + 1].z, t));
	}
	return best;
}

float Terrain::rawHeight(float x, float y) const {
	const uint32_t s = td.seed;
	switch (td.biome) {
	case Biome::Coast: {
		const float c = y + 2000.0f * fbm2(x / 9000.0f, y / 9000.0f, 3, s) + 420.0f * fbm2(x / 1700.0f, y / 1700.0f, 3, s + 3);
		const float land = smoothstep(-900.0f, 700.0f, c);
		const float hills = smoothstep(2200.0f, 13000.0f, c) * (950.0f * ridged2(x / 7500.0f, y / 7500.0f, 5, s + 9) + 60.0f);
		const float roll = smoothstep(500.0f, 4000.0f, c) * 70.0f * (fbm2(x / 1500.0f, y / 1500.0f, 4, s + 5) + 0.55f);
		return lerpf(-70.0f, 12.0f, land) + std::max(roll, 0.0f) + hills;
	}
	case Biome::CloudPeaks: {
		const float r = ridged2(x / 9500.0f, y / 9500.0f, 6, s);
		return 120.0f + 2900.0f * std::pow(r, 1.5f) + 220.0f * fbm2(x / 2600.0f, y / 2600.0f, 4, s + 11);
	}
	case Biome::SaltFlat: {
		float f1, f2;
		cellular2(x / 7600.0f, y / 7600.0f, s + 21, f1, f2);
		const float keepClear = smoothstep(3200.0f, 5200.0f, std::fabs(y)); // nothing stands on the rail line
		const float warp = 0.05f * fbm2(x / 900.0f, y / 900.0f, 3, s + 4);
		const float mesa = smoothstep(0.27f, 0.215f, f1 + warp) * keepClear * (230.0f + 170.0f * latticeHash(static_cast<int>(std::floor(x / 7600.0f)), static_cast<int>(std::floor(y / 7600.0f)), s));
		const float rim = smoothstep(27000.0f, 45000.0f, std::sqrt(x * x + y * y)) * (350.0f + 1100.0f * ridged2(x / 12000.0f, y / 12000.0f, 5, s + 2));
		return 0.7f * fbm2(x / 600.0f, y / 600.0f, 3, s) + mesa + rim;
	}
	case Biome::Canyon: {
		const float wx = x + 170.0f * fbm2(x / 1300.0f, y / 1300.0f, 3, s + 6), wy = y + 170.0f * fbm2(x / 1300.0f, y / 1300.0f, 3, s + 7);
		const float d = canyonDistance(wx, wy);
		float f1, f2;
		cellular2(x / 3400.0f, y / 3400.0f, s + 8, f1, f2);
		const float slot = smoothstep(0.02f, 0.16f, f2 - f1); // dry side canyons along cell borders
		const float plateau = 640.0f + 150.0f * fbm2(x / 5200.0f, y / 5200.0f, 3, s) + 38.0f * fbm2(x / 700.0f, y / 700.0f, 3, s + 1);
		const float butte = 130.0f * smoothstep(0.30f, 0.24f, f1) * smoothstep(900.0f, 1500.0f, d);
		float t = smoothstep(0.0f, 330.0f, d);
		// Terraced walls.
		const float steps = 4.0f, q = t * steps, base = std::floor(q);
		t = lerpf(t, (base + smoothstep(0.25f, 0.75f, q - base)) / steps, 0.75f);
		const float bed = 57.0f + 7.0f * fbm2(x / 260.0f, y / 260.0f, 2, s + 2) - 16.0f * smoothstep(-90.0f, -210.0f, d);
		return lerpf(bed, lerpf(300.0f, plateau, slot) + butte, t);
	}
	case Biome::Archipelago: {
		const float n = fbm2(x / 7800.0f, y / 7800.0f, 4, s) * 0.5f + 0.5f;
		const float shelf = smoothstep(0.50f, 0.575f, n), body = smoothstep(0.55f, 0.80f, n);
		return -48.0f + 53.0f * shelf + body * (760.0f * ridged2(x / 3900.0f, y / 3900.0f, 5, s + 4) + 90.0f) + shelf * 6.0f * fbm2(x / 420.0f, y / 420.0f, 3, s + 5);
	}
	case Biome::OpenSea: {
		float f1, f2;
		cellular2(x / 2900.0f, y / 2900.0f, s, f1, f2);
		const float pick = latticeHash(static_cast<int>(std::floor(x / 11600.0f)), static_cast<int>(std::floor(y / 11600.0f)), s + 3);
		const float stack = smoothstep(0.085f, 0.045f, f1 + 0.03f * fbm2(x / 160.0f, y / 160.0f, 3, s + 1)) * (pick < 0.42f ? 1.0f : 0.0f);
		return -80.0f + stack * (190.0f + 90.0f * pick);
	}
	case Biome::StormGlass: {
		const float r = std::sqrt(x * x + y * y);
		return -0.9f + 2.6f * fbm2(x / 1900.0f, y / 1900.0f, 4, s) + smoothstep(30000.0f, 46000.0f, r) * (250.0f + 900.0f * ridged2(x / 12000.0f, y / 12000.0f, 5, s + 2));
	}
	}
	return 0.0f;
}

float Terrain::levelled(float x, float y, float h) const {
	for (const FlatZone& f : td.flats) {
		const float d = length(Vec2(x, y) - f.c);
		if (d < f.radius + f.falloff) h = lerpf(h, f.height, smoothstep(f.radius + f.falloff, f.radius, d));
	}
	return h;
}

float Terrain::height(float x, float y) const {
	float h = rawHeight(x, y);
	if (worn) {
		// A smooth curve through the grid (quadratic B-spline), so that slopes have no creases.
		const Relief& r = *worn;
		const float u = (x - r.x0) / r.cell, v = (y - r.y0) / r.cell;
		if (u > 1.0f && v > 1.0f && u < static_cast<float>(r.nx - 2) && v < static_cast<float>(r.ny - 2)) {
			const int i = static_cast<int>(u + 0.5f), j = static_cast<int>(v + 0.5f);
			const float a = u - static_cast<float>(i), b = v - static_cast<float>(j);
			const float wx[3] = {0.5f * (0.5f - a) * (0.5f - a), 0.75f - a * a, 0.5f * (0.5f + a) * (0.5f + a)};
			const float wy[3] = {0.5f * (0.5f - b) * (0.5f - b), 0.75f - b * b, 0.5f * (0.5f + b) * (0.5f + b)};
			const float* p = &r.change[static_cast<size_t>((j - 1) * r.nx + i - 1)];
			for (int k = 0; k < 3; ++k, p += r.nx) h += wy[k] * (wx[0] * p[0] + wx[1] * p[1] + wx[2] * p[2]);
		}
	}
	return levelled(x, y, h);
}

Vec3 Terrain::normal(float x, float y, float e) const {
	return normalize(Vec3(height(x - e, y) - height(x + e, y), height(x, y - e) - height(x, y + e), 2.0f * e));
}

Color Terrain::tone() const {
	const GroundLayer* l = layers();
	switch (td.biome) {
	case Biome::SaltFlat:
	case Biome::StormGlass: return l[0].b;
	case Biome::CloudPeaks: return lerp(l[2].a, l[3].a, 0.4f);
	case Biome::Canyon: return l[1].a;
	default: return lerp(l[1].a, hexColor(0x1B3A40), 0.6f); // half of it is sea
	}
}

bool Terrain::readMap(float x, float y, float out[4]) const {
	if (!worn) return false;
	const Relief& r = *worn;
	const float gx = (x - r.x0) / r.cell, gy = (y - r.y0) / r.cell;
	if (gx < 0.0f || gy < 0.0f || gx >= static_cast<float>(r.nx - 1) || gy >= static_cast<float>(r.ny - 1)) return false;
	const int i = static_cast<int>(gx), j = static_cast<int>(gy);
	const uint8_t *p = &r.map[static_cast<size_t>(j * r.nx + i) * 4], *q = p + static_cast<size_t>(r.nx) * 4;
	const float a = gx - static_cast<float>(i), b = gy - static_cast<float>(j);
	for (int c = 0; c < 4; ++c) out[c] = lerpf(lerpf(p[c], p[c + 4], a), lerpf(q[c], q[c + 4], a), b) / 255.0f;
	return true;
}

Vec3 Terrain::broadNormal(float x, float y, float h) const {
	float m[4];
	if (readMap(x, y, m)) {
		const float a = m[0] * 2.0f - 1.0f, b = m[1] * 2.0f - 1.0f;
		return {a, b, std::sqrt(std::max(1.0f - a * a - b * b, 0.01f))};
	}
	return normalize(Vec3(h - height(x + 50.0f, y), h - height(x, y + 50.0f), 50.0f));
}

const GroundLayer* Terrain::layers() const {
	using G = GroundStyle;
	static const GroundLayer coast[kLayers] = {{hexColor(0xC3A877), hexColor(0xD2BC8E), 0.92f, G::Sand}, {hexColor(0x6E6B3C), hexColor(0x4C5A32), 0.92f, G::Plants}, {hexColor(0x7C6A58), hexColor(0x8F7C66), 0.88f, G::Rock}, {hexColor(0xA39685), hexColor(0xB3A48C), 0.92f, G::Sand}};
	static const GroundLayer peaks[kLayers] = {{hexColor(0x4A5440), hexColor(0x5E6147), 0.92f, G::Plants}, {hexColor(0x6A655F), hexColor(0x7D766C), 0.92f, G::Sand}, {hexColor(0x54505A), hexColor(0x6B6363), 0.86f, G::Rock}, {hexColor(0xEAF0F6), hexColor(0xDCE6F2), 0.55f, G::Snow}};
	static const GroundLayer salt[kLayers] = {{hexColor(0xE9E4DA), hexColor(0xE3CDBE), 0.70f, G::Salt}, {hexColor(0xD8B088), hexColor(0xC99A72), 0.92f, G::Sand}, {hexColor(0xB06A48), hexColor(0xD8B088), 0.90f, G::Rock}, {hexColor(0x9FB0B4), hexColor(0xC4C2BC), 0.10f, G::Salt}};
	static const GroundLayer canyon[kLayers] = {{hexColor(0x7F8A52), hexColor(0x66753F), 0.92f, G::Plants}, {hexColor(0xB98A5E), hexColor(0x8E7B4F), 0.92f, G::Sand}, {hexColor(0x9C4F33), hexColor(0xC98253), 0.90f, G::Rock}, {hexColor(0xD9AE80), hexColor(0xC4905F), 0.92f, G::Sand}};
	static const GroundLayer isles[kLayers] = {{hexColor(0xE4D3A6), hexColor(0xD8C394), 0.92f, G::Sand}, {hexColor(0x3F6B34), hexColor(0x2B4F2E), 0.92f, G::Plants}, {hexColor(0x6F6255), hexColor(0x857566), 0.88f, G::Rock}, {hexColor(0xA89A76), hexColor(0x8D8A5E), 0.92f, G::Sand}};
	static const GroundLayer stacks[kLayers] = {{hexColor(0x3B3A3F), hexColor(0x4A474A), 0.80f, G::Sand}, {hexColor(0x6D7466), hexColor(0x5A6552), 0.92f, G::Plants}, {hexColor(0x3B3A3F), hexColor(0x57535A), 0.82f, G::Rock}, {hexColor(0xB4B1A6), hexColor(0x9A978E), 0.85f, G::Sand}};
	static const GroundLayer glass[kLayers] = {{hexColor(0xCFC9C4), hexColor(0xBDB8B6), 0.70f, G::Salt}, {hexColor(0x77747A), hexColor(0x8D8A8C), 0.85f, G::Sand}, {hexColor(0x4E4A50), hexColor(0x625C60), 0.90f, G::Rock}, {hexColor(0x8D8A8C), hexColor(0x9A989C), 0.12f, G::Salt}};
	switch (td.biome) {
	case Biome::Coast: return coast;
	case Biome::CloudPeaks: return peaks;
	case Biome::SaltFlat: return salt;
	case Biome::Canyon: return canyon;
	case Biome::Archipelago: return isles;
	case Biome::OpenSea: return stacks;
	case Biome::StormGlass: break;
	}
	return glass;
}

// How much of each layer lies here: by height, slope and what the water did. Each rule lays its material
// over what is there already.
GroundMix Terrain::mix(float x, float y, float h, const Vec3& n) const {
	const uint32_t s = td.seed;
	const float slope = 1.0f - n.z;
	const float v = fbm2(x / 900.0f, y / 900.0f, 3, s + 40) * 0.5f + 0.5f, w = fbm2(x / 3800.0f, y / 3800.0f, 2, s + 41) * 0.5f + 0.5f;
	float wear[4];
	const bool wet = readMap(x, y, wear);
	const float flow = wet ? wear[2] : 0.0f, silt = wet ? saturate(wear[3] * 2.0f - 1.0f) : 0.0f;
	GroundMix m;
	auto lay = [&m](int layer, float amount) {
		for (float& k : m.w) k *= 1.0f - amount;
		m.w[layer] += amount;
	};
	switch (td.biome) {
	case Biome::Coast:
		lay(1, smoothstep(7.0f, 34.0f, h + 14.0f * w));
		lay(3, smoothstep(0.10f, 0.45f, silt) * smoothstep(12.0f, 60.0f, h) * 0.75f);
		lay(2, smoothstep(0.045f, 0.16f, slope + 0.05f * (v - 0.5f)));
		lay(3, smoothstep(620.0f, 1000.0f, h) * 0.6f);
		break;
	case Biome::CloudPeaks: {
		lay(1, smoothstep(0.20f, 0.60f, silt + 0.3f * (v - 0.5f)));
		lay(2, smoothstep(500.0f, 1000.0f, h + 900.0f * slope));
		lay(2, smoothstep(0.10f, 0.26f, slope));
		const float line = h + 420.0f * (v - 0.5f) + 260.0f * flow; // snow lies deeper where water gathers
		lay(3, smoothstep(1250.0f, 1650.0f, line) * smoothstep(0.42f, 0.20f, slope));
		break;
	}
	case Biome::SaltFlat:
		lay(3, smoothstep(0.55f, 0.68f, w) * smoothstep(4.0f, 1.0f, h));
		lay(1, smoothstep(3.0f, 10.0f, h));
		lay(2, smoothstep(6.0f, 18.0f, h) * smoothstep(0.03f, 0.10f, slope + 0.03f * (v - 0.5f)));
		break;
	case Biome::Canyon:
		lay(1, smoothstep(58.0f, 90.0f, h));
		lay(3, smoothstep(0.15f, 0.55f, silt));
		lay(2, smoothstep(0.03f, 0.12f, slope));
		break;
	case Biome::Archipelago:
		lay(1, smoothstep(6.0f, 15.0f, h + 5.0f * w));
		lay(3, smoothstep(0.20f, 0.60f, silt) * smoothstep(8.0f, 40.0f, h) * 0.6f);
		lay(2, smoothstep(0.13f, 0.27f, slope + 0.05f * (v - 0.5f)));
		break;
	case Biome::OpenSea:
		lay(2, smoothstep(0.05f, 0.2f, slope));
		lay(1, smoothstep(0.35f, 0.1f, slope) * smoothstep(20.0f, 60.0f, h));
		lay(3, smoothstep(0.55f, 0.75f, v) * smoothstep(90.0f, 170.0f, h) * 0.7f);
		break;
	case Biome::StormGlass:
		lay(3, smoothstep(1.4f, 0.1f, h));
		lay(1, smoothstep(4.0f, 14.0f, h));
		lay(2, smoothstep(8.0f, 40.0f, h) * smoothstep(0.01f, 0.06f, slope));
		break;
	}
	return m;
}

void Terrain::buildWater(MeshData& out) const {
	out.clear();
	const int segs = 64, rings = 26;
	for (int r = 0; r <= rings; ++r) {
		const float t = static_cast<float>(r) / static_cast<float>(rings), rad = 180000.0f * t * t * t + 600.0f * t;
		for (int s = 0; s < segs; ++s) {
			const Vec2 d = dirFromAngle(kTau * static_cast<float>(s) / static_cast<float>(segs));
			MeshVertex v;
			v.p = Vec3(d.x * rad, d.y * rad, waterZ);
			v.n = Vec3(0.0f, 0.0f, 1.0f);
			v.rough = 0.08f;
			out.verts.push_back(v);
		}
	}
	for (int r = 0; r < rings; ++r)
		for (int s = 0; s < segs; ++s) {
			const uint32_t a = static_cast<uint32_t>(r * segs + s), b = static_cast<uint32_t>(r * segs + (s + 1) % segs), c = b + static_cast<uint32_t>(segs), d = a + static_cast<uint32_t>(segs);
			out.indices.insert(out.indices.end(), {a, b, c, a, c, d});
		}
}

} // namespace sg
