// An air base: runway with its markings and lights, taxiways, a slabbed apron with parked aircraft, open
// hangars, hardened shelters, a control tower, fuel, vehicles and a fence. It needs level ground below it.
#include "SgScenery.h"

namespace sg {

using namespace palette;

namespace {
Paint dull(const Color& c, float rough = 0.85f, Detail d = Detail::None) { return Paint(c, 0.0f, rough, 0.0f, d); }
Paint glowing(const Color& c, float power) { return Paint(c, 0.0f, 0.5f, power); }

struct Yard {
	MeshBuilder& b;
	// A painted rectangle on the ground, seen from above.
	void flat(float x0, float y0, float x1, float y1, float z, const Paint& p) {
		b.quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, {0.0f, 0.0f, 1.0f}, p);
	}
	void rise(float x, float y, float z0, float hx, float hy, float h, const Paint& p) { b.box({x, y, z0 + h * 0.5f}, {hx, hy, h * 0.5f}, p); }

	// A digit of the runway number, drawn with bars; `up` is the way that is read as upwards along X.
	void digit(int n, float x, float y, float up, float z, const Paint& p) {
		static const int bars[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
		const float tall = 9.0f, half = 3.2f, thick = 0.9f;
		// top, upper right, lower right, bottom, lower left, upper left, middle; right as read is +Y when up is +X
		const float at[7][4] = {{tall, 0.0f, 0, 1}, {tall * 0.5f, half, 1, 0}, {-tall * 0.5f, half, 1, 0}, {-tall, 0.0f, 0, 1}, {-tall * 0.5f, -half, 1, 0}, {tall * 0.5f, -half, 1, 0}, {0.0f, 0.0f, 0, 1}};
		for (int k = 0; k < 7; ++k) {
			if (!(bars[n] >> k & 1)) continue;
			const float cx = x + up * at[k][0], cy = y + up * at[k][1], hx = at[k][2] > 0.5f ? tall * 0.5f + thick : thick, hy = at[k][3] > 0.5f ? half + thick : thick;
			flat(cx - hx, cy - hy, cx + hx, cy + hy, z, p);
		}
	}

	// A vault: an arched roof open at the front (towards -Y), with a wall at the back.
	void vault(float x, float y, float half, float deep, float high, float thick, const Paint& skin, const Paint& inside, float square) {
		const int n = 14;
		auto arc = [&](int k, float grow) {
			const float a = kPi * static_cast<float>(k) / static_cast<float>(n), c = std::cos(a), s = std::sin(a);
			return Vec2((half + grow) * std::copysign(std::pow(std::fabs(c), square), c), (high + grow) * std::pow(std::max(s, 0.0f), square));
		};
		for (int k = 0; k < n; ++k) {
			const Vec2 a = arc(k, thick), c = arc(k + 1, thick), ia = arc(k, 0.0f), ic = arc(k + 1, 0.0f);
			const Vec3 out(0.5f * (a.x + c.x) / half, 0.0f, 0.5f * (a.y + c.y) / high + 0.02f);
			const Color shade = skin.c * (k % 2 ? 1.0f : 0.93f); // sheets of the roof
			b.quad({x + a.x, y - deep, a.y}, {x + a.x, y + deep, a.y}, {x + c.x, y + deep, c.y}, {x + c.x, y - deep, c.y}, out, Paint(shade, skin.metal, skin.rough));
			b.quad({x + ia.x, y - deep, ia.y}, {x + ia.x, y + deep, ia.y}, {x + ic.x, y + deep, ic.y}, {x + ic.x, y - deep, ic.y}, out * -1.0f, inside);
			b.quad({x + a.x, y - deep, a.y}, {x + c.x, y - deep, c.y}, {x + ic.x, y - deep, ic.y}, {x + ia.x, y - deep, ia.y}, {0.0f, -1.0f, 0.0f}, dull(skin.c * 0.8f));
			b.tri({x + a.x, y + deep, a.y}, {x + c.x, y + deep, c.y}, {x, y + deep, 0.0f}, {0.0f, 1.0f, 0.0f}, skin);
			b.tri({x + ia.x, y + deep - 0.3f, ia.y}, {x + ic.x, y + deep - 0.3f, ic.y}, {x, y + deep - 0.3f, 0.0f}, {0.0f, -1.0f, 0.0f}, inside);
		}
	}

	void truck(float x, float y, bool along, const Color& c, bool tank) {
		const float len = tank ? 4.6f : 3.0f;
		auto part = [&](float u, float hu, float hv, float z, float h, const Paint& p) { along ? rise(x + u, y, z, hu, hv, h, p) : rise(x, y + u, z, hv, hu, h, p); };
		part(0.0f, len, 1.15f, 0.5f, 0.5f, dull(hexColor(0x26282B), 0.8f)); // frame
		part(len - 0.9f, 0.9f, 1.15f, 1.0f, 1.7f, dull(c, 0.5f));          // cab
		part(len - 0.35f, 0.4f, 1.0f, 1.9f, 0.6f, Paint(hexColor(0x11181C), 0.0f, 0.15f));
		if (tank) {
			const Vec3 a = along ? Vec3(x - len, y, 2.0f) : Vec3(x, y - len, 2.0f), e = along ? Vec3(x + len - 2.2f, y, 2.0f) : Vec3(x, y + len - 2.2f, 2.0f);
			b.tube(a, e, 1.15f, 1.15f, 10, dull(c * 1.1f, 0.45f));
		} else part(-0.9f, len - 1.0f, 1.1f, 1.0f, 1.3f, dull(c * 0.85f, 0.7f));
		for (float u : {-len * 0.7f, len * 0.7f})
			for (float v : {-1.05f, 1.05f}) {
				const Vec3 w = along ? Vec3(x + u, y + v, 0.55f) : Vec3(x + v, y + u, 0.55f), t = along ? Vec3(0.0f, 0.16f, 0.0f) : Vec3(0.16f, 0.0f, 0.0f);
				b.tube(w - t, w + t, 0.55f, 0.55f, 8, dull(hexColor(0x141414), 0.9f));
			}
	}
};

// An aircraft on its wheels, as one plain mesh. Returns it with the ground at height 0.
void parked(MeshData& out, ModelId id, const Vec3& at, float yaw) {
	const ModelInfo& info = modelInfo(id);
	Pose pose;
	pose.gear = 1.0f;
	const Quat turn = yawRotation(yaw);
	const Vec3 base = at - Vec3(0.0f, 0.0f, info.ground);
	const size_t first = out.verts.size();
	out.append(modelMesh(info.distant), base, turn, 1.0f);
	for (const ModelPart& p : info.parts) {
		if (p.drive != Drive::Leg) continue;
		Vec3 pos, scale(1.0f, 1.0f, 1.0f);
		Quat rot;
		if (pose.place(p, pos, rot, scale)) out.append(modelMesh(p.model), base + turn.rotate(pos), turn * rot, scale.x);
	}
	for (size_t k = first; k < out.verts.size(); ++k) { // canopies are covered, and displays are off
		MeshVertex& v = out.verts[k];
		const Detail d = static_cast<Detail>(static_cast<int>(v.detail + 0.5f));
		if (d == Detail::Glass || d == Detail::Hole || d == Detail::Screen) {
			v.c = hexColor(0x14191C);
			v.detail = 0.0f;
			v.metal = 0.0f;
			v.rough = 0.12f;
		}
		v.emissive = 0.0f;
	}
}
} // namespace

void Scenery::airbase(const Vec2& ctr, bool north, float len, const std::vector<ModelId>& fleet, uint32_t seed) {
	const float g = terrain.height(ctr.x, ctr.y), H = len * 0.5f, W = 24.0f;
	const bool large = len > 1500.0f;
	const float yaw = north ? kPi * 0.5f : 0.0f;
	const Quat turn = yawRotation(yaw);
	Rng r(seed);
	yards.push_back({ctr.x, ctr.y, north ? 700.0f : H + 160.0f, north ? H + 160.0f : 700.0f, g});
	AirField field;
	field.at = ctr;
	field.north = north;
	field.large = large;
	field.level = g;
	field.half = H;
	field.reach = large ? 520.0f : 170.0f;
	field.back = large ? 380.0f : 253.4f;
	field.links = large ? 5 : 3;
	fields.push_back(field);
	auto solid = [&](float x, float y, float hx, float hy, float top) {
		const Vec3 p = turn.rotate({x, y, 0.0f});
		boxes.push_back({ctr.x + p.x, ctr.y + p.y, north ? hy : hx, north ? hx : hy, g + top});
	};
	auto fresh = [&]() -> MeshData& { return chunk({ctr.x, ctr.y, g}).mesh; };

	const Color tar = hexColor(0x37393D), slabs = hexColor(0x8A8780), white = hexColor(0xD9D8D2), yellow = hexColor(0xC79A24);
	const float zRoad = 0.45f, zRun = 0.60f, zPaint = 0.85f;

	{ // Paving and its paint
		MeshBuilder b(fresh());
		b.place({}, turn);
		Yard y{b};
		for (float x = -H; x < H - 1.0f; x += 60.0f) { // laid in lengths, each a little different; rubber where wheels touch down
			const float x1 = std::min(x + 60.0f, H), away = H - std::fabs(x + 30.0f), worn = smoothstep(560.0f, 380.0f, away) * smoothstep(120.0f, 260.0f, away);
			const Color c = tar * r.range(0.90f, 1.08f);
			y.flat(x, -W - 7.0f, x1, -W, zRoad, dull(c * 0.72f, 0.95f));
			y.flat(x, W, x1, W + 7.0f, zRoad, dull(c * 0.72f, 0.95f));
			for (int k = 0; k < 6; ++k) {
				const float y0 = -W + 8.0f * static_cast<float>(k);
				y.flat(x, y0, x1, y0 + 8.0f, zRun, dull(c * (1.0f - (k == 1 || k == 4 ? 0.42f : (k == 2 || k == 3 ? 0.25f : 0.0f)) * worn), 0.80f));
			}
		}
		for (float s : {-1.0f, 1.0f}) {
			y.flat(-H, s * (W - 1.4f) - 0.45f, H, s * (W - 1.4f) + 0.45f, zPaint, dull(white, 0.7f)); // edge lines
			for (int k = 0; k < 12; ++k) { // the piano keys of the threshold
				const float y0 = (static_cast<float>(k) - 5.5f) * 3.5f + (k < 6 ? -1.0f : 1.0f), x0 = s * (H - 8.0f), x1 = s * (H - 40.0f);
				y.flat(std::min(x0, x1), y0 - 0.9f, std::max(x0, x1), y0 + 0.9f, zPaint, dull(white, 0.7f));
			}
			// The heading in tens of degrees, read by whoever lands towards it.
			const int number = north ? (s < 0.0f ? 18 : 36) : (s < 0.0f ? 9 : 27);
			y.digit(number / 10, s * (H - 62.0f), s * 5.4f, -s, zPaint, dull(white, 0.7f));
			y.digit(number % 10, s * (H - 62.0f), -s * 5.4f, -s, zPaint, dull(white, 0.7f));
			for (float side : {-1.0f, 1.0f}) { // where to touch down
				const float cx = s * (H - 330.0f);
				if (large) y.flat(cx - 24.0f, side * 9.0f - 3.0f, cx + 24.0f, side * 9.0f + 3.0f, zPaint, dull(white, 0.7f));
				for (int k = 0; k < 3; ++k) {
					const float bx = s * (H - 170.0f - (k == 2 ? 300.0f : 0.0f)), by = side * (7.0f + 3.0f * static_cast<float>(k % 2));
					if (large) y.flat(bx - 11.0f, by - 0.9f, bx + 11.0f, by + 0.9f, zPaint, dull(white, 0.7f));
				}
			}
		}
		for (float x = -H + 100.0f; x < H - 100.0f; x += 60.0f) y.flat(x, -0.5f, x + 32.0f, 0.5f, zPaint, dull(white, 0.7f));

		// Taxiways: one beside the runway, and links to it.
		const float ty = 130.0f, tw = 10.0f, reach = large ? 520.0f : 170.0f;
		const Paint road = dull(tar * 1.12f, 0.88f), line = dull(yellow, 0.7f);
		y.flat(-H + 6.0f, ty - tw, H - 6.0f, ty + tw, zRoad, road);
		y.flat(-H + 6.0f, ty - 0.25f, H - 6.0f, ty + 0.25f, zPaint, line);
		const int links = large ? 5 : 3;
		for (int k = 0; k < links; ++k) {
			const float x = lerpf(-H + 18.0f, H - 18.0f, static_cast<float>(k) / static_cast<float>(links - 1));
			y.flat(x - 12.0f, W, x + 12.0f, ty - tw, zRoad + 0.05f, road);
			y.flat(x - 0.25f, W, x + 0.25f, ty, zPaint, line);
			for (float off : {0.0f, 1.2f}) y.flat(x - 12.0f, W + 34.0f + off, x + 12.0f, W + 34.5f + off, zPaint, line); // hold here
		}
		const int nx = large ? 26 : 9, ny = large ? 6 : 3;
		const float cell = 2.0f * reach / static_cast<float>(nx), ay = ty + tw;
		for (int j = 0; j < ny; ++j)
			for (int i = 0; i < nx; ++i) {
				const float x0 = -reach + cell * static_cast<float>(i), y0 = ay + cell * static_cast<float>(j);
				y.flat(x0, y0, x0 + cell, y0 + cell, zRoad, dull(slabs * 0.45f, 0.95f)); // joints
				y.flat(x0 + 0.35f, y0 + 0.35f, x0 + cell - 0.35f, y0 + cell - 0.35f, zRoad + 0.2f, dull(slabs * r.range(0.78f, 1.02f), 0.85f));
			}
		const float back = ay + cell * static_cast<float>(ny);
		y.flat(-reach, back - 46.0f, reach, back - 45.4f, zPaint + 0.05f, line);
		// A road around it all.
		const float far = large ? 640.0f : 330.0f, x0 = -H - 60.0f, x1 = H + 60.0f, south = -110.0f;
		const Paint lane = dull(hexColor(0x5B564E), 0.95f);
		y.flat(x0, south, x1, south + 7.0f, zRoad, lane);
		y.flat(x0, far, x1, far + 7.0f, zRoad, lane);
		y.flat(x0, south, x0 + 7.0f, far, zRoad, lane);
		y.flat(x1 - 7.0f, south, x1, far, zRoad, lane);
		y.flat(-6.0f, back, 6.0f, far, zRoad, lane);

		// Lamps along the edges: white, blue beside the taxiway, green and red at the ends, bars before the threshold.
		auto bulb = [&](float x, float yy, const Color& c, float power) { b.boxTapered({x, yy, zRun + 0.35f}, {0.45f, 0.45f, 0.35f}, 0.6f, 0.6f, glowing(c, power), glowing(c, power)); };
		for (float x = -H; x <= H; x += 60.0f)
			for (float s : {-1.0f, 1.0f}) {
				bulb(x, s * (W + 1.6f), hexColor(0xFFF1CF), 5.0f);
				bulb(x, ty + s * (tw + 1.2f), hexColor(0x3C6CFF), 5.0f);
			}
		for (float s : {-1.0f, 1.0f}) {
			for (int k = -6; k <= 6; ++k) bulb(s * (H + 2.0f), static_cast<float>(k) * 3.6f, k % 2 ? hexColor(0x35E07A) : hexColor(0xFF3B2A), 5.0f);
			for (int j = 1; j <= 4; ++j)
				for (int k = -2; k <= 2; ++k) bulb(s * (H + 28.0f * static_cast<float>(j)), static_cast<float>(k) * (j == 4 ? 5.0f : 2.0f), hexColor(0xFFF1CF), 6.0f);
			for (int k = 0; k < 4; ++k) bulb(s * (H - 330.0f), s * (W + 14.0f + 5.0f * static_cast<float>(k)), k < 2 ? hexColor(0xFFF6E8) : hexColor(0xFF3B2A), 7.0f); // the right glide path
		}
	}

	const float ay = 140.0f, back = ay + (large ? 240.0f : 113.4f), reach = large ? 520.0f : 170.0f;
	{ // Buildings
		MeshBuilder b(fresh());
		b.place({}, turn);
		Yard y{b};
		const Paint sheet(hexColor(0x8E9793), 0.35f, 0.55f), dim = dull(hexColor(0x3A3D3E), 0.9f), wall = dull(hexColor(0xB4AC9C), 0.8f), walls = dull(hexColor(0xB4AC9C), 0.75f, Detail::Windows), roofing = dull(hexColor(0x5A5C5E), 0.9f), steel(hexColor(0x6E7377), 0.6f, 0.5f);
		const int sheds = large ? 5 : 2;
		for (int k = 0; k < sheds; ++k) {
			const float x = (static_cast<float>(k) - 0.5f * static_cast<float>(sheds - 1)) * (large ? 128.0f : 110.0f) - (large ? 60.0f : 0.0f), cy = back + 42.0f;
			y.vault(x, cy, 44.0f, 36.0f, 21.0f, 1.2f, sheet, dim, 0.72f);
			y.flat(x - 44.0f, cy - 36.0f, x + 44.0f, cy + 35.0f, 0.5f, dull(slabs * 0.8f, 0.5f));
			for (float s : {-1.0f, 1.0f}) // sliding doors, pushed aside
				for (int d = 0; d < 3; ++d) y.rise(x + s * (47.0f + 1.0f * static_cast<float>(d) - 11.0f), cy - 37.5f - 0.8f * static_cast<float>(d), 0.0f, 7.0f, 0.3f, 13.0f, Paint(hexColor(0x77817E) * (1.0f - 0.08f * static_cast<float>(d)), 0.3f, 0.6f));
			for (int j = 0; j < 4; ++j) { // light inside, ribs of the roof
				const float yy = cy - 26.0f + 17.0f * static_cast<float>(j);
				for (float s : {-20.0f, 0.0f, 20.0f}) b.box({x + s, yy, 17.0f}, {3.0f, 0.4f, 0.2f}, glowing(hexColor(0xFFF1CF), 2.2f));
				b.box({x, yy + 5.0f, 18.4f}, {38.0f, 0.3f, 0.4f}, steel);
			}
			for (float s : {-14.0f, 14.0f}) b.tube({x + s, cy, 21.0f}, {x + s, cy, 24.5f}, 1.1f, 1.1f, 8, steel); // vents
			y.rise(x + 50.0f, cy + 8.0f, 0.0f, 5.0f, 22.0f, 6.0f, walls);
			solid(x, cy, 45.0f, 36.0f, 22.0f);
		}
		if (large)
			for (int k = 0; k < 8; ++k) { // hardened shelters, buried under earth, each with its own way out
				const float x = reach + 70.0f + 78.0f * static_cast<float>(k % 6 > 5 ? 0 : k), cy = 214.0f;
				if (x > H - 40.0f) break;
				y.vault(x, cy, 12.0f, 19.0f, 8.0f, 2.6f, dull(hexColor(0x767460), 0.95f), dim, 0.85f);
				y.flat(x - 9.0f, ay, x + 9.0f, cy + 18.0f, 0.55f, dull(slabs * 0.85f, 0.85f));
				y.rise(x, cy + 24.0f, 0.0f, 5.0f, 4.0f, 5.0f, dull(concrete * 0.8f));
				solid(x, cy, 14.0f, 19.0f, 10.0f);
			}
		{ // the control tower
			const float x = -reach - 90.0f, cy = ay + 70.0f, top = large ? 38.0f : 22.0f;
			b.boxTapered({x, cy, top * 0.5f}, {5.2f, 5.2f, top * 0.5f}, 0.82f, 0.82f, wall, wall);
			for (float z = 6.0f; z < top - 4.0f; z += 5.5f) {
				const float out = 5.2f * (1.0f - 0.18f * z / top);
				for (float e : {-1.0f, 1.0f}) {
					b.box({x, cy + e * out, z}, {1.4f, 0.15f, 1.0f}, Paint(hexColor(0x10181C), 0.0f, 0.12f));
					b.box({x + e * out, cy, z}, {0.15f, 1.4f, 1.0f}, Paint(hexColor(0x10181C), 0.0f, 0.12f));
				}
			}
			std::vector<Vec2> ring;
			for (int k = 0; k < 8; ++k) ring.push_back(dirFromAngle(kTau * (static_cast<float>(k) + 0.5f) / 8.0f) * 7.4f);
			b.place(turn.rotate({x, cy, 0.0f}), turn);
			b.prism(ring, top, top + 1.6f, 1.0f, wall, wall);
			b.prism(ring, top + 1.6f, top + 5.6f, 1.16f, Paint(hexColor(0x15323A), 0.0f, 0.08f, 0.10f), roofing); // slanted glass
			for (Vec2& q : ring) q = q * 1.24f;
			b.prism(ring, top + 5.6f, top + 6.5f, 0.96f, wall, roofing);
			b.ring({0.0f, 0.0f, top + 2.6f}, {0.0f, 0.0f, 1.0f}, 9.4f, 0.10f, 16, 4, steel); // handrail
			b.tube({0.0f, 0.0f, top + 6.5f}, {0.0f, 0.0f, top + 15.0f}, 0.25f, 0.10f, 6, steel);
			b.box({0.0f, 0.0f, top + 15.2f}, {0.5f, 0.5f, 0.5f}, glowing(vermilion, 6.0f));
			for (float s : {-3.0f, 3.5f}) b.tube({s, 1.5f, top + 6.5f}, {s, 1.5f, top + 11.0f}, 0.08f, 0.05f, 4, steel);
			b.ellipsoid({3.0f, -2.5f, top + 7.8f}, {1.5f, 1.5f, 1.5f}, 8, [&](const Vec3&, const Vec3&) { return dull(ivory, 0.5f); });
			b.place({}, turn);
			y.rise(x + 26.0f, cy + 14.0f, 0.0f, 20.0f, 9.0f, 8.2f, walls); // operations
			y.rise(x + 26.0f, cy + 14.0f, 8.2f, 20.6f, 9.6f, 0.6f, roofing);
			for (int k = 0; k < 4; ++k) y.rise(x + 14.0f + 7.0f * static_cast<float>(k), cy + 12.0f, 8.8f, 1.6f, 1.2f, 1.3f, steel);
			solid(x, cy, 9.0f, 9.0f, top + 7.0f);
			solid(x + 26.0f, cy + 14.0f, 20.0f, 9.0f, 9.0f);
		}
		if (large) {
			for (int k = 0; k < 7; ++k) { // barracks and stores
				const float x = -reach + 40.0f + 118.0f * static_cast<float>(k), cy = 545.0f;
				const float h = 3.8f * static_cast<float>(r.irange(1, 3)) + 0.6f;
				y.rise(x, cy, -1.0f, 40.0f, 8.5f, h + 1.0f, walls);
				b.boxTapered({x, cy, h + 1.6f}, {41.0f, 9.4f, 1.6f}, 0.97f, 0.12f, dull(hexColor(0x7A5444), 0.9f), dull(hexColor(0x7A5444), 0.9f));
				solid(x, cy, 40.0f, 8.5f, h + 3.0f);
			}
			for (int k = 0; k < 6; ++k) { // fuel, inside a wall that would hold a leak
				const float x = reach + 120.0f + 42.0f * static_cast<float>(k % 3), cy = 430.0f + 44.0f * static_cast<float>(k / 3);
				b.tube({x, cy, 0.0f}, {x, cy, 11.0f}, 14.0f, 14.0f, 24, dull(hexColor(0xD5D3C8), 0.5f));
				b.tube({x, cy, 11.0f}, {x, cy, 12.8f}, 14.0f, 1.0f, 24, dull(hexColor(0xC2C0B5), 0.6f), false, true);
				b.ring({x, cy, 11.4f}, {0.0f, 0.0f, 1.0f}, 13.9f, 0.10f, 20, 4, steel);
				b.box({x + 14.2f, cy, 5.5f}, {0.4f, 0.8f, 5.5f}, steel);
				solid(x, cy, 12.0f, 12.0f, 12.5f);
			}
			for (float s : {-1.0f, 1.0f}) {
				y.rise(reach + 162.0f, 452.0f + s * 46.0f, 0.0f, 64.0f, 0.5f, 1.8f, dull(concrete));
				y.rise(reach + 162.0f + s * 64.0f, 452.0f, 0.0f, 0.5f, 46.0f, 1.8f, dull(concrete));
			}
			// A radar under its dome.
			const float x = -reach - 260.0f, cy = 440.0f;
			b.tube({x, cy, 0.0f}, {x, cy, 14.0f}, 5.0f, 4.2f, 8, wall);
			b.ellipsoid({x, cy, 20.0f}, {8.5f, 8.5f, 8.5f}, 14, [&](const Vec3& p, const Vec3&) { return dull(ivory * (static_cast<int>(std::floor(p.z * 0.4f)) % 2 ? 0.96f : 1.0f), 0.55f); });
			solid(x, cy, 8.0f, 8.0f, 28.0f);
		}
		for (float x = -reach; x <= reach + 1.0f; x += reach * 0.4f) { // floodlights behind the apron
			b.tube({x, back - 3.0f, 0.0f}, {x, back - 3.0f, 22.0f}, 0.35f, 0.2f, 6, steel);
			b.box({x, back - 3.4f, 22.3f}, {2.6f, 0.5f, 0.8f}, steel);
			for (int k = -1; k <= 1; ++k) b.box({x + 1.6f * static_cast<float>(k), back - 4.0f, 22.2f}, {0.6f, 0.15f, 0.5f}, glowing(hexColor(0xFFF1CF), 6.0f));
		}
		// The windsock, and the fence.
		b.tube({-H + 260.0f, -60.0f, 0.0f}, {-H + 260.0f, -60.0f, 8.0f}, 0.15f, 0.1f, 6, steel);
		for (int k = 0; k < 5; ++k) b.tube({-H + 260.0f + 1.0f * static_cast<float>(k), -60.0f, 7.7f - 0.10f * static_cast<float>(k)}, {-H + 261.0f + 1.0f * static_cast<float>(k), -60.0f, 7.6f - 0.10f * static_cast<float>(k)}, 0.75f - 0.09f * static_cast<float>(k), 0.66f - 0.09f * static_cast<float>(k), 8, dull(k % 2 ? ivory : hexColor(0xE0561F), 0.8f), false, false);
		const float x0 = -H - 72.0f, x1 = H + 72.0f, y0 = -122.0f, y1 = large ? 654.0f : 344.0f;
		for (float x = x0; x <= x1; x += 24.0f)
			for (float yy : {y0, y1}) y.rise(x, yy, -1.0f, 0.10f, 0.10f, 3.8f, steel);
		for (float yy = y0; yy <= y1; yy += 24.0f)
			for (float x : {x0, x1}) y.rise(x, yy, -1.0f, 0.10f, 0.10f, 3.8f, steel);
		for (float z : {0.9f, 1.8f, 2.7f}) {
			for (float yy : {y0, y1}) b.box({0.5f * (x0 + x1), yy, z}, {0.5f * (x1 - x0), 0.04f, 0.05f}, steel);
			for (float x : {x0, x1}) b.box({x, 0.5f * (y0 + y1), z}, {0.04f, 0.5f * (y1 - y0), 0.05f}, steel);
		}
	}

	if (!fleet.empty()) { // What stands on the apron, and what serves it
		MeshData& m = fresh();
		MeshBuilder b(m);
		b.place({}, turn);
		Yard y{b};
		const int rows = large ? 2 : 1, each = large ? 6 : 3;
		for (int j = 0; j < rows; ++j) {
			const ModelId id = fleet[static_cast<size_t>(j) % fleet.size()];
			const float wide = std::max(modelInfo(id).radius, 8.0f), step = std::max(2.6f * wide, 30.0f);
			for (int i = 0; i < each; ++i) {
				const float x = (static_cast<float>(i) - 0.5f * static_cast<float>(each - 1)) * step + (j ? 40.0f : -60.0f), yy = ay + (large ? 70.0f + 95.0f * static_cast<float>(j) : 50.0f);
				if (large && r.chance(0.15f)) continue; // one is out flying
				parked(m, id, turn.rotate({x, yy, zRoad + 0.2f}), yaw - kPi * 0.5f);
				solid(x, yy, wide * 0.7f, wide * 0.9f, 5.0f);
				y.flat(x - 0.2f, yy - wide - 14.0f, x + 0.2f, yy + wide, zPaint + 0.05f, dull(yellow, 0.7f));
				if (r.chance(0.6f)) y.truck(x + wide * 0.75f + 3.0f, yy + r.range(-4.0f, 4.0f), r.chance(0.3f), r.chance(0.5f) ? hexColor(0x5E6B4A) : hexColor(0xB08A2E), r.chance(0.45f));
			}
		}
		for (int k = 0; k < (large ? 12 : 3); ++k) y.truck(r.range(-reach, reach) * 0.95f, back - r.range(8.0f, 16.0f), true, k % 3 ? hexColor(0x5E6B4A) : hexColor(0x9A9C97), k % 4 == 0);
	}
}

} // namespace sg
