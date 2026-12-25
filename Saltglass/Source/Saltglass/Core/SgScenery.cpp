#include "SgScenery.h"

#include "SgWave.h"

namespace sg {

using namespace palette;

static Paint matteP(const Color& c, float rough = 0.85f, Detail d = Detail::None) { return Paint(c, 0.0f, rough, 0.0f, d); }

namespace {
enum Lot { kPark, kSquare, kHouse, kTower, kStreet, kRow, kPassage };
enum Edge : uint8_t { kOpen = 0, kRoad = 1, kWall = 2 };

std::vector<WaveTile> cityTiles(CityStyle style) {
	const bool village = style == CityStyle::Village;
	std::vector<WaveTile> t;
	auto add = [&t](int kind, int a, int b, int c, int d, float edge, float core) {
		WaveTile w;
		w.side[0] = static_cast<uint8_t>(a); w.side[1] = static_cast<uint8_t>(b); w.side[2] = static_cast<uint8_t>(c); w.side[3] = static_cast<uint8_t>(d);
		w.kind = kind; w.edge = edge; w.core = core;
		WaveField::addTurns(t, w);
	};
	add(kPark, kOpen, kOpen, kOpen, kOpen, village ? 4.0f : 5.0f, 0.25f);
	add(kSquare, kOpen, kOpen, kOpen, kOpen, 0.2f, 0.25f);
	add(kHouse, kOpen, kOpen, kOpen, kOpen, 6.0f, village ? 7.0f : 3.2f);
	if (!village) add(kTower, kOpen, kOpen, kOpen, kOpen, 0.05f, 5.0f);
	add(kStreet, kRoad, kOpen, kRoad, kOpen, 1.0f, 1.0f);
	add(kStreet, kRoad, kRoad, kOpen, kOpen, 0.12f, 0.06f);
	add(kStreet, kRoad, kRoad, kRoad, kOpen, 0.10f, 0.16f);
	add(kStreet, kRoad, kRoad, kRoad, kRoad, 0.03f, 0.12f);
	add(kRow, kWall, kOpen, kOpen, kOpen, 0.6f, 0.8f);
	add(kRow, kWall, kOpen, kWall, kOpen, 0.9f, 3.0f);
	add(kRow, kWall, kWall, kOpen, kOpen, 0.25f, 1.0f);
	if (!village) add(kRow, kWall, kWall, kWall, kOpen, 0.05f, 0.4f);
	add(kPassage, kRoad, kWall, kRoad, kWall, 0.05f, 0.3f); // a street that runs through a row
	return t;
}
} // namespace

void Scenery::city(const Vec2& ctr, float radius, float maxHeight, uint32_t seed, CityStyle style) {
	const bool village = style == CityStyle::Village;
	const float cell = village ? 44.0f : 64.0f, half = cell * 0.5f, chunkSize = 1600.0f;
	const int n = 2 * static_cast<int>(std::ceil(radius / cell)) + 1, mid = n / 2, avenue = village ? 1000 : 9;
	auto placeX = [&](int i) { return ctr.x + static_cast<float>(i - mid) * cell; };
	auto placeY = [&](int j) { return ctr.y + static_cast<float>(j - mid) * cell; };

	const std::vector<WaveTile> tiles = cityTiles(style);
	WaveField field(tiles, n, n, seed);
	for (int j = 0; j < n; ++j)
		for (int i = 0; i < n; ++i) {
			const float x = placeX(i), y = placeY(j), d = length(Vec2(x, y) - ctr) / radius;
			field.lean(i, j, saturate(1.25f * std::exp(-d * d * 3.2f) - 0.08f));
			if (d > 1.0f || terrain.height(x, y) < std::max(3.0f, terrain.waterLevel() + 3.0f) || terrain.normal(x, y).z < 0.95f) field.leaveOut(i, j);
		}
	for (int j = 0; j < n; ++j)
		for (int i = 0; i < n; ++i) {
			if (!field.used(i, j)) continue;
			// Avenues are given; nothing leans on empty ground.
			const bool alongX = (j - mid) % avenue == 0, alongY = (i - mid) % avenue == 0;
			const bool next[4] = {field.used(i + 1, j), field.used(i, j + 1), field.used(i - 1, j), field.used(i, j - 1)};
			uint64_t may = 0;
			for (size_t k = 0; k < tiles.size(); ++k) {
				const WaveTile& t = tiles[k];
				bool ok = true;
				for (int s = 0; s < 4; ++s) ok = ok && (next[s] || t.side[s] != kWall);
				if (alongX) ok = ok && t.side[0] == kRoad && t.side[2] == kRoad;
				if (alongY) ok = ok && t.side[1] == kRoad && t.side[3] == kRoad;
				if (ok) may |= uint64_t{1} << k;
			}
			field.allow(i, j, may);
		}
	if (!field.solve()) return; // never for the cities of this game; see the tests

	struct Piece { StaticChunk chunk; int cx, cy; };
	std::vector<Piece> pieces;
	auto pieceFor = [&](float x, float y) -> StaticChunk& {
		const int cx = static_cast<int>(std::floor(x / chunkSize)), cy = static_cast<int>(std::floor(y / chunkSize));
		for (Piece& p : pieces)
			if (p.cx == cx && p.cy == cy) return p.chunk;
		pieces.push_back({});
		pieces.back().cx = cx;
		pieces.back().cy = cy;
		pieces.back().chunk.origin = Vec3((static_cast<float>(cx) + 0.5f) * chunkSize, (static_cast<float>(cy) + 0.5f) * chunkSize, 0.0f);
		return pieces.back().chunk;
	};

	const Paint asphalt = matteP(style == CityStyle::Authority ? hexColor(0x2A2B30) : (village ? hexColor(0x8A7A62) : hexColor(0x3C3B3D)), 0.88f);
	const Paint paving = matteP(style == CityStyle::Authority ? hexColor(0x565860) : hexColor(0x9C8E78), 0.85f);
	const Color crown[2] = {hexColor(0x3E5B2C), hexColor(0x5A6A34)};
	static const Vec2 ways[4] = {{1.0f, 0.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}, {0.0f, -1.0f}};
	for (int j = 0; j < n; ++j)
		for (int i = 0; i < n; ++i) {
			if (!field.used(i, j)) continue;
			const WaveTile& t = field.tile(i, j);
			const float x = placeX(i), y = placeY(j), d = length(Vec2(x, y) - ctr) / radius, g = terrain.height(x, y);
			Rng r(hash32(static_cast<uint32_t>(j * n + i) * 2654435761U + seed));
			StaticChunk& ch = pieceFor(x, y);
			MeshBuilder b(ch.mesh);
			const Vec3 base = Vec3(x, y, 0.0f) - ch.origin;

			// Neighbours in a row share most of their height, in whole storeys.
			const float patch = fbm2(x / 210.0f, y / 210.0f, 2, seed + 3U) * 0.5f + 0.5f, core = std::exp(-d * d * 5.0f);
			const float storey = 3.8f, slim = village ? 0.45f : 1.0f;
			float tall = (8.0f + 0.30f * maxHeight * core * patch + 12.0f * patch) * slim;
			if (t.kind == kTower) tall = 26.0f + maxHeight * (0.25f + 0.75f * core) * (0.35f + 0.65f * std::pow(r.unit(), 1.4f));
			tall = storey * std::max(std::floor(tall / storey + 0.5f), village ? 1.0f : 2.0f) + 0.6f;
			Rng tone(hash32(static_cast<uint32_t>(static_cast<int>(patch * 7.0f)) + seed * 31U + (t.kind == kRow || t.kind == kPassage ? 0U : r.next() % 97U)));
			Color wall, roof;
			if (style == CityStyle::Authority) {
				wall = lerp(hexColor(0x3E424B), hexColor(0x6B6F78), tone.unit());
				roof = tone.chance(0.12f) ? vermilion : hexColor(0x2B2E35);
			} else {
				const Color tones[5] = {hexColor(0xD9C6A2), hexColor(0xC7A57C), hexColor(0xB87F5B), hexColor(0xE4DAC6), hexColor(0x93A39B)};
				wall = tones[tone.irange(0, 4)];
				roof = tone.chance(0.22f) ? teal : (tone.chance(0.4f) ? hexColor(0xA5583A) : hexColor(0x8C7B66));
			}
			const Paint side = matteP(wall, 0.75f, Detail::Windows), top = matteP(roof, 0.85f);
			auto block = [&](float bx, float by, float hx, float hy, float from, float to, float taper) {
				const float low = from > 0.0f ? from : -3.0f; // walls reach into the ground
				b.boxTapered(base + Vec3(bx, by, g + 0.5f * (low + to)), {hx, hy, 0.5f * (to - low)}, taper, taper, side, top);
				boxes.push_back({x + bx, y + by, hx, hy, g + to});
			};
			auto pitched = [&](float bx, float by, float hx, float hy, float from, float rise) { // a hipped roof
				b.boxTapered(base + Vec3(bx, by, g + from + 0.5f * rise), {hx * 1.06f, hy * 1.06f, 0.5f * rise}, hx > hy ? 1.0f - hy / hx * 0.9f : 0.12f, hy > hx ? 1.0f - hx / hy * 0.9f : 0.12f, top, top);
			};
			auto slab = [&](float cx, float cy, float hx, float hy, float lift, const Paint& p) { // follows the slope of the ground
				auto corner = [&](float sx, float sy) { return base + Vec3(cx + sx * hx, cy + sy * hy, terrain.height(x + cx + sx * hx, y + cy + sy * hy) + lift); };
				b.quad(corner(-1.0f, -1.0f), corner(-1.0f, 1.0f), corner(1.0f, 1.0f), corner(1.0f, -1.0f), {0.0f, 0.0f, 1.0f}, p);
			};
			auto tree = [&](float tx, float ty) {
				const float h = r.range(6.0f, 12.0f) * (village ? 0.8f : 1.0f), w = h * r.range(0.24f, 0.34f);
				const Vec3 p = base + Vec3(tx, ty, terrain.height(x + tx, y + ty) - 0.5f);
				const Paint leaves = matteP(crown[r.irange(0, 1)] * r.range(0.8f, 1.15f), 0.95f);
				b.tube(p, p + Vec3(0.0f, 0.0f, h * 0.6f), w * 0.8f, w, 5, leaves, false, false);
				b.tube(p + Vec3(0.0f, 0.0f, h * 0.6f), p + Vec3(0.0f, 0.0f, h), w, 0.0f, 5, leaves, false, false);
			};
			auto lampPost = [&](float tx, float ty) { b.box(base + Vec3(tx, ty, g + 6.4f), {0.8f, 0.8f, 0.35f}, Paint(lamp, 0.0f, 0.5f, 3.2f)); };

			// Paving between the streets; a village stands on the bare ground.
			auto patch4 = [&](float ax, float ay, float bx2, float by2, const Paint& p) { slab(0.5f * (ax + bx2), 0.5f * (ay + by2), 0.5f * (bx2 - ax), 0.5f * (by2 - ay), 0.7f, p); };
			const float worn = 0.82f + 0.30f * r.unit();
			const Paint yard = t.kind == kPark ? matteP(crown[1] * (0.9f * worn), 0.95f) : matteP(paving.c * (t.kind == kHouse ? 0.85f * worn : worn), 0.9f);
			if (t.kind == kStreet || t.kind == kPassage) {
				const bool wideX = (j - mid) % avenue == 0, wideY = (i - mid) % avenue == 0;
				const float slimRoad = village ? 3.0f : 5.5f, wx = wideX ? 9.0f : slimRoad, wy = wideY ? 9.0f : slimRoad; // half widths of the streets along X and along Y
				const float cutX[4] = {-half, -wy, wy, half}, cutY[4] = {-half, -wx, wx, half};
				for (int v = 0; v < 3; ++v)
					for (int u = 0; u < 3; ++u) { // corners, arms and the middle
						const int s = u == 1 ? (v == 0 ? 3 : 1) : (u == 0 ? 2 : 0);
						const bool road = (u == 1 && v == 1) || ((u == 1) != (v == 1) && t.side[s] == kRoad);
						if (road || !village) patch4(cutX[u], cutY[v], cutX[u + 1], cutY[v + 1], road ? asphalt : yard);
					}
				for (int s = 0; s < 4; ++s) {
					if (t.side[s] != kRoad) continue;
					const bool wide = s % 2 == 0 ? wideX : wideY;
					const float w = s % 2 == 0 ? wx : wy;
					const Vec2 k = ways[s];
					streets.push_back({{x, y, g}, {x + k.x * half, y + k.y * half, terrain.height(x + k.x * half, y + k.y * half)}});
					if (r.chance(village ? 0.35f : 0.8f)) lampPost(k.x * half * 0.6f + k.y * (w + 1.5f), k.y * half * 0.6f - k.x * (w + 1.5f));
					if (wide && r.chance(0.6f)) tree(k.x * half * 0.8f - k.y * (w + 6.0f), k.y * half * 0.8f + k.x * (w + 6.0f));
				}
			} else if (!village) patch4(-half, -half, half, half, yard);
			switch (t.kind) {
			case kPark:
				if (d < 0.9f)
					for (int k = r.irange(0, village ? 2 : 4); k > 0; --k) tree(r.range(-0.4f, 0.4f) * cell, r.range(-0.4f, 0.4f) * cell);
				break;
			case kSquare:
				if (village) slab(0.0f, 0.0f, half * 0.7f, half * 0.7f, 0.6f, paving);
				b.boxTapered(base + Vec3(0.0f, 0.0f, g + 4.0f), {2.4f, 2.4f, 5.0f}, 0.4f, 0.4f, paving, Paint(lamp, 0.0f, 0.5f, 2.0f));
				for (float s : {-0.6f, 0.6f}) tree(s * half, 0.6f * half);
				break;
			case kHouse: {
				const float hx = half * r.range(0.46f, 0.74f), hy = half * r.range(0.46f, 0.74f), ox = r.range(-0.1f, 0.1f) * cell, oy = r.range(-0.1f, 0.1f) * cell;
				const float h = std::min(tall, 24.0f) * (village ? 1.0f : 0.8f);
				block(ox, oy, hx, hy, 0.0f, h, 1.0f);
				if (h < 14.0f && style != CityStyle::Authority) pitched(ox, oy, hx, hy, h, std::min(hx, hy) * 0.55f);
				if (r.chance(0.5f)) tree(ox + (hx + 5.0f) * (r.chance(0.5f) ? 1.0f : -1.0f), oy);
				break;
			}
			case kTower: { // a plinth, a shaft, and often a second shaft on top
				const float hx = half * r.range(0.50f, 0.68f), hy = half * r.range(0.50f, 0.68f), foot = storey * 3.0f + 0.6f;
				block(0.0f, 0.0f, half * 0.84f, half * 0.84f, 0.0f, foot, 1.0f);
				const bool stepped = tall > 60.0f && r.chance(0.6f);
				const float body = stepped ? storey * std::floor(tall * 0.62f / storey) : tall;
				block(0.0f, 0.0f, hx, hy, foot, std::max(body, foot + storey), 1.0f);
				if (stepped) block(0.0f, 0.0f, hx * 0.68f, hy * 0.68f, body, tall, 0.92f);
				else b.box(base + Vec3(hx * 0.3f, -hy * 0.2f, g + std::max(body, foot + storey) + 1.6f), {hx * 0.3f, hy * 0.25f, 1.6f}, matteP(roof * 0.8f));
				if (tall > 90.0f && r.chance(0.5f)) b.box(base + Vec3(0.0f, 0.0f, g + tall + 9.0f), {0.5f, 0.5f, 9.0f}, Paint(vermilion, 0.0f, 0.5f, 1.5f));
				break;
			}
			case kRow:
			case kPassage: {
				const float deep = village ? 6.0f : 13.0f;
				const bool alongX = t.side[0] == kWall || t.side[2] == kWall, alongY = t.side[1] == kWall || t.side[3] == kWall;
				const float gate = t.kind == kPassage ? 7.6f : 0.0f; // the street passes underneath
				if (alongX) {
					const float a = t.side[2] == kWall ? -half : -deep, e = t.side[0] == kWall ? half : deep;
					if (gate > 0.0f)
						for (float s : {-1.0f, 1.0f}) block(s * (half + 9.5f) * 0.5f, 0.0f, (half - 9.5f) * 0.5f, deep, 0.0f, gate, 1.0f);
					block(0.5f * (a + e), 0.0f, 0.5f * (e - a), deep, gate, std::max(tall, gate + storey), 1.0f);
				}
				if (alongY) {
					const float a = t.side[3] == kWall ? -half : (alongX ? deep : -deep), e = t.side[1] == kWall ? half : (alongX ? -deep : deep);
					if (gate > 0.0f)
						for (float s : {-1.0f, 1.0f}) block(0.0f, s * (half + 9.5f) * 0.5f, deep, (half - 9.5f) * 0.5f, 0.0f, gate, 1.0f);
					// Next to an arm along X only what sticks out is built.
					if (!alongX) block(0.0f, 0.5f * (a + e), deep, 0.5f * (e - a), gate, std::max(tall, gate + storey), 1.0f);
					else {
						if (t.side[1] == kWall) block(0.0f, 0.5f * (deep + half), deep, 0.5f * (half - deep), 0.0f, tall, 1.0f);
						if (t.side[3] == kWall) block(0.0f, -0.5f * (deep + half), deep, 0.5f * (half - deep), 0.0f, tall, 1.0f);
					}
				}
				if (r.chance(0.4f)) b.box(base + Vec3(0.0f, 0.0f, g + std::max(tall, gate + storey) + 1.2f), {deep * 0.35f, deep * 0.35f, 1.2f}, matteP(roof * 0.8f));
				break;
			}
			default: break;
			}
		}
	for (Piece& p : pieces)
		if (!p.chunk.mesh.empty()) chunks.push_back(std::move(p.chunk));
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

void Scenery::sortLots() const {
	const float size = 200.0f;
	lots = Lots();
	lots.known = boxes.size();
	float farX = -1e9f, farY = -1e9f;
	lots.x0 = lots.y0 = 1e9f;
	for (const BoxCollider& b : boxes) {
		lots.x0 = std::min(lots.x0, b.x - b.hx); lots.y0 = std::min(lots.y0, b.y - b.hy);
		farX = std::max(farX, b.x + b.hx); farY = std::max(farY, b.y + b.hy);
	}
	lots.nx = static_cast<int>((farX - lots.x0) / size) + 1;
	lots.ny = static_cast<int>((farY - lots.y0) / size) + 1;
	std::vector<std::vector<int>> cells(static_cast<size_t>(lots.nx * lots.ny));
	for (size_t k = 0; k < boxes.size(); ++k) {
		const BoxCollider& b = boxes[k];
		for (int j = static_cast<int>((b.y - b.hy - lots.y0) / size); j <= static_cast<int>((b.y + b.hy - lots.y0) / size); ++j)
			for (int i = static_cast<int>((b.x - b.hx - lots.x0) / size); i <= static_cast<int>((b.x + b.hx - lots.x0) / size); ++i) cells[static_cast<size_t>(j * lots.nx + i)].push_back(static_cast<int>(k));
	}
	for (const std::vector<int>& cell : cells) {
		lots.start.push_back(static_cast<int>(lots.item.size()));
		lots.item.insert(lots.item.end(), cell.begin(), cell.end());
	}
	lots.start.push_back(static_cast<int>(lots.item.size()));
}

float Scenery::obstacle(float x, float y) const {
	float h = terrain.surface(x, y);
	if (boxes.empty()) return h;
	if (lots.known != boxes.size()) sortLots();
	const float u = (x - lots.x0) / 200.0f, v = (y - lots.y0) / 200.0f;
	if (u < 0.0f || v < 0.0f || u >= static_cast<float>(lots.nx) || v >= static_cast<float>(lots.ny)) return h;
	const size_t cell = static_cast<size_t>(static_cast<int>(v) * lots.nx + static_cast<int>(u));
	for (int k = lots.start[cell]; k < lots.start[cell + 1]; ++k) {
		const BoxCollider& b = boxes[static_cast<size_t>(lots.item[static_cast<size_t>(k)])];
		if (std::fabs(x - b.x) < b.hx && std::fabs(y - b.y) < b.hy) h = std::max(h, b.top);
	}
	return h;
}

} // namespace sg
