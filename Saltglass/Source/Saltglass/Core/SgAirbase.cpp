// An air base: runway with its markings and lights, taxiways, a slabbed apron with parked aircraft, open
// hangars, hardened shelters, a control tower, fuel, vehicles and a fence. It needs level ground below it.
#include "SgAirbaseKit.h"

namespace sg {

using namespace palette;

namespace {
Paint dull(const Color& c, float rough = 0.85f, Detail d = Detail::None) { return Paint(c, 0.0f, rough, 0.0f, d); }
Paint glowing(const Color& c, float power) { return Paint(c, 0.0f, 0.5f, power); }

constexpr float kLift = 0.03f;

struct Yard {
	MeshBuilder& b;
	MeshBuilder* ink = nullptr;
	const AirField* field = nullptr;
	// Paint: just above whatever paving lies there.
	void line(float x0, float y0, float x1, float y1, const Paint& p) {
		float z = 0.0f;
		for (int k = 0; k < 9; ++k) z = std::max(z, field->deck(lerpf(x0, x1, 0.02f + 0.48f * static_cast<float>(k % 3)), lerpf(y0, y1, 0.02f + 0.48f * static_cast<float>(k / 3))));
		z += kLift;
		ink->quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, {0.0f, 0.0f, 1.0f}, p);
	}
	// A painted rectangle on the ground, seen from above.
	void flat(float x0, float y0, float x1, float y1, float z, const Paint& p) {
		b.quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, {0.0f, 0.0f, 1.0f}, p);
	}
	void rise(float x, float y, float z0, float hx, float hy, float h, const Paint& p) { b.box({x, y, z0 + h * 0.5f}, {hx, hy, h * 0.5f}, p); }

	// A digit of the runway number, drawn with bars; `up` is the way that is read as upwards along X.
	void digit(int n, float x, float y, float up, const Paint& p) {
		static const int bars[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
		const float tall = 9.0f, half = 3.2f, thick = 0.9f;
		// top, upper right, lower right, bottom, lower left, upper left, middle; right as read is +Y when up is +X
		const float at[7][4] = {{tall, 0.0f, 0, 1}, {tall * 0.5f, half, 1, 0}, {-tall * 0.5f, half, 1, 0}, {-tall, 0.0f, 0, 1}, {-tall * 0.5f, -half, 1, 0}, {tall * 0.5f, -half, 1, 0}, {0.0f, 0.0f, 0, 1}};
		for (int k = 0; k < 7; ++k) {
			if (!(bars[n] >> k & 1)) continue;
			const float cx = x + up * at[k][0], cy = y + up * at[k][1], hx = at[k][2] > 0.5f ? tall * 0.5f + thick : thick, hy = at[k][3] > 0.5f ? half + thick : thick;
			line(cx - hx, cy - hy, cx + hx, cy + hy, p);
		}
	}

	// A vault: an arched roof open at the front (towards -Y), with a wall at the back.
	void vault(float x, float y, float half, float deep, float high, float thick, const Paint& skin, const Paint& inside, float square) {
		const int n = 26;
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
};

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
	field.fleet = fleet;
	auto solid = [&](float x, float y, float hx, float hy, float top) {
		const Vec3 p = turn.rotate({x, y, 0.0f});
		boxes.push_back({ctr.x + p.x, ctr.y + p.y, north ? hy : hx, north ? hx : hy, g + top});
	};
	AirbaseKit kit(turn, {ctr.x, ctr.y, g}, seed + 77U);
	auto fresh = [&]() -> MeshData& { return chunk({ctr.x, ctr.y, g}).mesh; };

	MeshData painted; // everything that is painted on the paving
	MeshBuilder ink(painted);
	ink.place({}, turn);

	const Color tar = hexColor(0x37393D), slabs = hexColor(0x8A8780), white = hexColor(0xD9D8D2), yellow = hexColor(0xC79A24);
	const float zRoad = 0.45f, zRun = 0.60f;

	{ // Paving and its paint
		MeshBuilder b(fresh());
		chunks.back().lies = StaticChunk::Lies::Flat;
		b.place({}, turn);
		Yard y{b, &ink, &field};
		for (float x = -H; x < H - 1.0f; x += 60.0f) { // laid in lengths, each a little different; rubber where wheels touch down
			const float x1 = std::min(x + 60.0f, H), away = H - std::fabs(x + 30.0f), worn = smoothstep(560.0f, 380.0f, away) * smoothstep(120.0f, 260.0f, away);
			const Color c = tar * r.range(0.90f, 1.08f);
			y.flat(x, -W - 7.0f, x1, -W, zRoad, dull(c * 0.72f, 0.95f, Detail::Tarmac));
			y.flat(x, W, x1, W + 7.0f, zRoad, dull(c * 0.72f, 0.95f, Detail::Tarmac));
			for (int k = 0; k < 6; ++k) {
				const float y0 = -W + 8.0f * static_cast<float>(k);
				y.flat(x, y0, x1, y0 + 8.0f, zRun, dull(c * (1.0f - (k == 1 || k == 4 ? 0.42f : (k == 2 || k == 3 ? 0.25f : 0.0f)) * worn), 0.80f, Detail::Tarmac));
			}
		}
		for (float s : {-1.0f, 1.0f}) {
			y.line(-H, s * (W - 1.4f) - 0.45f, H, s * (W - 1.4f) + 0.45f, dull(white, 0.7f, Detail::Tarmac)); // edge lines
			for (int k = 0; k < 12; ++k) { // the piano keys of the threshold
				const float y0 = (static_cast<float>(k) - 5.5f) * 3.5f + (k < 6 ? -1.0f : 1.0f), x0 = s * (H - 8.0f), x1 = s * (H - 40.0f);
				y.line(std::min(x0, x1), y0 - 0.9f, std::max(x0, x1), y0 + 0.9f, dull(white, 0.7f, Detail::Tarmac));
			}
			// The heading in tens of degrees, read by whoever lands towards it.
			const int number = north ? (s < 0.0f ? 18 : 36) : (s < 0.0f ? 9 : 27);
			y.digit(number / 10, s * (H - 62.0f), s * 5.4f, -s, dull(white, 0.7f, Detail::Tarmac));
			y.digit(number % 10, s * (H - 62.0f), -s * 5.4f, -s, dull(white, 0.7f, Detail::Tarmac));
			for (float side : {-1.0f, 1.0f}) { // where to touch down
				const float cx = s * (H - 330.0f);
				if (large) y.line(cx - 24.0f, side * 9.0f - 3.0f, cx + 24.0f, side * 9.0f + 3.0f, dull(white, 0.7f, Detail::Tarmac));
				for (int k = 0; k < 3; ++k) {
					const float bx = s * (H - 170.0f - (k == 2 ? 300.0f : 0.0f)), by = side * (7.0f + 3.0f * static_cast<float>(k % 2));
					if (large) y.line(bx - 11.0f, by - 0.9f, bx + 11.0f, by + 0.9f, dull(white, 0.7f, Detail::Tarmac));
				}
			}
		}
		for (float x = -H + 100.0f; x < H - 100.0f; x += 60.0f) y.line(x, -0.5f, x + 32.0f, 0.5f, dull(white, 0.7f, Detail::Tarmac));

		// Taxiways: one beside the runway, and links to it.
		const float ty = 130.0f, tw = 10.0f, reach = large ? 520.0f : 170.0f;
		const Paint road = dull(tar * 1.12f, 0.88f, Detail::Tarmac), line = dull(yellow, 0.7f, Detail::Tarmac);
		y.flat(-H + 6.0f, ty - tw, H - 6.0f, ty + tw, zRoad, road);
		y.line(-H + 6.0f, ty - 0.25f, H - 6.0f, ty + 0.25f, line);
		const int links = large ? 5 : 3;
		for (int k = 0; k < links; ++k) {
			const float x = lerpf(-H + 18.0f, H - 18.0f, static_cast<float>(k) / static_cast<float>(links - 1));
			y.flat(x - 12.0f, W, x + 12.0f, ty - tw, zRoad + 0.05f, road);
			y.line(x - 0.25f, W, x + 0.25f, ty, line);
			for (float off : {0.0f, 1.2f}) y.line(x - 12.0f, W + 34.0f + off, x + 12.0f, W + 34.5f + off, line); // hold here
		}
		const int nx = large ? 26 : 9, ny = large ? 6 : 3;
		const float cell = 2.0f * reach / static_cast<float>(nx), ay = ty + tw;
		for (int j = 0; j < ny; ++j)
			for (int i = 0; i < nx; ++i) {
				const float x0 = -reach + cell * static_cast<float>(i), y0 = ay + cell * static_cast<float>(j);
				y.flat(x0, y0, x0 + cell, y0 + cell, zRoad, dull(slabs * 0.45f, 0.95f)); // joints
				y.flat(x0 + 0.35f, y0 + 0.35f, x0 + cell - 0.35f, y0 + cell - 0.35f, zRoad + 0.2f, dull(slabs * r.range(0.78f, 1.02f), 0.85f, Detail::Tarmac));
			}
		const float back = ay + cell * static_cast<float>(ny);
		y.line(-reach, back - 46.0f, reach, back - 45.4f, line);
		// Hard ground beyond the ends, not meant for rolling: yellow arrow heads.
		for (float s : {-1.0f, 1.0f}) {
			y.flat(std::min(s * H, s * (H + 50.0f)), -W, std::max(s * H, s * (H + 50.0f)), W, zRoad, dull(tar * 0.8f, 0.92f, Detail::Tarmac));
			for (int k = 0; k < 3; ++k)
				for (float side : {-1.0f, 1.0f}) {
					const float x = H + 6.0f + 14.0f * static_cast<float>(k);
					ink.quad({s * x, 0.0f, zRoad + kLift}, {s * (x + 2.2f), 0.0f, zRoad + kLift}, {s * (x + 17.0f), side * (W - 3.0f), zRoad + kLift}, {s * (x + 14.8f), side * (W - 3.0f), zRoad + kLift}, {0.0f, 0.0f, 1.0f}, line);
				}
			// The wire for aircraft without brakes, with its winches.
			const float cx = s * (H - 420.0f);
			b.tube({cx, -W - 10.0f, zRun + 0.10f}, {cx, W + 10.0f, zRun + 0.10f}, 0.035f, 0.035f, 6, Paint(hexColor(0x2C2A28), 0.6f, 0.5f));
			for (int k = -5; k <= 5; ++k) b.tube({cx, 4.0f * static_cast<float>(k) - 0.12f, zRun + 0.10f}, {cx, 4.0f * static_cast<float>(k) + 0.12f, zRun + 0.10f}, 0.11f, 0.11f, 10, dull(hexColor(0x151515)));
			kit.cableHouse({cx, W + 13.0f, 0.0f}, 0.0f);
			kit.cableHouse({cx, -W - 13.0f, 0.0f}, kPi);
			kit.aerials({s * (H + 65.0f), 0.0f, 0.0f}, s > 0.0f ? 0.0f : kPi);
			kit.blastWall({s * (H + 1.0f), ty, zRoad}, s > 0.0f ? 0.0f : kPi, 10.0f);
		}
		const Color black_ = hexColor(0x101010), signRed = hexColor(0xA81D14), signYellow = hexColor(0xE0AE20);
		for (float x = -H + 300.0f; x < H - 100.0f; x += 300.0f) // how much runway is left, in thousands of feet
			for (float s : {-1.0f, 1.0f}) {
				const int ahead = static_cast<int>((H - s * x) / 304.8f);
				if (ahead > 0) kit.sign({x, s * (W + 13.0f), 0.0f}, s > 0.0f ? 0.0f : kPi, std::to_string(ahead), black_, white);
			}
		for (int k = 0; k < links; ++k) {
			const float x = lerpf(-H + 18.0f, H - 18.0f, static_cast<float>(k) / static_cast<float>(links - 1));
			for (float s : {-1.0f, 1.0f}) kit.sign({x + s * 14.5f, W + 36.0f, 0.0f}, -kPi * 0.5f, north ? "18-36" : "09-27", signRed, white);
			const std::string name(1, static_cast<char>('A' + k));
			kit.sign({x + 15.0f, ty - tw - 4.0f, 0.0f}, 0.0f, name + ">", signYellow, black_);
			kit.sign({x - 15.0f, ty - tw - 4.0f, 0.0f}, kPi, "<" + name, signYellow, black_);
			for (int j = 0; j < 7; ++j) y.line(x - 11.0f + 3.4f * static_cast<float>(j), W + 32.0f, x - 9.4f + 3.4f * static_cast<float>(j), W + 32.4f, line);
		}

		// A road around it all.
		const float far = large ? 640.0f : 330.0f, x0 = -H - 60.0f, x1 = H + 60.0f, south = -110.0f;
		const Paint lane = dull(hexColor(0x5B564E), 0.95f, Detail::Tarmac);
		y.flat(x0, south, x1, south + 7.0f, zRoad, lane);
		y.flat(x0, far, x1, far + 7.0f, zRoad, lane);
		y.flat(x0, south, x0 + 7.0f, far, zRoad, lane);
		y.flat(x1 - 7.0f, south, x1, far, zRoad, lane);
		y.flat(-6.0f, back, 6.0f, far, zRoad, lane);

		// Lamps along the edges: white, blue beside the taxiway, green and red at the ends, bars before the threshold.
		auto bulb = [&](float x, float yy, const Color& c, float power) { b.boxTapered({x, yy, zRun + 0.42f}, {0.20f, 0.20f, 0.16f}, 0.6f, 0.6f, glowing(c, power * 2.2f), glowing(c, power * 2.2f)); kit.lamp({x, yy, zRun - 0.05f}, c, power); };
		for (float x = -H; x <= H; x += 60.0f)
			for (float s : {-1.0f, 1.0f}) {
				bulb(x, s * (W + 1.6f), hexColor(0xFFF1CF), 5.0f);
				bulb(x, ty + s * (tw + 1.2f), hexColor(0x3C6CFF), 5.0f);
			}
		for (float s : {-1.0f, 1.0f}) {
			for (int k = -6; k <= 6; ++k) bulb(s * (H + 2.0f), static_cast<float>(k) * 3.6f, k % 2 ? hexColor(0x35E07A) : hexColor(0xFF3B2A), 5.0f);
			for (int j = 1; j <= 4; ++j)
				for (int k = -2; k <= 2; ++k) bulb(s * (H + 28.0f * static_cast<float>(j)), static_cast<float>(k) * (j == 4 ? 5.0f : 2.0f), hexColor(0xFFF1CF), 6.0f);
			for (int k = 0; k < 4; ++k) kit.glideLamp({s * (H - 330.0f), s * (W + 14.0f + 5.0f * static_cast<float>(k)), 0.0f}, s > 0.0f ? kPi : 0.0f, k < 2 ? hexColor(0xFFF6E8) : hexColor(0xFF3B2A)); // the right glide path
		}
	}

	const float ay = 140.0f, back = ay + (large ? 240.0f : 113.4f), reach = large ? 520.0f : 170.0f;
	{ // Buildings
		MeshBuilder b(fresh());
		b.place({}, turn);
		Yard y{b, &ink, &field};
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
			for (float yy = cy - 36.0f; yy <= cy + 36.1f; yy += 6.0f) // ribs outside
				for (int j = 0; j < 20; ++j) {
					auto arc = [&](int i) { const float a = kPi * static_cast<float>(i) / 20.0f, c = std::cos(a), sn = std::max(std::sin(a), 0.0f); return Vec3(x + 45.35f * std::copysign(std::pow(std::fabs(c), 0.72f), c), yy, 22.35f * std::pow(sn, 0.72f)); };
					b.tube(arc(j), arc(j + 1), 0.16f, 0.16f, 4, Paint(hexColor(0x7D8683), 0.35f, 0.5f), false, false);
				}
			b.box({x, cy - 38.6f, 13.4f}, {58.0f, 1.6f, 0.25f}, steel); // rail and roof of the doors
			b.box({x, cy - 40.1f, 14.6f}, {58.0f, 0.1f, 1.1f}, Paint(hexColor(0x59615F), 0.3f, 0.5f));
			for (int j = -4; j <= 4; ++j) { // lamps above the gate
				b.tube({x + 12.0f * static_cast<float>(j), cy - 40.2f, 14.9f}, {x + 12.0f * static_cast<float>(j), cy - 41.6f, 15.4f}, 0.06f, 0.06f, 6, steel);
				b.boxTapered({x + 12.0f * static_cast<float>(j), cy - 41.7f, 15.25f}, {0.35f, 0.35f, 0.14f}, 0.5f, 0.5f, steel, steel);
				b.box({x + 12.0f * static_cast<float>(j), cy - 41.7f, 15.10f}, {0.28f, 0.28f, 0.02f}, glowing(hexColor(0xFFE9B8), 6.0f));
			}
			for (float s : {-1.0f, 1.0f}) { // ribs on the doors, yellow and black edges
				for (int d = 0; d < 3; ++d)
					for (int j = 0; j < 9; ++j) b.box({x + s * (47.0f + static_cast<float>(d) - 11.0f) - 6.4f + 1.6f * static_cast<float>(j), cy - 37.85f - 0.8f * static_cast<float>(d), 6.5f}, {0.07f, 0.07f, 6.4f}, Paint(hexColor(0x66706D), 0.3f, 0.6f));
				for (int j = 0; j < 8; ++j) b.box({x + s * 29.6f, cy - 39.6f, 0.6f + 0.8f * static_cast<float>(j)}, {0.35f, 0.06f, 0.4f}, dull(j % 2 ? yellow : hexColor(0x141414), 0.6f));
				kit.bench({x + s * 30.0f, cy + 30.0f, 0.5f}, 0.0f);
				kit.boxes({x + s * 38.0f - 2.0f, cy - 8.0f, 0.5f}, 0.0f, 7);
				kit.extinguisher({x + s * 40.0f, cy - 30.0f, 0.5f}, s * 0.4f);
				if (!fleet.empty()) { // under repair at the sides; the middle stays free for those who leave
					const ModelId id = fleet[static_cast<size_t>(k) % fleet.size()];
					field.stands.push_back({id, field.world({x + s * 24.0f, cy + 4.0f, 0.5f}), yaw - kPi * 0.5f});
					const ModelInfo& info = modelInfo(id);
					kit.ladder({x + s * 24.0f - 2.4f, cy + 4.0f - info.eye.x, 0.5f}, 0.0f, std::max(1.2f, info.eye.z - info.ground - 1.1f));
					kit.person({x + s * 24.0f + 3.2f, cy - 1.0f, 0.5f}, kPi * 0.9f, k + 2);
					if (k % 2) kit.person({x + s * 28.0f, cy + 27.6f, 0.5f}, kPi * 0.5f, k + 3);
				}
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
			for (int k = 0; k < 16; ++k) { // frames of the windows, posts of the balcony
				const Vec2 d = dirFromAngle(kTau * (static_cast<float>(k) + 0.5f) / 16.0f);
				const float in = k % 2 ? 0.94f : 1.0f;
				b.tube({d.x * 7.35f * in, d.y * 7.35f * in, top + 1.5f}, {d.x * 8.55f * in, d.y * 8.55f * in, top + 5.7f}, 0.10f, 0.10f, 5, dull(hexColor(0xE2E0D8), 0.5f));
				b.tube({d.x * 9.4f, d.y * 9.4f, top + 1.4f}, {d.x * 9.4f, d.y * 9.4f, top + 2.6f}, 0.04f, 0.04f, 5, steel);
			}
			b.tube({0.0f, 0.0f, top + 1.2f}, {0.0f, 0.0f, top + 1.45f}, 9.5f, 9.5f, 20, dull(concrete));
			b.ring({0.0f, 0.0f, top + 2.0f}, {0.0f, 0.0f, 1.0f}, 9.4f, 0.03f, 20, 4, steel);
			for (int k = 0; k < static_cast<int>(top / 1.0f); ++k) { // stairs outside, turning round the shaft
				const float z = static_cast<float>(k) + 0.5f, a = 0.62f * static_cast<float>(k), q = 6.6f - 0.95f * z / top;
				b.place(turn.rotate({x, cy, 0.0f}), turn * yawRotation(a));
				b.box({q, 0.0f, z}, {0.85f, 1.9f, 0.06f}, steel);
				b.tube({q + 0.8f, -1.9f, z}, {q + 0.8f, -1.9f, z + 1.1f}, 0.03f, 0.03f, 4, steel);
				b.tube({q + 0.8f, -1.9f, z + 1.1f}, {q + 0.8f, 1.9f, z + 1.5f}, 0.03f, 0.03f, 4, steel);
			}
			b.place(turn.rotate({x, cy, 0.0f}), turn);
			for (int k = 0; k < 6; ++k) { // aerials on the roof
				const Vec2 d = dirFromAngle(1.05f * static_cast<float>(k)) * 5.5f;
				b.tube({d.x, d.y, top + 6.4f}, {d.x, d.y, top + 9.0f + 0.5f * static_cast<float>(k % 3)}, 0.05f, 0.02f, 5, dull(white, 0.5f));
			}
			b.ring({0.0f, 0.0f, top + 2.6f}, {0.0f, 0.0f, 1.0f}, 9.4f, 0.10f, 16, 4, steel); // handrail
			b.tube({0.0f, 0.0f, top + 6.5f}, {0.0f, 0.0f, top + 15.0f}, 0.25f, 0.10f, 6, steel);
			b.box({0.0f, 0.0f, top + 15.2f}, {0.5f, 0.5f, 0.5f}, glowing(vermilion, 6.0f));
			for (float s : {-3.0f, 3.5f}) b.tube({s, 1.5f, top + 6.5f}, {s, 1.5f, top + 11.0f}, 0.08f, 0.05f, 4, steel);
			b.ellipsoid({3.0f, -2.5f, top + 7.8f}, {1.5f, 1.5f, 1.5f}, 8, [&](const Vec3&, const Vec3&) { return dull(ivory, 0.5f); });
			b.place({}, turn);
			y.rise(x + 26.0f, cy + 14.0f, 0.0f, 20.0f, 9.0f, 8.2f, walls); // operations
			y.rise(x + 26.0f, cy + 14.0f, 8.2f, 20.6f, 9.6f, 0.6f, roofing);
			for (float s : {-1.0f, 1.0f}) y.rise(x + 26.0f, cy + 14.0f + s * 9.45f, 8.8f, 20.6f, 0.15f, 0.7f, wall); // edge of the roof
			y.rise(x + 26.0f, cy + 3.4f, 3.0f, 3.2f, 1.8f, 0.18f, roofing); // porch
			for (float s : {-2.9f, 2.9f}) b.tube({x + 26.0f + s, cy + 1.9f, 0.0f}, {x + 26.0f + s, cy + 1.9f, 3.0f}, 0.10f, 0.10f, 8, steel);
			b.box({x + 26.0f, cy + 4.9f, 1.3f}, {1.3f, 0.12f, 1.3f}, Paint(hexColor(0x10181C), 0.0f, 0.10f));
			kit.lorry({x + 14.0f, cy - 12.0f, 0.4f}, -kPi * 0.5f, hexColor(0xB5271C), 2);
			kit.lorry({x + 22.0f, cy - 12.0f, 0.4f}, -kPi * 0.5f, hexColor(0xB5271C), 2);
			kit.lorry({x + 44.0f, cy - 10.0f, 0.4f}, 0.0f, hexColor(0x2F5C8A), 3);
			y.flat(x + 6.0f, ay, x + 60.0f, cy, 0.42f, dull(tar * 1.2f, 0.9f, Detail::Tarmac));
			y.flat(x + 2.0f, cy + 26.0f, x + 60.0f, cy + 52.0f, 0.42f, dull(tar * 1.2f, 0.9f, Detail::Tarmac)); // cars of those on duty
			for (int k = 0; k < 18; ++k) {
				const float px = x + 5.0f + 3.0f * static_cast<float>(k);
				y.flat(px + 1.45f, cy + 40.0f, px + 1.55f, cy + 46.0f, 0.62f, dull(white, 0.8f));
				static const uint32_t cars[] = {0x8E2B22, 0xC9CAC6, 0x2C3E57, 0x3B4038, 0xE3E1DA, 0x77797B};
				if (r.chance(0.72f)) kit.car({px, cy + 43.0f, 0.42f}, kPi * (r.chance(0.5f) ? 0.5f : -0.5f), hexColor(cars[r.irange(0, 5)]));
			}
			kit.mast({x - 40.0f, cy + 60.0f, 0.0f}, 0.4f, large ? 46.0f : 30.0f, false);
			kit.waterTower({x - (large ? 110.0f : 40.0f), cy + (large ? 190.0f : -10.0f), 0.0f});
			solid(x - (large ? 110.0f : 40.0f), cy + (large ? 190.0f : -10.0f), 5.0f, 5.0f, 28.0f);
			kit.gate({0.0f, large ? 648.0f : 338.0f, 0.4f}, kPi * 0.5f);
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
			kit.mast({x, back - 3.0f, 0.0f}, -kPi * 0.5f, 21.6f, true);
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
		MeshBuilder b(fresh());
		b.place({}, turn);
		Yard y{b, &ink, &field};
		const int rows = large ? 2 : 1, each = large ? 6 : 3;
		const Paint line = dull(yellow, 0.7f, Detail::Tarmac), red = dull(hexColor(0xA8281C), 0.7f, Detail::Tarmac), mark = dull(white, 0.7f, Detail::Tarmac);
		static const ModelId stores[] = {ModelId::Aim9, ModelId::Gbu31, ModelId::Aim120, ModelId::Fab500};
		const float top = zRoad + 0.2f;
		int number = 0;
		for (int j = 0; j < rows; ++j) {
			const ModelId id = fleet[static_cast<size_t>(j) % fleet.size()];
			const ModelInfo& info = modelInfo(id);
			const float wide = std::max(info.radius, 8.0f), step = std::max(2.6f * wide, 30.0f);
			for (int i = 0; i < each; ++i) {
				const float x = (static_cast<float>(i) - 0.5f * static_cast<float>(each - 1)) * step + (j ? 40.0f : -60.0f), yy = ay + (large ? 70.0f + 95.0f * static_cast<float>(j) : 50.0f);
				++number;
				y.line(x - 0.2f, yy - wide - 14.0f, x + 0.2f, yy + wide, line);
				y.line(x - 2.4f, yy - 2.2f, x + 2.4f, yy - 1.9f, line); // where the nose wheel stops
				const float q = wide + 3.0f;
				for (float s : {-1.0f, 1.0f}) { // nobody walks or drives inside the red line while engines run
					y.line(x + s * q - 0.12f, yy - q, x + s * q + 0.12f, yy + q, red);
					y.line(x - q, yy + s * q - 0.12f, x - 1.0f, yy + s * q + 0.12f, red);
					y.line(x + 1.0f, yy + s * q - 0.12f, x + q, yy + s * q + 0.12f, red);
				}
				if (number > 9) y.digit(number / 10, x + 5.0f, yy - q - 6.0f, 1.0f, mark);
				y.digit(number % 10, x + 5.0f, yy - q - 6.0f + (number > 9 ? 8.0f : 0.0f), 1.0f, mark);
				if (large && r.chance(0.15f)) { // one is out flying: its place is swept
					kit.cone({x - 2.0f, yy, top});
					kit.generator({x + 6.0f, yy + 4.0f, top}, 1.2f, yellow);
					continue;
				}
				field.stands.push_back({id, field.world({x, yy, top}), yaw - kPi * 0.5f});
				solid(x, yy, wide * 0.7f, wide * 0.9f, 5.0f);
				const float cockpit = std::max(1.2f, info.eye.z - info.ground - 1.1f);
				if (r.chance(0.75f)) kit.ladder({x - 2.4f, yy - info.eye.x, top}, 0.0f, cockpit);
				kit.generator({x + 4.6f, yy - info.eye.x - 1.0f, top}, -kPi * 0.5f + r.range(-0.2f, 0.2f), r.chance(0.5f) ? yellow : hexColor(0x59664A));
				kit.extinguisher({x - 5.0f, yy - wide * 0.8f, top}, r.range(-1.0f, 1.0f));
				if (r.chance(0.8f)) kit.trolley({x - 6.8f, yy + 1.5f, top}, r.range(-0.3f, 0.3f) + kPi * 0.5f, stores[r.irange(0, 3)], 2);
				if (r.chance(0.5f)) kit.trolley({x + 7.2f, yy + 3.0f, top}, r.range(-0.3f, 0.3f) + kPi * 0.5f, stores[r.irange(0, 3)], 2);
				for (float s : {-1.0f, 1.0f}) {
					kit.cone({x + s * (wide * 0.72f), yy + 2.0f, top});
					kit.cone({x + s * 2.2f, yy - wide - 1.6f, top});
				}
				const int crew = r.irange(1, 3);
				for (int c = 0; c < crew; ++c) kit.person({x + r.range(-1.0f, 1.0f) * 5.5f, yy - wide * r.range(0.25f, 1.05f), top}, r.range(0.0f, kTau), r.irange(0, 9));
				if (r.chance(0.5f)) kit.lorry({x + wide * 0.9f + 4.0f, yy + r.range(-3.0f, 3.0f), top}, kPi * 0.5f, r.chance(0.5f) ? hexColor(0x5E6B4A) : hexColor(0xB9B7AC), r.chance(0.6f) ? 1 : 0);
				else kit.tug({x + r.range(-2.0f, 2.0f), yy - wide - 6.0f, top}, kPi * 0.5f, r.chance(0.5f) ? yellow : hexColor(0x5E6B4A));
			}
		}
		for (int k = 0; k < (large ? 14 : 5); ++k) {
			const float x = r.range(-reach, reach) * 0.95f;
			if (std::fabs(x) < 9.0f) continue;
			if (k % 3 == 2) kit.boxes({x, back - 12.0f, top}, 0.0f, 8);
			else kit.lorry({x, back - r.range(8.0f, 13.0f), top}, r.chance(0.5f) ? 0.0f : kPi, k % 2 ? hexColor(0x5E6B4A) : hexColor(0x9A9C97), k % 4 == 0 ? 1 : 0);
			kit.person({x + r.range(-7.0f, 7.0f), back - 17.0f, top}, r.range(0.0f, kTau), k);
		}
		for (int k = 0; k < field.links; ++k) kit.person({field.link(k) + 17.0f, 112.0f, 0.1f}, kPi, 1 + 4 * k); // those who wave aircraft on to the runway
	}
	chunk({ctr.x, ctr.y, g}).mesh = std::move(painted);
	chunks.back().lies = StaticChunk::Lies::Painted;
	kit.finish(chunks);
	fields.push_back(field);
}

} // namespace sg
