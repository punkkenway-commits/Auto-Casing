// The small things of an air base, the ones that are seen from the cockpit while rolling: signs, lamps, carts,
// ladders, cones, people, blast walls, aerials. They are sorted into squares, so that only near ones are drawn.
#include "SgAirbaseKit.h"

namespace sg {

using namespace palette;

namespace {
constexpr float kCell = 170.0f;
Paint dull(const Color& c, float rough = 0.85f, Detail d = Detail::None) { return Paint(c, 0.0f, rough, 0.0f, d); }
Paint glowing(const Color& c, float power) { return Paint(c, 0.0f, 0.5f, power); }
Paint steelPaint(float shade = 1.0f) { return Paint(hexColor(0x7A7F83) * shade, 0.6f, 0.45f); }
const Color kYellow = hexColor(0xD2A21E), kRed = hexColor(0xB5271C), kWhite = hexColor(0xDEDDD6), kTyre = hexColor(0x131313), kOlive = hexColor(0x59664A), kGlassy = hexColor(0x11181C);
} // namespace

AirbaseKit::AirbaseKit(const Quat& t, const Vec3& c, uint32_t seed) : r(seed), turn(t), centre(c) {}

MeshBuilder AirbaseKit::at(const Vec3& p, float yaw) {
	const int cx = static_cast<int>(std::floor(p.x / kCell)), cy = static_cast<int>(std::floor(p.y / kCell));
	Cell* cell = nullptr;
	for (auto& c : cells)
		if (c->x == cx && c->y == cy) cell = c.get();
	if (!cell) {
		cells.push_back(std::make_unique<Cell>());
		cell = cells.back().get();
		cell->x = cx;
		cell->y = cy;
	}
	MeshBuilder b(cell->mesh);
	const Vec3 mid((static_cast<float>(cx) + 0.5f) * kCell, (static_cast<float>(cy) + 0.5f) * kCell, 0.0f);
	b.parent(turn.rotate(p - mid), turn * yawRotation(yaw));
	return b;
}

void AirbaseKit::finish(std::vector<StaticChunk>& out) {
	for (auto& c : cells) {
		out.emplace_back();
		out.back().mesh = std::move(c->mesh);
		out.back().origin = centre + turn.rotate({(static_cast<float>(c->x) + 0.5f) * kCell, (static_cast<float>(c->y) + 0.5f) * kCell, 0.0f});
		out.back().seen = 2600.0f;
	}
	cells.clear();
}

// ---- Beside the runway --------------------------------------------------------------------------

void AirbaseKit::lamp(const Vec3& p, const Color& c, float power) {
	MeshBuilder b = at(p);
	b.tube({0, 0, 0}, {0, 0, 0.10f}, 0.24f, 0.22f, 10, dull(hexColor(0x3A3D40)));
	b.tube({0, 0, 0.10f}, {0, 0, 0.32f}, 0.06f, 0.06f, 6, dull(kYellow, 0.5f));
	b.tube({0, 0, 0.32f}, {0, 0, 0.40f}, 0.17f, 0.17f, 10, steelPaint());
	b.ellipsoid({0, 0, 0.42f}, {0.15f, 0.15f, 0.20f}, 8, [&](const Vec3&, const Vec3&) { return glowing(c, power); });
}

// A lit board. The text is made of strokes on a grid of three by five.
void AirbaseKit::sign(const Vec3& p, float yaw, const std::string& text, const Color& board, const Color& ink) {
	static const char* letters = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ<>-";
	static const uint16_t font[] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF, 0x7BED, 0x6BAE, 0x7927, 0x6B6E, 0x79A7, 0x79A4, 0x796F, 0x5BED, 0x7497, 0x126F, 0x5BAD, 0x4927, 0x5FED, 0x6B6D, 0x7B6F, 0x7BE4, 0x7B79, 0x7BAD, 0x79CF, 0x7492, 0x5B6F, 0x5B6A, 0x5B7D, 0x5AAD, 0x5A92, 0x72A7, 0x1511, 0x4454, 0x01C0};
	MeshBuilder b = at(p, yaw);
	const float px = 0.13f, wide = static_cast<float>(text.size()) * 4.0f * px + 0.35f;
	b.box({0, 0, 0.85f}, {0.13f, wide * 0.5f + 0.06f, 0.56f}, dull(hexColor(0x2A2C2E), 0.6f));
	b.box({-0.125f, 0, 0.85f}, {0.02f, wide * 0.5f, 0.50f}, Paint(board, 0.0f, 0.4f, 0.7f));
	for (float s : {-1.0f, 1.0f}) {
		b.tube({0, s * wide * 0.36f, 0}, {0, s * wide * 0.36f, 0.35f}, 0.05f, 0.05f, 6, steelPaint());
		b.box({0, s * wide * 0.36f, 0.03f}, {0.22f, 0.16f, 0.03f}, dull(concrete));
	}
	for (size_t i = 0; i < text.size(); ++i) {
		const char* q = std::strchr(letters, text[i]);
		if (!q || !*q) continue;
		const uint16_t f = font[q - letters];
		for (int row = 0; row < 5; ++row)
			for (int col = 0; col < 3; ++col) {
				if (!(f >> (14 - row * 3 - col) & 1)) continue;
				// The reader looks along X and has +Y on the right.
				const float y = -wide * 0.5f + 0.24f + (static_cast<float>(i) * 4.0f + static_cast<float>(col) + 0.5f) * px, z = 0.85f + (2.0f - static_cast<float>(row)) * px * 1.25f;
				b.box({-0.152f, y, z}, {0.008f, px * 0.52f, px * 0.64f}, Paint(ink, 0.0f, 0.5f, 0.5f));
			}
	}
}

void AirbaseKit::glideLamp(const Vec3& p, float yaw, const Color& c) {
	MeshBuilder b = at(p, yaw);
	b.box({0, 0, 0.08f}, {1.1f, 0.9f, 0.08f}, dull(concrete));
	for (float s : {-1.0f, 1.0f})
		for (float x : {-0.6f, 0.6f}) b.tube({x, s * 0.45f, 0.1f}, {x, s * 0.45f, 0.55f}, 0.05f, 0.05f, 6, steelPaint());
	b.boxTapered({0, 0, 0.80f}, {0.95f, 0.62f, 0.26f}, 0.92f, 0.94f, dull(kYellow, 0.5f), dull(kYellow * 0.9f, 0.5f));
	for (float s : {-0.38f, 0.0f, 0.38f}) {
		b.tube({-0.93f, s, 0.80f}, {-1.05f, s, 0.80f}, 0.16f, 0.17f, 12, dull(hexColor(0x202224)));
		b.tube({-1.03f, s, 0.80f}, {-1.055f, s, 0.80f}, 0.13f, 0.13f, 12, glowing(c, 7.0f));
	}
}

void AirbaseKit::cableHouse(const Vec3& p, float yaw) { // one end of the wire that stops aircraft without brakes
	MeshBuilder b = at(p, yaw);
	b.box({0, 0, 0.12f}, {3.4f, 2.2f, 0.12f}, dull(concrete));
	b.boxTapered({0, 0.4f, 0.95f}, {2.0f, 1.2f, 0.72f}, 0.94f, 0.88f, dull(kOlive, 0.6f), dull(kOlive * 0.85f, 0.7f));
	for (int k = 0; k < 7; ++k) b.box({-1.4f + 0.46f * static_cast<float>(k), -0.82f, 0.95f}, {0.14f, 0.03f, 0.34f}, dull(hexColor(0x23261F)));
	b.tube({0, -1.2f, 0.42f}, {0, -2.1f, 0.42f}, 0.34f, 0.34f, 14, steelPaint(0.8f));
	b.ring({0, -1.65f, 0.42f}, {0, 1, 0}, 0.52f, 0.10f, 16, 6, dull(hexColor(0x2B2521)));
	b.tube({1.5f, 0.5f, 1.6f}, {1.5f, 0.5f, 2.1f}, 0.07f, 0.09f, 8, dull(hexColor(0x3B3026)));
}

void AirbaseKit::aerials(const Vec3& p, float yaw) { // the beam that marks the middle of the runway
	MeshBuilder b = at(p, yaw);
	for (int k = -6; k <= 6; ++k) {
		const float y = 2.3f * static_cast<float>(k);
		const Paint c = dull(k & 1 ? kRed : kWhite, 0.5f);
		for (float s : {-0.5f, 0.5f}) b.tube({s, y, 0}, {0, y, 1.7f}, 0.05f, 0.05f, 6, c);
		b.box({0, y, 1.85f}, {1.25f, 0.05f, 0.05f}, c);
		for (int j = 0; j < 5; ++j) b.box({-1.1f + 0.55f * static_cast<float>(j), y, 1.85f}, {0.025f, 0.72f - 0.09f * static_cast<float>(j), 0.025f}, steelPaint());
	}
	b.box({0, 0, 1.55f}, {0.06f, 14.2f, 0.06f}, dull(kRed, 0.5f));
	b.box({5.0f, 17.5f, 1.3f}, {1.8f, 1.3f, 1.3f}, dull(kWhite, 0.6f, Detail::Panels));
	b.box({5.0f, 17.5f, 2.7f}, {2.0f, 1.5f, 0.12f}, dull(kRed));
}

// ---- Around parked aircraft ----------------------------------------------------------------------

void AirbaseKit::wheel(MeshBuilder& b, const Vec3& c, float rad, float half) {
	b.tube(c - Vec3(0, half, 0), c + Vec3(0, half, 0), rad, rad, 14, dull(kTyre, 0.9f));
	b.tube(c - Vec3(0, half + 0.02f, 0), c + Vec3(0, half + 0.02f, 0), rad * 0.55f, rad * 0.55f, 10, steelPaint(1.1f));
}

void AirbaseKit::cone(const Vec3& p) {
	MeshBuilder b = at(p);
	b.box({0, 0, 0.03f}, {0.21f, 0.21f, 0.03f}, dull(hexColor(0x1E1E1E)));
	b.tube({0, 0, 0.05f}, {0, 0, 0.30f}, 0.16f, 0.10f, 10, dull(hexColor(0xD85A1A), 0.6f));
	b.tube({0, 0, 0.30f}, {0, 0, 0.45f}, 0.10f, 0.07f, 10, dull(kWhite, 0.5f));
	b.tube({0, 0, 0.45f}, {0, 0, 0.72f}, 0.07f, 0.025f, 10, dull(hexColor(0xD85A1A), 0.6f));
}

void AirbaseKit::extinguisher(const Vec3& p, float yaw) {
	MeshBuilder b = at(p, yaw);
	b.tube({0, 0, 0.35f}, {0, 0, 1.15f}, 0.24f, 0.24f, 12, dull(kRed, 0.35f));
	b.ellipsoid({0, 0, 1.15f}, {0.24f, 0.24f, 0.14f}, 8, [](const Vec3&, const Vec3&) { return dull(kRed, 0.35f); });
	b.tube({0, 0, 1.25f}, {0, 0, 1.42f}, 0.05f, 0.05f, 6, steelPaint());
	for (float s : {-1.0f, 1.0f}) {
		wheel(b, {-0.12f, s * 0.36f, 0.27f}, 0.27f, 0.05f);
		b.tube({-0.1f, s * 0.20f, 0.3f}, {-0.45f, s * 0.20f, 1.35f}, 0.025f, 0.025f, 5, dull(hexColor(0x222222)));
	}
	b.tube({-0.45f, -0.22f, 1.35f}, {-0.45f, 0.22f, 1.35f}, 0.03f, 0.03f, 5, dull(hexColor(0x222222)));
}

void AirbaseKit::person(const Vec3& p, float yaw, int job) {
	MeshBuilder b = at(p, yaw);
	static const uint32_t vests[] = {0xD9C41E, 0xB5271C, 0x2F6E3A, 0x7B4B9A, 0xD9731E};
	const Color cloth = job % 2 ? hexColor(0x4A5142) : hexColor(0x3E4650), vest = hexColor(vests[static_cast<size_t>(job) % 5]), skinTone = hexColor(job % 3 == 0 ? 0x8A5A3C : (job % 3 == 1 ? 0xC08A66 : 0x5E3D29));
	const bool wave = job % 4 == 1, bent = job % 4 == 2;
	const float lean = bent ? 0.35f : 0.02f;
	for (float s : {-1.0f, 1.0f}) {
		b.ellipsoid({0.05f, s * 0.12f, 0.05f}, {0.15f, 0.06f, 0.06f}, 8, [](const Vec3&, const Vec3&) { return dull(hexColor(0x17140F)); });
		b.tube({0, s * 0.12f, 0.08f}, {0.03f, s * 0.11f, 0.48f}, 0.060f, 0.075f, 8, dull(cloth));
		b.tube({0.03f, s * 0.11f, 0.48f}, {0, s * 0.09f, 0.92f}, 0.075f, 0.095f, 8, dull(cloth));
		const Vec3 shoulder(lean * 0.55f, s * 0.21f, 1.42f - lean * 0.12f), elbow = wave ? Vec3(0.10f, s * 0.42f, 1.62f) : Vec3(lean + 0.10f, s * 0.27f, 1.15f), hand = wave ? Vec3(0.16f, s * 0.36f, 1.92f) : Vec3(lean + 0.32f, s * 0.20f, 1.05f);
		b.tube(shoulder, elbow, 0.060f, 0.050f, 7, dull(cloth));
		b.tube(elbow, hand, 0.050f, 0.038f, 7, dull(cloth));
		b.ellipsoid(hand, {0.05f, 0.05f, 0.06f}, 7, [&](const Vec3&, const Vec3&) { return dull(skinTone); });
		if (wave) b.tube(hand, hand + Vec3(0.02f, s * 0.05f, 0.42f), 0.03f, 0.035f, 7, glowing(hexColor(0xFF7A2A), 3.0f)); // light sticks
	}
	b.ellipsoid({lean * 0.05f, 0, 0.95f}, {0.13f, 0.17f, 0.13f}, 9, [&](const Vec3&, const Vec3&) { return dull(cloth); });
	b.place({0, 0, 0.92f}, bodyRotation(kPi * 0.5f - lean, 0.0f, 0.0f)); // the body, built lying down
	b.loft({{0.0f, 0, 0, 0.17f, 0.12f, 0.12f, 2.4f}, {0.25f, 0, 0, 0.185f, 0.13f, 0.12f, 2.4f}, {0.46f, 0, 0, 0.20f, 0.13f, 0.12f, 2.4f}, {0.55f, 0, 0, 0.09f, 0.07f, 0.07f, 2.0f}}, 2, 12, [&](const Vec3& q, const Vec3&) { return dull(q.x > 0.20f && q.x < 0.25f ? kWhite : vest, 0.8f); });
	b.place({});
	b.ellipsoid({lean * 0.65f, 0, 1.66f - lean * 0.15f}, {0.10f, 0.085f, 0.125f}, 10, [&](const Vec3& q, const Vec3&) { return dull(q.z > 1.70f - lean * 0.15f ? hexColor(0x2B2E33) : skinTone, 0.7f); });
	b.ring({lean * 0.65f, 0, 1.67f - lean * 0.15f}, {1, 0, 0}, 0.115f, 0.015f, 12, 4, dull(hexColor(0x202020)));
	for (float s : {-1.0f, 1.0f}) b.ellipsoid({lean * 0.65f, s * 0.10f, 1.65f - lean * 0.15f}, {0.05f, 0.03f, 0.06f}, 7, [&](const Vec3&, const Vec3&) { return dull(vest * 0.8f, 0.4f); });
}

void AirbaseKit::ladder(const Vec3& p, float yaw, float high) { // steps to a cockpit, on wheels
	MeshBuilder b = at(p, yaw);
	const Paint frame = dull(kYellow, 0.5f), tread = steelPaint();
	const float run = high * 0.75f;
	for (float s : {-0.42f, 0.42f}) {
		b.tube({-run, s, 0.25f}, {0, s, high}, 0.035f, 0.035f, 6, frame);
		b.tube({-run, s, 1.15f}, {0, s, high + 0.95f}, 0.025f, 0.025f, 6, frame);
		b.tube({0, s, 0.25f}, {0, s, high + 0.95f}, 0.035f, 0.035f, 6, frame);
		b.tube({0.9f, s, 0.25f}, {0.9f, s, high + 0.95f}, 0.030f, 0.030f, 6, frame);
		b.tube({0, s, high + 0.95f}, {0.9f, s, high + 0.95f}, 0.025f, 0.025f, 6, frame);
		b.tube({-run, s, 0.25f}, {0.9f, s, 0.25f}, 0.035f, 0.035f, 6, frame);
		b.tube({0, s, 0.3f}, {0.9f, s, high * 0.95f}, 0.020f, 0.020f, 5, frame);
		wheel(b, {-run * 0.85f, s * 1.2f, 0.16f}, 0.16f, 0.04f);
		wheel(b, {0.7f, s * 1.2f, 0.16f}, 0.16f, 0.04f);
	}
	const int n = std::max(3, static_cast<int>(high / 0.24f));
	for (int k = 1; k < n; ++k) {
		const float t = static_cast<float>(k) / static_cast<float>(n);
		b.box({-run * (1.0f - t), 0, lerpf(0.25f, high, t)}, {0.12f, 0.42f, 0.015f}, tread);
	}
	b.box({0.45f, 0, high}, {0.46f, 0.43f, 0.025f}, tread);
}

void AirbaseKit::generator(const Vec3& p, float yaw, const Color& c) { // power for a parked aircraft
	MeshBuilder b = at(p, yaw);
	b.boxTapered({0, 0, 0.98f}, {1.35f, 0.72f, 0.58f}, 0.97f, 0.94f, dull(c, 0.45f, Detail::Panels), dull(c * 0.9f, 0.5f));
	for (int k = 0; k < 8; ++k) b.box({1.355f, 0, 0.62f + 0.09f * static_cast<float>(k)}, {0.015f, 0.55f, 0.022f}, dull(hexColor(0x1B1D1E)));
	for (float s : {-1.0f, 1.0f}) {
		b.box({-0.4f, s * 0.725f, 1.02f}, {0.42f, 0.015f, 0.26f}, dull(hexColor(0x24272A), 0.4f));
		for (int k = 0; k < 4; ++k) b.tube({-0.70f + 0.2f * static_cast<float>(k), s * 0.73f, 1.12f}, {-0.70f + 0.2f * static_cast<float>(k), s * 0.77f, 1.12f}, 0.05f, 0.05f, 8, k == 0 ? glowing(hexColor(0x49E07A), 2.0f) : dull(kWhite));
		for (float x : {-0.9f, 0.9f}) wheel(b, {x, s * 0.70f, 0.27f}, 0.27f, 0.09f);
	}
	b.box({0, 0, 0.36f}, {1.4f, 0.55f, 0.07f}, dull(hexColor(0x202224)));
	b.tube({-1.35f, 0, 0.36f}, {-2.3f, 0, 0.20f}, 0.04f, 0.04f, 6, steelPaint()); // tow bar
	b.ring({-2.38f, 0, 0.20f}, {0, 0, 1}, 0.08f, 0.02f, 10, 5, steelPaint());
	b.tube({0.8f, 0.35f, 1.55f}, {0.8f, 0.35f, 1.95f}, 0.05f, 0.05f, 8, dull(hexColor(0x3A2E26)));
	Vec3 last(0.3f, -0.72f, 0.75f); // the cable on the ground
	for (int k = 1; k <= 9; ++k) {
		const float t = static_cast<float>(k) / 9.0f;
		const Vec3 q(0.3f + 0.5f * std::sin(t * 7.0f), -0.72f - 4.2f * t, std::max(0.05f, 0.75f - 2.6f * t));
		b.tube(last, q, 0.035f, 0.035f, 6, dull(kTyre), false, false);
		last = q;
	}
}

void AirbaseKit::trolley(const Vec3& p, float yaw, ModelId store, int count) { // weapons on their way to a wing
	MeshBuilder b = at(p, yaw);
	b.box({0, 0, 0.42f}, {1.7f, 0.62f, 0.05f}, dull(kYellow, 0.5f));
	for (float x : {-1.2f, 0.0f, 1.2f}) b.box({x, 0, 0.55f}, {0.06f, 0.66f, 0.09f}, dull(hexColor(0x33363A)));
	for (float s : {-1.0f, 1.0f})
		for (float x : {-1.2f, 1.2f}) wheel(b, {x, s * 0.68f, 0.22f}, 0.22f, 0.06f);
	b.tube({1.7f, 0, 0.42f}, {2.8f, 0, 0.25f}, 0.04f, 0.04f, 6, steelPaint());
	Cell* cell = nullptr;
	const int cx = static_cast<int>(std::floor(p.x / kCell)), cy = static_cast<int>(std::floor(p.y / kCell));
	for (auto& c : cells)
		if (c->x == cx && c->y == cy) cell = c.get();
	const Vec3 mid((static_cast<float>(cx) + 0.5f) * kCell, (static_cast<float>(cy) + 0.5f) * kCell, 0.0f);
	const Quat way = turn * yawRotation(yaw);
	for (int k = 0; k < count && cell; ++k) {
		const float y = (static_cast<float>(k) - 0.5f * static_cast<float>(count - 1)) * 0.48f;
		cell->mesh.append(modelMesh(store), turn.rotate(p - mid) + way.rotate({0, y, 0.84f}), way, 1.0f);
	}
}

void AirbaseKit::tug(const Vec3& p, float yaw, const Color& c) {
	MeshBuilder b = at(p, yaw);
	b.boxTapered({0, 0, 0.72f}, {2.1f, 1.05f, 0.40f}, 0.98f, 0.96f, dull(c, 0.45f), dull(c * 0.95f, 0.5f));
	b.box({2.12f, 0, 0.55f}, {0.06f, 1.08f, 0.16f}, dull(hexColor(0x1C1C1C)));
	b.box({-2.12f, 0, 0.55f}, {0.06f, 1.08f, 0.16f}, dull(hexColor(0x1C1C1C)));
	b.boxTapered({-0.7f, 0, 1.45f}, {0.72f, 0.86f, 0.42f}, 0.86f, 0.90f, Paint(kGlassy, 0.0f, 0.10f), dull(c, 0.45f));
	for (float s : {-1.0f, 1.0f})
		for (float x : {-1.38f, 0.05f}) b.tube({x, s * 0.84f, 1.05f}, {x + (x < -1.0f ? 0.1f : -0.1f), s * 0.76f, 1.88f}, 0.045f, 0.045f, 6, dull(c, 0.45f));
	b.box({-0.7f, 0, 1.91f}, {0.68f, 0.82f, 0.05f}, dull(c, 0.45f));
	b.tube({-0.7f, 0, 1.95f}, {-0.7f, 0, 2.12f}, 0.10f, 0.08f, 10, glowing(hexColor(0xFF9A1E), 5.0f));
	for (float s : {-1.0f, 1.0f}) {
		for (float x : {-1.3f, 1.3f}) wheel(b, {x, s * 0.95f, 0.42f}, 0.42f, 0.14f);
		b.box({2.12f, s * 0.75f, 0.85f}, {0.03f, 0.16f, 0.09f}, glowing(hexColor(0xFFF1CF), 2.0f));
		b.box({-2.12f, s * 0.80f, 0.85f}, {0.03f, 0.12f, 0.07f}, glowing(hexColor(0xD8261A), 1.6f));
	}
}

// Lorries with a chassis, a cab one can look into, mudguards and lamps.
void AirbaseKit::lorry(const Vec3& p, float yaw, const Color& c, int kind) { // 0 canvas, 1 fuel, 2 fire engine, 3 bus
	MeshBuilder b = at(p, yaw);
	const Paint body = dull(c, 0.42f), dark = dull(hexColor(0x1D1F21), 0.8f), pane(kGlassy, 0.0f, 0.10f);
	const float len = kind == 3 ? 5.4f : 4.6f;
	auto lamps = [&](float front, float back, float z) {
		for (float s : {-1.0f, 1.0f}) {
			b.box({front, s * 0.85f, z}, {0.03f, 0.20f, 0.11f}, glowing(hexColor(0xFFF1CF), 1.8f));
			b.box({back, s * 0.92f, z}, {0.03f, 0.13f, 0.10f}, glowing(hexColor(0xD8261A), 1.5f));
		}
	};
	if (kind == 3) {
		b.loft({{-len, 0, 1.75f, 1.18f, 1.25f, 1.25f, 9.0f}, {len - 0.2f, 0, 1.75f, 1.18f, 1.25f, 1.25f, 9.0f}, {len, 0, 1.70f, 1.10f, 1.10f, 1.18f, 9.0f}}, 1, 20, [&](const Vec3& q, const Vec3& n) {
			const bool window = q.z > 1.75f && q.z < 2.55f && std::fabs(n.z) < 0.5f;
			return window ? pane : Paint(q.z < 1.1f ? c : kWhite, 0.0f, 0.4f);
		});
		for (float s : {-1.0f, 1.0f})
			for (int k = 0; k < 7; ++k) b.box({-4.4f + 1.5f * static_cast<float>(k), s * 1.19f, 2.15f}, {0.05f, 0.012f, 0.42f}, dull(kWhite, 0.4f));
		lamps(len + 0.02f, -len - 0.02f, 0.95f);
	} else {
		b.box({0, 0, 0.78f}, {len, 0.45f, 0.13f}, dark);
		b.boxTapered({len - 0.95f, 0, 1.40f}, {0.95f, 1.18f, 0.58f}, 1.0f, 1.0f, body, body);
		b.boxTapered({len - 1.0f, 0, 2.30f}, {0.88f, 1.14f, 0.36f}, 0.86f, 0.92f, pane, body);
		b.box({len - 1.05f, 0, 2.70f}, {0.78f, 1.06f, 0.06f}, body);
		for (float s : {-1.0f, 1.0f}) {
			b.tube({len - 0.16f, s * 1.10f, 1.96f}, {len - 0.34f, s * 1.02f, 2.68f}, 0.05f, 0.05f, 6, body);
			b.box({len - 1.05f, s * 1.09f, 2.30f}, {0.05f, 0.03f, 0.37f}, body);
			b.box({len - 0.95f, s * 1.19f, 1.72f}, {0.10f, 0.02f, 0.03f}, dark); // door handle
			b.tube({len - 0.05f, s * 1.18f, 2.0f}, {len + 0.12f, s * 1.38f, 2.15f}, 0.02f, 0.02f, 5, dark);
			b.box({len + 0.12f, s * 1.40f, 2.05f}, {0.03f, 0.10f, 0.20f}, dark); // mirror
		}
		for (int k = 0; k < 5; ++k) b.box({len + 0.01f, 0, 1.12f + 0.11f * static_cast<float>(k)}, {0.02f, 0.55f, 0.03f}, dark); // grille
		b.box({len + 0.05f, 0, 0.72f}, {0.10f, 1.18f, 0.14f}, steelPaint(0.7f));
		lamps(len + 0.03f, -len - 0.02f, 0.98f);
	}
	if (kind == 0) {
		b.box({-1.4f, 0, 1.12f}, {3.1f, 1.18f, 0.20f}, body);
		b.loft({{-4.5f, 0, 1.3f, 1.18f, 1.45f, 0.02f, 4.0f}, {-3.7f, 0, 1.3f, 1.16f, 1.38f, 0.02f, 4.0f}, {-2.9f, 0, 1.3f, 1.18f, 1.45f, 0.02f, 4.0f}, {-2.1f, 0, 1.3f, 1.16f, 1.38f, 0.02f, 4.0f}, {-1.3f, 0, 1.3f, 1.18f, 1.45f, 0.02f, 4.0f}, {-0.5f, 0, 1.3f, 1.16f, 1.38f, 0.02f, 4.0f}, {0.3f, 0, 1.3f, 1.18f, 1.45f, 0.02f, 4.0f}, {1.65f, 0, 1.3f, 1.18f, 1.42f, 0.02f, 4.0f}}, 3, 18, [&](const Vec3&, const Vec3&) { return dull(c * 0.72f, 0.95f); });
	} else if (kind == 1) {
		b.loft({{-4.55f, 0, 1.95f, 0.75f, 0.60f, 0.60f, 2.4f}, {-4.35f, 0, 1.95f, 1.12f, 0.92f, 0.92f, 2.4f}, {1.55f, 0, 1.95f, 1.12f, 0.92f, 0.92f, 2.4f}, {1.75f, 0, 1.95f, 0.75f, 0.60f, 0.60f, 2.4f}}, 2, 22, [&](const Vec3& q, const Vec3&) { return Paint(q.z > 1.80f && q.z < 2.02f && q.x > -4.2f && q.x < 1.5f ? kYellow : c * 1.08f, 0.0f, 0.35f); });
		for (float x : {-3.4f, -1.4f, 0.6f}) b.tube({x, 0, 2.84f}, {x, 0, 2.98f}, 0.28f, 0.28f, 12, steelPaint());
		for (float s : {-0.45f, 0.45f}) b.tube({-4.2f, s, 3.10f}, {1.4f, s, 3.10f}, 0.025f, 0.025f, 5, steelPaint());
		b.box({-3.2f, -1.12f, 1.05f}, {0.9f, 0.10f, 0.40f}, steelPaint(0.8f)); // hose locker
		b.ring({-2.9f, -1.28f, 1.05f}, {0, 1, 0}, 0.27f, 0.07f, 16, 6, dull(kTyre));
	} else if (kind == 2) {
		b.box({-1.4f, 0, 1.85f}, {3.1f, 1.18f, 0.95f}, body);
		for (float s : {-1.0f, 1.0f}) {
			for (int k = 0; k < 3; ++k) {
				b.box({-3.6f + 1.9f * static_cast<float>(k), s * 1.19f, 1.85f}, {0.82f, 0.02f, 0.62f}, steelPaint(1.15f));
				for (int j = 0; j < 7; ++j) b.box({-3.6f + 1.9f * static_cast<float>(k), s * 1.21f, 1.34f + 0.17f * static_cast<float>(j)}, {0.80f, 0.012f, 0.02f}, steelPaint(0.6f));
			}
			b.box({-0.2f, s * 1.195f, 1.05f}, {4.4f, 0.012f, 0.09f}, dull(kWhite, 0.4f));
			b.box({len - 1.0f, s * 0.6f, 2.84f}, {0.12f, 0.30f, 0.10f}, glowing(hexColor(0x3C7CFF), 5.0f));
		}
		b.tube({-0.2f, 0, 2.8f}, {-0.2f, 0, 3.15f}, 0.30f, 0.22f, 12, steelPaint());
		b.tube({-0.4f, 0, 3.22f}, {1.5f, 0, 3.42f}, 0.11f, 0.07f, 10, steelPaint(1.1f)); // the water gun
		for (float s : {-0.25f, 0.25f}) b.tube({-4.3f, s, 2.92f}, {-0.9f, s, 2.92f}, 0.03f, 0.03f, 5, steelPaint());
		for (int k = 0; k < 11; ++k) b.tube({-4.2f + 0.31f * static_cast<float>(k), -0.25f, 2.92f}, {-4.2f + 0.31f * static_cast<float>(k), 0.25f, 2.92f}, 0.02f, 0.02f, 5, steelPaint());
	}
	const std::vector<float> axles = kind == 3 ? std::vector<float>{-3.4f, 3.4f} : std::vector<float>{-3.4f, -2.2f, len - 1.0f};
	for (float x : axles)
		for (float s : {-1.0f, 1.0f}) {
			wheel(b, {x, s * 1.02f, 0.52f}, 0.52f, 0.16f);
			b.box({x, s * 1.05f, 1.12f}, {0.62f, 0.20f, 0.03f}, dark);
		}
}

void AirbaseKit::car(const Vec3& p, float yaw, const Color& c) {
	MeshBuilder b = at(p, yaw);
	b.loft({{-2.15f, 0, 0.62f, 0.78f, 0.20f, 0.30f, 5.0f}, {-1.7f, 0, 0.66f, 0.86f, 0.24f, 0.36f, 5.0f}, {1.5f, 0, 0.64f, 0.86f, 0.20f, 0.34f, 5.0f}, {2.15f, 0, 0.56f, 0.72f, 0.14f, 0.24f, 5.0f}}, 3, 18, [&](const Vec3&, const Vec3&) { return Paint(c, 0.25f, 0.25f); });
	b.loft({{-1.75f, 0, 0.82f, 0.66f, 0.05f, 0.05f, 4.0f}, {-1.0f, 0, 0.86f, 0.68f, 0.56f, 0.05f, 4.0f}, {0.2f, 0, 0.86f, 0.68f, 0.56f, 0.05f, 4.0f}, {1.05f, 0, 0.80f, 0.68f, 0.04f, 0.05f, 4.0f}}, 3, 16, [&](const Vec3& q, const Vec3& n) { return n.z > 0.92f && q.x > -1.2f && q.x < 0.4f ? Paint(c, 0.25f, 0.25f) : Paint(kGlassy, 0.0f, 0.08f); });
	for (float s : {-1.0f, 1.0f}) {
		for (float x : {-1.35f, 1.35f}) wheel(b, {x, s * 0.80f, 0.32f}, 0.32f, 0.10f);
		b.box({2.10f, s * 0.55f, 0.62f}, {0.04f, 0.14f, 0.06f}, glowing(hexColor(0xFFF1CF), 0.8f));
		b.box({-2.14f, s * 0.60f, 0.66f}, {0.03f, 0.13f, 0.06f}, glowing(hexColor(0xD8261A), 0.8f));
	}
}

// ---- Larger pieces ---------------------------------------------------------------------------------

void AirbaseKit::blastWall(const Vec3& p, float yaw, float half) { // turns the exhaust upwards; hollow side towards -X
	MeshBuilder b = at(p, yaw);
	const int n = 6;
	for (int j = 0; j * 2.0f < 2.0f * half; ++j) {
		const float y0 = -half + 2.0f * static_cast<float>(j) + 0.03f, y1 = std::min(y0 + 1.94f, half);
		Vec3 last(-0.9f, 0, 0.05f);
		for (int k = 1; k <= n; ++k) {
			const float a = 1.25f * static_cast<float>(k) / static_cast<float>(n);
			const Vec3 q(-0.9f + 3.4f * std::sin(a) * 0.55f, 0, 0.05f + 3.4f * (1.0f - std::cos(a)) * 1.25f);
			const Vec3 out = normalize(Vec3(-(q.z - last.z), 0.0f, q.x - last.x));
			const Paint c = k == n ? dull((j / 2) % 2 ? kYellow : hexColor(0x1C1C1C), 0.6f) : Paint(hexColor(0x7C7F7D) * (1.0f - 0.10f * static_cast<float>(j % 2)), 0.4f, 0.6f);
			b.quad({last.x, y0, last.z}, {last.x, y1, last.z}, {q.x, y1, q.z}, {q.x, y0, q.z}, out, c);
			b.quad({last.x + 0.05f, y0, last.z - 0.02f}, {last.x + 0.05f, y1, last.z - 0.02f}, {q.x + 0.05f, y1, q.z - 0.02f}, {q.x + 0.05f, y0, q.z - 0.02f}, out * -1.0f, steelPaint(0.6f));
			last = q;
		}
		b.tube({last.x, y0, last.z - 0.1f}, {2.4f, y0, 0.0f}, 0.06f, 0.06f, 6, steelPaint(0.7f));
		b.tube({0.0f, y0, 0.7f}, {2.0f, y0, 0.0f}, 0.05f, 0.05f, 6, steelPaint(0.7f));
	}
}

void AirbaseKit::mast(const Vec3& p, float yaw, float high, bool flood) { // lattice, with floodlights or a red lamp
	MeshBuilder b = at(p, yaw);
	const float foot = 0.85f, head = 0.35f;
	const Paint steel = steelPaint();
	b.box({0, 0, 0.15f}, {1.2f, 1.2f, 0.15f}, dull(concrete));
	const int n = std::max(4, static_cast<int>(high / 1.9f));
	auto leg = [&](int k, float t) { const float a = kPi * 0.25f + kPi * 0.5f * static_cast<float>(k), q = lerpf(foot, head, t) * 1.414f; return Vec3(std::cos(a) * q, std::sin(a) * q, 0.3f + (high - 0.3f) * t); };
	for (int k = 0; k < 4; ++k) {
		b.tube(leg(k, 0.0f), leg(k, 1.0f), 0.06f, 0.05f, 6, steel);
		for (int j = 0; j < n; ++j) {
			const float t0 = static_cast<float>(j) / static_cast<float>(n), t1 = static_cast<float>(j + 1) / static_cast<float>(n);
			b.tube(leg(k + j % 2, t0), leg(k + 1 - j % 2, t1), 0.028f, 0.028f, 4, steel, false, false);
			b.tube(leg(k, t1), leg(k + 1, t1), 0.028f, 0.028f, 4, steel, false, false);
		}
	}
	if (flood) {
		b.box({0, 0, high}, {0.7f, 2.6f, 0.05f}, steel);
		for (float s : {-1.0f, 1.0f}) b.tube({s * 0.68f, -2.6f, high + 0.9f}, {s * 0.68f, 2.6f, high + 0.9f}, 0.025f, 0.025f, 5, steel);
		for (int k = -3; k <= 3; ++k) {
			const float y = 0.72f * static_cast<float>(k);
			b.boxTapered({0.85f, y, high + 0.55f}, {0.16f, 0.29f, 0.24f}, 0.9f, 0.9f, dull(hexColor(0x33373A)), dull(hexColor(0x33373A)));
			b.box({1.02f, y, high + 0.55f}, {0.015f, 0.25f, 0.20f}, glowing(hexColor(0xFFF1CF), 6.0f));
		}
	} else {
		b.tube({0, 0, high}, {0, 0, high + 2.6f}, 0.05f, 0.02f, 6, steel);
		b.ellipsoid({0, 0, high + 0.3f}, {0.22f, 0.22f, 0.28f}, 8, [](const Vec3&, const Vec3&) { return glowing(hexColor(0xFF2A1A), 6.0f); });
		for (int k = 0; k < 3; ++k) b.box({0.0f, 0.55f, high - 2.0f - 2.2f * static_cast<float>(k)}, {0.05f, 0.35f, 0.8f}, dull(kWhite, 0.4f));
	}
}

void AirbaseKit::gate(const Vec3& p, float yaw) { // guards, barriers, blocks that slow cars down
	MeshBuilder b = at(p, yaw);
	b.box({0, 0, 1.45f}, {2.2f, 1.6f, 1.45f}, dull(hexColor(0xB4AC9C), 0.8f));
	b.box({0, 0, 1.75f}, {2.23f, 1.63f, 0.50f}, Paint(kGlassy, 0.0f, 0.10f));
	for (float x : {-2.2f, -0.7f, 0.7f, 2.2f})
		for (float s : {-1.0f, 1.0f}) b.box({x, s * 1.62f, 1.75f}, {0.06f, 0.04f, 0.52f}, dull(kWhite));
	b.box({0, 0, 3.0f}, {2.9f, 2.3f, 0.12f}, dull(hexColor(0x4A4D50)));
	for (float s : {-1.0f, 1.0f}) {
		b.box({3.6f, s * 0.8f, 0.55f}, {0.22f, 0.22f, 0.55f}, dull(kYellow, 0.5f));
		for (int k = 0; k < 8; ++k) b.box({3.6f, s * (1.3f + 0.75f * static_cast<float>(k)), 1.05f}, {0.05f, 0.375f, 0.07f}, dull(k % 2 ? kRed : kWhite, 0.5f));
		for (int k = 0; k < 3; ++k) b.boxTapered({9.0f + 6.0f * static_cast<float>(k), s * (k % 2 ? 5.0f : 2.2f), 0.45f}, {0.35f, 1.5f, 0.45f}, 0.45f, 0.98f, dull(concrete), dull(concrete));
	}
	b.tube({-3.4f, 2.6f, 0}, {-3.4f, 2.6f, 9.0f}, 0.06f, 0.04f, 8, steelPaint(1.2f));
	for (int k = 0; k < 6; ++k) b.box({-3.4f + 0.02f * static_cast<float>(k), 2.95f + 0.45f * static_cast<float>(k), 8.1f + 0.10f * std::sin(static_cast<float>(k) * 1.4f)}, {0.02f, 0.23f, 0.72f}, dull(k < 3 ? saffron : deepTeal)); // the flag of Lantern Flight
}

void AirbaseKit::waterTower(const Vec3& p) {
	MeshBuilder b = at(p);
	const Paint steel = steelPaint();
	for (int k = 0; k < 6; ++k) {
		const float a = kTau * static_cast<float>(k) / 6.0f, c = kTau * static_cast<float>(k + 1) / 6.0f;
		b.tube({std::cos(a) * 5.0f, std::sin(a) * 5.0f, 0}, {std::cos(a) * 3.9f, std::sin(a) * 3.9f, 20.0f}, 0.22f, 0.18f, 8, steel);
		for (float z : {0.0f, 10.0f}) {
			const float q0 = 5.0f - 0.055f * z, q1 = 5.0f - 0.055f * (z + 10.0f);
			b.tube({std::cos(a) * q0, std::sin(a) * q0, z}, {std::cos(c) * q1, std::sin(c) * q1, z + 10.0f}, 0.05f, 0.05f, 5, steel);
			b.tube({std::cos(a) * q1, std::sin(a) * q1, z + 10.0f}, {std::cos(c) * q1, std::sin(c) * q1, z + 10.0f}, 0.08f, 0.08f, 5, steel);
		}
	}
	b.tube({0, 0, 0}, {0, 0, 19.0f}, 0.5f, 0.5f, 12, steel);
	b.tube({0, 0, 18.4f}, {0, 0, 20.6f}, 1.2f, 5.0f, 28, dull(kWhite, 0.45f));
	b.tube({0, 0, 20.6f}, {0, 0, 26.0f}, 5.0f, 5.0f, 28, dull(kWhite, 0.45f), false, false);
	b.tube({0, 0, 23.2f}, {0, 0, 24.4f}, 5.03f, 5.03f, 28, dull(kRed, 0.45f), false, false);
	b.tube({0, 0, 26.0f}, {0, 0, 28.0f}, 5.0f, 0.4f, 28, dull(kWhite * 0.95f, 0.45f));
	b.ring({0, 0, 20.7f}, {0, 0, 1}, 5.7f, 0.06f, 28, 4, steel);
	b.ring({0, 0, 21.7f}, {0, 0, 1}, 5.8f, 0.03f, 28, 4, steel);
	b.box({0, 0, 28.4f}, {0.2f, 0.2f, 0.3f}, glowing(vermilion, 5.0f));
}

void AirbaseKit::boxes(const Vec3& p, float yaw, int n) { // crates and drums
	MeshBuilder b = at(p, yaw);
	for (int k = 0; k < n; ++k) {
		const float x = 1.35f * static_cast<float>(k % 4), y = 1.3f * static_cast<float>(k / 4);
		if ((k * 7 + n) % 3 == 0) {
			b.tube({x, y, 0}, {x, y, 0.88f}, 0.30f, 0.30f, 14, Paint(k % 2 ? hexColor(0x2F5C8A) : kRed, 0.3f, 0.5f));
			for (float z : {0.29f, 0.59f, 0.86f}) b.ring({x, y, z}, {0, 0, 1}, 0.30f, 0.018f, 14, 4, steelPaint());
		} else {
			const float h = 0.40f + 0.12f * static_cast<float>(k % 3);
			b.box({x, y, 0.08f}, {0.60f, 0.52f, 0.06f}, dull(hexColor(0x8A6B42)));
			b.box({x, y, 0.14f + h}, {0.56f, 0.48f, h}, dull(k % 2 ? hexColor(0x5E6B4A) : hexColor(0x977648)));
			for (float s : {-0.4f, 0.4f}) b.box({x + s, y, 0.14f + h}, {0.045f, 0.495f, h + 0.015f}, dull(k % 2 ? hexColor(0x47523A) : hexColor(0x7A5D36)));
		}
	}
}

void AirbaseKit::bench(const Vec3& p, float yaw) { // a work place inside a hangar
	MeshBuilder b = at(p, yaw);
	b.box({0, 0, 0.92f}, {2.4f, 0.45f, 0.04f}, dull(hexColor(0x8A6B42), 0.6f));
	for (float x : {-2.2f, 0.0f, 2.2f}) b.box({x, 0, 0.45f}, {0.05f, 0.40f, 0.45f}, steelPaint(0.8f));
	b.box({0, 0.48f, 1.75f}, {2.4f, 0.03f, 0.75f}, dull(hexColor(0x3D5A74), 0.7f));
	for (int k = 0; k < 14; ++k) b.box({-2.1f + 0.32f * static_cast<float>(k), 0.43f, 1.55f + 0.32f * static_cast<float>(k % 3)}, {0.03f, 0.015f, 0.10f + 0.03f * static_cast<float>(k % 4)}, steelPaint(1.2f));
	for (int k = 0; k < 2; ++k) { // tool chests
		const float x = 3.4f + 1.1f * static_cast<float>(k);
		b.box({x, 0, 0.62f}, {0.48f, 0.34f, 0.52f}, dull(kRed, 0.35f));
		for (int j = 0; j < 5; ++j) b.box({x, -0.35f, 0.24f + 0.19f * static_cast<float>(j)}, {0.44f, 0.012f, 0.012f}, steelPaint(1.2f));
	}
}

} // namespace sg
