#include "SgTerrain.h"

namespace sg {

void Terrain::setup(const TerrainDesc& d) {
	td = d;
	waterOn = d.biome != Biome::SaltFlat && d.biome != Biome::CloudPeaks;
	waterZ = d.biome == Biome::Canyon ? 48.0f : 0.0f;
	if (td.focus.empty()) td.focus.push_back({0.0f, 0.0f, 5000.0f});
	tileList.clear();
	const float root = 16000.0f, minSize = d.biome == Biome::Canyon ? 1000.0f : 2000.0f;
	for (float y = -kExtent; y < kExtent - 1.0f; y += root)
		for (float x = -kExtent; x < kExtent - 1.0f; x += root) split(x, y, root, minSize);
	// Very coarse apron out to the horizon.
	for (int j = -1; j <= 1; ++j)
		for (int i = -1; i <= 1; ++i)
			if (i != 0 || j != 0) tileList.push_back({-kExtent + 2.0f * kExtent * static_cast<float>(i), -kExtent + 2.0f * kExtent * static_cast<float>(j), 2.0f * kExtent});
}

void Terrain::split(float x, float y, float size, float minSize) {
	if (size > minSize + 1.0f)
		for (const Vec3& f : td.focus) {
			const float dx = std::max(std::max(x - f.x, f.x - (x + size)), 0.0f), dy = std::max(std::max(y - f.y, f.y - (y + size)), 0.0f);
			if (std::sqrt(dx * dx + dy * dy) < f.z + (size - minSize) * 0.85f) {
				const float h = size * 0.5f;
				split(x, y, h, minSize);
				split(x + h, y, h, minSize);
				split(x, y + h, h, minSize);
				split(x + h, y + h, h, minSize);
				return;
			}
		}
	tileList.push_back({x, y, size});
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

float Terrain::height(float x, float y) const {
	float h = rawHeight(x, y);
	for (const FlatZone& f : td.flats) {
		const float d = length(Vec2(x, y) - f.c);
		if (d < f.radius + f.falloff) h = lerpf(h, f.height, smoothstep(f.radius + f.falloff, f.radius, d));
	}
	return h;
}

Vec3 Terrain::normal(float x, float y, float e) const {
	return normalize(Vec3(height(x - e, y) - height(x + e, y), height(x, y - e) - height(x, y + e), 2.0f * e));
}

Paint Terrain::shade(float x, float y, float h, const Vec3& n) const {
	const uint32_t s = td.seed;
	const float slope = 1.0f - n.z;
	const float v = fbm2(x / 900.0f, y / 900.0f, 3, s + 40) * 0.5f + 0.5f, w = fbm2(x / 3800.0f, y / 3800.0f, 3, s + 41) * 0.5f + 0.5f;
	Color c;
	float rough = 0.9f;
	Detail det = Detail::Ground;
	switch (td.biome) {
	case Biome::Coast: {
		const Color sandC = hexColor(0xC3A877), scrub = hexColor(0x6E6B3C), olive = hexColor(0x4C5A32), rock = hexColor(0x7C6A58);
		c = lerp(sandC, lerp(scrub, olive, smoothstep(0.35f, 0.7f, v)), smoothstep(7.0f, 34.0f, h + 14.0f * w));
		c = lerp(c, rock, smoothstep(0.10f, 0.30f, slope));
		c = lerp(c, hexColor(0xA39685), smoothstep(620.0f, 1000.0f, h) * 0.6f);
		break;
	}
	case Biome::CloudPeaks: {
		const Color rock = hexColor(0x54505A), moss = hexColor(0x4A5440), snow = hexColor(0xEAF0F6);
		c = lerp(moss, rock, smoothstep(300.0f, 900.0f, h + 300.0f * slope));
		const float sn = smoothstep(1050.0f, 1500.0f, h + 300.0f * v) * smoothstep(0.55f, 0.28f, slope);
		c = lerp(c, snow, sn);
		rough = lerpf(0.9f, 0.55f, sn);
		break;
	}
	case Biome::SaltFlat: {
		const float wet = smoothstep(0.55f, 0.68f, w) * smoothstep(4.0f, 1.0f, h);
		c = lerp(hexColor(0xE9E4DA), hexColor(0xE3CDBE), smoothstep(0.35f, 0.75f, v) * 0.7f);
		c = lerp(c, hexColor(0x9FB0B4), wet * 0.75f);
		rough = lerpf(0.75f, 0.05f, wet);
		det = Detail::Salt;
		const Color strata = lerp(hexColor(0xB06A48), hexColor(0xD8B088), smooth01(0.5f + 0.5f * std::sin(h * 0.09f + 2.0f * v)));
		const float rockMask = smoothstep(4.0f, 16.0f, h);
		c = lerp(c, strata, rockMask);
		rough = lerpf(rough, 0.92f, rockMask);
		if (rockMask > 0.5f) det = Detail::Ground;
		break;
	}
	case Biome::Canyon: {
		const float band = 0.5f + 0.5f * std::sin(h * 0.052f + 3.0f * w), band2 = 0.5f + 0.5f * std::sin(h * 0.017f + 1.0f);
		const Color strata = lerp(lerp(hexColor(0x9C4F33), hexColor(0xC98253), smooth01(band)), hexColor(0xE2BE92), smoothstep(0.72f, 0.95f, band2) * 0.8f);
		const Color flatTop = lerp(hexColor(0xB98A5E), hexColor(0x8E7B4F), smoothstep(0.4f, 0.7f, v));
		c = lerp(flatTop, strata, smoothstep(0.05f, 0.20f, slope));
		if (h < 90.0f) c = lerp(hexColor(0x7F8A52), c, smoothstep(58.0f, 90.0f, h));
		break;
	}
	case Biome::Archipelago: {
		const Color beach = hexColor(0xE4D3A6), green = hexColor(0x3F6B34), dark = hexColor(0x2B4F2E), rock = hexColor(0x6F6255);
		c = lerp(beach, lerp(green, dark, smoothstep(0.35f, 0.7f, v)), smoothstep(6.0f, 15.0f, h + 5.0f * w));
		c = lerp(c, rock, smoothstep(0.24f, 0.42f, slope));
		break;
	}
	case Biome::OpenSea:
		c = lerp(hexColor(0x3B3A3F), hexColor(0x6D7466), smoothstep(0.35f, 0.1f, slope) * smoothstep(20.0f, 60.0f, h));
		break;
	case Biome::StormGlass: {
		const float shore = smoothstep(1.4f, 0.1f, h);
		c = lerp(hexColor(0xCFC9C4), hexColor(0x8D8A8C), shore);
		rough = lerpf(0.7f, 0.12f, shore);
		det = Detail::Salt;
		if (h > 8.0f) { c = hexColor(0x4E4A50); rough = 0.9f; det = Detail::Ground; }
		break;
	}
	}
	if (waterOn && h < waterZ + 1.5f && td.biome != Biome::StormGlass) { // wet edge and sea bed
		const float k = smoothstep(waterZ + 1.5f, waterZ - 6.0f, h);
		c = lerp(c, hexColor(0x35524E), 0.35f + 0.55f * k);
		rough = 0.35f;
	}
	const float g = 0.86f + 0.28f * v;
	return Paint(c * g, 0.0f, rough, 0.0f, det);
}

void Terrain::buildTile(const TileDesc& t, MeshData& out) const {
	out.clear();
	const int n = kCells, w = n + 3;
	const float cell = t.size / static_cast<float>(n);
	const bool apron = t.size > 2.0f * kExtent - 1.0f;
	std::vector<float> hs(static_cast<size_t>(w * w));
	for (int j = 0; j < w; ++j)
		for (int i = 0; i < w; ++i) hs[static_cast<size_t>(j * w + i)] = height(t.x + static_cast<float>(i - 1) * cell, t.y + static_cast<float>(j - 1) * cell) - (apron ? 25.0f : 0.0f);
	auto at = [&](int i, int j) { return hs[static_cast<size_t>((j + 1) * w + i + 1)]; };
	out.verts.reserve(static_cast<size_t>((n + 1) * (n + 1) + 4 * (n + 1)));
	auto addVert = [&](int i, int j, float drop) {
		const float x = t.x + static_cast<float>(i) * cell, y = t.y + static_cast<float>(j) * cell, h = at(i, j);
		MeshVertex v;
		v.p = Vec3(x, y, h - drop);
		v.n = normalize(Vec3(at(i - 1, j) - at(i + 1, j), at(i, j - 1) - at(i, j + 1), 2.0f * cell));
		const Paint p = shade(x, y, h, v.n);
		v.c = p.c;
		v.rough = p.rough;
		v.detail = static_cast<float>(p.detail);
		out.verts.push_back(v);
		return static_cast<uint32_t>(out.verts.size() - 1);
	};
	for (int j = 0; j <= n; ++j)
		for (int i = 0; i <= n; ++i) addVert(i, j, 0.0f);
	auto id = [&](int i, int j) { return static_cast<uint32_t>(j * (n + 1) + i); };
	auto quadIdx = [&](uint32_t a, uint32_t b, uint32_t c, uint32_t d) { out.indices.insert(out.indices.end(), {a, b, c, a, c, d}); };
	// Winding: counter-clockwise from above in Unreal's axes is +Y then +X.
	for (int j = 0; j < n; ++j)
		for (int i = 0; i < n; ++i) quadIdx(id(i, j), id(i, j + 1), id(i + 1, j + 1), id(i + 1, j));
	// Skirts hide the cracks between levels of detail.
	const float drop = cell * 0.7f + 4.0f;
	for (int side = 0; side < 4; ++side) {
		uint32_t prevTop = 0, prevLow = 0;
		for (int k = 0; k <= n; ++k) {
			const int i = side == 0 ? k : (side == 1 ? n : (side == 2 ? n - k : 0));
			const int j = side == 0 ? 0 : (side == 1 ? k : (side == 2 ? n : n - k));
			const uint32_t top = id(i, j), low = addVert(i, j, drop);
			if (k > 0) quadIdx(prevTop, top, low, prevLow);
			prevTop = top;
			prevLow = low;
		}
	}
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
