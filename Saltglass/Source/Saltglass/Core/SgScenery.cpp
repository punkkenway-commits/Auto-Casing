#include "SgScenery.h"

namespace sg {

using namespace palette;

static Paint matteP(const Color& c, float rough = 0.85f, Detail d = Detail::None) { return Paint(c, 0.0f, rough, 0.0f, d); }

void Scenery::city(const Vec2& ctr, float radius, float maxHeight, uint32_t seed, CityStyle style) {
	const float block = style == CityStyle::Village ? 46.0f : 88.0f, cellSize = 1600.0f;
	const int cells = static_cast<int>(std::ceil(radius / cellSize));
	for (int cj = -cells; cj < cells; ++cj)
		for (int ci = -cells; ci < cells; ++ci) {
			const Vec2 base(ctr.x + static_cast<float>(ci) * cellSize, ctr.y + static_cast<float>(cj) * cellSize);
			StaticChunk ch;
			ch.origin = Vec3(base.x + cellSize * 0.5f, base.y + cellSize * 0.5f, 0.0f);
			MeshBuilder b(ch.mesh);
			const int n = static_cast<int>(cellSize / block);
			for (int j = 0; j < n; ++j)
				for (int i = 0; i < n; ++i) {
					const float x = base.x + (static_cast<float>(i) + 0.5f) * block, y = base.y + (static_cast<float>(j) + 0.5f) * block;
					const float d = length(Vec2(x, y) - ctr) / radius;
					const uint32_t h = hash32(static_cast<uint32_t>(static_cast<int>(x) * 7349 + static_cast<int>(y) * 9151) + seed);
					Rng r(h);
					if (d > 1.0f || r.unit() < 0.16f + 0.55f * d * d) continue;
					const float g = terrain.height(x, y);
					if (g < 3.0f || terrain.normal(x, y).z < 0.93f) continue;
					const float core = std::exp(-d * d * 5.0f);
					const float hgt = std::max(7.0f, (6.0f + maxHeight * core * std::pow(r.unit(), 1.8f) + 14.0f * r.unit()) * (style == CityStyle::Village ? 0.45f : 1.0f));
					const Vec3 half(block * r.range(0.24f, 0.40f), block * r.range(0.24f, 0.40f), hgt * 0.5f + 3.0f);
					Color wall, roof;
					if (style == CityStyle::Authority) {
						wall = lerp(hexColor(0x3E424B), hexColor(0x6B6F78), r.unit());
						roof = r.chance(0.12f) ? vermilion : hexColor(0x2B2E35);
					} else {
						const Color tones[5] = {hexColor(0xD9C6A2), hexColor(0xC7A57C), hexColor(0xB87F5B), hexColor(0xE4DAC6), hexColor(0x93A39B)};
						wall = tones[r.irange(0, 4)];
						roof = r.chance(0.22f) ? teal : (r.chance(0.4f) ? hexColor(0xA5583A) : hexColor(0x8C7B66));
					}
					const Vec3 c = Vec3(x, y, g + half.z - 3.0f) - ch.origin;
					const float taper = hgt > 60.0f ? r.range(0.75f, 1.0f) : 1.0f;
					b.boxTapered(c, half, taper, taper, matteP(wall, 0.75f, Detail::Windows), matteP(roof, 0.85f));
					if (hgt > 45.0f && r.chance(0.6f)) b.box(c + Vec3(0.0f, 0.0f, half.z + 5.0f), Vec3(half.x * 0.45f, half.y * 0.45f, 5.0f), matteP(wall * 0.8f, 0.8f, Detail::Windows));
					else if (r.chance(0.35f)) b.box(c + Vec3(half.x * 0.3f, -half.y * 0.2f, half.z + 1.6f), Vec3(half.x * 0.3f, half.y * 0.25f, 1.6f), matteP(roof * 0.8f));
					if (hgt > 90.0f && r.chance(0.5f)) b.box(c + Vec3(0.0f, 0.0f, half.z + 18.0f), Vec3(0.5f, 0.5f, 9.0f), Paint(vermilion, 0.0f, 0.5f, 1.5f));
					boxes.push_back({x, y, half.x, half.y, g + hgt});
				}
			if (!ch.mesh.empty()) chunks.push_back(std::move(ch));
		}
}

void Scenery::trees(const Vec2& ctr, float radius, int count, uint32_t seed, float size) {
	Rng r(seed);
	StaticChunk& ch = chunk({ctr.x, ctr.y, 0.0f});
	MeshBuilder b(ch.mesh);
	const Color tones[3] = {hexColor(0x2F5A2E), hexColor(0x4B7034), hexColor(0x6D7F3C)};
	for (int i = 0; i < count; ++i) {
		const float a = r.range(0.0f, kTau), d = radius * std::sqrt(r.unit());
		const float x = ctr.x + std::cos(a) * d, y = ctr.y + std::sin(a) * d;
		if (fbm2(x / 380.0f, y / 380.0f, 3, seed) < -0.05f) continue; // clearings
		const float g = terrain.height(x, y);
		if (g < terrain.waterLevel() + 4.0f || terrain.normal(x, y).z < 0.86f) continue;
		const float hgt = size * r.range(9.0f, 19.0f), w = hgt * r.range(0.26f, 0.42f);
		const Vec3 p = Vec3(x, y, g - 1.0f) - ch.origin;
		const Paint leafP = matteP(tones[r.irange(0, 2)] * r.range(0.75f, 1.2f), 0.95f);
		b.tube(p, p + Vec3(0.0f, 0.0f, hgt * 0.62f), w, w * 0.72f, 5, leafP, false, false);
		b.tube(p + Vec3(0.0f, 0.0f, hgt * 0.62f), p + Vec3(0.0f, 0.0f, hgt), w * 0.72f, 0.0f, 5, leafP, false, false);
	}
}

void Scenery::rocks(const Vec2& ctr, float radius, int count, uint32_t seed, float size, const Color& c) {
	Rng r(seed);
	StaticChunk& ch = chunk({ctr.x, ctr.y, 0.0f});
	MeshBuilder b(ch.mesh);
	for (int i = 0; i < count; ++i) {
		const float a = r.range(0.0f, kTau), d = radius * std::sqrt(r.unit());
		const float x = ctr.x + std::cos(a) * d, y = ctr.y + std::sin(a) * d, s = size * r.range(0.4f, 1.6f);
		const Vec3 p = Vec3(x, y, terrain.height(x, y) + s * 0.15f) - ch.origin;
		b.place(p, yawRotation(r.range(0.0f, kTau)));
		b.ellipsoid({}, {s * r.range(0.7f, 1.3f), s * r.range(0.5f, 1.0f), s * r.range(0.4f, 0.9f)}, 6, [&](const Vec3&, const Vec3& n) { return matteP(c * (0.75f + 0.3f * n.z), 0.95f); });
	}
	b.place({});
}

void Scenery::runway(const Vec2& ctr, float yaw, float len, float width) {
	const float g = terrain.height(ctr.x, ctr.y);
	StaticChunk& ch = chunk({ctr.x, ctr.y, g});
	MeshBuilder b(ch.mesh);
	b.place({}, yawRotation(yaw));
	b.box({0.0f, 0.0f, 0.3f}, {len * 0.5f, width * 0.5f, 0.5f}, matteP(hexColor(0x34353A), 0.7f));
	for (float x = -len * 0.5f + 40.0f; x < len * 0.5f - 40.0f; x += 60.0f) b.box({x, 0.0f, 0.86f}, {14.0f, 0.7f, 0.06f}, matteP(ivory, 0.6f));
	for (float x = -len * 0.5f; x <= len * 0.5f; x += 50.0f)
		for (float s : {-1.0f, 1.0f}) b.box({x, s * width * 0.52f, 1.0f}, {0.8f, 0.8f, 0.5f}, Paint(lamp, 0.0f, 0.5f, 4.0f));
	for (int i = 0; i < 6; ++i) b.boxTapered({-len * 0.32f + 95.0f * static_cast<float>(i), width * 0.5f + 90.0f, 9.0f}, {36.0f, 26.0f, 10.0f}, 0.95f, 0.6f, matteP(i % 2 ? canvas : hexColor(0x7F9A92)), matteP(slate));
}

void Scenery::pier(const Vec2& a, const Vec2& b2, float width, float top) {
	const Vec2 mid = (a + b2) * 0.5f, d = normalize(b2 - a);
	const float len = length(b2 - a);
	StaticChunk& ch = chunk({mid.x, mid.y, 0.0f});
	MeshBuilder b(ch.mesh);
	b.place({}, yawRotation(std::atan2(d.y, d.x)));
	b.box({0.0f, 0.0f, top - 2.0f}, {len * 0.5f, width * 0.5f, 2.0f}, matteP(concrete));
	for (float x = -len * 0.5f + 12.0f; x < len * 0.5f; x += 34.0f)
		for (float s : {-0.4f, 0.4f}) b.tube({x, s * width, -14.0f}, {x, s * width, top - 3.0f}, 2.2f, 2.2f, 6, matteP(concrete * 0.7f), false, false);
	Rng r(static_cast<uint32_t>(len) + 3U);
	for (float x = -len * 0.42f; x < len * 0.42f; x += 17.0f)
		if (r.chance(0.6f)) {
			const Color cs[4] = {hexColor(0xB5512C), teal, hexColor(0xC79A3B), hexColor(0x5C6A74)};
			const int stack = r.irange(1, 3);
			for (int k = 0; k < stack; ++k) b.box({x, r.range(-0.2f, 0.2f) * width, top + 1.4f + 2.8f * static_cast<float>(k)}, {6.0f, 1.3f, 1.35f}, matteP(cs[r.irange(0, 3)], 0.6f));
		}
	boxes.push_back({mid.x, mid.y, std::fabs(d.x) * len * 0.5f + std::fabs(d.y) * width * 0.5f, std::fabs(d.y) * len * 0.5f + std::fabs(d.x) * width * 0.5f, top});
}

void Scenery::platform(const Vec2& ctr, float radius, float top) {
	StaticChunk& ch = chunk({ctr.x, ctr.y, 0.0f});
	MeshBuilder b(ch.mesh);
	std::vector<Vec2> hex;
	for (int i = 0; i < 6; ++i) hex.push_back(dirFromAngle(kTau * static_cast<float>(i) / 6.0f) * radius);
	b.prism(hex, top - 16.0f, top, 0.97f, matteP(hexColor(0x4B4E55), 0.7f, Detail::Windows), matteP(hexColor(0x5E6066), 0.8f));
	for (const Vec2& p : hex) b.tube({p.x * 0.8f, p.y * 0.8f, -70.0f}, {p.x * 0.8f, p.y * 0.8f, top - 15.0f}, radius * 0.07f, radius * 0.055f, 12, matteP(concrete * 0.8f), false, false);
	b.tube({0.0f, 0.0f, -70.0f}, {0.0f, 0.0f, top - 15.0f}, radius * 0.16f, radius * 0.12f, 14, matteP(concrete * 0.8f), false, false);
	for (int i = 0; i < 6; ++i) {
		const Vec2 a = hex[static_cast<size_t>(i)], c = hex[static_cast<size_t>((i + 1) % 6)];
		for (int k = 1; k < 8; ++k) {
			const Vec2 p = lerp(a, c, static_cast<float>(k) / 8.0f) * 0.965f;
			b.box({p.x, p.y, top + 1.0f}, {0.8f, 0.8f, 1.0f}, Paint(k % 2 ? lamp : vermilion, 0.0f, 0.5f, 5.0f));
		}
	}
	boxes.push_back({ctr.x, ctr.y, radius * 0.88f, radius * 0.88f, top});
}

void Scenery::wreck(const Vec2& pos, float yaw, float roll, float sink, float scale, uint32_t seed) {
	const float g = terrain.height(pos.x, pos.y);
	StaticChunk& ch = chunk({pos.x, pos.y, g - sink});
	ch.mesh.append(modelMesh(seed % 2U == 0U ? ModelId::Tanker : ModelId::Cruiser), {}, yawRotation(yaw) * bodyRotation(0.06f, roll, 0.0f), scale);
	for (MeshVertex& v : ch.mesh.verts) {
		const float n = fbm2(v.p.x * 0.05f + v.p.z * 0.08f, v.p.y * 0.05f, 3, seed);
		v.c = lerp(lerp(rust, hexColor(0x4C382E), smoothstep(-0.2f, 0.4f, n)), hexColor(0xD9CFC2), smoothstep(16.0f, -4.0f, v.p.z - sink) * 0.7f);
		v.emissive = 0.0f;
		v.metal = 0.0f;
		v.rough = 0.95f;
	}
}

void Scenery::rail(const Vec2& a, const Vec2& b2) {
	const Vec2 d = normalize(b2 - a);
	const float len = length(b2 - a), seg = 3000.0f;
	for (float s = 0.0f; s < len; s += seg) {
		const Vec2 m = a + d * (s + seg * 0.5f);
		StaticChunk& ch = chunk({m.x, m.y, terrain.height(m.x, m.y)});
		MeshBuilder b(ch.mesh);
		b.place({}, yawRotation(std::atan2(d.y, d.x)));
		b.box({0.0f, 0.0f, 0.3f}, {seg * 0.5f, 12.0f, 1.0f}, matteP(hexColor(0x8F857A)));
		for (float y : {-6.2f, 6.2f}) b.box({0.0f, y, 1.6f}, {seg * 0.5f, 0.5f, 0.4f}, Paint(gunmetal, 0.9f, 0.35f));
		for (float x = -seg * 0.5f; x < seg * 0.5f; x += 150.0f) b.boxTapered({x, 24.0f, 12.0f}, {0.7f, 0.7f, 12.0f}, 0.5f, 0.5f, matteP(slate), matteP(vermilion));
	}
}

void Scenery::bridge(const Vec3& a, const Vec3& b2, float width) {
	const Vec3 mid = (a + b2) * 0.5f, d = b2 - a;
	const float len = length(d);
	StaticChunk& ch = chunk(mid);
	MeshBuilder b(ch.mesh);
	b.place({}, lookRotation(d));
	b.box({0.0f, 0.0f, 0.0f}, {len * 0.5f, width * 0.5f, 2.4f}, matteP(hexColor(0x8A5A40)));
	for (int i = 0; i < 14; ++i) { // arch below the deck
		const float t0 = static_cast<float>(i) / 14.0f, t1 = static_cast<float>(i + 1) / 14.0f;
		auto pt = [&](float t) { return Vec3((t - 0.5f) * len * 0.96f, 0.0f, -6.0f - 0.16f * len * (2.0f * t - 1.0f) * (2.0f * t - 1.0f)); };
		for (float s : {-0.4f, 0.4f}) {
			b.tube(pt(t0) + Vec3(0.0f, s * width, 0.0f), pt(t1) + Vec3(0.0f, s * width, 0.0f), 2.2f, 2.2f, 6, matteP(hexColor(0x6B4632)), false, false);
			b.tube(pt(t0) + Vec3(0.0f, s * width, 0.0f), {pt(t0).x, s * width, -2.0f}, 0.9f, 0.9f, 5, matteP(hexColor(0x6B4632)), false, false);
		}
	}
}

void Scenery::model(ModelId id, const Vec3& pos, float yaw, float scale) { chunk(pos).mesh.append(modelMesh(id), {}, yawRotation(yaw), scale); }

float Scenery::obstacle(float x, float y) const {
	float h = terrain.surface(x, y);
	for (const BoxCollider& b : boxes)
		if (std::fabs(x - b.x) < b.hx && std::fabs(y - b.y) < b.hy) h = std::max(h, b.top);
	return h;
}

} // namespace sg
