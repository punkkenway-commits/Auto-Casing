#include "SgAircraft.h"

#include <string>

#include "SgNoise.h"

namespace sg {

using namespace palette;

namespace {

// Lengths are measured back from the tip of the nose, as in a drawing: station s lies at x = -s.
// A Craft moves everything so that the centre of gravity becomes the origin of the model.

Paint skinPaint(const Color& c, float rough = 0.46f, float metal = 0.0f) { return {c, metal, rough, 0.0f, Detail::Airframe}; }
Paint hot(const Color& c, float rough = 0.34f) { return {c, 0.88f, rough, 0.0f, Detail::Hot}; }
Paint dull(const Color& c, float rough = 0.8f) { return {c, 0.0f, rough}; }
Paint steelPaint(const Color& c, float rough = 0.35f) { return {c, 0.85f, rough}; }
Paint lamp_(const Color& c, float power) { return {c, 0.0f, 0.5f, power}; }
Paint pane(const Color& c) { return {c, 0.0f, 0.05f, 0.0f, Detail::Glass}; }
Paint display(float u, float v, int kind) { return {Color(u, v, static_cast<float>(kind) / 16.0f), 0.0f, 0.12f, 1.0f, Detail::Screen}; }
Paint hole() { return {Color(), 0.0f, 1.0f, 0.0f, Detail::Hole}; }
SkinFn all(const Paint& p) { return [p](const SkinSpot&) { return p; }; }
PaintFn plain(const Paint& p) { return [p](const Vec3&, const Vec3&) { return p; }; }

const Color kTyre = hexColor(0x1B1C1E), kGearWhite = hexColor(0xD5D8D8), kDark = hexColor(0x1D1F22), kPit = hexColor(0x34383B), kBurnt = hexColor(0x6B6259);

using Pen = std::function<void(MeshBuilder&, float side)>;

class Craft {
public:
	Craft(AircraftMeshes& target, MeshData& to, bool isDistant, float cg) : body(to), info(target.info), distant(isDistant), out(target), centre(cg, 0.0f, 0.0f) {
		body.fineness = isDistant ? 0.34f : 1.0f;
		body.place(centre);
	}
	MeshBuilder body;
	ModelInfo& info;
	const bool distant;
	float aside = 0.0f; // moves what is built next to one side, for seats next to each other

	Vec3 at(float s, float y, float z) const { return {centre.x - s, y, z}; }
	std::vector<std::function<void()>> later; // work that needs the finished skin
	void both(const std::function<void(MeshBuilder&, float)>& fn) {
		body.mirror(false);
		fn(body, 1.0f);
		body.mirror(true);
		fn(body, -1.0f);
		body.mirror(false);
	}
	// A piece that turns around a hinge. Angles are given in radians for full stick, `swing` for a door or a leg.
	void moving(Drive drive, const Vec3& hinge, const Vec3& axis, float side, float pitch, float roll, float yaw, const std::function<void(MeshBuilder&)>& fn, float swing = 0.0f, float grow = 0.0f) {
		if (distant) { // a distant aircraft is one stiff piece
			if (drive == Drive::Leg || drive == Drive::LegDoor || drive == Drive::LegWell || drive == Drive::SideDoor || drive == Drive::SideWell || drive == Drive::Stick || drive == Drive::Lever || drive == Drive::Head) return;
			body.mirror(side < 0.0f);
			fn(body);
			body.mirror(false);
			return;
		}
		ModelPart p;
		p.hinge = centre + Vec3(hinge.x, hinge.y * side + aside, hinge.z);
		p.axis = normalize(Vec3(axis.x * side, axis.y, axis.z * side));
		if (drive == Drive::Rudder) p.axis = normalize(Vec3(axis.x, axis.y * side, axis.z));
		p.drive = drive;
		p.pitch = pitch;
		p.roll = roll * side;
		p.yaw = yaw;
		p.swing = swing;
		p.grow = grow;
		info.parts.push_back(p);
		out.parts.emplace_back();
		MeshBuilder b(out.parts.back());
		b.place(centre + Vec3(0.0f, aside, 0.0f) - p.hinge);
		b.mirror(side < 0.0f);
		fn(b);
	}
	// The rear part of a foil as a flap, with a narrow gap in front of it.
	void flap(const Foil& f, float v0, float v1, float u0, float side, Drive drive, float pitch, float roll, float yaw, const SkinFn& paint) {
		const Vec3 a = f.spot(v0, u0, 0.0f), b = f.spot(v1, u0, 0.0f);
		moving(drive, a, normalize(b - a), side, pitch, roll, yaw, [&](MeshBuilder& m) { m.foil(f, v0 + 0.004f, v1 - 0.004f, u0 + 0.006f, 1.0f, 3.0f, 3.0f, paint); });
	}

private:
	AircraftMeshes& out;
	Vec3 centre;
	const std::vector<MeshVertex>& verts() const { return (distant ? out.distant : out.body).verts; }
	const std::vector<uint32_t>& corners() const { return (distant ? out.distant : out.body).indices; }
	friend class Underside;
};

// The skin seen from below: finds the height of the belly over a place, so that doors lie flush with it.
class Underside {
public:
	// Looks at stations s0..s1 on the right side, between two distances from the middle, above a height.
	// From the side, heights take the place of distances and -y that of the height.
	Underside(const Craft& k, float s0, float s1, float yLow, float yHigh, float lowest, bool fromSide = false) : cx(k.centre.x) {
		const std::vector<MeshVertex>& v = k.verts();
		const std::vector<uint32_t>& id = k.corners();
		for (size_t i = 0; i + 2 < id.size(); i += 3) {
			Vec3 a = v[id[i]].p, b = v[id[i + 1]].p, c = v[id[i + 2]].p;
			if (fromSide) for (Vec3* q : {&a, &b, &c}) *q = Vec3(q->x, q->z, -q->y);
			if (std::max(a.x, std::max(b.x, c.x)) < cx - s1 || std::min(a.x, std::min(b.x, c.x)) > cx - s0) continue;
			if (std::max(a.y, std::max(b.y, c.y)) < yLow || std::min(a.y, std::min(b.y, c.y)) > yHigh) continue;
			if (std::min(a.z, std::min(b.z, c.z)) < lowest) continue;
			const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x), whole = length(cross(b - a, c - a));
			if (std::fabs(area) < whole * 0.25f || whole < 1e-7f) continue; // walls
			tris.push_back({a, b, c, area});
		}
	}
	float at(float s, float y, float other) const {
		float low = 1e9f;
		const float x = cx - s;
		for (const Tri& t : tris) {
			const float u = ((x - t.a.x) * (t.c.y - t.a.y) - (y - t.a.y) * (t.c.x - t.a.x)) / t.area, v = ((t.b.x - t.a.x) * (y - t.a.y) - (t.b.y - t.a.y) * (x - t.a.x)) / t.area;
			if (u < -1e-3f || v < -1e-3f || u + v > 1.001f) continue;
			low = std::min(low, t.a.z + (t.b.z - t.a.z) * u + (t.c.z - t.a.z) * v);
		}
		return low < 1e8f ? low : other;
	}

private:
	struct Tri { Vec3 a, b, c; float area; };
	std::vector<Tri> tris;
	float cx;
};

// ---- Ribs ----------------------------------------------------------------------------------------

Rib rib(float s, std::vector<Vec2> at, float sharp = 0.0f, bool hard = false) {
	Rib r;
	r.x = -s;
	r.at = std::move(at);
	r.sharp = sharp;
	r.hard = hard;
	return r;
}
// An oval rib with its centre at height z.
Rib oval(float s, float z, float w, float top, float bottom, int points, float shape = 2.0f) {
	std::vector<Vec2> at;
	const float e = 2.0f / shape;
	for (int k = 0; k < points; ++k) {
		const float a = kPi * static_cast<float>(k) / static_cast<float>(points - 1), sn = std::max(std::sin(a), 0.0f), c = std::cos(a);
		at.push_back({k == 0 || k == points - 1 ? 0.0f : w * std::pow(sn, e), z + (c > 0.0f ? top : bottom) * signf(c) * std::pow(std::fabs(c), e)});
	}
	return rib(s, at);
}
Vec3 st(float s, float y, float z) { return {-s, y, z}; }
WingStation ws(float s, float y, float z, float chord, float thick) { return {{-s, y, z}, chord, thick}; }

// ---- Pieces shared by all aircraft ---------------------------------------------------------------

// The canopy stands on a line of the fuselage skin.
struct Canopy {
	std::vector<Vec2> crown;     // station and height of the top, from front to back
	float sillU = 2.0f;          // the point of the ribs that it stands on
	float bulge = 1.05f;         // widest a little above the sill
	float shape = 2.0f;
	std::vector<Vec2> bows;      // frames across it: from station, to station
	float sillFrame = 0.45f;     // width of the frame along the sill, in rib points of the canopy
	Color tint = hexColor(0x9FB0B4);
	Paint frame;
};

Skin canopySkin(const Skin& hull, const Canopy& c) {
	Skin s;
	for (const Vec2& q : c.crown) {
		const Vec2 sill = hull.point(-q.x, c.sillU);
		std::vector<Vec2> at;
		constexpr int n = 7;
		for (int k = 0; k < n; ++k) {
			const float a = kPi * 0.5f * static_cast<float>(k) / static_cast<float>(n - 1), e = 2.0f / c.shape;
			const float swell = 1.0f + (c.bulge - 1.0f) * std::sin(a * 2.0f);
			at.push_back({k == 0 ? 0.0f : sill.x * std::pow(std::sin(a), e) * swell, sill.y + (q.y - sill.y) * std::pow(std::max(std::cos(a), 0.0f), e)});
		}
		s.ribs.push_back(rib(q.x, at));
	}
	s.creases = (1U << 0) | (1U << 6);
	for (Rib& r : s.ribs) r.sharp = 0.0f;
	for (const Vec2& w : c.bows) {
		s.cuts.push_back(-w.x);
		s.cuts.push_back(-w.y);
	}
	return s;
}

void canopy(Craft& k, const Skin& hull, const Canopy& c) {
	const Skin s = canopySkin(hull, c);
	const float front = c.crown.front().x, back = c.crown.back().x;
	auto framed = [&](const SkinSpot& q) {
		if (q.u > 6.0f - c.sillFrame) return true;
		for (const Vec2& w : c.bows)
			if (-q.p.x > w.x - 0.002f && -q.p.x < w.y + 0.002f) return true;
		return false;
	};
	k.both([&](MeshBuilder& b, float) { b.skin(s, 0.16f, 3.0f, [&](const SkinSpot& q) { return framed(q) ? c.frame : pane(c.tint); }); });
	if (k.distant) return;
	// The same frames as the pilot sees them.
	k.both([&](MeshBuilder& b, float) {
		auto strip = [&](float s0, float s1, float u0, float u1) {
			const Vec3 e[4] = {s.spot(-s0, u0), s.spot(-s0, u1), s.spot(-s1, u1), s.spot(-s1, u0)};
			Vec3 in[4];
			for (int i = 0; i < 4; ++i) {
				const float x = i < 2 ? -s0 : -s1, u = i == 0 || i == 3 ? u0 : u1;
				in[i] = e[i] - s.normal(x, u) * 0.022f;
			}
			b.quad(in[0], in[1], in[2], in[3], normalize(Vec3(0.0f, 0.0f, 0.3f) - (in[0] + in[2]) * 0.5f + Vec3((in[0].x + in[2].x) * 0.5f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, -1.0f)), dull(kDark, 0.7f));
			b.quad(e[0], e[1], in[1], in[0], {1.0f, 0.0f, 0.0f}, dull(kDark, 0.7f));
			b.quad(e[3], e[2], in[2], in[3], {-1.0f, 0.0f, 0.0f}, dull(kDark, 0.7f));
		};
		for (const Vec2& w : c.bows)
			for (int i = 0; i < 24; ++i) strip(w.x, w.y, 0.25f * static_cast<float>(i), 0.25f * static_cast<float>(i + 1));
		const int n = 16;
		for (int i = 0; i < n; ++i) {
			const float a = lerpf(front + 0.05f, back - 0.05f, static_cast<float>(i) / static_cast<float>(n)), d = lerpf(front + 0.05f, back - 0.05f, static_cast<float>(i + 1) / static_cast<float>(n));
			strip(a, d, 6.0f - c.sillFrame, 6.0f);
		}
	});
}

// A round piece made by turning an outline (distance along `axis`, radius) about its axis.
void turned(MeshBuilder& b, const Vec3& c, const Vec3& axis, const std::vector<Vec2>& line, int segs, const std::function<Paint(size_t)>& paint, float hard = 0.7f) {
	const Vec3 w = normalize(axis), u = normalize(std::fabs(w.y) > 0.9f ? cross(w, Vec3(1.0f, 0.0f, 0.0f)) : cross(w, Vec3(0.0f, 1.0f, 0.0f))), v = cross(w, u);
	auto slope = [&](size_t i) { const Vec2 d = line[i + 1] - line[i]; const float l = std::max(length(d), 1e-6f); return Vec2(-d.y / l, d.x / l); };
	for (size_t i = 0; i + 1 < line.size(); ++i) {
		const Vec2 mine = slope(i), before = i > 0 ? slope(i - 1) : mine, after = i + 2 < line.size() ? slope(i + 1) : mine;
		const Vec2 na = dot(mine, before) > hard ? (mine + before) * 0.5f : mine, nb = dot(mine, after) > hard ? (mine + after) * 0.5f : mine;
		for (int k = 0; k < segs; ++k) {
			const float a0 = kTau * static_cast<float>(k) / static_cast<float>(segs), a1 = kTau * static_cast<float>(k + 1) / static_cast<float>(segs);
			const Vec3 d0 = u * std::cos(a0) + v * std::sin(a0), d1 = u * std::cos(a1) + v * std::sin(a1);
			const Vec3 pos[4] = {c + w * line[i].x + d0 * line[i].y, c + w * line[i].x + d1 * line[i].y, c + w * line[i + 1].x + d1 * line[i + 1].y, c + w * line[i + 1].x + d0 * line[i + 1].y};
			const Vec3 nrm[4] = {normalize(w * na.x + d0 * na.y), normalize(w * na.x + d1 * na.y), normalize(w * nb.x + d1 * nb.y), normalize(w * nb.x + d0 * nb.y)};
			b.quadSmooth(pos, nrm, paint(i));
		}
	}
}

// A gloved hand closed around something upright at `grip`; the arm comes from `elbow`.
void hand(MeshBuilder& b, const Vec3& grip, const Vec3& elbow, float side) {
	const Paint glove = dull(hexColor(0x3B3F33), 0.85f), cuff = dull(hexColor(0x51563F), 0.9f);
	const Vec3 wrist = grip + normalize(elbow - grip) * 0.085f + Vec3(0.0f, side * 0.012f, -0.005f);
	b.tube(elbow, wrist, 0.052f, 0.033f, 14, cuff, false, false);
	b.tube(wrist + (elbow - wrist) * 0.10f, wrist, 0.040f, 0.037f, 14, glove, true, false);
	b.ellipsoid(lerp(wrist, grip, 0.55f) + Vec3(0.0f, side * 0.018f, 0.004f), {0.052f, 0.024f, 0.046f}, 14, plain(glove));
	for (int i = 0; i < 4; ++i) { // fingers curl round the front
		const float z = 0.030f - 0.021f * static_cast<float>(i);
		const Vec3 a = grip + Vec3(-0.010f, side * 0.030f, z), m = grip + Vec3(0.030f, side * 0.020f, z - 0.002f), e = grip + Vec3(0.030f, -side * 0.014f, z - 0.004f);
		b.tube(a, m, 0.0115f, 0.0110f, 8, glove);
		b.tube(m, e, 0.0110f, 0.0095f, 8, glove);
		b.ellipsoid(m, {0.0115f, 0.0115f, 0.0115f}, 8, plain(glove));
	}
	b.tube(grip + Vec3(-0.018f, side * 0.018f, 0.030f), grip + Vec3(0.010f, -side * 0.018f, 0.052f), 0.013f, 0.010f, 8, glove); // thumb
}

// A pilot in an ejection seat. `eye` is the place of the eyes; the hands lie on the stick and the throttle.
void pilot(Craft& k, const Vec3& eye, float floorZ, const Color& helmet, const Vec3& stickAt, const Vec3& leverAt, bool visible, bool guest) {
	MeshBuilder& b = k.body;
	const Color suit = hexColor(0x4C5240), vest = hexColor(0x33382D), seat = hexColor(0x25282B), cushion = hexColor(0x3B4034), strap = hexColor(0x6E6B55);
	const Vec3 head = eye + Vec3(-0.10f, 0.0f, 0.03f);
	const float hip = eye.z - 0.74f;
	// Seat: rails, back, cushions, head box, drogue and handles
	b.boxTapered(head + Vec3(-0.42f, 0.0f, -0.42f), {0.09f, 0.23f, 0.66f}, 0.8f, 0.85f, dull(seat, 0.6f), dull(seat, 0.6f));
	b.boxTapered(head + Vec3(-0.27f, 0.0f, -0.02f), {0.07f, 0.17f, 0.17f}, 0.8f, 0.8f, dull(seat, 0.6f), dull(hexColor(0xB98D1E), 0.6f));
	b.box(head + Vec3(-0.17f, 0.0f, -0.01f), {0.035f, 0.12f, 0.12f}, dull(cushion));
	b.box({head.x - 0.30f, 0.0f, eye.z - 0.45f}, {0.05f, 0.21f, 0.30f}, dull(cushion));
	b.box({head.x - 0.02f, 0.0f, hip - 0.10f}, {0.27f, 0.23f, 0.08f}, dull(cushion));
	b.box({head.x - 0.06f, 0.0f, (hip + floorZ) * 0.5f - 0.1f}, {0.26f, 0.20f, std::max(0.05f, (hip - floorZ) * 0.5f - 0.08f)}, dull(seat));
	for (const float y : {-0.25f, 0.25f}) {
		b.box(head + Vec3(-0.40f, y, -0.52f), {0.05f, 0.02f, 0.66f}, steelPaint(hexColor(0x7C8084)));
		b.tube(head + Vec3(-0.44f, y * 0.7f, 0.10f), head + Vec3(-0.44f, y * 0.7f, 0.27f), 0.035f, 0.035f, 10, steelPaint(hexColor(0x6A6E70)));
		b.box({head.x + 0.05f, y * 0.96f, hip - 0.08f}, {0.22f, 0.018f, 0.09f}, dull(seat, 0.55f));
	}
	for (int i = 0; i < 10; ++i) { // the ejection handle, a striped loop between the knees
		const float a0 = kPi * static_cast<float>(i) / 10.0f, a1 = kPi * static_cast<float>(i + 1) / 10.0f;
		const Vec3 c(head.x + 0.27f, 0.0f, hip - 0.02f);
		b.tube(c + Vec3(0.0f, std::cos(a0) * 0.05f, std::sin(a0) * 0.07f), c + Vec3(0.0f, std::cos(a1) * 0.05f, std::sin(a1) * 0.07f), 0.010f, 0.010f, 8, dull(i % 2 ? hexColor(0xE0B020) : hexColor(0x141414), 0.6f), false, false);
	}
	// Body with a survival vest and harness
	b.loft({{head.x - 0.16f, 0.0f, eye.z - 0.52f, 0.02f, 0.02f, 0.02f, 2.0f}, {head.x - 0.15f, 0.0f, eye.z - 0.48f, 0.20f, 0.29f, 0.28f, 2.8f}, {head.x + 0.02f, 0.0f, eye.z - 0.49f, 0.19f, 0.26f, 0.27f, 2.8f}, {head.x + 0.06f, 0.0f, eye.z - 0.50f, 0.10f, 0.16f, 0.2f, 2.2f}},
		4, 20, plain(dull(vest)));
	b.tube(head + Vec3(-0.02f, 0.0f, -0.10f), head + Vec3(-0.07f, 0.0f, -0.24f), 0.075f, 0.09f, 12, dull(suit));
	b.box({head.x + 0.07f, 0.0f, eye.z - 0.50f}, {0.016f, 0.028f, 0.028f}, steelPaint(hexColor(0x9A9E9F))); // buckle
	const Vec3 grips[2] = {leverAt, stickAt};
	for (int i = 0; i < 2; ++i) {
		const float y = i == 0 ? -1.0f : 1.0f;
		const Vec3 shoulder(head.x - 0.08f, y * 0.22f, eye.z - 0.27f), grip = grips[i];
		const Vec3 elbow = lerp(shoulder, grip, 0.46f) + Vec3(-0.07f, y * 0.07f, -0.15f);
		b.ellipsoid(shoulder, {0.085f, 0.085f, 0.085f}, 14, plain(dull(suit)));
		b.tube(shoulder, elbow, 0.075f, 0.058f, 14, dull(suit));
		b.ellipsoid(elbow, {0.059f, 0.059f, 0.059f}, 14, plain(dull(suit)));
		if (visible) hand(b, grip, elbow, i == 0 ? -1.0f : 1.0f);
		else b.tube(elbow, grip, 0.055f, 0.036f, 10, dull(suit));
		const Vec3 knee(head.x + 0.42f, y * 0.17f, hip + 0.12f);
		b.tube({head.x - 0.05f, y * 0.12f, hip + 0.04f}, knee, 0.105f, 0.075f, 16, dull(suit));
		b.ellipsoid(knee, {0.076f, 0.076f, 0.076f}, 14, plain(dull(suit)));
		b.tube(knee, {head.x + 0.66f, y * 0.16f, floorZ + 0.12f}, 0.072f, 0.055f, 14, dull(suit));
		b.box({head.x + 0.72f, y * 0.16f, floorZ + 0.07f}, {0.12f, 0.045f, 0.045f}, dull(hexColor(0x17181A), 0.5f)); // boot
		b.quad({head.x - 0.02f, y * 0.10f, eye.z - 0.22f}, {head.x - 0.02f, y * 0.15f, eye.z - 0.22f}, {head.x + 0.075f, y * 0.14f, eye.z - 0.62f}, {head.x + 0.075f, y * 0.09f, eye.z - 0.62f}, {1.0f, 0.0f, 0.2f}, dull(strap));
		b.box({head.x + 0.075f, y * 0.12f, eye.z - 0.40f}, {0.012f, 0.03f, 0.018f}, steelPaint(hexColor(0x8C9092)));
	}
	b.box({head.x + 0.22f, 0.15f, hip + 0.175f}, {0.085f, 0.058f, 0.008f}, dull(hexColor(0x1E2022))); // kneeboard with a chart
	b.box({head.x + 0.22f, 0.15f, hip + 0.185f}, {0.078f, 0.050f, 0.002f}, dull(hexColor(0xCFCCBC), 0.9f));
	// Head: helmet, visor, mask and hose. It looks into the turn, and is left out when the camera takes its place.
	const Pen helm = [&](MeshBuilder& m, float) {
		m.ellipsoid(head + Vec3(-0.01f, 0.0f, 0.02f), {0.150f, 0.122f, 0.140f}, 24, plain({helmet, 0.0f, 0.26f}));
		m.ellipsoid(head + Vec3(0.034f, 0.0f, 0.020f), {0.116f, 0.108f, 0.080f}, 20, plain({hexColor(0x14181D), 0.4f, 0.05f}));
		m.box(head + Vec3(0.055f, 0.0f, 0.118f), {0.05f, 0.032f, 0.016f}, dull(hexColor(0x2A2D2F), 0.5f));
		for (const float y : {-0.118f, 0.118f}) m.tube(head + Vec3(-0.01f, y, -0.02f), head + Vec3(-0.01f, y * 1.08f, -0.02f), 0.045f, 0.040f, 14, dull(hexColor(0x3A3D3F), 0.6f));
		m.boxTapered(head + Vec3(0.105f, 0.0f, -0.085f), {0.05f, 0.05f, 0.045f}, 0.8f, 0.9f, dull(hexColor(0x24272A), 0.6f), dull(hexColor(0x24272A), 0.6f));
		m.tube(head + Vec3(0.13f, 0.0f, -0.10f), head + Vec3(0.16f, 0.0f, -0.12f), 0.024f, 0.028f, 12, dull(hexColor(0x1C1E20), 0.5f));
		m.tube(head + Vec3(0.13f, 0.0f, -0.11f), head + Vec3(0.10f, 0.06f, -0.38f), 0.02f, 0.02f, 10, dull(hexColor(0x3A3D3F)));
	};
	if (guest) helm(b, 1.0f);
	else k.moving(Drive::Head, head + Vec3(-0.02f, 0.0f, -0.12f), {0.0f, 0.0f, 1.0f}, 1.0f, 0.0f, 0.30f, 0.35f, [&](MeshBuilder& m) { helm(m, 1.0f); });
}

struct Seat { float s, z; };                   // place of the eyes
struct Pit {
	float front, back;         // stations of the tub
	float halfWidth, sill, floor;
	std::vector<Seat> seats;
	bool sideStick = false;
	Color helmet = hexColor(0xC9CCC8), wall = hexColor(0x3A3F43);
	float panelTop = 0.0f;     // height of the top of the instrument panel
	bool wide = false;         // one large display in the middle instead of keys over a small one
	bool sight = true;         // with a head-up display
	bool guest = false;        // for the second pilot, whose head stays when the camera takes the place of the first
	float aside = 0.0f;        // to the right of the middle
};

// The room under the canopy. Every switch is geometry; the displays are drawn live by the materials.
void pit(Craft& k, const Pit& c) {
	if (k.distant) return;
	MeshBuilder& b = k.body;
	k.aside = c.aside;
	b.parent({0.0f, c.aside, 0.0f});
	const Paint wall = dull(c.wall, 0.72f), black = dull(hexColor(0x141618), 0.88f), board = dull(c.wall * 0.72f, 0.6f), plate = dull(hexColor(0x1C1F21), 0.55f), key = dull(hexColor(0x2C3033), 0.5f), white = dull(hexColor(0xC9CCC4), 0.5f), metal = steelPaint(hexColor(0x8D9294), 0.35f);
	const Color legend = hexColor(0x8FE0B0);
	const float w = c.halfWidth;
	// Tub: walls with frames, floor, rear wall, a rail along the sill
	for (const float y : {-1.0f, 1.0f}) {
		b.quad(st(c.front, y * w * 0.72f, c.sill), st(c.back, y * w, c.sill), st(c.back, y * w, c.floor), st(c.front, y * w * 0.72f, c.floor), {0.0f, -y, 0.0f}, wall);
		b.tube(st(c.front + 0.1f, y * w * 0.76f, c.sill - 0.01f), st(c.back, y * w * 0.98f, c.sill - 0.01f), 0.018f, 0.018f, 10, black);
		for (int i = 0; i < 9; ++i) {
			const float t = (static_cast<float>(i) + 0.5f) / 9.0f, s = lerpf(c.front, c.back, t), yw = y * w * lerpf(0.72f, 1.0f, t);
			b.box(st(s, yw * 0.975f, (c.sill + c.floor) * 0.5f), {0.014f, 0.012f, (c.sill - c.floor) * 0.48f}, wall);
		}
		for (const float z : {0.10f, 0.16f}) b.tube(st(c.front + 0.2f, y * w * 0.75f, c.sill - z), st(c.back, y * w * 0.965f, c.sill - z), 0.008f, 0.008f, 6, dull(hexColor(z > 0.12f ? 0x20282E : 0x3E3428), 0.6f));
	}
	b.quad(st(c.front, -w, c.floor), st(c.back, -w, c.floor), st(c.back, w, c.floor), st(c.front, w, c.floor), {0.0f, 0.0f, 1.0f}, black);
	b.quad(st(c.back, -w, c.floor), st(c.back, w, c.floor), st(c.back, w, c.sill), st(c.back, -w, c.sill), {1.0f, 0.0f, 0.0f}, wall);
	for (size_t i = 0; i < c.seats.size(); ++i) {
		const Seat& seat = c.seats[i];
		const float panel = seat.s - 0.74f, top = i == 0 ? c.panelTop : seat.z - 0.24f, half = w * 0.84f, low = seat.z - 0.86f;
		const Vec3 stickAt = c.sideStick ? st(seat.s - 0.46f, 0.29f, seat.z - 0.45f) : st(seat.s - 0.43f, 0.0f, seat.z - 0.46f), leverAt = st(seat.s - 0.42f, -0.29f, seat.z - 0.47f);
		pilot(k, st(seat.s, 0.0f, seat.z), c.floor, c.helmet, stickAt, leverAt, i == 0, c.guest);

		// ---- Instrument panel, leaning away from the pilot
		auto onPanel = [&](float y, float d, float out) { return st(panel - 0.10f * (d / std::max(top - low, 0.1f)) + out, y, top - 0.03f - d); };
		// A block standing out of the panel: centre, half sizes, from one depth to another, with a bevelled face
		auto block = [&](float y, float d, float hw, float hh, float from, float to, const Paint& p, float bevel = 0.0f) {
			const Vec3 f[4] = {onPanel(y - hw + bevel, d - hh + bevel, to), onPanel(y + hw - bevel, d - hh + bevel, to), onPanel(y + hw - bevel, d + hh - bevel, to), onPanel(y - hw + bevel, d + hh - bevel, to)};
			const Vec3 r[4] = {onPanel(y - hw, d - hh, from), onPanel(y + hw, d - hh, from), onPanel(y + hw, d + hh, from), onPanel(y - hw, d + hh, from)};
			b.quad(f[0], f[1], f[2], f[3], {-1.0f, 0.0f, 0.1f}, p);
			b.quad(r[0], r[1], f[1], f[0], {-bevel * 40.0f, 0.0f, 1.0f}, p);
			b.quad(r[3], r[2], f[2], f[3], {-bevel * 40.0f, 0.0f, -1.0f}, p);
			b.quad(r[0], r[3], f[3], f[0], {-bevel * 40.0f, -1.0f, 0.0f}, p);
			b.quad(r[1], r[2], f[2], f[1], {-bevel * 40.0f, 1.0f, 0.0f}, p);
		};
		auto screw = [&](float y, float d, float from) { const Vec3 at = onPanel(y, d, from); b.tube(at, at + Vec3(-0.0025f, 0.0f, 0.0f), 0.0035f, 0.003f, 6, metal, false, true); };
		auto knob = [&](float y, float d, float r, float from) {
			const Vec3 at = onPanel(y, d, from);
			turned(b, at, {-1.0f, 0.0f, 0.0f}, {{0.0f, r * 1.15f}, {0.005f, r * 1.1f}, {0.006f, r * 0.9f}, {0.018f, r * 0.8f}, {0.020f, r * 0.65f}, {0.020f, 0.0005f}}, 14, [&](size_t) { return key; });
			b.quad(at + Vec3(-0.0205f, -0.0012f, 0.0f), at + Vec3(-0.0205f, 0.0012f, 0.0f), at + Vec3(-0.0205f, 0.0012f, r * 0.62f), at + Vec3(-0.0205f, -0.0012f, r * 0.62f), {-1.0f, 0.0f, 0.0f}, white);
		};
		// A display in its frame: sunk glass, a bevelled bezel, five keys on each side
		auto screen = [&](float y, float d, float hw, float hh, int kind, bool keys) {
			const float rim = keys ? 0.024f : 0.008f, face = 0.022f;
			const Vec3 g[4] = {onPanel(y - hw, d - hh, 0.010f), onPanel(y + hw, d - hh, 0.010f), onPanel(y + hw, d + hh, 0.010f), onPanel(y - hw, d + hh, 0.010f)}, n = normalize(Vec3(-1.0f, 0.0f, 0.12f)), nrm[4] = {n, n, n, n};
			const Paint pic[4] = {display(0.0f, 0.0f, kind), display(1.0f, 0.0f, kind), display(1.0f, 1.0f, kind), display(0.0f, 1.0f, kind)};
			b.patch(g, nrm, pic);
			struct Bar { float yLow, yHigh, d0, d1; };
			const Bar bars[4] = {{y - hw - rim, y + hw + rim, d - hh - rim, d - hh}, {y - hw - rim, y + hw + rim, d + hh, d + hh + rim}, {y - hw - rim, y - hw, d - hh, d + hh}, {y + hw, y + hw + rim, d - hh, d + hh}};
			for (const Bar& r : bars) block((r.yLow + r.yHigh) * 0.5f, (r.d0 + r.d1) * 0.5f, (r.yHigh - r.yLow) * 0.5f, (r.d1 - r.d0) * 0.5f, 0.0f, face, plate);
			// The slopes from the bezel down to the glass
			b.quad(onPanel(y - hw, d - hh, face), onPanel(y + hw, d - hh, face), g[1], g[0], {-0.3f, 0.0f, -1.0f}, black);
			b.quad(onPanel(y - hw, d + hh, face), onPanel(y + hw, d + hh, face), g[2], g[3], {-0.3f, 0.0f, 1.0f}, black);
			b.quad(onPanel(y - hw, d - hh, face), onPanel(y - hw, d + hh, face), g[3], g[0], {-0.3f, 1.0f, 0.0f}, black);
			b.quad(onPanel(y + hw, d - hh, face), onPanel(y + hw, d + hh, face), g[2], g[1], {-0.3f, -1.0f, 0.0f}, black);
			if (!keys) return;
			for (int q = 0; q < 5; ++q) {
				const float t = (static_cast<float>(q) - 2.0f) * 0.36f, e = rim * 0.5f;
				for (const float o : {-1.0f, 1.0f}) {
					block(y + t * hw, d + o * (hh + e), 0.0075f, 0.0055f, face, face + 0.006f, key, 0.0015f);
					block(y + o * (hw + e), d + t * hh, 0.0055f, 0.0075f, face, face + 0.006f, key, 0.0015f);
				}
			}
			for (const float oy : {-1.0f, 1.0f}) for (const float od : {-1.0f, 1.0f}) screw(y + oy * (hw + rim * 0.55f), d + od * (hh + rim * 0.55f), face);
		};
		{ // the board itself, with rounded shoulders
			const int n = 14;
			for (int q = 0; q < n; ++q) {
				const float yLow = lerpf(-half, half, static_cast<float>(q) / n), yHigh = lerpf(-half, half, static_cast<float>(q + 1) / n);
				b.quad(onPanel(yLow, -0.02f, 0.0f), onPanel(yHigh, -0.02f, 0.0f), onPanel(yHigh, top - low, 0.0f), onPanel(yLow, top - low, 0.0f), {-1.0f, 0.0f, 0.1f}, board);
			}
		}
		const float mw = std::min(half * 0.265f, 0.092f), mid = half - mw - 0.034f;
		if (c.wide && i == 0) {
			screen(-mid, 0.105f, mw, mw, 0, true);
			screen(mid, 0.105f, mw, mw, 2, true);
			block(0.0f, 0.055f, mid - mw - 0.034f, 0.045f, 0.0f, 0.030f, plate, 0.004f);
			screen(-0.045f, 0.045f, 0.034f, 0.022f, 4, false);
			screen(0.045f, 0.045f, 0.034f, 0.022f, 5, false);
			for (int q = 0; q < 6; ++q) block((static_cast<float>(q) - 2.5f) * 0.024f, 0.086f, 0.008f, 0.006f, 0.030f, 0.036f, key, 0.0015f);
			screen(0.0f, 0.225f, mw * 1.12f, mw * 1.05f, 1, true);
			screen(-mid, 0.32f, mw * 0.72f, mw * 0.62f, 3, true);
			screen(mid, 0.32f, mw * 0.72f, mw * 0.62f, 1, true);
		} else {
			screen(-mid, 0.105f, mw, mw, 0, true);
			screen(mid, 0.105f, mw, mw, 1, true);
			// Up-front controls: a read-out, a keypad, two knobs
			const float uw = mid - mw - 0.036f;
			block(0.0f, 0.062f, uw, 0.074f, 0.0f, 0.034f, plate, 0.004f);
			auto front = [&](float y, float d, float hw, float hh, const Paint& p) { block(y, d, hw, hh, 0.034f, 0.040f, p, 0.0015f); };
			const Vec3 g[4] = {onPanel(-uw * 0.62f, 0.002f, 0.0352f), onPanel(uw * 0.62f, 0.002f, 0.0352f), onPanel(uw * 0.62f, 0.038f, 0.0352f), onPanel(-uw * 0.62f, 0.038f, 0.0352f)}, n = normalize(Vec3(-1.0f, 0.0f, 0.12f)), nrm[4] = {n, n, n, n};
			const Paint pic[4] = {display(0.0f, 0.0f, 4), display(1.0f, 0.0f, 4), display(1.0f, 1.0f, 4), display(0.0f, 1.0f, 4)};
			b.patch(g, nrm, pic);
			for (int q = 0; q < 12; ++q) front((static_cast<float>(q % 4) - 1.5f) * uw * 0.36f, 0.058f + 0.024f * static_cast<float>(q / 4), uw * 0.13f, 0.0085f, q % 5 == 4 ? white : key);
			knob(-uw * 0.84f, 0.022f, 0.010f, 0.034f);
			knob(uw * 0.84f, 0.022f, 0.010f, 0.034f);
			screen(0.0f, 0.245f, mw * 0.95f, mw * 0.95f, i == 0 ? 2 : 3, true);
			screen(-mid, 0.31f, mw * 0.62f, mw * 0.55f, 3, false);
			screen(mid, 0.31f, mw * 0.62f, mw * 0.55f, 5, false);
		}
		// Rows of small things between and below the displays
		for (int q = 0; q < 14; ++q) {
			const float y = lerpf(-half * 0.94f, half * 0.94f, static_cast<float>(q) / 13.0f), d = 0.425f;
			if (latticeHash(q, static_cast<int>(i), 71) > 0.45f) {
				const Vec3 at = onPanel(y, d, 0.0f);
				b.tube(at, at + Vec3(-0.006f, 0.0f, 0.0f), 0.0065f, 0.0055f, 8, metal, false, true);
				b.tube(at, at + Vec3(-0.024f, 0.0f, latticeHash(q, 4, 72) > 0.5f ? 0.010f : -0.010f), 0.0025f, 0.0038f, 7, metal);
			} else knob(y, d, 0.008f, 0.0f);
		}
		for (const float y : {-half * 0.985f, half * 0.985f}) for (int q = 0; q < 5; ++q) screw(y, 0.02f + 0.1f * static_cast<float>(q), 0.0f);

		// ---- Glare shield: a hood with a rounded lip, in matt cloth
		if (i == 0) {
			constexpr int na = 18, nt = 8;
			auto hood = [&](float a, float t) {
				const float y = lerpf(-1.0f, 1.0f, a), f = smooth01(t), wide = lerpf(w * 0.40f, half * 1.03f, std::pow(t, 0.75f)), arch = 1.0f - y * y * (0.55f + 0.45f * y * y);
				const float base = lerpf(c.sill + 0.005f, top - 0.018f, f), crown = lerpf(c.sill + 0.03f, top + 0.012f, f);
				return st(lerpf(c.front - 0.02f, panel + 0.085f, t), y * wide, lerpf(base, crown, arch));
			};
			for (int p = 0; p < na; ++p)
				for (int q = 0; q < nt; ++q) {
					const float a[2] = {static_cast<float>(p) / na, static_cast<float>(p + 1) / na}, t[2] = {static_cast<float>(q) / nt, static_cast<float>(q + 1) / nt};
					Vec3 pos[4], nrm[4];
					for (int e = 0; e < 4; ++e) {
						const float ca = a[e == 1 || e == 2], ct = t[e >= 2];
						pos[e] = hood(ca, ct);
						const Vec3 v = normalize(cross(hood(ca, std::min(ct + 0.02f, 1.0f)) - hood(ca, std::max(ct - 0.02f, 0.0f)), hood(std::min(ca + 0.02f, 1.0f), ct) - hood(std::max(ca - 0.02f, 0.0f), ct)), {0.0f, 0.0f, 1.0f});
						nrm[e] = v.z < 0.0f ? -v : v;
					}
					b.quadSmooth(pos, nrm, black);
				}
			for (int p = 0; p < na; ++p) { // the lip, and the shade under it
				const Vec3 u = hood(static_cast<float>(p) / na, 1.0f), v = hood(static_cast<float>(p + 1) / na, 1.0f), drop(-0.012f, 0.0f, -0.016f), in(0.10f, 0.0f, -0.012f);
				b.tube(u + drop * 0.5f, v + drop * 0.5f, 0.011f, 0.011f, 8, black, false, false);
				b.quad(u + drop, v + drop, v + in, u + in, {0.0f, 0.0f, -1.0f}, dull(hexColor(0x08090A), 0.95f));
			}
			for (const float y : {-1.0f, 1.0f}) { // shelves beside the hood, down to the sill
				b.quad(st(c.front - 0.02f, y * w * 0.40f, c.sill + 0.005f), st(panel + 0.085f, y * half * 1.03f, top - 0.018f), st(panel + 0.085f, y * w, c.sill - 0.02f), st(c.front, y * w * 0.72f, c.sill - 0.01f), {0.0f, y * 0.4f, 1.0f}, black);
				b.quad(st(panel + 0.085f, y * half * 1.0f, top - 0.018f), st(panel + 0.085f, y * w, c.sill - 0.02f), st(panel, y * w, low), st(panel, y * half, low), {-1.0f, 0.0f, 0.0f}, board);
			}
			for (const float y : {-1.0f, 1.0f}) { // grab handles on the hood
				const Vec3 a = hood(0.5f + y * 0.36f, 0.86f), e = hood(0.5f + y * 0.36f, 0.52f), u(0.0f, 0.0f, 0.035f);
				b.tube(a, a + u, 0.007f, 0.007f, 8, metal);
				b.tube(e, e + u, 0.007f, 0.007f, 8, metal);
				b.tube(a + u, e + u, 0.007f, 0.007f, 8, metal);
			}
		} else b.box(st(panel - 0.12f, 0.0f, (top + low) * 0.5f), {0.115f, half * 1.02f, (top - low) * 0.5f + 0.02f}, black);

		// ---- Side consoles: modules of different height, knobs, guarded switches, lit legends
		for (const float y : {-1.0f, 1.0f}) {
			const float outer = w * 0.97f, inner = std::max(w * 0.60f, 0.27f), high = seat.z - 0.62f, breadth = outer - inner;
			b.box(st(seat.s + 0.02f, y * (outer + inner) * 0.5f, (high + c.floor) * 0.5f), {0.66f, breadth * 0.5f, (high - c.floor) * 0.5f}, wall);
			float s = seat.s - 0.60f;
			for (int n = 0; s < seat.s + 0.42f; ++n) {
				const int seed = n + (y > 0.0f ? 40 : 0) + static_cast<int>(i) * 80;
				const float len = 0.09f + 0.08f * latticeHash(seed, 1, 73), z = high + 0.006f + 0.010f * latticeHash(seed, 2, 73), yc = y * (outer + inner) * 0.5f;
				b.boxTapered(st(s + len * 0.5f, yc, (high + z) * 0.5f), {len * 0.5f - 0.003f, breadth * 0.47f, (z - high) * 0.5f + 0.001f}, 0.97f, 0.97f, plate, plate);
				const int cols = std::max(2, static_cast<int>(len / 0.030f)), rows = breadth > 0.12f ? 3 : 2;
				for (int q = 0; q < cols * rows; ++q) {
					const float ps = s + len * (static_cast<float>(q % cols) + 0.5f) / static_cast<float>(cols), py = yc + breadth * 0.80f * ((static_cast<float>(q / cols) + 0.5f) / static_cast<float>(rows) - 0.5f), what = latticeHash(seed * 7 + q, 3, 74);
					const Vec3 at = st(ps, py, z);
					if (what < 0.30f) turned(b, at, {0.0f, 0.0f, 1.0f}, {{0.0f, 0.0115f}, {0.006f, 0.011f}, {0.007f, 0.009f}, {0.020f, 0.008f}, {0.0215f, 0.0065f}, {0.0215f, 0.0005f}}, 12, [&](size_t) { return key; });
					else if (what < 0.58f) {
						b.tube(at, at + Vec3(0.0f, 0.0f, 0.006f), 0.006f, 0.005f, 8, metal, false, true);
						b.tube(at, at + Vec3(what < 0.44f ? 0.009f : -0.009f, 0.0f, 0.026f), 0.0024f, 0.0040f, 7, metal);
					} else if (what < 0.72f) b.boxTapered(at + Vec3(0.0f, 0.0f, 0.004f), {0.0085f, 0.0085f, 0.004f}, 0.85f, 0.85f, key, what < 0.62f ? lamp_(hexColor(0xFFB040), 0.9f) : key);
					else if (what < 0.76f) b.boxTapered(at + Vec3(0.0f, 0.0f, 0.008f), {0.013f, 0.008f, 0.008f}, 0.7f, 0.9f, dull(hexColor(0xA8281C), 0.45f), dull(hexColor(0xA8281C), 0.45f)); // guarded
					b.quad(at + Vec3(0.0155f, -0.007f, 0.0008f), at + Vec3(0.0155f, 0.007f, 0.0008f), at + Vec3(0.0135f, 0.007f, 0.0008f), at + Vec3(0.0135f, -0.007f, 0.0008f), {0.0f, 0.0f, 1.0f}, lamp_(legend, 0.35f)); // the lit name of each control
				}
				s += len;
			}
		}
		// ---- Stick and throttle, which follow the pilot's hands
		const Paint grip = dull(hexColor(0x17191B), 0.45f);
		const Vec3 foot = c.sideStick ? stickAt - Vec3(0.02f, 0.0f, 0.14f) : st(seat.s - 0.36f, 0.0f, c.floor + 0.05f);
		const float play = c.sideStick ? 0.10f : 0.16f;
		k.moving(Drive::Stick, foot, {0.0f, 1.0f, 0.0f}, 1.0f, play, play, 0.0f, [&](MeshBuilder& m) {
			m.tube(foot, stickAt - Vec3(0.0f, 0.0f, 0.055f), 0.016f, 0.014f, 12, metal);
			turned(m, foot, {0.0f, 0.0f, 1.0f}, {{0.0f, 0.045f}, {0.02f, 0.040f}, {0.03f, 0.030f}, {0.05f, 0.026f}, {0.06f, 0.018f}}, 14, [&](size_t) { return black; });
			turned(m, stickAt - Vec3(0.0f, 0.0f, 0.06f), {0.10f, 0.0f, 1.0f}, {{0.0f, 0.027f}, {0.012f, 0.022f}, {0.05f, 0.018f}, {0.09f, 0.020f}, {0.115f, 0.026f}, {0.128f, 0.022f}, {0.130f, 0.001f}}, 16, [&](size_t) { return grip; });
			m.ellipsoid(stickAt + Vec3(-0.012f, 0.0f, 0.072f), {0.008f, 0.008f, 0.007f}, 8, plain(dull(hexColor(0xA02418), 0.4f)));
			m.tube(stickAt + Vec3(0.006f, 0.014f, 0.068f), stickAt + Vec3(-0.002f, 0.016f, 0.084f), 0.007f, 0.006f, 8, key);
			m.box(stickAt + Vec3(0.026f, 0.0f, 0.030f), {0.005f, 0.005f, 0.014f}, dull(hexColor(0x6A6E70), 0.4f)); // trigger
		});
		k.moving(Drive::Lever, leverAt - Vec3(0.0f, 0.0f, 0.16f), {0.0f, 1.0f, 0.0f}, 1.0f, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			for (const float y : {-0.017f, 0.017f}) {
				m.tube(leverAt + Vec3(0.0f, y, -0.16f), leverAt + Vec3(0.0f, y, -0.02f), 0.007f, 0.007f, 8, metal);
				m.boxTapered(leverAt + Vec3(0.0f, y, 0.0f), {0.040f, 0.016f, 0.024f}, 0.85f, 0.85f, grip, grip);
				m.ellipsoid(leverAt + Vec3(0.030f, y, 0.022f), {0.007f, 0.007f, 0.006f}, 8, plain(metal));
			}
		}, 0.20f);
		// Rudder pedals
		for (const float y : {-0.16f, 0.16f}) {
			b.boxTapered(st(panel - 0.02f, y, c.floor + 0.16f), {0.012f, 0.055f, 0.06f}, 1.0f, 0.9f, metal, metal);
			b.tube(st(panel + 0.02f, y, c.floor + 0.30f), st(panel - 0.02f, y, c.floor + 0.16f), 0.012f, 0.012f, 7, metal);
		}
		if (i > 0 || !c.sight) continue;
		// ---- Head-up display: projector, side plates, a slanted combiner glass and its camera
		const float hudTop = seat.z + 0.05f;
		b.boxTapered(st(panel - 0.035f, 0.0f, top + 0.014f), {0.085f, 0.098f, 0.028f}, 0.86f, 0.92f, plate, plate);
		b.tube(st(panel - 0.01f, 0.0f, top + 0.040f), st(panel - 0.01f, 0.0f, top + 0.046f), 0.062f, 0.058f, 24, black);
		b.tube(st(panel - 0.01f, 0.0f, top + 0.0455f), st(panel - 0.01f, 0.0f, top + 0.0470f), 0.052f, 0.052f, 24, {hexColor(0x122018), 0.6f, 0.04f});
		const Vec3 a = st(panel + 0.03f, 0.0f, top + 0.05f), e = st(panel - 0.10f, 0.0f, hudTop);
		for (const float y : {-1.0f, 1.0f}) {
			b.tube(a + Vec3(0.0f, y * 0.088f, 0.0f), e + Vec3(0.0f, y * 0.088f, 0.0f), 0.0035f, 0.0025f, 8, black);
			b.tube(st(panel - 0.09f, y * 0.088f, top + 0.045f), lerp(a, e, 0.45f) + Vec3(0.0f, y * 0.088f, 0.0f), 0.0035f, 0.0030f, 8, black);
		}
		b.tube(e + Vec3(0.0f, -0.088f, 0.0f), e + Vec3(0.0f, 0.088f, 0.0f), 0.0025f, 0.0025f, 8, black);
		const Paint clear = pane(hexColor(0x7FA08C));
		for (const float s : {-1.0f, 1.0f}) b.quad(a + Vec3(0.0f, -0.085f, 0.0f), a + Vec3(0.0f, 0.085f, 0.0f), e + Vec3(0.0f, 0.085f, 0.0f), e + Vec3(0.0f, -0.085f, 0.0f), Vec3(s, 0.0f, s * 0.6f), clear);
	}
	k.aside = 0.0f;
	b.parent({});
	if (!c.guest) k.info.eye = k.at(c.seats[0].s, c.aside, c.seats[0].z) + Vec3(0.03f, 0.0f, 0.02f);
}

// An engine nozzle made of overlapping petals, which open and close with the throttle. `c` is the centre
// where the petals start; `vectoring` is how far the whole nozzle turns with the elevators.
void petals(Craft& k, float side, const Vec3& c, float r0, float r1, float len, int count, const Color& tone, float glowDepth = 0.75f, float vectoring = 0.0f) {
	MeshBuilder& whole = k.body;
	const bool rough = k.distant;
	const int n = rough ? 10 : count, steps = rough ? 1 : 5;
	auto ring = [&](float a, float t, float r) { return c + Vec3(-t * len, std::cos(a) * r, std::sin(a) * r); };
	auto outer = [&](float t) { return lerpf(r0, r1, t * t * (1.7f - 0.7f * t)); };
	k.info.vectoring = std::max(k.info.vectoring, vectoring);
	k.moving(Drive::Nozzle, c, {0.0f, 1.0f, 0.0f}, side, vectoring, 0.0f, 0.0f, [&](MeshBuilder& b) {
		for (int i = 0; i < n; ++i) {
			const float a0 = kTau * static_cast<float>(i) / static_cast<float>(n), a1 = kTau * static_cast<float>(i + 1) / static_cast<float>(n), gap = (a1 - a0) * 0.10f;
			const float shade = 0.82f + 0.36f * latticeHash(i, count, 21);
			for (int j = 0; j < steps; ++j) {
				const float t0 = static_cast<float>(j) / static_cast<float>(steps), t1 = static_cast<float>(j + 1) / static_cast<float>(steps);
				const Vec3 mid = normalize(ring(0.5f * (a0 + a1), 0.0f, 1.0f) - c);
				auto way = [&](float a) { return Vec3(-(r1 - r0) / len, std::cos(a), std::sin(a)); };
				const Color hue = lerp(tone, kBurnt, t0 * 0.7f) * shade;
				const Vec3 pos[4] = {ring(a0 + gap, t0, outer(t0)), ring(a1 - gap, t0, outer(t0)), ring(a1 - gap, t1, outer(t1)), ring(a0 + gap, t1, outer(t1))};
				const Vec3 nrm[4] = {lerp(way(a0), mid, 0.4f), lerp(way(a1), mid, 0.4f), lerp(way(a1), mid, 0.4f), lerp(way(a0), mid, 0.4f)};
				b.quadSmooth(pos, nrm, hot(hue));
				if (!rough) { // a stiffener along the middle of every petal
					const float am = 0.5f * (a0 + a1), dw = (a1 - a0) * 0.07f, h0 = 0.012f * (1.0f - t0) + 0.004f, h1 = 0.012f * (1.0f - t1) + 0.004f;
					b.quad(ring(am - dw, t0, outer(t0) + h0), ring(am + dw, t0, outer(t0) + h0), ring(am + dw, t1, outer(t1) + h1), ring(am - dw, t1, outer(t1) + h1), mid, hot(hue * 0.85f));
					for (const float e : {-1.0f, 1.0f}) b.quad(ring(am + dw * e, t0, outer(t0) + h0), ring(am + dw * e, t0, outer(t0)), ring(am + dw * e, t1, outer(t1)), ring(am + dw * e, t1, outer(t1) + h1), {0.0f, -std::sin(am) * e, std::cos(am) * e}, hot(hue * 0.5f));
				}
				// Seals between the petals lie deeper.
				b.quad(ring(a1 - gap, t0, outer(t0) - 0.012f), ring(a1 + gap, t0, outer(t0) - 0.012f), ring(a1 + gap, t1, outer(t1) - 0.006f), ring(a1 - gap, t1, outer(t1) - 0.006f), way(a1), hot(hue * 0.30f, 0.5f));
				// Inside, seen from behind
				const float throat = 0.80f, in0 = lerpf(r0 * throat, r1 * 0.95f, t0), in1 = lerpf(r0 * throat, r1 * 0.95f, t1);
				const Vec3 inPos[4] = {ring(a0, t0, in0), ring(a1, t0, in0), ring(a1, t1, in1), ring(a0, t1, in1)}, inNrm[4] = {-way(a0 + gap * 2.0f), -way(a1 - gap * 2.0f), -way(a1 - gap * 2.0f), -way(a0 + gap * 2.0f)};
				b.quadSmooth(inPos, inNrm, hot(lerp(hexColor(0x2B2522), hexColor(0x9A8E80), t1) * shade, 0.55f));
			}
			b.quad(ring(a0, 1.0f, r1), ring(a1, 1.0f, r1), ring(a1, 1.0f, r1 * 0.95f), ring(a0, 1.0f, r1 * 0.95f), {-1.0f, 0.0f, 0.0f}, hot(kBurnt * 0.6f));
		}
	}, 0.0f, 0.10f);
	// Jet pipe, darker towards the turbine
	const float deep = -glowDepth;
	for (int i = 0; i < n; ++i) {
		const float a0 = kTau * static_cast<float>(i) / static_cast<float>(n), a1 = kTau * static_cast<float>(i + 1) / static_cast<float>(n);
		whole.quad(ring(a0, 0.02f, r0 * 0.82f), ring(a1, 0.02f, r0 * 0.82f), ring(a1, deep, r0 * 0.76f), ring(a0, deep, r0 * 0.76f), -normalize(ring(0.5f * (a0 + a1), 0.0f, 1.0f) - c), hot(hexColor(0x3A302B), 0.6f));
	}
	const Vec3 disc = c + Vec3(glowDepth * len, 0.0f, 0.0f);
	whole.tube(disc + Vec3(0.02f, 0.0f, 0.0f), disc, r0 * 0.76f, r0 * 0.76f, std::max(10, whole.parts(24.0f)), lamp_(hexColor(0xE0581E), 0.22f), false, true);
	if (rough) return;
	turned(whole, c, {-1.0f, 0.0f, 0.0f}, {{-0.10f, r0 * 1.015f}, {0.0f, r0 * 1.015f}, {0.05f, r0 * 0.96f}}, 40, [&](size_t) { return hot(tone * 0.7f, 0.4f); }); // the collar that the petals slide under
	for (const float at : {0.46f, 0.22f}) whole.ring(disc - Vec3(0.12f, 0.0f, 0.0f), {1.0f, 0.0f, 0.0f}, r0 * at, 0.024f, 24, 6, dull(hexColor(0x1A1512)));
	for (int i = 0; i < 12; ++i) {
		const float a = kTau * static_cast<float>(i) / 12.0f;
		const Vec3 d(0.0f, std::cos(a), std::sin(a));
		whole.tube(disc - Vec3(0.11f, 0.0f, 0.0f) + d * (r0 * 0.05f), disc - Vec3(0.11f, 0.0f, 0.0f) + d * (r0 * 0.74f), 0.014f, 0.014f, 4, dull(hexColor(0x1A1512)), false, false);
	}
	whole.ellipsoid(disc, {0.20f, r0 * 0.16f, r0 * 0.16f}, 12, plain(dull(hexColor(0x241C18))));
}

// ---- Doors ---------------------------------------------------------------------------------------

// A door cut out of the skin. `on` gives its outer face: a from 0 to 1 across, t from front to back.
using Face = std::function<Vec3(float a, float t)>;
void doorLeaf(MeshBuilder& b, const Face& on, const Vec3& outward, int na, int nt, float thick, const Paint& outside, const Paint& inside) {
	auto normal = [&](float a, float t) {
		const float e = 0.02f, a0 = std::max(a - e, 0.0f), a1 = std::min(a + e, 1.0f), t0 = std::max(t - e, 0.0f), t1 = std::min(t + e, 1.0f);
		const Vec3 n = normalize(cross(on(a1, t) - on(a0, t), on(a, t1) - on(a, t0)), outward);
		return dot(n, outward) < 0.0f ? -n : n;
	};
	for (int i = 0; i < na; ++i)
		for (int j = 0; j < nt; ++j) {
			const float a[2] = {static_cast<float>(i) / static_cast<float>(na), static_cast<float>(i + 1) / static_cast<float>(na)}, t[2] = {static_cast<float>(j) / static_cast<float>(nt), static_cast<float>(j + 1) / static_cast<float>(nt)};
			Vec3 p[4], n[4], q[4], back[4];
			for (int c = 0; c < 4; ++c) {
				const float ca = a[c == 1 || c == 2], ct = t[c >= 2];
				p[c] = on(ca, ct);
				n[c] = normal(ca, ct);
				q[c] = p[c] - n[c] * thick;
				back[c] = -n[c];
			}
			b.quadSmooth(p, n, outside);
			b.quadSmooth(q, back, inside);
			const int edge[4][3] = {{0, 1, j == 0}, {1, 2, i == na - 1}, {2, 3, j == nt - 1}, {3, 0, i == 0}};
			for (const auto& e : edge)
				if (e[2]) b.quad(p[e[0]], p[e[1]], q[e[1]], q[e[0]], (p[e[0]] + p[e[1]]) * 0.5f - (on(0.5f, 0.5f)), outside);
		}
	// Frames on the inner side
	for (int j = 1; j < 5; ++j) {
		const float t = static_cast<float>(j) / 5.0f, w = 0.012f;
		for (int i = 0; i < na; ++i) {
			const float a0 = lerpf(0.06f, 0.94f, static_cast<float>(i) / static_cast<float>(na)), a1 = lerpf(0.06f, 0.94f, static_cast<float>(i + 1) / static_cast<float>(na));
			const Vec3 n = normal(a0, t), in = n * -(thick + 0.018f);
			b.quad(on(a0, t - w) + in, on(a1, t - w) + in, on(a1, t + w) + in, on(a0, t + w) + in, -n, inside);
			for (const float e : {-1.0f, 1.0f}) b.quad(on(a0, t + w * e) + in, on(a1, t + w * e) + in, on(a1, t + w * e) - n * thick, on(a0, t + w * e) - n * thick, {-e, 0.0f, 0.0f}, inside);
		}
	}
}
// A leaf hinged at the side a = 1 (`outer`) or a = 0.
void doorPart(Craft& k, Drive drive, float side, const Face& on, bool outer, float swing, const Vec3& outward, int na, int nt, const Paint& outside, const Paint& inside, float thick = 0.022f) {
	const float h = outer ? 1.0f : 0.0f;
	const Vec3 a = on(h, 0.0f), e = on(h, 1.0f);
	k.moving(drive, a, normalize(a - e), side, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) { doorLeaf(m, on, outward, k.distant ? 1 : na, k.distant ? 2 : nt, thick, outside, inside); }, outer ? swing : -swing);
}

// The mouth of an intake: a lip, a duct that turns dark, and the first stage of the compressor.
void intake(MeshBuilder& b, const Section& mouth, const Section& deep, const Color& lip, float wall = 0.045f) {
	const int n = std::max(12, b.parts(32.0f)), steps = b.parts(5.0f);
	auto inner = [&](float t, float a) {
		Section s;
		s.x = lerpf(mouth.x, deep.x, t);
		s.y = lerpf(mouth.y, deep.y, smooth01(t));
		s.z = lerpf(mouth.z, deep.z, smooth01(t));
		s.w = lerpf(mouth.w - wall, deep.w, t);
		s.top = lerpf(mouth.top - wall, deep.top, t);
		s.bottom = lerpf(mouth.bottom - wall, deep.bottom, t);
		s.shape = lerpf(mouth.shape, deep.shape, t);
		s.rake = lerpf(mouth.rake, 0.0f, t);
		s.skew = lerpf(mouth.skew, 0.0f, t);
		s.curl = lerpf(mouth.curl, 0.0f, t);
		return s.at(a);
	};
	for (int i = 0; i < n; ++i) {
		const float a0 = kTau * static_cast<float>(i) / static_cast<float>(n), a1 = kTau * static_cast<float>(i + 1) / static_cast<float>(n);
		b.quad(mouth.at(a0), mouth.at(a1), inner(0.0f, a1), inner(0.0f, a0), normalize(Vec3(1.0f, -mouth.skew, -mouth.rake)), skinPaint(lip));
		for (int k = 0; k < steps; ++k) {
			const float t0 = static_cast<float>(k) / static_cast<float>(steps), t1 = static_cast<float>(k + 1) / static_cast<float>(steps);
			const Vec3 p0 = inner(t0, a0), p1 = inner(t0, a1), p2 = inner(t1, a1), p3 = inner(t1, a0), hub((p0.x + p2.x) * 0.5f, lerpf(mouth.y, deep.y, t0), lerpf(mouth.z, deep.z, t0));
			const float dim = std::exp(-3.4f * t0);
			b.quad(p0, p1, p2, p3, normalize(hub - (p0 + p2) * 0.5f), dull(lerp(hexColor(0x0A0B0C), hexColor(0xB9BDBE), dim), 0.6f));
		}
	}
	const Vec3 hub(deep.x, deep.y, deep.z);
	const int blades = b.fineness < 0.9f ? 8 : 26;
	for (int i = 0; i < blades; ++i) {
		const float a0 = kTau * static_cast<float>(i) / static_cast<float>(blades), a1 = kTau * static_cast<float>(i + 1) / static_cast<float>(blades);
		b.tri(hub, deep.at(a0), deep.at(a1), {1.0f, 0.0f, 0.0f}, steelPaint(hexColor(i % 2 ? 0x17191B : 0x3C4043), 0.4f));
	}
	b.ellipsoid(hub, {0.22f, deep.w * 0.28f, deep.w * 0.28f}, 8, plain(steelPaint(hexColor(0x2A2D30), 0.5f)));
}

// ---- Landing gear --------------------------------------------------------------------------------

struct Strut { Vec3 up, hub; }; // where it meets the airframe, and the centre of the wheel

void wheel(MeshBuilder& b, const Vec3& hub, float r, float w) {
	const Paint rubber = dull(kTyre, 0.92f), rim = steelPaint(kGearWhite, 0.4f), brake = steelPaint(hexColor(0x54504B), 0.5f);
	const float h = w * 0.5f;
	turned(b, hub, {0.0f, 1.0f, 0.0f}, {{-h * 0.80f, r * 0.62f}, {-h, r * 0.74f}, {-h * 0.94f, r * 0.88f}, {-h * 0.66f, r * 0.97f}, {-h * 0.26f, r}, {-h * 0.22f, r * 0.982f}, {-h * 0.14f, r * 0.982f}, {-h * 0.10f, r}, {h * 0.10f, r}, {h * 0.14f, r * 0.982f}, {h * 0.22f, r * 0.982f}, {h * 0.26f, r}, {h * 0.66f, r * 0.97f}, {h * 0.94f, r * 0.88f}, {h, r * 0.74f}, {h * 0.80f, r * 0.62f}},
		36, [&](size_t) { return rubber; });
	for (const float e : {-1.0f, 1.0f}) {
		turned(b, hub, {0.0f, e, 0.0f}, {{h * 0.80f, r * 0.63f}, {h * 0.86f, r * 0.60f}, {h * 0.52f, r * 0.52f}, {h * 0.46f, r * 0.30f}, {h * 0.80f, r * 0.24f}, {h * 0.84f, r * 0.10f}, {h * 0.84f, 0.001f}}, 28, [&](size_t i) { return i == 3 ? brake : rim; });
		for (int i = 0; i < 9; ++i) { // lightening holes and bolts
			const float t = kTau * static_cast<float>(i) / 9.0f;
			const Vec3 q = hub + Vec3(std::cos(t) * r * 0.415f, e * h * 0.50f, std::sin(t) * r * 0.415f), z = hub + Vec3(std::cos(t + 0.35f) * r * 0.17f, e * h * 0.80f, std::sin(t + 0.35f) * r * 0.17f);
			b.tube(q, q + Vec3(0.0f, e * 0.006f, 0.0f), r * 0.065f, r * 0.065f, 9, dull(kDark), false, true);
			b.tube(z, z + Vec3(0.0f, e * 0.014f, 0.0f), r * 0.025f, r * 0.022f, 6, steelPaint(hexColor(0x8E9294)), false, true);
		}
	}
}

void leg(MeshBuilder& b, const Strut& at, float r, float width, bool twin, bool nose) {
	const Paint white = steelPaint(kGearWhite, 0.42f), chrome = steelPaint(hexColor(0xD4D8DC), 0.10f), hose = dull(hexColor(0x202224), 0.6f), steel = steelPaint(hexColor(0x8C9195), 0.35f);
	const Vec3 up = at.up, hub = at.hub, knee = lerp(up, hub, 0.56f), axis = normalize(hub - up);
	const float thick = clampf(r * 0.21f, 0.05f, 0.14f);
	// Outer cylinder with collars, polished piston
	turned(b, up, axis, {{-0.05f, thick * 0.9f}, {0.0f, thick * 1.35f}, {0.09f, thick * 1.35f}, {0.12f, thick}, {length(knee - up) - 0.07f, thick * 0.94f}, {length(knee - up) - 0.05f, thick * 1.2f}, {length(knee - up), thick * 1.2f}, {length(knee - up) + 0.005f, thick * 0.6f}}, 18, [&](size_t) { return white; });
	b.tube(knee, hub, thick * 0.62f, thick * 0.62f, 16, chrome);
	b.tube(up + Vec3(0.0f, -thick * 2.6f, 0.0f), up + Vec3(0.0f, thick * 2.6f, 0.0f), thick * 0.7f, thick * 0.7f, 12, white); // trunnion
	// Drag brace and retraction jack
	const Vec3 low = lerp(up, hub, 0.48f);
	b.tube(up + Vec3(0.62f, 0.0f, 0.04f), low, thick * 0.42f, thick * 0.42f, 10, white);
	b.tube(up + Vec3(-0.45f, thick, 0.03f), lerp(up, hub, 0.30f), thick * 0.45f, thick * 0.45f, 10, steel);
	b.tube(up + Vec3(-0.18f, thick * 0.5f, -0.06f), lerp(up, hub, 0.30f), thick * 0.24f, thick * 0.24f, 8, chrome);
	// Torque links behind the piston
	const Vec3 elbow = lerp(up, hub, 0.74f) + Vec3(-0.17f - thick, 0.0f, 0.0f);
	for (const float y : {-0.035f, 0.035f}) {
		b.tube(lerp(up, hub, 0.54f) + Vec3(-thick, y, 0.0f), elbow + Vec3(0.0f, y * 0.4f, 0.0f), 0.016f, 0.013f, 7, white);
		b.tube(elbow + Vec3(0.0f, y * 0.4f, 0.0f), hub + Vec3(-thick * 0.6f, y, 0.05f), 0.013f, 0.016f, 7, white);
	}
	// Brake lines
	Vec3 last = up + Vec3(-thick, thick, -0.05f);
	for (int i = 1; i <= 8; ++i) {
		const float t = static_cast<float>(i) / 8.0f;
		const Vec3 next = lerp(up, hub, 0.08f + 0.86f * t) + Vec3(-thick * (1.0f + 0.5f * std::sin(t * 9.0f)), thick * (0.9f + 0.5f * std::sin(t * 7.0f)), 0.0f);
		b.tube(last, next, 0.009f, 0.009f, 6, hose, false, false);
		last = next;
	}
	const float reach = twin ? width * 1.25f : width * 0.5f + 0.02f;
	b.tube(hub - Vec3(0.0f, reach, 0.0f), hub + Vec3(0.0f, reach, 0.0f), r * 0.10f, r * 0.10f, 12, steel);
	if (twin) for (const float y : {-0.75f, 0.75f}) wheel(b, hub + Vec3(0.0f, y * width, 0.0f), r, width);
	else { // a fork over the single wheel
		wheel(b, hub, r, width);
		const Vec3 crown = hub - axis * (r + 0.05f);
		for (const float y : {-1.0f, 1.0f}) b.tube(crown + Vec3(0.0f, y * thick * 0.4f, 0.0f), hub + Vec3(0.0f, y * reach, 0.0f), thick * 0.5f, thick * 0.36f, 9, white);
	}
	if (nose) { // landing and taxi lights
		const Vec3 lampAt = lerp(up, hub, 0.40f) + Vec3(thick + 0.05f, 0.0f, 0.0f);
		b.tube(lampAt - Vec3(0.05f, 0.0f, 0.0f), lampAt + Vec3(0.02f, 0.0f, 0.0f), 0.045f, 0.075f, 14, white, true, false);
		b.tube(lampAt + Vec3(0.012f, 0.0f, 0.0f), lampAt + Vec3(0.018f, 0.0f, 0.0f), 0.07f, 0.07f, 14, lamp_(hexColor(0xFFF4DC), 7.0f), false, true);
	}
}

// Legs that fold together, their doors and the well behind. Worked out when the skin is finished, since the doors follow it.
void gear(Craft& k, float side, const std::vector<Strut>& legs, float r, float width, bool twin, const Color& colour, bool backward = false) {
	if (k.distant) return;
	Craft* const craft = &k;
	k.later.push_back([craft, side, legs, r, width, twin, colour, backward]() {
		Craft& c = *craft;
		const bool nose = std::fabs(legs[0].up.y) < 0.01f;
		float s0 = 1e9f, s1 = -1e9f, yLow = 1e9f, yHigh = -1e9f, top = 0.0f;
		for (const Strut& q : legs) {
			const float l = distance(q.up, q.hub), s = -q.up.x, half = twin ? width * 1.35f : width * 0.62f;
			s0 = std::min(s0, backward ? s - 0.35f : s - l - r * 0.96f);
			s1 = std::max(s1, backward ? s + l + r * 0.96f : s + 0.35f);
			yLow = std::min(yLow, std::min(q.up.y, q.hub.y) - half);
			yHigh = std::max(yHigh, std::max(q.up.y, q.hub.y) + half);
			top = q.up.z;
			c.moving(Drive::Leg, q.up, {0.0f, 1.0f, 0.0f}, side, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) { leg(m, q, r, width, twin, nose); }, backward ? 1.72f : -1.72f);
		}
		// The skin over the well, as a grid of heights
		constexpr int na = 6, nt = 8;
		const Underside skin(c, s0, s1, nose ? 0.0f : yLow, yHigh, top - 0.75f);
		std::vector<float> z, sorted;
		for (int j = 0; j <= nt; ++j)
			for (int i = 0; i <= na; ++i) z.push_back(skin.at(lerpf(s0, s1, static_cast<float>(j) / nt), std::fabs(lerpf(yLow, yHigh, static_cast<float>(i) / na)), top));
		sorted = z;
		std::sort(sorted.begin(), sorted.end());
		const float usual = sorted[sorted.size() / 2];
		for (float& v : z) v = clampf(v, usual - 0.22f, usual + 0.22f);
		for (int pass = 0; pass < 8; ++pass) // no steps: a door is one smooth sheet
			for (int j = 0; j <= nt; ++j)
				for (int i = 0; i <= na; ++i) {
					float& v = z[static_cast<size_t>(j * (na + 1) + i)];
					if (i > 0) v = std::min(v, z[static_cast<size_t>(j * (na + 1) + i - 1)] + (yHigh - yLow) / na * 0.8f);
					if (i < na) v = std::min(v, z[static_cast<size_t>(j * (na + 1) + i + 1)] + (yHigh - yLow) / na * 0.8f);
					if (j > 0) v = std::min(v, z[static_cast<size_t>((j - 1) * (na + 1) + i)] + 0.10f);
					if (j < nt) v = std::min(v, z[static_cast<size_t>((j + 1) * (na + 1) + i)] + 0.10f);
				}
		auto on = [&](float a, float t, float lift) {
			const float x = clampf(a, 0.0f, 1.0f) * na, y = clampf(t, 0.0f, 1.0f) * nt;
			const int i = std::min(static_cast<int>(x), na - 1), j = std::min(static_cast<int>(y), nt - 1);
			auto h = [&](int p, int q) { return z[static_cast<size_t>(q * (na + 1) + p)]; };
			const float fx = x - static_cast<float>(i), fy = y - static_cast<float>(j);
			return st(lerpf(s0, s1, t), lerpf(yLow, yHigh, a), lerpf(lerpf(h(i, j), h(i + 1, j), fx), lerpf(h(i, j + 1), h(i + 1, j + 1), fx), fy) - lift);
		};
		const Vec3 down(0.0f, 0.0f, -1.0f);
		const Paint outside = skinPaint(colour), inside = dull(kGearWhite, 0.55f);
		const float split = nose ? 0.5f : 0.36f;
		doorPart(c, Drive::LegDoor, side, [&](float a, float t) { return on(lerpf(split + 0.01f, 1.0f, a), t, 0.007f); }, true, 1.65f, down, 4, 8, outside, inside);
		doorPart(c, Drive::LegDoor, side, [&](float a, float t) { return on(lerpf(0.0f, split - 0.01f, a), t, 0.007f); }, false, 1.75f, down, 4, 8, outside, inside);
		c.moving(Drive::LegWell, Vec3(), {0.0f, 1.0f, 0.0f}, side, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			for (int j = 0; j < nt; ++j)
				for (int i = 0; i < na; ++i) {
					const float a0 = lerpf(0.03f, 0.97f, static_cast<float>(i) / na), a1 = lerpf(0.03f, 0.97f, static_cast<float>(i + 1) / na), t0 = lerpf(0.02f, 0.98f, static_cast<float>(j) / nt), t1 = lerpf(0.02f, 0.98f, static_cast<float>(j + 1) / nt);
					m.quad(on(a0, t0, 0.004f), on(a1, t0, 0.004f), on(a1, t1, 0.004f), on(a0, t1, 0.004f), down, dull(hexColor((i + j) % 2 ? 0x0B0C0D : 0x101213), 0.95f));
				}
		});
	});
}
void gear(Craft& k, float side, const Vec3& up, const Vec3& hub, float r, float width, bool twin, const Color& colour) { gear(k, side, std::vector<Strut>{{up, hub}}, r, width, twin, colour); }

void pylon(MeshBuilder& b, float s, float y, float zWing, float len, float drop, const Color& c) {
	b.loft({{-s, y, zWing - drop * 0.5f, 0.01f, drop * 0.5f, drop * 0.5f, 6.0f, 0.5f}, {-s - 0.25f, y, zWing - drop * 0.5f, 0.055f, drop * 0.5f, drop * 0.5f, 5.0f, 0.3f}, {-s - len * 0.7f, y, zWing - drop * 0.5f, 0.055f, drop * 0.5f, drop * 0.5f, 5.0f}, {-s - len, y, zWing - drop * 0.4f, 0.01f, drop * 0.4f, drop * 0.3f, 6.0f}},
		2, b.parts(10.0f), plain(skinPaint(c)));
}

// ---- Markings ------------------------------------------------------------------------------------

// Flat shapes laid on a curved surface. `on` gives a point just above the surface for coordinates in metres.
using Sheet = std::function<Vec3(float a, float b)>;

void stencil(MeshBuilder& b, const std::string& text, const Sheet& on, const Vec3& outward, float size, const Color& c) {
	// Block letters on a grid of 3 by 5, row by row, the look of aircraft serials.
	static const struct { char ch; const char* dots; } font[] = {
		{'0', "111101101101111"}, {'1', "010110010010111"}, {'2', "111001111100111"}, {'3', "111001111001111"}, {'4', "101101111001001"}, {'5', "111100111001111"},
		{'6', "111100111101111"}, {'7', "111001010010010"}, {'8', "111101111101111"}, {'9', "111101111001111"}, {'A', "010101111101101"}, {'F', "111100111100100"}, {'L', "100100100100111"}};
	const Paint p = dull(c, 0.55f);
	float x = 0.0f;
	for (const char ch : text) {
		for (const auto& g : font) {
			if (g.ch != ch) continue;
			for (int k = 0; k < 15; ++k) {
				if (g.dots[k] != '1') continue;
				const float x0 = x + size * static_cast<float>(k % 3) / 5.0f, z0 = -size * static_cast<float>(k / 3) / 5.0f, e = size / 5.0f;
				b.quad(on(x0, z0), on(x0 + e, z0), on(x0 + e, z0 - e), on(x0, z0 - e), outward, p);
			}
		}
		x += size * 0.8f;
	}
}

// The badge of Lantern Flight, a lamp in a ring, or the Authority's stamped square.
void badge(MeshBuilder& b, const Sheet& on, const Vec3& outward, float r, bool lantern, const Color& c) {
	const Paint p = dull(c, 0.55f);
	constexpr int n = 28;
	for (int i = 0; i < n; ++i) {
		const float a0 = kTau * static_cast<float>(i) / static_cast<float>(n), a1 = kTau * static_cast<float>(i + 1) / static_cast<float>(n);
		auto ring = [&](float a, float k) {
			const float q = lantern ? 1.0f : 1.0f / std::max(std::fabs(std::cos(a)), std::fabs(std::sin(a))) * 0.85f;
			return on(std::cos(a) * r * k * q, std::sin(a) * r * k * q);
		};
		b.quad(ring(a0, 1.0f), ring(a1, 1.0f), ring(a1, 0.82f), ring(a0, 0.82f), outward, p);
	}
	if (lantern) {
		b.quad(on(-0.22f * r, -0.42f * r), on(0.22f * r, -0.42f * r), on(0.36f * r, 0.05f * r), on(-0.36f * r, 0.05f * r), outward, p);
		b.tri(on(-0.36f * r, 0.05f * r), on(0.36f * r, 0.05f * r), on(0.0f, 0.62f * r), outward, p);
	} else {
		for (const float z : {-0.32f, 0.0f, 0.32f}) b.quad(on(-0.5f * r, (z - 0.08f) * r), on(0.5f * r, (z - 0.08f) * r), on(0.5f * r, (z + 0.08f) * r), on(-0.5f * r, (z + 0.08f) * r), outward, p);
	}
}

// A sheet on one side of a foil: `a` runs back along the chord (forward if `way` is -1), `b` outwards along the span.
Sheet onFoil(const Foil& f, float v, float u, float side, float way = 1.0f) {
	return [&f, v, u, side, way](float along, float up) {
		const float a = along * way;
		const WingStation w = f.station(v);
		const float span = std::max(length(Vec3(0.0f, f.st.back().le.y - f.st.front().le.y, f.st.back().le.z - f.st.front().le.z)), 0.1f) / static_cast<float>(f.st.size() - 1);
		const float at = v + up / span;
		// Stay at the same station while the chord changes along the span.
		const WingStation q = f.station(at);
		const float back = (q.le.x - (w.le.x - u * w.chord - a)) / std::max(q.chord, 0.01f);
		return f.spot(at, back, side) + f.normal(at, clampf(back, 0.02f, 0.98f), side) * (0.004f + 0.005f * q.chord);
	};
}

// ---- Weapons -------------------------------------------------------------------------------------

void blades(MeshBuilder& b, const Vec3& c, float r, float x0, float x1, float span, float tipFrom, float tipTo, float turn, const Paint& p, int count = 4) {
	for (int i = 0; i < count; ++i) {
		const float a = turn + kTau * static_cast<float>(i) / static_cast<float>(count);
		const Vec3 d(0.0f, std::cos(a), std::sin(a)), n(0.0f, -d.z, d.y);
		const Vec3 r0 = c + Vec3(x0, 0.0f, 0.0f) + d * r, r1 = c + Vec3(x1, 0.0f, 0.0f) + d * r, t0 = c + Vec3(tipFrom, 0.0f, 0.0f) + d * span, t1 = c + Vec3(tipTo, 0.0f, 0.0f) + d * span;
		for (const float s : {-1.0f, 1.0f}) b.quad(r0 + n * (0.008f * s), r1 + n * (0.008f * s), t1 + n * (0.004f * s), t0 + n * (0.004f * s), n * s, p);
	}
}

void body(MeshBuilder& b, const Vec3& c, float len, float r, float noseLen, const Paint& nose, const Paint& tube, bool blunt = false) {
	const int n = std::max(6, b.parts(14.0f));
	const float x0 = c.x + len * 0.5f;
	const int steps = b.parts(4.0f);
	for (int i = 0; i < steps; ++i) {
		const float t0 = static_cast<float>(i) / static_cast<float>(steps), t1 = static_cast<float>(i + 1) / static_cast<float>(steps);
		auto prof = [&](float t) { return r * (blunt ? std::sqrt(std::max(0.0f, 1.0f - (1.0f - t) * (1.0f - t))) : std::pow(t, 0.62f)); };
		b.tube({x0 - noseLen * t0, c.y, c.z}, {x0 - noseLen * t1, c.y, c.z}, prof(t0), prof(t1), n, nose, false, false);
	}
	b.tube({x0 - noseLen, c.y, c.z}, {c.x - len * 0.5f, c.y, c.z}, r, r, n, tube, false, true);
}

} // namespace

void buildStore(MeshBuilder& b, Store s, const Vec3& c) {
	const Paint grey = dull(hexColor(0xA9AEB1), 0.45f), white = dull(hexColor(0xDDDEDA), 0.4f), metal = steelPaint(hexColor(0x9A9EA2), 0.35f), dark = dull(hexColor(0x4B5054), 0.5f), glassy = dull(hexColor(0x15181B), 0.08f), olive = dull(hexColor(0x5B5F46), 0.65f);
	const float q = kPi * 0.25f;
	const bool fine = b.fineness > 0.9f;
	auto band = [&](float x, float w, float r, const Color& col) { if (fine) b.tube(c + Vec3(x, 0.0f, 0.0f), c + Vec3(x - w, 0.0f, 0.0f), r * 1.01f, r * 1.01f, 14, dull(col, 0.5f), false, false); };
	switch (s) {
	case Store::Aim9: // 3.02 m long, 0.127 m thick
		body(b, c, 3.02f, 0.0635f, 0.14f, glassy, grey, true);
		blades(b, c, 0.06f, 1.18f, 0.98f, 0.17f, 1.08f, 0.99f, q, dark);
		blades(b, c, 0.06f, -1.02f, -1.46f, 0.22f, -1.22f, -1.46f, q, grey);
		band(0.75f, 0.06f, 0.0635f, hexColor(0xC9A227)); band(-0.35f, 0.06f, 0.0635f, hexColor(0x7A5230));
		break;
	case Store::Aim120: // 3.66 m, 0.178 m
		body(b, c, 3.66f, 0.089f, 0.52f, white, grey);
		blades(b, c, 0.086f, 0.18f, -0.20f, 0.26f, -0.12f, -0.20f, q, grey);
		blades(b, c, 0.086f, -1.42f, -1.74f, 0.32f, -1.60f, -1.78f, q, grey);
		band(0.92f, 0.07f, 0.089f, hexColor(0xC9A227)); band(-0.5f, 0.07f, 0.089f, hexColor(0x7A5230));
		break;
	case Store::Meteor: // 3.65 m, 0.178 m, with two ramjet intakes under the body
		body(b, c, 3.65f, 0.089f, 0.55f, white, grey);
		for (const float y : {-1.0f, 1.0f}) b.boxTapered(c + Vec3(-0.75f, y * 0.095f, -0.075f), {0.95f, 0.035f, 0.045f}, 0.96f, 0.9f, grey, grey);
		blades(b, c, 0.086f, -1.40f, -1.72f, 0.30f, -1.56f, -1.76f, q, grey);
		break;
	case Store::R73: // 2.93 m, 0.165 m
		body(b, c, 2.93f, 0.0825f, 0.20f, glassy, white, true);
		blades(b, c, 0.08f, 1.16f, 1.04f, 0.16f, 1.10f, 1.05f, q, grey);
		blades(b, c, 0.08f, 0.94f, 0.70f, 0.20f, 0.80f, 0.71f, q, dark);
		blades(b, c, 0.08f, -0.92f, -1.42f, 0.255f, -1.12f, -1.40f, q, white);
		break;
	case Store::R77: // 3.6 m, 0.2 m, with grid fins
		body(b, c, 3.6f, 0.10f, 0.55f, white, white);
		blades(b, c, 0.09f, 0.35f, -0.75f, 0.20f, 0.10f, -0.75f, q, white);
		for (int i = 0; i < 4; ++i) {
			const float a = q + kPi * 0.5f * static_cast<float>(i);
			const Vec3 d(0.0f, std::cos(a), std::sin(a)), n(0.0f, -d.z, d.y);
			for (int k = 0; k < (fine ? 5 : 2); ++k) {
				const Vec3 at = c + Vec3(-1.62f, 0.0f, 0.0f) + d * (0.12f + 0.055f * static_cast<float>(k));
				for (const float e : {-1.0f, 1.0f}) b.quad(at + n * 0.09f, at - n * 0.09f, at - n * 0.09f + Vec3(-0.05f, 0.0f, 0.0f), at + n * 0.09f + Vec3(-0.05f, 0.0f, 0.0f), d * e, dark);
			}
			for (const float y : {-0.09f, -0.03f, 0.03f, 0.09f})
				for (const float e : {-1.0f, 1.0f}) b.quad(c + Vec3(-1.62f, 0.0f, 0.0f) + n * y + d * 0.1f, c + Vec3(-1.67f, 0.0f, 0.0f) + n * y + d * 0.1f, c + Vec3(-1.67f, 0.0f, 0.0f) + n * y + d * 0.35f, c + Vec3(-1.62f, 0.0f, 0.0f) + n * y + d * 0.35f, n * e, dark);
		}
		break;
	case Store::R33: // 4.15 m, 0.38 m
		body(b, c, 4.15f, 0.19f, 0.95f, white, white);
		blades(b, c, 0.18f, -0.35f, -1.45f, 0.42f, -1.05f, -1.45f, q, white);
		blades(b, c, 0.18f, -1.62f, -2.02f, 0.55f, -1.85f, -2.05f, q, white);
		break;
	case Store::Jdam: // 3.88 m, 0.46 m
		body(b, c, 3.88f, 0.23f, 0.95f, olive, olive);
		b.tube(c + Vec3(-1.05f, 0.0f, 0.0f), c + Vec3(-1.94f, 0.0f, 0.0f), 0.24f, 0.16f, std::max(6, b.parts(14.0f)), dull(hexColor(0x7C8078), 0.55f));
		blades(b, c, 0.18f, -1.45f, -1.92f, 0.44f, -1.66f, -1.94f, q, dull(hexColor(0x7C8078), 0.55f));
		blades(b, c, 0.22f, 0.75f, -0.45f, 0.30f, 0.60f, -0.40f, q, olive);
		band(1.05f, 0.08f, 0.23f, hexColor(0xC9A227));
		break;
	case Store::R60: // 2.09 m, 0.12 m
		body(b, c, 2.09f, 0.06f, 0.16f, glassy, white, true);
		blades(b, c, 0.055f, 0.92f, 0.84f, 0.10f, 0.88f, 0.84f, q, dark);
		blades(b, c, 0.055f, 0.74f, 0.50f, 0.155f, 0.58f, 0.50f, q, grey);
		blades(b, c, 0.055f, -0.42f, -0.98f, 0.195f, -0.86f, -1.00f, q, white);
		band(0.35f, 0.05f, 0.06f, hexColor(0xC9A227));
		break;
	case Store::Fab500: { // 2.47 m, 0.40 m; a plain bomb with a pointed nose and a boat tail
		const int n = std::max(8, b.parts(22.0f));
		auto at = [&](float x, float r) { return Section{c.x + x, c.y, c.z, r, r, r, 2.0f}; };
		b.loft({at(1.235f, 0.02f), at(1.10f, 0.075f), at(0.85f, 0.145f), at(0.50f, 0.190f), at(0.20f, 0.20f), at(-0.45f, 0.20f), at(-0.85f, 0.155f), at(-1.22f, 0.085f)}, b.parts(6.0f), n, plain(dull(hexColor(0x60665F), 0.55f)));
		blades(b, c, 0.12f, -0.72f, -1.22f, 0.275f, -0.95f, -1.235f, q, dull(hexColor(0x60665F), 0.55f));
		if (fine) for (const float x : {0.125f, -0.125f}) b.ring(c + Vec3(x, 0.0f, 0.215f), {0.0f, 1.0f, 0.0f}, 0.03f, 0.009f, 14, 6, metal);
		band(0.72f, 0.03f, 0.172f, hexColor(0x9A9EA2));
		break;
	}
	case Store::Kab500: // 3.0 m, 0.40 m; steered by satellite, with strakes along the body
		body(b, c, 3.0f, 0.20f, 0.62f, dull(hexColor(0xD9DAD4), 0.4f), grey);
		blades(b, c, 0.19f, 0.70f, -0.55f, 0.29f, 0.45f, -0.50f, q, grey);
		blades(b, c, 0.18f, -1.02f, -1.48f, 0.375f, -1.20f, -1.50f, q, dark);
		band(0.72f, 0.05f, 0.20f, hexColor(0xC9A227));
		break;
	case Store::Kh101: { // 7.45 m; a flattened body, wings that have swung out, the engine hanging below
		const Paint shell = dull(hexColor(0xB4B9BA), 0.5f);
		auto at = [&](float x, float w, float h) { return Section{c.x + x, c.y, c.z, w, h, h, 2.8f}; };
		b.loft({at(3.72f, 0.02f, 0.02f), at(3.45f, 0.17f, 0.11f), at(2.9f, 0.30f, 0.20f), at(2.0f, 0.37f, 0.26f), at(-2.4f, 0.37f, 0.27f), at(-3.3f, 0.25f, 0.20f), at(-3.72f, 0.12f, 0.12f)}, b.parts(6.0f), std::max(8, b.parts(24.0f)), plain(shell));
		for (const float y : {-1.0f, 1.0f}) {
			for (const float e : {-1.0f, 1.0f}) {
				b.quad(c + Vec3(0.30f, y * 0.30f, 0.02f * e), c + Vec3(-0.22f, y * 0.30f, 0.02f * e), c + Vec3(-0.72f, y * 1.55f, 0.008f * e), c + Vec3(-0.42f, y * 1.55f, 0.008f * e), {0.0f, 0.0f, e}, shell);
				b.quad(c + Vec3(-3.05f, y * 0.22f, 0.012f * e), c + Vec3(-3.45f, y * 0.20f, 0.012f * e), c + Vec3(-3.65f, y * 0.72f, 0.006f * e), c + Vec3(-3.40f, y * 0.72f, 0.006f * e), {0.0f, 0.0f, e}, shell);
			}
		}
		for (const float e : {-1.0f, 1.0f}) b.quad(c + Vec3(-3.0f, 0.012f * e, 0.18f), c + Vec3(-3.5f, 0.012f * e, 0.16f), c + Vec3(-3.65f, 0.006f * e, 0.66f), c + Vec3(-3.38f, 0.006f * e, 0.66f), {0.0f, e, 0.0f}, shell);
		b.tube(c + Vec3(-2.0f, 0.0f, -0.42f), c + Vec3(-3.0f, 0.0f, -0.40f), 0.17f, 0.13f, std::max(8, b.parts(18.0f)), metal);
		break;
	}
	case Store::B8: { // B-8M1, 2.76 m, 0.52 m, with twenty rockets
		const int n = std::max(10, b.parts(28.0f));
		const Paint shell = dull(hexColor(0x8D968F), 0.5f), front = dull(hexColor(0x6F7671), 0.5f);
		b.tube(c + Vec3(1.18f, 0.0f, 0.0f), c + Vec3(1.38f, 0.0f, 0.0f), 0.26f, 0.225f, n, shell, false, true);
		b.tube(c + Vec3(1.18f, 0.0f, 0.0f), c + Vec3(-0.85f, 0.0f, 0.0f), 0.26f, 0.26f, n, shell);
		b.tube(c + Vec3(-0.85f, 0.0f, 0.0f), c + Vec3(-1.38f, 0.0f, 0.0f), 0.26f, 0.15f, n, shell, false, true);
		if (fine) {
			for (int i = 0; i < 20; ++i) {
				const bool inner = i >= 13;
				const float a = inner ? kTau * static_cast<float>(i - 13) / 7.0f : kTau * static_cast<float>(i) / 13.0f, r = inner ? 0.088f : 0.178f;
				const Vec3 m = c + Vec3(1.381f, std::cos(a) * r, std::sin(a) * r);
				b.tube(m, m + Vec3(0.004f, 0.0f, 0.0f), 0.036f, 0.034f, 12, dull(kDark), false, true);
				b.ellipsoid(m, {0.030f, 0.020f, 0.020f}, 8, plain(front));
			}
			for (const float x : {0.55f, -0.30f}) band(x, 0.03f, 0.26f, hexColor(0x6A726C));
		}
		break;
	}
	case Store::Drop800: { // PTB-800, 800 litres, 4.9 m
		auto at = [&](float x, float r) { return Section{c.x + x, c.y, c.z, r, r, r, 2.0f}; };
		b.loft({at(2.45f, 0.01f), at(2.2f, 0.11f), at(1.6f, 0.225f), at(0.8f, 0.27f), at(-0.6f, 0.27f), at(-1.6f, 0.19f), at(-2.45f, 0.03f)}, b.parts(5.0f), std::max(8, b.parts(24.0f)), plain(skinPaint(hexColor(0x8D968F), 0.5f)));
		blades(b, c, 0.10f, -1.65f, -2.25f, 0.33f, -1.95f, -2.30f, q, skinPaint(hexColor(0x8D968F), 0.5f));
		break;
	}
	case Store::Tank: { // a drop tank of 600 gallons, 6.3 m
		const int n = std::max(8, b.parts(18.0f));
		b.loft({{c.x + 3.15f, c.y, c.z, 0.01f, 0.01f, 0.01f, 2.0f}, {c.x + 2.4f, c.y, c.z, 0.24f, 0.24f, 0.24f, 2.0f}, {c.x + 1.2f, c.y, c.z, 0.40f, 0.40f, 0.40f, 2.0f}, {c.x - 1.2f, c.y, c.z, 0.40f, 0.40f, 0.40f, 2.0f}, {c.x - 3.15f, c.y, c.z, 0.05f, 0.05f, 0.05f, 2.0f}},
			b.parts(4.0f), n, plain(skinPaint(hexColor(0x6F7579))));
		break;
	}
	}
	(void)metal;
}

namespace {

// ---- F-16C ---------------------------------------------------------------------------------------
// 15.03 m long, span 9.45 m, height 5.09 m; leading edges swept 40 degrees, aerofoil NACA 64A204.

void buildF16(Craft& k) {
	const Color top = hexColor(0x5E666C), side = hexColor(0x8A9296), under = hexColor(0x9DA5A8), nose = hexColor(0x7B8386);
	auto grey = [=](const Vec3& p, const Vec3& n) {
		if (n.z < -0.35f) return under;
		// The darker grey covers the front and the middle of the upper side, with a soft wavy edge.
		const float wave = noise2(p.x * 0.55f, p.y * 0.55f, 3) * 1.1f;
		const float d = std::min(-3.0f - p.x + wave, p.x + 10.9f + wave) * 0.5f, high = (p.z - 0.10f) * 2.0f + n.z * 1.2f - 0.55f;
		return lerp(side, top, smoothstep(-0.16f, 0.16f, std::min(d, high)));
	};
	Skin hull;
	hull.ribs = {oval(0.52f, 0.0f, 0.012f, 0.012f, 0.012f, 9), oval(0.80f, 0.0f, 0.10f, 0.095f, 0.095f, 9), oval(1.25f, 0.005f, 0.225f, 0.21f, 0.21f, 9), oval(1.95f, 0.012f, 0.37f, 0.345f, 0.345f, 9), oval(2.65f, 0.02f, 0.475f, 0.43f, 0.43f, 9),
		rib(3.35f, {{0.0f, 0.525f}, {0.06f, 0.522f}, {0.12f, 0.515f}, {0.40f, 0.37f}, {0.565f, 0.08f}, {0.55f, -0.14f}, {0.46f, -0.30f}, {0.26f, -0.42f}, {0.0f, -0.46f}}),
		rib(3.62f, {{0.0f, 0.545f}, {0.13f, 0.54f}, {0.27f, 0.52f}, {0.46f, 0.36f}, {0.59f, 0.09f}, {0.57f, -0.13f}, {0.48f, -0.30f}, {0.27f, -0.43f}, {0.0f, -0.465f}}),
		rib(4.05f, {{0.0f, 0.555f}, {0.20f, 0.55f}, {0.40f, 0.52f}, {0.54f, 0.35f}, {0.62f, 0.12f}, {0.60f, -0.08f}, {0.50f, -0.28f}, {0.28f, -0.43f}, {0.0f, -0.465f}}),
		rib(4.55f, {{0.0f, 0.56f}, {0.24f, 0.55f}, {0.455f, 0.52f}, {0.59f, 0.34f}, {0.675f, 0.155f}, {0.62f, -0.02f}, {0.52f, -0.26f}, {0.30f, -0.43f}, {0.0f, -0.465f}}, 0.6f),
		rib(5.2f, {{0.0f, 0.56f}, {0.25f, 0.555f}, {0.465f, 0.53f}, {0.61f, 0.33f}, {0.82f, 0.15f}, {0.65f, 0.04f}, {0.56f, -0.24f}, {0.34f, -0.43f}, {0.0f, -0.47f}}, 1.0f),
		rib(6.15f, {{0.0f, 0.58f}, {0.20f, 0.58f}, {0.39f, 0.565f}, {0.61f, 0.355f}, {1.03f, 0.11f}, {0.70f, 0.02f}, {0.62f, -0.25f}, {0.42f, -0.46f}, {0.0f, -0.50f}}, 1.0f),
		rib(6.95f, {{0.0f, 0.835f}, {0.06f, 0.832f}, {0.12f, 0.815f}, {0.56f, 0.44f}, {1.19f, 0.07f}, {0.74f, -0.01f}, {0.70f, -0.26f}, {0.50f, -0.49f}, {0.0f, -0.52f}}, 1.0f),
		rib(7.7f, {{0.0f, 0.845f}, {0.15f, 0.82f}, {0.29f, 0.72f}, {0.62f, 0.42f}, {1.27f, 0.045f}, {0.80f, -0.05f}, {0.76f, -0.28f}, {0.60f, -0.50f}, {0.0f, -0.55f}}, 1.0f),
		rib(9.0f, {{0.0f, 0.835f}, {0.17f, 0.80f}, {0.33f, 0.69f}, {0.68f, 0.37f}, {1.25f, 0.03f}, {0.86f, -0.07f}, {0.80f, -0.30f}, {0.60f, -0.55f}, {0.0f, -0.60f}}, 1.0f),
		rib(10.5f, {{0.0f, 0.80f}, {0.18f, 0.77f}, {0.36f, 0.66f}, {0.68f, 0.36f}, {1.22f, 0.03f}, {0.90f, -0.08f}, {0.78f, -0.34f}, {0.50f, -0.56f}, {0.0f, -0.62f}}, 1.0f),
		rib(11.8f, {{0.0f, 0.76f}, {0.18f, 0.73f}, {0.36f, 0.62f}, {0.64f, 0.36f}, {1.18f, 0.03f}, {0.92f, -0.07f}, {0.72f, -0.36f}, {0.44f, -0.56f}, {0.0f, -0.62f}}, 1.0f),
		rib(13.0f, {{0.0f, 0.70f}, {0.18f, 0.67f}, {0.36f, 0.58f}, {0.60f, 0.34f}, {1.15f, 0.04f}, {0.94f, -0.05f}, {0.64f, -0.34f}, {0.36f, -0.55f}, {0.0f, -0.61f}}, 1.0f),
		rib(13.95f, {{0.0f, 0.61f}, {0.20f, 0.575f}, {0.38f, 0.47f}, {0.55f, 0.26f}, {0.64f, 0.02f}, {0.61f, -0.12f}, {0.50f, -0.34f}, {0.28f, -0.53f}, {0.0f, -0.59f}}, 0.4f)};
	hull.creases = 1U << 4;
	hull.cuts = {-2.65f, -3.37f, -6.93f, -5.9f};
	const Vec2 pitHole(3.36f, 6.94f);
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > pitHole.x && s < pitHole.y && q.u < 2.0f) return hole();
		if (s < 2.65f) return skinPaint(nose, 0.52f);
		if (s < 3.9f && q.u < 2.6f) return dull(hexColor(0x2E3336), 0.7f);
		return skinPaint(grey(q.p, q.n));
	};
	const auto section = [=](const Vec3& p, const Vec3& n) { return skinPaint(grey(p, n)); };

	Foil wing;
	wing.st = {ws(7.42f, 1.0f, 0.02f, 4.15f, 0.04f), ws(8.09f, 1.8f, 0.02f, 3.48f, 0.04f), ws(9.55f, 3.54f, 0.02f, 2.02f, 0.04f), ws(10.46f, 4.62f, 0.02f, 1.11f, 0.04f)};
	Foil tail;
	tail.st = {ws(12.32f, 1.13f, 0.02f, 2.28f, 0.045f), ws(13.44f, 2.47f, -0.215f, 1.02f, 0.035f), ws(13.86f, 2.79f, -0.27f, 0.58f, 0.03f)};
	tail.up = normalize(Vec3(0.0f, 0.174f, 0.985f));
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(10.35f, 0.0f, 0.70f, 3.28f, 0.05f), ws(13.10f, 0.0f, 3.20f, 1.05f, 0.032f)};
	fin.cuts = {0.896f, 0.928f};
	Foil fillet;
	fillet.up = fin.up;
	fillet.st = {ws(8.75f, 0.0f, 0.72f, 3.6f, 0.035f), ws(10.55f, 0.0f, 0.99f, 1.5f, 0.06f)};
	const SkinFn wingPaint = [=](const SkinSpot& q) { return skinPaint(q.n.z < 0.0f ? under : (q.u < 0.035f ? side : grey(q.p, q.n))); };
	const SkinFn finPaint = [=](const SkinSpot& q) {
		if (q.v > 0.928f) return skinPaint(teal, 0.5f);
		if (q.v > 0.896f) return skinPaint(saffron, 0.5f);
		return skinPaint(side);
	};

	k.both([&](MeshBuilder& b, float side_) {
		b.skin(hull, 0.16f, 4.8f, hullPaint);
		// Shelves beside the nozzle, which open as speed brakes
		b.loft({{-12.9f, 0.84f, 0.04f, 0.30f, 0.14f, 0.12f, 4.0f}, {-13.7f, 0.84f, 0.035f, 0.29f, 0.12f, 0.11f, 4.0f}, {-14.5f, 0.83f, 0.03f, 0.27f, 0.03f, 0.03f, 4.0f}}, b.parts(3.0f), b.parts(18.0f), section);
		b.foil(wing, 0.0f, 0.25f, 0.0f, 1.0f, 3.0f, 12.0f, wingPaint);
		b.foil(wing, 0.25f, 2.0f, 0.0f, 0.77f, 4.0f, 10.0f, wingPaint);
		b.foil(wing, 2.0f, 3.0f, 0.0f, 1.0f, 4.0f, 12.0f, wingPaint);
		k.flap(wing, 0.25f, 2.0f, 0.77f, side_, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(13.5f, 1.12f, 0.02f), {0.0f, 1.0f, 0.0f}, side_, 0.38f, 0.16f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 3.0f, 10.0f, wingPaint); });
		// Ventral fins
		Foil keel;
		keel.st = {ws(11.35f, 0.52f, -0.47f, 1.55f, 0.03f), ws(11.72f, 0.68f, -1.02f, 1.0f, 0.025f)};
		keel.up = normalize(Vec3(0.0f, 0.96f, 0.28f));
		b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 2.0f, 6.0f, all(skinPaint(under)));
		// Missiles: one on each wing tip, two under each wing
		b.loft({{-10.0f, 4.70f, 0.02f, 0.01f, 0.02f, 0.02f, 3.0f}, {-10.3f, 4.70f, 0.02f, 0.045f, 0.06f, 0.06f, 4.0f}, {-12.5f, 4.70f, 0.02f, 0.045f, 0.06f, 0.06f, 4.0f}, {-12.75f, 4.70f, 0.02f, 0.02f, 0.03f, 0.03f, 4.0f}}, 2, b.parts(8.0f), section);
		buildStore(b, Store::Aim120, st(11.15f, 4.86f, 0.02f));
		pylon(b, 9.95f, 3.95f, -0.02f, 1.5f, 0.20f, under);
		buildStore(b, Store::Aim9, st(10.75f, 3.95f, -0.30f));
		pylon(b, 8.95f, 2.85f, -0.02f, 2.2f, 0.30f, under);
		buildStore(b, Store::Aim120, st(9.95f, 2.85f, -0.43f));
		if (!k.distant) {
			b.tube(st(10.2f, 4.60f, 0.06f), st(10.34f, 4.60f, 0.06f), 0.025f, 0.02f, 6, lamp_(side_ > 0.0f ? hexColor(0x30FF80) : hexColor(0xFF3020), 6.0f));
			// Static dischargers
			for (const float y : {3.9f, 4.2f, 4.5f}) b.tube(wing.spot(2.0f + (y - 3.54f) / 1.08f, 1.0f, 0.0f), wing.spot(2.0f + (y - 3.54f) / 1.08f, 1.0f, 0.0f) - Vec3(0.13f, 0.0f, 0.0f), 0.005f, 0.003f, 4, dull(kDark));
			stencil(b, "LF", onFoil(fin, 0.58f, side_ > 0.0f ? 0.52f : 0.20f, 1.0f, -side_), {0.0f, 1.0f, 0.0f}, 0.42f, hexColor(0x3A4044));
			badge(b, onFoil(wing, 2.4f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.34f, true, hexColor(0x444B50));
			// Gun port on the left, probes at the nose
			if (side_ < 0.0f) {
				b.tube(st(4.85f, 0.66f, 0.30f), st(5.05f, 0.60f, 0.30f), 0.045f, 0.045f, 8, dull(kDark));
				b.boxTapered(st(5.35f, 0.60f, 0.31f), {0.5f, 0.04f, 0.10f}, 0.9f, 0.7f, hot(hexColor(0x55595C)), hot(hexColor(0x55595C)));
			}
			b.tube(st(2.95f, 0.50f, -0.02f), st(3.12f, 0.53f, -0.04f), 0.012f, 0.03f, 6, steelPaint(hexColor(0x9AA0A4)));
		}
		gear(k, side_, st(9.85f, 0.62f, -0.72f), st(9.95f, 1.18f, -1.52f), 0.33f, 0.22f, false, under);
	});
	gear(k, 1.0f, st(6.2f, 0.0f, -0.90f), st(6.35f, 0.0f, -1.62f), 0.23f, 0.15f, false, under);

	MeshBuilder& b = k.body;
	const Section mouth{-5.02f, 0.0f, -0.77f, 0.63f, 0.25f, 0.28f, 2.7f, -0.10f};
	b.loft({mouth, {-5.6f, 0.0f, -0.76f, 0.66f, 0.27f, 0.30f, 2.8f, -0.05f}, {-7.4f, 0.0f, -0.70f, 0.74f, 0.34f, 0.36f, 3.2f}, {-9.0f, 0.0f, -0.63f, 0.74f, 0.33f, 0.36f, 3.0f}, {-10.6f, 0.0f, -0.50f, 0.70f, 0.32f, 0.31f, 2.7f}, {-12.2f, 0.0f, -0.40f, 0.58f, 0.22f, 0.27f, 2.4f}, {-13.4f, 0.0f, -0.35f, 0.40f, 0.12f, 0.21f, 2.2f}},
		b.parts(5.0f), b.parts(34.0f), section, false, true);
	intake(b, mouth, {-7.6f, 0.0f, -0.36f, 0.42f, 0.42f, 0.42f, 2.0f}, hexColor(0x8F979A));
	b.foil(fin, 0.0f, 0.03f, 0.0f, 1.0f, 1.0f, 10.0f, finPaint);
	b.foil(fin, 0.03f, 0.84f, 0.0f, 0.74f, 6.0f, 10.0f, finPaint);
	b.foil(fin, 0.84f, 1.0f, 0.0f, 1.0f, 8.0f, 12.0f, finPaint);
	b.foil(fillet, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 8.0f, finPaint);
	k.flap(fin, 0.03f, 0.84f, 0.74f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	b.loft({{-11.6f, 0.0f, 0.78f, 0.05f, 0.05f, 0.1f, 2.5f}, {-12.3f, 0.0f, 0.78f, 0.135f, 0.17f, 0.2f, 2.5f}, {-14.0f, 0.0f, 0.74f, 0.13f, 0.17f, 0.2f, 2.5f}, {-14.5f, 0.0f, 0.74f, 0.06f, 0.10f, 0.1f, 2.5f}}, b.parts(3.0f), b.parts(12.0f), section);
	petals(k, 1.0f, st(13.9f, 0.0f, 0.01f), 0.585f, 0.455f, 1.05f, 16, hexColor(0x6D6A66));

	Canopy c;
	c.crown = {{3.36f, 0.53f}, {3.62f, 0.735f}, {4.0f, 0.97f}, {4.5f, 1.17f}, {5.0f, 1.245f}, {5.6f, 1.215f}, {6.3f, 1.06f}, {6.94f, 0.842f}};
	c.bows = {{5.88f, 5.98f}};
	c.sillFrame = 0.32f;
	c.tint = hexColor(0x9A8456);
	c.frame = skinPaint(top);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.5f; p.back = 6.0f; p.halfWidth = 0.42f; p.sill = 0.50f; p.floor = -0.32f;
	p.panelTop = 0.63f;
	p.seats = {{4.98f, 0.95f}};
	p.sideStick = true;
	pit(k, p);
	b.tube(st(0.0f, 0.0f, 0.0f), st(0.56f, 0.0f, 0.0f), 0.008f, 0.018f, 8, steelPaint(hexColor(0x8E9498)));
	if (!k.distant) {
		for (const float s : {3.05f, 3.13f, 3.21f}) b.box(st(s, 0.0f, 0.51f + (s - 3.05f) * 0.2f), {0.02f, 0.012f, 0.05f}, dull(hexColor(0x51585C)));
		b.boxTapered(st(8.4f, 0.0f, 0.90f), {0.12f, 0.012f, 0.08f}, 0.6f, 1.0f, dull(kDark), dull(kDark));
	}
	k.info.nozzles = {k.at(14.85f, 0.0f, 0.01f)};
	k.info.nozzleRadius = 0.43f;
	k.info.wingtips = {k.at(11.6f, 4.75f, 0.02f), k.at(11.6f, -4.75f, 0.02f)};
	k.info.rails = {k.at(9.9f, 2.85f, -0.6f), k.at(9.9f, -2.85f, -0.6f)};
	k.info.gun = k.at(4.7f, -0.66f, 0.30f);
	k.info.ground = -1.85f;
}

// ---- Shared by the types below --------------------------------------------------------------------

using Tone = std::function<Color(const Vec3& p, const Vec3& n)>;
PaintFn bodyPaint(const Tone& t, float rough = 0.46f, float metal = 0.0f) { return [=](const Vec3& p, const Vec3& n) { return skinPaint(t(p, n), rough, metal); }; }
SkinFn foilPaint(const Tone& t, float rough = 0.46f, float metal = 0.0f) { return [=](const SkinSpot& q) { return skinPaint(t(q.p, q.n), rough, metal); }; }

// Lights, wicks and the like that every fighter carries.
void trimmings(Craft& k, MeshBuilder& b, const Foil& wing, float lastFrom, float side) {
	if (k.distant) return;
	const float tip = static_cast<float>(wing.st.size() - 1);
	const Vec3 edge = wing.spot(tip, 0.02f, 0.0f);
	b.ellipsoid(edge, {0.07f, 0.035f, 0.025f}, 8, plain(lamp_(side > 0.0f ? hexColor(0x30FF80) : hexColor(0xFF3020), 6.0f)));
	for (int i = 0; i < 4; ++i) {
		const Vec3 p = wing.spot(lerpf(lastFrom, tip - 0.02f, static_cast<float>(i) / 3.0f), 1.0f, 0.0f);
		b.tube(p + Vec3(0.02f, 0.0f, 0.0f), p - Vec3(0.13f, 0.0f, 0.0f), 0.006f, 0.003f, 4, dull(kDark));
	}
}
void nozzles(Craft& k, float s, float y, float z, float r) {
	k.info.nozzles.push_back(k.at(s, y, z));
	k.info.nozzles.push_back(k.at(s, -y, z));
	k.info.nozzleRadius = r;
}
// A slit between two panels that carries an antenna, a scoop or a probe.
void blade(MeshBuilder& b, float s, float y, float z, float len, float high, const Color& c) { b.boxTapered(st(s, y, z + high * 0.5f), {len * 0.5f, 0.012f, high * 0.5f}, 0.55f, 0.8f, dull(c), dull(c)); }

// ---- Eurofighter Typhoon --------------------------------------------------------------------------
// 15.96 m long, span 10.95 m, height 5.28 m; a delta swept 53 degrees with foreplanes ahead of it.

void buildTyphoon(Craft& k) {
	const Color top = hexColor(0x8C959B), under = hexColor(0x9CA5AA), nose = hexColor(0x7E878D);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(under, top, smoothstep(-0.5f, 0.1f, n.z + 0.15f * noise2(p.x, p.y, 4))); };
	Skin hull;
	hull.ribs = {oval(0.0f, -0.12f, 0.012f, 0.012f, 0.012f, 9), oval(0.35f, -0.11f, 0.13f, 0.125f, 0.125f, 9), oval(1.0f, -0.09f, 0.315f, 0.30f, 0.30f, 9), oval(1.9f, -0.06f, 0.49f, 0.455f, 0.46f, 9),
		rib(2.85f, {{0.0f, 0.475f}, {0.05f, 0.473f}, {0.10f, 0.465f}, {0.42f, 0.30f}, {0.59f, 0.0f}, {0.56f, -0.25f}, {0.43f, -0.45f}, {0.22f, -0.55f}, {0.0f, -0.575f}}),
		rib(3.4f, {{0.0f, 0.505f}, {0.17f, 0.50f}, {0.345f, 0.475f}, {0.55f, 0.27f}, {0.65f, -0.02f}, {0.61f, -0.28f}, {0.47f, -0.48f}, {0.24f, -0.58f}, {0.0f, -0.60f}}),
		rib(4.4f, {{0.0f, 0.545f}, {0.23f, 0.54f}, {0.465f, 0.515f}, {0.64f, 0.29f}, {0.73f, 0.0f}, {0.69f, -0.28f}, {0.55f, -0.50f}, {0.30f, -0.61f}, {0.0f, -0.63f}}),
		rib(5.4f, {{0.0f, 0.60f}, {0.22f, 0.595f}, {0.44f, 0.57f}, {0.71f, 0.33f}, {0.85f, 0.03f}, {0.81f, -0.28f}, {0.63f, -0.52f}, {0.34f, -0.63f}, {0.0f, -0.65f}}),
		rib(6.35f, {{0.0f, 0.985f}, {0.075f, 0.98f}, {0.15f, 0.955f}, {0.66f, 0.52f}, {0.94f, 0.06f}, {0.91f, -0.30f}, {0.73f, -0.55f}, {0.40f, -0.66f}, {0.0f, -0.68f}}),
		rib(7.5f, {{0.0f, 1.005f}, {0.16f, 0.975f}, {0.32f, 0.86f}, {0.76f, 0.47f}, {0.99f, 0.05f}, {0.97f, -0.36f}, {0.86f, -0.63f}, {0.50f, -0.74f}, {0.0f, -0.76f}}),
		rib(9.5f, {{0.0f, 0.98f}, {0.18f, 0.94f}, {0.36f, 0.82f}, {0.80f, 0.45f}, {1.01f, 0.04f}, {0.99f, -0.40f}, {0.89f, -0.73f}, {0.52f, -0.87f}, {0.0f, -0.89f}}),
		rib(11.5f, {{0.0f, 0.90f}, {0.18f, 0.87f}, {0.38f, 0.76f}, {0.80f, 0.43f}, {1.0f, 0.02f}, {0.98f, -0.38f}, {0.87f, -0.69f}, {0.50f, -0.83f}, {0.0f, -0.85f}}),
		rib(13.2f, {{0.0f, 0.79f}, {0.20f, 0.765f}, {0.42f, 0.67f}, {0.79f, 0.41f}, {0.965f, 0.0f}, {0.92f, -0.35f}, {0.78f, -0.59f}, {0.46f, -0.69f}, {0.0f, -0.68f}}),
		rib(14.65f, {{0.0f, 0.55f}, {0.22f, 0.56f}, {0.46f, 0.52f}, {0.76f, 0.34f}, {0.90f, 0.0f}, {0.85f, -0.28f}, {0.68f, -0.44f}, {0.42f, -0.48f}, {0.0f, -0.42f}})};
	hull.cuts = {-1.9f, -2.87f, -6.33f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 2.86f && s < 6.34f && q.u < 2.0f) return hole();
		if (s < 1.9f) return skinPaint(nose, 0.55f);
		return skinPaint(tone(q.p, q.n));
	};
	const PaintFn section = bodyPaint(tone);
	const SkinFn wingPaint = foilPaint(tone);
	Foil wing;
	wing.st = {ws(6.95f, 0.92f, -0.30f, 6.85f, 0.036f), ws(9.02f, 2.48f, -0.32f, 4.62f, 0.036f), ws(11.35f, 4.24f, -0.34f, 2.10f, 0.036f), ws(12.75f, 5.30f, -0.35f, 0.58f, 0.04f)};
	Foil fore;
	fore.st = {ws(3.55f, 0.60f, -0.10f, 1.52f, 0.05f), ws(5.15f, 1.98f, -0.42f, 0.42f, 0.04f)};
	fore.up = normalize(Vec3(0.0f, 0.23f, 0.97f));
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(10.15f, 0.0f, 0.82f, 4.15f, 0.045f), ws(12.98f, 0.0f, 3.24f, 1.38f, 0.032f)};
	fin.cuts = {0.90f, 0.935f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.935f ? teal : (q.v > 0.90f ? saffron : tone(q.p, {0.0f, 1.0f, 0.0f})), 0.46f); };

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.16f, 4.8f, hullPaint);
		// Flaperons run along the whole trailing edge, in two pieces.
		b.foil(wing, 0.0f, 1.0f, 0.0f, 0.84f, 4.0f, 12.0f, wingPaint);
		b.foil(wing, 1.0f, 2.0f, 0.0f, 0.74f, 4.0f, 11.0f, wingPaint);
		b.foil(wing, 2.0f, 3.0f, 0.0f, 1.0f, 3.0f, 11.0f, wingPaint);
		k.flap(wing, 0.05f, 1.0f, 0.84f, side, Drive::Flap, 0.10f, 0.26f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 2.0f, 0.74f, side, Drive::Flap, 0.10f, 0.32f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(4.55f, 0.6f, -0.10f), {0.0f, 1.0f, -0.23f}, side, -0.42f, 0.0f, 0.0f, [&](MeshBuilder& m) { m.foil(fore, 0.0f, 1.0f, 0.0f, 1.0f, 4.0f, 9.0f, wingPaint); });
		// Pods on the wing tips
		b.loft({{-10.85f, 5.36f, -0.35f, 0.01f, 0.01f, 0.01f, 2.0f}, {-11.3f, 5.36f, -0.35f, 0.095f, 0.105f, 0.105f, 2.2f}, {-13.6f, 5.36f, -0.35f, 0.11f, 0.12f, 0.12f, 2.4f}, {-14.5f, 5.36f, -0.35f, 0.05f, 0.05f, 0.05f, 2.0f}}, b.parts(4.0f), b.parts(14.0f), section);
		// Strakes beside the cockpit
		Foil strake;
		strake.st = {ws(5.1f, 0.78f, 0.17f, 1.0f, 0.03f), ws(5.65f, 1.08f, 0.21f, 0.4f, 0.03f)};
		b.foil(strake, 0.0f, 1.0f, 0.0f, 1.0f, 2.0f, 6.0f, wingPaint);
		petals(k, side, st(14.45f, 0.445f, 0.02f), 0.435f, 0.355f, 1.25f, 15, hexColor(0x5F5A55));
		pylon(b, 10.95f, 3.95f, -0.38f, 1.7f, 0.22f, under);
		buildStore(b, Store::Aim9, st(12.0f, 3.95f, -0.66f));
		pylon(b, 9.75f, 3.05f, -0.38f, 2.3f, 0.28f, under);
		buildStore(b, Store::Meteor, st(11.1f, 3.05f, -0.76f));
		buildStore(b, Store::Meteor, st(9.6f, 0.83f, -0.93f));
		buildStore(b, Store::Aim120, st(12.9f, 0.72f, -0.80f));
		trimmings(k, b, wing, 2.1f, side);
		if (!k.distant) {
			stencil(b, "LF", onFoil(fin, 0.50f, side > 0.0f ? 0.50f : 0.22f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.46f, hexColor(0x596268));
			badge(b, onFoil(wing, 1.75f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.42f, true, hexColor(0x5C656B));
			badge(b, [&](float x, float z) { const Vec3 p = hull.spot(-7.1f - x * side * -1.0f, 3.62f - z * 1.9f); return p + hull.normal(p.x, 3.62f) * 0.008f; }, {0.0f, 1.0f, 0.3f}, 0.20f, true, hexColor(0x5C656B));
		}
		gear(k, side, st(10.05f, 1.25f, -0.40f), st(10.15f, 1.75f, -1.68f), 0.36f, 0.24f, false, under);
	});
	gear(k, 1.0f, st(6.8f, 0.0f, -1.0f), st(6.95f, 0.0f, -1.79f), 0.25f, 0.18f, false, under);
	MeshBuilder& b = k.body;
	// The chin intake is one wide smile, split in the middle.
	Section mouth{-6.02f, 0.0f, -0.99f, 0.98f, 0.27f, 0.30f, 3.0f, 0.62f};
	mouth.curl = 0.20f;
	Section mid{-7.4f, 0.0f, -0.92f, 1.0f, 0.34f, 0.32f, 3.4f, 0.2f};
	mid.curl = 0.14f;
	b.loft({mouth, mid, {-9.4f, 0.0f, -0.72f, 0.99f, 0.5f, 0.36f, 3.6f}, {-11.6f, 0.0f, -0.62f, 0.93f, 0.4f, 0.32f, 3.2f}, {-13.6f, 0.0f, -0.45f, 0.72f, 0.3f, 0.26f, 2.8f}}, b.parts(5.0f), b.parts(40.0f), section, false, true);
	intake(b, mouth, {-8.3f, 0.0f, -0.55f, 0.86f, 0.36f, 0.36f, 3.0f}, hexColor(0x8C959B));
	b.boxTapered(st(6.65f, 0.0f, -1.0f), {0.62f, 0.028f, 0.29f}, 1.0f, 1.0f, skinPaint(under), skinPaint(under));
	b.foil(fin, 0.0f, 0.86f, 0.0f, 0.72f, 6.0f, 12.0f, finPaint);
	b.foil(fin, 0.86f, 1.0f, 0.0f, 1.0f, 8.0f, 12.0f, finPaint);
	k.flap(fin, 0.02f, 0.86f, 0.72f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	// Air scoop at the foot of the fin
	const Section scoop{-9.55f, 0.0f, 1.06f, 0.11f, 0.09f, 0.10f, 2.6f, 0.3f};
	b.loft({scoop, {-10.4f, 0.0f, 1.04f, 0.12f, 0.12f, 0.16f, 2.6f}, {-11.8f, 0.0f, 1.0f, 0.06f, 0.1f, 0.2f, 2.4f}}, b.parts(4.0f), b.parts(14.0f), section, false, true);
	intake(b, scoop, {-9.9f, 0.0f, 1.05f, 0.05f, 0.05f, 0.05f, 2.0f}, under, 0.02f);

	Canopy c;
	c.crown = {{2.86f, 0.48f}, {3.2f, 0.73f}, {3.65f, 0.97f}, {4.2f, 1.15f}, {4.8f, 1.225f}, {5.5f, 1.17f}, {6.33f, 0.99f}};
	c.bows = {{3.95f, 4.03f}, {5.75f, 5.83f}};
	c.sillFrame = 0.34f;
	c.tint = hexColor(0x8E9C9C);
	c.frame = skinPaint(top);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.0f; p.back = 5.7f; p.halfWidth = 0.43f; p.sill = 0.49f; p.floor = -0.36f;
	p.panelTop = 0.62f;
	p.seats = {{4.72f, 0.94f}};
	pit(k, p);
	if (!k.distant) {
		b.ellipsoid(st(2.72f, -0.24f, 0.45f), {0.15f, 0.11f, 0.13f}, 12, plain({hexColor(0x14181C), 0.3f, 0.06f})); // infrared sensor
		b.tube(st(-0.42f, 0.0f, -0.12f), st(0.05f, 0.0f, -0.12f), 0.006f, 0.014f, 6, steelPaint(hexColor(0x8E9498)));
		blade(b, 7.6f, 0.0f, 0.99f, 0.26f, 0.16f, kDark);
	}
	nozzles(k, 15.55f, 0.445f, 0.02f, 0.33f);
	k.info.wingtips = {k.at(13.6f, 5.40f, -0.35f), k.at(13.6f, -5.40f, -0.35f)};
	k.info.rails = {k.at(10.9f, 3.05f, -0.9f), k.at(10.9f, -3.05f, -0.9f)};
	k.info.gun = k.at(6.6f, 0.85f, 0.15f);
	k.info.ground = -2.04f;
}

// ---- F-15E ----------------------------------------------------------------------------------------
// 19.43 m long, span 13.05 m, height 5.63 m; two seats, leading edges swept 45 degrees.

void buildF15(Craft& k) {
	const Color dark = hexColor(0x50585F), light = hexColor(0x5C656C);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(light, dark, smoothstep(-0.4f, 0.2f, n.z + 0.2f * noise2(p.x * 0.7f, p.y, 4))); };
	Skin hull;
	hull.ribs = {oval(0.0f, -0.26f, 0.012f, 0.012f, 0.012f, 9), oval(0.4f, -0.25f, 0.17f, 0.165f, 0.165f, 9), oval(1.2f, -0.20f, 0.41f, 0.40f, 0.40f, 9), oval(2.2f, -0.13f, 0.58f, 0.55f, 0.55f, 9),
		rib(3.6f, {{0.0f, 0.50f}, {0.05f, 0.498f}, {0.10f, 0.49f}, {0.47f, 0.30f}, {0.70f, -0.06f}, {0.66f, -0.37f}, {0.49f, -0.61f}, {0.25f, -0.72f}, {0.0f, -0.74f}}),
		rib(4.3f, {{0.0f, 0.58f}, {0.21f, 0.575f}, {0.42f, 0.55f}, {0.63f, 0.33f}, {0.77f, -0.01f}, {0.72f, -0.36f}, {0.54f, -0.63f}, {0.28f, -0.75f}, {0.0f, -0.77f}}),
		rib(5.5f, {{0.0f, 0.65f}, {0.25f, 0.645f}, {0.50f, 0.62f}, {0.71f, 0.37f}, {0.84f, 0.02f}, {0.78f, -0.36f}, {0.58f, -0.65f}, {0.30f, -0.77f}, {0.0f, -0.79f}}),
		rib(7.0f, {{0.0f, 0.70f}, {0.23f, 0.695f}, {0.47f, 0.67f}, {0.73f, 0.44f}, {0.88f, 0.07f}, {0.82f, -0.33f}, {0.61f, -0.65f}, {0.31f, -0.77f}, {0.0f, -0.79f}}),
		rib(7.85f, {{0.0f, 1.09f}, {0.075f, 1.085f}, {0.15f, 1.06f}, {0.74f, 0.66f}, {1.02f, 0.38f}, {0.86f, -0.20f}, {0.66f, -0.62f}, {0.36f, -0.75f}, {0.0f, -0.77f}}, 0.6f),
		rib(8.9f, {{0.0f, 1.09f}, {0.20f, 1.05f}, {0.42f, 0.95f}, {0.98f, 0.69f}, {1.72f, 0.52f}, {1.05f, 0.10f}, {0.78f, -0.55f}, {0.42f, -0.72f}, {0.0f, -0.75f}}, 1.0f),
		rib(11.0f, {{0.0f, 0.97f}, {0.24f, 0.94f}, {0.50f, 0.85f}, {1.05f, 0.65f}, {1.78f, 0.48f}, {1.05f, 0.05f}, {0.76f, -0.50f}, {0.42f, -0.66f}, {0.0f, -0.70f}}, 1.0f),
		rib(13.2f, {{0.0f, 0.86f}, {0.26f, 0.84f}, {0.54f, 0.77f}, {1.08f, 0.61f}, {1.78f, 0.44f}, {1.0f, 0.0f}, {0.70f, -0.36f}, {0.40f, -0.50f}, {0.0f, -0.54f}}, 1.0f),
		rib(15.4f, {{0.0f, 0.72f}, {0.28f, 0.71f}, {0.58f, 0.67f}, {1.10f, 0.54f}, {1.74f, 0.38f}, {0.95f, -0.05f}, {0.60f, -0.22f}, {0.30f, -0.30f}, {0.0f, -0.32f}}, 1.0f),
		rib(17.2f, {{0.0f, 0.42f}, {0.28f, 0.47f}, {0.60f, 0.53f}, {1.06f, 0.44f}, {1.62f, 0.26f}, {0.95f, -0.05f}, {0.50f, -0.10f}, {0.26f, -0.12f}, {0.0f, -0.10f}}, 1.0f)};
	hull.creases = 1U << 4;
	hull.cuts = {-2.2f, -3.62f, -7.83f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.61f && s < 7.84f && q.u < 2.0f) return hole();
		if (s < 2.2f) return skinPaint(hexColor(0x474E54), 0.55f);
		if (s < 3.95f && q.u < 2.6f) return dull(hexColor(0x25292C), 0.7f);
		return skinPaint(tone(q.p, q.n));
	};
	const PaintFn section = bodyPaint(tone);
	const SkinFn wingPaint = foilPaint(tone);
	Foil wing;
	wing.st = {ws(8.75f, 1.70f, 0.42f, 5.62f, 0.05f), ws(10.25f, 3.20f, 0.40f, 4.42f, 0.045f), ws(11.95f, 4.90f, 0.37f, 3.06f, 0.035f), ws(12.98f, 5.93f, 0.35f, 2.24f, 0.03f), ws(14.0f, 6.525f, 0.34f, 1.24f, 0.03f)};
	Foil tail;
	tail.st = {ws(15.55f, 1.98f, 0.16f, 3.10f, 0.045f), ws(16.62f, 2.90f, 0.16f, 2.25f, 0.04f), ws(16.32f, 2.92f, 0.16f, 2.56f, 0.035f), ws(17.88f, 4.28f, 0.16f, 1.22f, 0.03f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(14.45f, 1.92f, 0.30f, 3.45f, 0.05f), ws(16.72f, 1.92f, 3.38f, 0.98f, 0.04f)};
	fin.cuts = {0.88f, 0.92f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.92f ? teal : (q.v > 0.88f ? saffron : tone(q.p, {0.0f, 1.0f, 0.0f}))); };

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.17f, 4.8f, hullPaint);
		// Box intakes: the upper lip reaches far forward
		const Section mouth{-6.72f, 1.29f, -0.12f, 0.455f, 0.62f, 0.62f, 9.0f, 0.86f};
		b.loft({mouth, {-7.9f, 1.29f, -0.12f, 0.46f, 0.63f, 0.63f, 8.0f, 0.3f}, {-9.4f, 1.27f, -0.13f, 0.52f, 0.62f, 0.63f, 5.0f}, {-12.0f, 1.12f, -0.13f, 0.63f, 0.56f, 0.60f, 3.0f}, {-14.6f, 0.90f, -0.08f, 0.66f, 0.54f, 0.58f, 2.3f}, {-17.3f, 0.665f, 0.02f, 0.585f, 0.565f, 0.565f, 2.0f}},
			b.parts(6.0f), b.parts(32.0f), section, false, false);
		intake(b, mouth, {-9.6f, 1.15f, -0.10f, 0.42f, 0.42f, 0.42f, 2.0f}, dark);
		b.box(st(6.6f, 0.86f, -0.02f), {0.55f, 0.02f, 0.45f}, skinPaint(light));
		// Conformal tanks hug the sides
		b.loft({{-7.75f, 1.80f, -0.10f, 0.02f, 0.10f, 0.15f, 2.2f}, {-8.6f, 1.88f, -0.14f, 0.26f, 0.40f, 0.42f, 2.6f}, {-11.0f, 1.90f, -0.18f, 0.38f, 0.48f, 0.46f, 2.8f}, {-13.6f, 1.82f, -0.14f, 0.36f, 0.42f, 0.42f, 2.6f}, {-15.6f, 1.62f, 0.0f, 0.10f, 0.16f, 0.18f, 2.2f}}, b.parts(5.0f), b.parts(22.0f), section);
		// Booms that carry the tail
		b.loft({{-13.4f, 1.72f, 0.25f, 0.18f, 0.18f, 0.2f, 3.0f}, {-15.6f, 1.72f, 0.18f, 0.30f, 0.20f, 0.26f, 3.0f}, {-17.8f, 1.72f, 0.16f, 0.26f, 0.16f, 0.18f, 3.0f}, {-18.75f, 1.76f, 0.16f, 0.14f, 0.07f, 0.07f, 3.0f}}, b.parts(4.0f), b.parts(18.0f), section);
		b.foil(wing, 0.0f, 0.08f, 0.0f, 1.0f, 1.0f, 12.0f, wingPaint);
		b.foil(wing, 0.08f, 0.96f, 0.0f, 0.77f, 4.0f, 11.0f, wingPaint);
		b.foil(wing, 0.96f, 1.1f, 0.0f, 1.0f, 2.0f, 12.0f, wingPaint);
		b.foil(wing, 1.1f, 2.0f, 0.0f, 0.77f, 4.0f, 11.0f, wingPaint);
		b.foil(wing, 2.0f, 4.0f, 0.0f, 1.0f, 3.0f, 12.0f, wingPaint);
		k.flap(wing, 0.08f, 0.96f, 0.77f, side, Drive::Flap, 0.0f, 0.10f, 0.0f, wingPaint);
		k.flap(wing, 1.1f, 2.0f, 0.77f, side, Drive::Flap, 0.0f, 0.38f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(17.3f, 1.95f, 0.16f), {0.0f, 1.0f, 0.0f}, side, 0.38f, 0.15f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 3.0f, 0.0f, 1.0f, 3.0f, 10.0f, wingPaint); });
		b.foil(fin, 0.0f, 0.16f, 0.0f, 1.0f, 6.0f, 10.0f, finPaint);
		b.foil(fin, 0.16f, 0.62f, 0.0f, 0.68f, 6.0f, 9.0f, finPaint);
		b.foil(fin, 0.62f, 1.0f, 0.0f, 1.0f, 8.0f, 10.0f, finPaint);
		k.flap(fin, 0.16f, 0.62f, 0.68f, side, Drive::Rudder, 0.0f, 0.0f, -0.45f, finPaint);
		const float pod = side > 0.0f ? 0.075f : 0.12f;
		b.loft({{-16.45f, 1.92f, 3.44f, 0.01f, 0.01f, 0.01f, 2.0f}, {-16.8f, 1.92f, 3.44f, pod, pod, pod, 2.0f}, {-17.7f, 1.92f, 3.44f, pod, pod, pod, 2.0f}, {-18.1f, 1.92f, 3.44f, 0.03f, 0.03f, 0.03f, 2.0f}}, b.parts(4.0f), b.parts(12.0f), section);
		petals(k, side, st(17.2f, 0.665f, 0.02f), 0.565f, 0.45f, 1.35f, 15, hexColor(0x6F6A64));
		pylon(b, 10.7f, 3.35f, 0.32f, 2.9f, 0.42f, dark);
		buildStore(b, Store::Jdam, st(12.1f, 3.35f, -0.34f));
		buildStore(b, Store::Aim120, st(12.2f, 3.72f, 0.02f));
		buildStore(b, Store::Aim9, st(12.0f, 2.98f, 0.04f));
		buildStore(b, Store::Jdam, st(10.2f, 1.72f, -0.92f));
		buildStore(b, Store::Jdam, st(13.6f, 1.60f, -0.80f));
		// Targeting and navigation pods under the intakes
		b.tube(st(7.9f, 1.22f, -0.95f), st(8.2f, 1.22f, -0.95f), 0.13f, 0.18f, std::max(8, b.parts(16.0f)), dull(hexColor(0x14181C), 0.15f));
		b.tube(st(8.2f, 1.22f, -0.95f), st(10.0f, 1.22f, -0.95f), 0.18f, 0.16f, std::max(8, b.parts(16.0f)), skinPaint(light));
		trimmings(k, b, wing, 2.1f, side);
		if (!k.distant) {
			stencil(b, "LF", onFoil(fin, 0.60f, side > 0.0f ? 0.60f : 0.18f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.50f, hexColor(0x23282C));
			badge(b, onFoil(wing, 1.95f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.46f, true, hexColor(0x2C3236));
		}
		gear(k, side, st(11.5f, 1.30f, -0.60f), st(11.6f, 1.38f, -1.72f), 0.45f, 0.26f, false, light);
	});
	gear(k, 1.0f, st(5.95f, 0.0f, -0.72f), st(6.1f, 0.0f, -1.89f), 0.28f, 0.20f, false, light);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{3.61f, 0.505f}, {4.0f, 0.86f}, {4.4f, 1.16f}, {4.9f, 1.38f}, {5.6f, 1.50f}, {6.4f, 1.50f}, {7.1f, 1.36f}, {7.83f, 1.095f}};
	c.bows = {{4.64f, 4.74f}, {5.72f, 5.80f}, {7.35f, 7.45f}};
	c.sillFrame = 0.30f;
	c.tint = hexColor(0x86948F);
	c.frame = skinPaint(dark);
	c.shape = 2.15f;
	canopy(k, hull, c);
	Pit p;
	p.front = 3.75f; p.back = 7.35f; p.halfWidth = 0.46f; p.sill = 0.55f; p.floor = -0.40f;
	p.panelTop = 0.87f;
	p.seats = {{5.25f, 1.17f}, {6.75f, 1.23f}};
	pit(k, p);
	if (!k.distant) {
		b.tube(st(-0.35f, 0.0f, -0.26f), st(0.05f, 0.0f, -0.26f), 0.006f, 0.014f, 6, steelPaint(hexColor(0x8E9498)));
		blade(b, 9.3f, 0.0f, 1.06f, 0.30f, 0.20f, kDark);
		blade(b, 4.9f, 0.0f, -0.92f, 0.28f, 0.18f, kDark);
		b.box(st(8.9f, -1.55f, 0.55f), {0.45f, 0.05f, 0.03f}, dull(kDark)); // gun port
	}
	nozzles(k, 18.4f, 0.665f, 0.02f, 0.42f);
	k.info.wingtips = {k.at(15.0f, 6.5f, 0.34f), k.at(15.0f, -6.5f, 0.34f)};
	k.info.rails = {k.at(11.6f, 3.35f, -0.6f), k.at(11.6f, -3.35f, -0.6f)};
	k.info.gun = k.at(8.3f, 1.55f, 0.55f);
	k.info.ground = -2.17f;
}

// ---- F-22A ----------------------------------------------------------------------------------------
// 18.92 m long, span 13.56 m, height 5.08 m; leading edges swept 42 degrees, trailing edges 17 forward.

// A weapon bay in the belly: a tub behind toothed doors, with missiles on their launchers. The skin of `hull`
// must have been left open from bay0 to bay1 for every place around it beyond 7.
void weaponBay(Craft& k, MeshBuilder& b, float side, const Skin& hull, float bay0, float bay1, float roof, int missiles, Store store, const Color& colour, const Paint& pale) {
	auto edge = [&](float s) { return hull.spot(-s, 7.0f); };
	if (!k.distant) {
		constexpr int n = 10;
		for (int i = 0; i < n; ++i) {
			const float s0 = lerpf(bay0, bay1, static_cast<float>(i) / n), s1 = lerpf(bay0, bay1, static_cast<float>(i + 1) / n);
			const Vec3 a = edge(s0), e = edge(s1);
			b.quad(a, e, {e.x, e.y, roof}, {a.x, a.y, roof}, {0.0f, -1.0f, 0.0f}, pale);
			b.quad({a.x, 0.025f, a.z - 0.02f}, {e.x, 0.025f, e.z - 0.02f}, {e.x, 0.025f, roof}, {a.x, 0.025f, roof}, {0.0f, 1.0f, 0.0f}, pale);
			b.quad({a.x, 0.0f, roof}, {e.x, 0.0f, roof}, {e.x, e.y, roof}, {a.x, a.y, roof}, {0.0f, 0.0f, -1.0f}, pale);
			b.box({e.x, e.y - 0.018f, 0.5f * (e.z + roof)}, {0.016f, 0.018f, 0.5f * (roof - e.z)}, pale); // frames
			b.box({e.x, 0.5f * e.y, roof - 0.02f}, {0.016f, 0.5f * e.y, 0.02f}, pale);
		}
		for (const float s : {bay0, bay1}) {
			const Vec3 a = edge(s);
			b.quad({a.x, 0.0f, a.z - 0.03f}, a, {a.x, a.y, roof}, {a.x, 0.0f, roof}, {s < bay1 ? -1.0f : 1.0f, 0.0f, 0.0f}, pale);
		}
		for (int i = 0; i < 3; ++i) b.tube(st(bay0 + 0.05f, 0.045f, roof - 0.06f - 0.05f * static_cast<float>(i)), st(bay1 - 0.05f, 0.045f, roof - 0.06f - 0.05f * static_cast<float>(i)), 0.011f, 0.011f, 8, dull(hexColor(i == 1 ? 0xB08A3A : 0x5A6266), 0.5f), false, false);
		for (int i = 0; i < missiles; ++i) {
			const float y = 0.14f + 0.185f * static_cast<float>(i), z = roof - (i == 1 ? 0.24f : 0.35f), middle = 0.5f * (bay0 + bay1);
			buildStore(b, store, st(middle - 0.03f + (i == 1 ? 0.06f : 0.0f), y, z));
			b.box(st(middle, y, 0.5f * (z + roof) + 0.04f), {0.85f, 0.028f, 0.5f * (roof - z) - 0.05f}, dull(hexColor(0x8E9598), 0.5f)); // launcher
		}
		b.box(st(bay0 + 0.09f, edge(bay0).y * 0.5f, roof - 0.08f), {0.05f, edge(bay0).y * 0.25f, 0.06f}, dull(hexColor(0x8E9598), 0.5f));
	}
	doorPart(k, Drive::BayDoor, side, [&](float a, float t) {
		const float saw = std::fabs(std::fmod(a * 2.0f, 1.0f) - 0.5f) * 0.36f, s = lerpf(bay0 - saw, bay1 + saw, t);
		const Vec3 p = hull.spot(-s, lerpf(7.985f, 6.99f, a));
		return p + Vec3(0.0f, 0.0f, k.distant ? 0.0f : -0.007f);
	}, true, 1.55f, {0.0f, 0.0f, -1.0f}, 8, 16, skinPaint(colour, 0.42f, 0.30f), pale);
}

void buildF22(Craft& k) {
	// The coating scatters light evenly; edges and seams carry a paler, rougher tape.
	const Color dark = hexColor(0x575F66), light = hexColor(0x7F878D), rim = hexColor(0x8F979B);
	const Tone tone = [=](const Vec3& p, const Vec3& n) {
		if (n.z < -0.2f) return light;
		return lerp(light, dark, smoothstep(-0.10f, 0.10f, noise2(p.x * 0.33f + 7.0f, std::fabs(p.y) * 0.45f, 8) + 0.10f));
	};
	auto chined = [](float s, float z, float w, float t, float d) {
		return rib(s, {{0.0f, z + t}, {0.34f * w, z + 0.94f * t}, {0.63f * w, z + 0.74f * t}, {0.86f * w, z + 0.38f * t}, {w, z}, {0.84f * w, z - 0.36f * d}, {0.62f * w, z - 0.72f * d}, {0.33f * w, z - 0.94f * d}, {0.0f, z - d}}, 1.0f);
	};
	Skin hull;
	hull.ribs = {chined(0.0f, -0.10f, 0.012f, 0.01f, 0.01f), chined(0.4f, -0.10f, 0.15f, 0.12f, 0.12f), chined(1.2f, -0.09f, 0.40f, 0.31f, 0.28f), chined(2.3f, -0.08f, 0.67f, 0.46f, 0.43f),
		rib(3.65f, {{0.0f, 0.525f}, {0.05f, 0.522f}, {0.10f, 0.515f}, {0.56f, 0.28f}, {0.93f, -0.05f}, {0.74f, -0.26f}, {0.53f, -0.47f}, {0.28f, -0.58f}, {0.0f, -0.60f}}, 1.0f),
		rib(4.5f, {{0.0f, 0.565f}, {0.21f, 0.56f}, {0.425f, 0.535f}, {0.72f, 0.29f}, {1.05f, -0.02f}, {0.83f, -0.27f}, {0.61f, -0.51f}, {0.33f, -0.62f}, {0.0f, -0.64f}}, 1.0f),
		rib(5.5f, {{0.0f, 0.61f}, {0.23f, 0.605f}, {0.47f, 0.58f}, {0.82f, 0.33f}, {1.16f, 0.02f}, {0.90f, -0.27f}, {0.67f, -0.54f}, {0.36f, -0.65f}, {0.0f, -0.67f}}, 1.0f),
		rib(6.6f, {{0.0f, 0.67f}, {0.20f, 0.665f}, {0.40f, 0.65f}, {0.94f, 0.45f}, {1.62f, 0.13f}, {0.98f, -0.20f}, {0.72f, -0.54f}, {0.40f, -0.67f}, {0.0f, -0.69f}}, 1.0f),
		rib(7.55f, {{0.0f, 0.955f}, {0.075f, 0.95f}, {0.15f, 0.93f}, {0.98f, 0.54f}, {1.98f, 0.10f}, {1.05f, -0.15f}, {0.78f, -0.56f}, {0.45f, -0.69f}, {0.0f, -0.71f}}, 1.0f),
		rib(9.5f, {{0.0f, 0.93f}, {0.28f, 0.90f}, {0.58f, 0.80f}, {1.20f, 0.51f}, {2.06f, 0.08f}, {1.66f, -0.36f}, {1.32f, -0.72f}, {0.70f, -0.83f}, {0.0f, -0.85f}}, 1.0f),
		rib(12.0f, {{0.0f, 0.85f}, {0.32f, 0.83f}, {0.65f, 0.75f}, {1.28f, 0.48f}, {2.06f, 0.08f}, {1.72f, -0.35f}, {1.38f, -0.68f}, {0.72f, -0.79f}, {0.0f, -0.81f}}, 1.0f),
		rib(14.4f, {{0.0f, 0.64f}, {0.36f, 0.63f}, {0.72f, 0.585f}, {1.32f, 0.39f}, {2.0f, 0.10f}, {1.72f, -0.16f}, {1.36f, -0.41f}, {0.72f, -0.50f}, {0.0f, -0.50f}}, 1.0f),
		rib(15.75f, {{0.0f, 0.44f}, {0.42f, 0.445f}, {0.84f, 0.42f}, {1.30f, 0.29f}, {1.93f, 0.10f}, {1.70f, -0.03f}, {1.30f, -0.21f}, {0.72f, -0.29f}, {0.0f, -0.29f}}, 1.0f)};
	hull.creases = 1U << 4;
	const float bay0 = 8.35f, bay1 = 12.15f; // the main weapon bay
	hull.cuts = {-2.3f, -3.67f, -7.53f, -bay0, -bay1};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.66f && s < 7.54f && q.u < 2.0f) return hole();
		if (s > bay0 && s < bay1 && q.u > 7.0f) return hole();
		if (s < 2.3f) return skinPaint(lerp(rim, light, smoothstep(0.0f, 0.5f, std::fabs(q.u - 4.0f))), 0.52f, 0.12f);
		return skinPaint(tone(q.p, q.n), 0.42f, 0.30f);
	};
	const PaintFn section = bodyPaint(tone, 0.42f, 0.30f);
	const SkinFn wingPaint = [=](const SkinSpot& q) { return skinPaint(q.u < 0.045f || q.u > 0.975f ? rim : tone(q.p, q.n), q.u < 0.045f || q.u > 0.975f ? 0.55f : 0.42f, 0.30f); };
	Foil wing;
	wing.st = {ws(7.42f, 1.92f, 0.08f, 7.35f, 0.045f), ws(8.75f, 3.40f, 0.05f, 5.57f, 0.042f), ws(10.55f, 5.40f, 0.02f, 3.16f, 0.04f), ws(11.44f, 6.38f, 0.0f, 1.97f, 0.038f), ws(12.15f, 6.78f, 0.0f, 1.14f, 0.035f)};
	Foil tail;
	tail.st = {ws(14.72f, 1.93f, 0.05f, 3.42f, 0.04f), ws(15.45f, 2.74f, 0.05f, 3.30f, 0.036f), ws(16.86f, 4.30f, 0.05f, 1.42f, 0.03f), ws(17.12f, 4.42f, 0.05f, 1.02f, 0.03f)};
	Foil fin;
	const float cant = 28.0f * kPi / 180.0f;
	fin.up = {0.0f, std::cos(cant), -std::sin(cant)};
	fin.st = {ws(12.05f, 1.86f, 0.28f, 4.75f, 0.045f), ws(13.38f, 3.42f, 3.22f, 2.02f, 0.03f)};
	fin.cuts = {0.935f, 0.965f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.965f ? teal : (q.v > 0.935f ? saffron : (q.u < 0.04f || q.u > 0.97f ? rim : dark)), 0.42f, 0.25f); };
	const Section mouth{-6.42f, 1.36f, -0.25f, 0.40f, 0.40f, 0.42f, 9.0f, 0.55f, -0.85f};
	const Paint pale = dull(hexColor(0xC4C9C9), 0.5f), glowStrip = lamp_(hexColor(0xC9E27A), 0.55f);

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.17f, 5.0f, hullPaint);
		// Slanted intakes, standing off the side of the body
		b.loft({mouth, {-7.6f, 1.38f, -0.26f, 0.44f, 0.36f, 0.44f, 8.0f, 0.2f, -0.3f}, {-9.4f, 1.28f, -0.30f, 0.50f, 0.30f, 0.46f, 5.0f}, {-12.0f, 1.05f, -0.30f, 0.55f, 0.30f, 0.44f, 3.6f}, {-14.4f, 0.90f, -0.10f, 0.55f, 0.30f, 0.38f, 3.2f}}, b.parts(9.0f), b.parts(56.0f), section, false, true);
		intake(b, mouth, {-9.0f, 0.95f, -0.10f, 0.38f, 0.38f, 0.38f, 2.0f}, rim);
		b.foil(wing, 0.0f, 0.05f, 0.0f, 1.0f, 1.0f, 18.0f, wingPaint);
		b.foil(wing, 0.05f, 1.0f, 0.0f, 0.79f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.0f, 1.12f, 0.0f, 1.0f, 2.0f, 18.0f, wingPaint);
		b.foil(wing, 1.12f, 2.0f, 0.0f, 0.77f, 7.0f, 16.0f, wingPaint);
		b.foil(wing, 2.0f, 4.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.05f, 1.0f, 0.79f, side, Drive::Flap, 0.0f, 0.18f, 0.0f, wingPaint);
		k.flap(wing, 1.12f, 2.0f, 0.77f, side, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(16.6f, 1.9f, 0.05f), {0.0f, 1.0f, 0.0f}, side, 0.40f, 0.16f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint); });
		b.foil(fin, 0.0f, 0.10f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
		b.foil(fin, 0.10f, 0.86f, 0.0f, 0.70f, 10.0f, 16.0f, finPaint);
		b.foil(fin, 0.86f, 1.0f, 0.0f, 1.0f, 10.0f, 18.0f, finPaint);
		k.flap(fin, 0.10f, 0.86f, 0.70f, side, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
		// Booms between the nozzles and the tailplanes
		b.loft({{-14.0f, 1.58f, 0.08f, 0.40f, 0.24f, 0.24f, 4.0f}, {-15.8f, 1.58f, 0.08f, 0.36f, 0.20f, 0.18f, 4.0f}, {-17.55f, 1.62f, 0.06f, 0.29f, 0.05f, 0.05f, 4.0f}}, b.parts(6.0f), b.parts(28.0f), section);

		// Flat nozzles. The upper and the lower wedge move apart with the throttle and together with the elevators.
		const float inner = 0.16f, outer = 1.18f, ym = 0.5f * (inner + outer);
		const Paint metal = hot(hexColor(0x6C665E), 0.42f), inside = hot(hexColor(0x8A7E70), 0.5f), deep = hot(hexColor(0x2A2422), 0.6f);
		for (const float e : {1.0f, -1.0f}) {
			const float root = e > 0.0f ? 0.40f : -0.27f, lip = e > 0.0f ? 0.20f : -0.12f, throat = 0.05f + e * 0.17f;
			k.moving(Drive::Nozzle, st(15.72f, ym, root - e * 0.03f), {0.0f, 1.0f, 0.0f}, side, 0.33f, 0.0f, 0.0f, [&](MeshBuilder& m) {
				constexpr int na = 8, nt = 6;
				auto upper = [&](float a, float t) { return st(lerpf(15.7f, 16.85f, t), lerpf(inner, outer, a), lerpf(root, lip, t * (0.75f + 0.25f * t)) + e * 0.035f * std::sin(t * kPi)); };
				for (int i = 0; i < na; ++i)
					for (int j = 0; j < nt; ++j) {
						const float a0 = static_cast<float>(i) / na, a1 = static_cast<float>(i + 1) / na, t0 = static_cast<float>(j) / nt, t1 = static_cast<float>(j + 1) / nt;
						m.quad(upper(a0, t0), upper(a1, t0), upper(a1, t1), upper(a0, t1), {-0.15f, 0.0f, e}, hot(lerp(hexColor(0x6A6E70), hexColor(0x6C5F52), t0) * (0.92f + 0.16f * latticeHash(i, j / 2, 33)), 0.40f));
					}
				const Vec3 d = st(16.85f, inner, lip), f = st(16.85f, outer, lip), g = st(17.35f, ym, lip - e * 0.035f), in(0.0f, 0.0f, -e * 0.03f);
				m.tri(d, f, g, {-0.1f, 0.0f, e}, metal);
				m.tri(d + in, f + in, g + in, {0.0f, 0.0f, -e}, inside);
				for (int j = 0; j < 4; ++j) { // the lining, tile by tile
					const float t0 = static_cast<float>(j) / 4.0f, t1 = static_cast<float>(j + 1) / 4.0f;
					auto lining = [&](float y, float t) { return lerp(st(16.85f, y, lip - e * 0.03f), st(16.0f, clampf(y, inner + 0.04f, outer - 0.04f), throat), t); };
					for (int i = 0; i < 5; ++i) {
						const float w0 = lerpf(inner, outer, static_cast<float>(i) / 5.0f), w1 = lerpf(inner, outer, static_cast<float>(i + 1) / 5.0f);
						m.quad(lining(w0, t0), lining(w1, t0), lining(w1, t1), lining(w0, t1), {-0.2f, 0.0f, -e}, hot(hexColor(0x8A7E70) * (0.72f + 0.4f * latticeHash(i, j, 34)), 0.5f));
					}
				}
				m.quad(st(16.0f, inner + 0.04f, throat), st(16.0f, outer - 0.04f, throat), st(15.6f, outer - 0.04f, throat + e * 0.05f), st(15.6f, inner + 0.04f, throat + e * 0.05f), {0.0f, 0.0f, -e}, deep);
				m.quad(d, d + in, g + in, g, {-0.8f, -0.5f, 0.0f}, metal);
				m.quad(f, f + in, g + in, g, {-0.8f, 0.5f, 0.0f}, metal);
			}, -e * 0.13f);
			b.quad(st(15.7f, inner + 0.04f, throat + e * 0.04f), st(15.7f, outer - 0.04f, throat + e * 0.04f), st(14.9f, outer - 0.04f, throat + e * 0.12f), st(14.9f, inner + 0.04f, throat + e * 0.12f), {0.0f, 0.0f, -e}, deep);
			b.quad(st(15.55f, inner - 0.01f, root + e * 0.012f), st(15.55f, outer + 0.01f, root + e * 0.012f), st(15.76f, outer + 0.01f, root + e * 0.006f), st(15.76f, inner - 0.01f, root + e * 0.006f), {0.0f, 0.0f, e}, metal); // cover over the hinge
		}
		for (const float y : {inner, outer}) {
			const float w = y < 0.5f ? -1.0f : 1.0f;
			for (const float e : {1.0f, -1.0f}) b.quad(st(15.6f, y + w * 0.012f * e, 0.41f), st(15.6f, y + w * 0.012f * e, -0.28f), st(16.92f, y + w * 0.012f * e, -0.15f), st(16.92f, y + w * 0.012f * e, 0.23f), {0.0f, w * e, 0.0f}, e > 0.0f ? metal : deep);
			b.quad(st(16.92f, y + 0.012f, -0.15f), st(16.92f, y - 0.012f, -0.15f), st(16.92f, y - 0.012f, 0.23f), st(16.92f, y + 0.012f, 0.23f), {-1.0f, 0.0f, 0.0f}, metal);
		}
		b.quad(st(15.0f, inner, 0.36f), st(15.0f, outer, 0.36f), st(15.0f, outer, -0.26f), st(15.0f, inner, -0.26f), {-1.0f, 0.0f, 0.0f}, lamp_(hexColor(0xE0581E), 0.22f));
		if (!k.distant) for (int i = 0; i < 9; ++i) b.box(st(15.08f, lerpf(inner, outer, (static_cast<float>(i) + 0.5f) / 9.0f), 0.05f), {0.05f, 0.012f, 0.24f}, dull(hexColor(0x1A1512)));
		trimmings(k, b, wing, 2.1f, side);

		weaponBay(k, b, side, hull, bay0, bay1, -0.20f, 3, Store::Aim120, light, pale);
		if (k.distant) return;

		// ---- Side bay for the short-range missile, in the cheek of the intake
		Craft* const craft = &k;
		k.later.push_back([craft, side, light, pale]() {
			const Underside cheek(*craft, 7.7f, 11.0f, -0.55f, 0.02f, -3.0f, true);
			std::vector<float> out;
			for (int i = 0; i <= 12; ++i) out.push_back(-cheek.at(lerpf(7.85f, 10.85f, static_cast<float>(i) / 12.0f), -0.28f, -1.8f));
			auto on = [&](float a, float t, float lift) {
				const float saw = std::fabs(std::fmod(a * 1.0f, 1.0f) - 0.5f) * 0.30f, s = lerpf(7.95f - saw, 10.75f + saw, t), z = lerpf(-0.46f, -0.10f, a);
				return st(s, -cheek.at(s, z, -out[static_cast<size_t>(clampf(t, 0.0f, 1.0f) * 12.0f)]) + lift, z);
			};
			doorPart(*craft, Drive::SideDoor, side, [&](float a, float t) { return on(a, t, 0.008f); }, true, 1.45f, {0.0f, 1.0f, 0.0f}, 5, 14, skinPaint(light, 0.42f, 0.30f), pale);
			craft->moving(Drive::SideWell, Vec3(), {1.0f, 0.0f, 0.0f}, side, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) {
				for (int j = 0; j < 14; ++j) {
					const float t0 = lerpf(0.02f, 0.98f, static_cast<float>(j) / 14.0f), t1 = lerpf(0.02f, 0.98f, static_cast<float>(j + 1) / 14.0f);
					m.quad(on(0.04f, t0, 0.004f), on(0.04f, t1, 0.004f), on(0.96f, t1, 0.004f), on(0.96f, t0, 0.004f), {0.0f, 1.0f, 0.0f}, dull(hexColor(0x111315), 0.9f));
				}
				const float y = out[6] + 0.20f; // the rail swings out before the missile leaves
				buildStore(m, Store::Aim9, st(9.35f, y, -0.36f));
				m.box(st(9.35f, y - 0.03f, -0.265f), {0.95f, 0.03f, 0.025f}, dull(hexColor(0x8E9598), 0.5f));
				for (const float s : {8.7f, 10.0f}) m.tube(st(s, y - 0.24f, -0.24f), st(s, y - 0.03f, -0.265f), 0.025f, 0.025f, 8, pale);
			});
		});

		// ---- Small things
		stencil(b, "LF", onFoil(fin, 0.62f, side > 0.0f ? 0.58f : 0.26f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.50f, hexColor(0x30373C));
		stencil(b, "22", onFoil(fin, 0.40f, side > 0.0f ? 0.52f : 0.30f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.24f, hexColor(0x30373C));
		badge(b, onFoil(wing, 1.5f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.44f, true, hexColor(0x3A4247));
		auto strip = [&](const Vec3& a, const Vec3& e, const Vec3& wide, const Vec3& n) { b.quad(a, e, e + wide, a + wide, n, glowStrip); };
		{ // formation lights that glow in the dark: on the nose, on the intakes and on the fins
			const Vec3 a = hull.spot(-2.75f, 3.45f), e = hull.spot(-3.45f, 3.45f), n = hull.normal(-3.1f, 3.45f), w = hull.spot(-3.1f, 3.60f) - hull.spot(-3.1f, 3.45f);
			strip(a + n * 0.006f, e + n * 0.006f, w, n);
			const Vec3 f = fin.spot(0.60f, 0.10f, 1.0f), g = fin.spot(0.60f, 0.24f, 1.0f), m = fin.normal(0.60f, 0.17f, 1.0f);
			strip(f + m * 0.006f, g + m * 0.006f, (fin.spot(0.62f, 0.17f, 1.0f) - fin.spot(0.60f, 0.17f, 1.0f)), m);
		}
		b.tube(hull.spot(-2.05f, 4.6f), hull.spot(-2.05f, 4.6f) + Vec3(0.10f, 0.05f, -0.02f), 0.014f, 0.008f, 8, steelPaint(hexColor(0x9CA2A5))); // air data probe
		for (const float s : {13.05f, 13.45f, 13.85f}) { // louvres that let the bleed air out
			for (int i = 0; i < 6; ++i) {
				const Vec3 p = hull.spot(-(s + 0.05f * static_cast<float>(i)), 2.45f), q = hull.spot(-(s + 0.05f * static_cast<float>(i)), 2.85f), n = hull.normal(p.x, 2.6f);
				b.quad(p + n * 0.004f, q + n * 0.004f, q + n * 0.016f + Vec3(-0.035f, 0.0f, 0.0f), p + n * 0.016f + Vec3(-0.035f, 0.0f, 0.0f), n + Vec3(0.3f, 0.0f, 0.0f), dull(hexColor(0x2A2E31), 0.6f));
			}
		}
		// Gap between the intake and the body, where slow air is led away
		b.quad(st(6.75f, 0.86f, 0.10f), st(8.2f, 0.98f, 0.16f), st(8.2f, 0.98f, -0.52f), st(6.75f, 0.86f, -0.50f), {0.0f, 1.0f, 0.0f}, dull(hexColor(0x15181A), 0.9f));
		gear(k, side, st(10.6f, 1.42f, -0.52f), st(10.7f, 1.62f, -1.44f), 0.42f, 0.26f, false, light);
	});
	gear(k, 1.0f, st(4.95f, 0.0f, -0.60f), st(5.1f, 0.0f, -1.60f), 0.26f, 0.20f, false, light);
	k.info.vectoring = 0.33f;
	if (!k.distant) {
		MeshBuilder& b = k.body;
		// Receptacle for the tanker's boom, on the spine; blade aerials; lamps
		const Vec3 r0 = hull.spot(-8.6f, 0.0f), r1 = hull.spot(-9.5f, 0.0f);
		for (int i = 0; i < 2; ++i) {
			const float g = i == 0 ? 0.20f : 0.13f, up = i == 0 ? 0.005f : 0.008f;
			b.quad(r0 + Vec3(0.0f, -g, up), r1 + Vec3(0.0f, -g, up), r1 + Vec3(0.0f, g, up), r0 + Vec3(0.0f, g, up), {0.0f, 0.0f, 1.0f}, i == 0 ? skinPaint(rim, 0.55f, 0.2f) : dull(hexColor(0x3A4044), 0.6f));
		}
		blade(b, 10.9f, 0.0f, 0.90f, 0.30f, 0.10f, hexColor(0x4A5156));
		b.ellipsoid(hull.spot(-12.8f, 0.0f), {0.06f, 0.03f, 0.03f}, 10, plain(lamp_(hexColor(0xFF3020), 3.0f)));
		b.ellipsoid(hull.spot(-13.4f, 8.0f), {0.06f, 0.03f, 0.03f}, 10, plain(lamp_(hexColor(0xFF3020), 3.0f)));
	}
	Canopy c;
	c.crown = {{3.66f, 0.53f}, {4.0f, 0.77f}, {4.45f, 1.02f}, {5.0f, 1.19f}, {5.6f, 1.25f}, {6.3f, 1.19f}, {7.0f, 1.07f}, {7.53f, 0.96f}};
	c.sillFrame = 0.30f;
	c.tint = hexColor(0xA08A4E); // a thin coat of metal gives the glass its gold
	c.frame = skinPaint(rim * 0.92f, 0.5f, 0.3f);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.82f; p.back = 6.5f; p.halfWidth = 0.42f; p.sill = 0.52f; p.floor = -0.34f;
	p.panelTop = 0.67f;
	p.seats = {{5.42f, 0.96f}};
	p.sideStick = true;
	p.wide = true;
	pit(k, p);
	nozzles(k, 17.1f, 0.67f, 0.04f, 0.36f);
	k.info.wingtips = {k.at(13.2f, 6.75f, 0.0f), k.at(13.2f, -6.75f, 0.0f)};
	k.info.rails = {k.at(9.2f, 2.0f, -0.40f), k.at(9.2f, -2.0f, -0.40f)};
	k.info.racks = {k.at(9.9f, 0.33f, -0.75f), k.at(9.9f, -0.33f, -0.75f), k.at(9.9f, 0.52f, -0.80f), k.at(9.9f, -0.52f, -0.80f), k.at(9.9f, 0.14f, -0.80f), k.at(9.9f, -0.14f, -0.80f)};
	k.info.gun = k.at(8.0f, 1.3f, 0.5f);
	k.info.ground = -1.86f;
}

// ---- Su-57 ----------------------------------------------------------------------------------------
// 20.1 m long, span 14.1 m, height 4.6 m; engines far apart, movable roots ahead of the wing.

void buildSu57(Craft& k) {
	const Color dark = hexColor(0x46525D), mid = hexColor(0x65737E), pale = hexColor(0x9DB0BC), rim = hexColor(0xA9B8C0);
	const Tone tone = [=](const Vec3& p, const Vec3& n) {
		if (n.z < -0.15f) return pale;
		// Splinters fade from dark in the middle to light at the edges.
		const float cell = latticeHash(static_cast<int>(std::floor(p.x * 1.6f)), static_cast<int>(std::floor(std::fabs(p.y) * 1.6f)), 12) - 0.5f;
		const float out = std::fabs(p.y) * 0.17f + noise2(p.x * 0.35f, std::fabs(p.y) * 0.35f, 6) * 0.55f + cell * 0.22f;
		return out > 0.92f ? pale : (out > 0.40f ? mid : dark);
	};
	Skin hull;
	hull.ribs = {oval(0.0f, -0.16f, 0.012f, 0.01f, 0.01f, 9), oval(0.45f, -0.15f, 0.17f, 0.14f, 0.15f, 9), oval(1.3f, -0.12f, 0.42f, 0.34f, 0.34f, 9), oval(2.4f, -0.07f, 0.66f, 0.52f, 0.50f, 9),
		rib(3.85f, {{0.0f, 0.55f}, {0.05f, 0.548f}, {0.10f, 0.54f}, {0.54f, 0.32f}, {0.84f, -0.02f}, {0.74f, -0.28f}, {0.53f, -0.50f}, {0.28f, -0.60f}, {0.0f, -0.62f}}, 0.3f),
		rib(4.6f, {{0.0f, 0.60f}, {0.22f, 0.595f}, {0.44f, 0.57f}, {0.70f, 0.34f}, {0.94f, 0.02f}, {0.80f, -0.27f}, {0.58f, -0.52f}, {0.30f, -0.63f}, {0.0f, -0.65f}}, 0.6f),
		rib(5.8f, {{0.0f, 0.66f}, {0.24f, 0.655f}, {0.48f, 0.63f}, {0.80f, 0.38f}, {1.08f, 0.08f}, {0.88f, -0.24f}, {0.64f, -0.53f}, {0.34f, -0.65f}, {0.0f, -0.67f}}, 1.0f),
		rib(7.1f, {{0.0f, 1.03f}, {0.08f, 1.025f}, {0.16f, 1.0f}, {0.86f, 0.56f}, {1.35f, 0.13f}, {0.92f, -0.15f}, {0.66f, -0.52f}, {0.36f, -0.65f}, {0.0f, -0.67f}}, 1.0f),
		rib(8.6f, {{0.0f, 1.03f}, {0.22f, 0.99f}, {0.46f, 0.88f}, {1.10f, 0.52f}, {1.95f, 0.14f}, {1.00f, -0.06f}, {0.66f, -0.46f}, {0.36f, -0.60f}, {0.0f, -0.62f}}, 1.0f),
		rib(11.0f, {{0.0f, 0.90f}, {0.28f, 0.87f}, {0.58f, 0.78f}, {1.30f, 0.52f}, {2.20f, 0.13f}, {1.00f, -0.05f}, {0.64f, -0.40f}, {0.34f, -0.52f}, {0.0f, -0.54f}}, 1.0f),
		rib(13.6f, {{0.0f, 0.70f}, {0.30f, 0.68f}, {0.62f, 0.62f}, {1.36f, 0.50f}, {2.22f, 0.13f}, {0.96f, -0.04f}, {0.62f, -0.28f}, {0.34f, -0.38f}, {0.0f, -0.40f}}, 1.0f),
		rib(16.2f, {{0.0f, 0.46f}, {0.28f, 0.45f}, {0.56f, 0.42f}, {1.38f, 0.42f}, {2.12f, 0.12f}, {0.90f, 0.0f}, {0.56f, -0.10f}, {0.30f, -0.16f}, {0.0f, -0.18f}}, 1.0f),
		rib(17.7f, {{0.0f, 0.34f}, {0.26f, 0.33f}, {0.50f, 0.29f}, {0.66f, 0.22f}, {0.80f, 0.12f}, {0.64f, 0.03f}, {0.46f, -0.05f}, {0.24f, -0.09f}, {0.0f, -0.10f}}, 1.0f),
		rib(19.3f, {{0.0f, 0.18f}, {0.16f, 0.178f}, {0.30f, 0.165f}, {0.40f, 0.14f}, {0.46f, 0.11f}, {0.40f, 0.08f}, {0.30f, 0.05f}, {0.16f, 0.04f}, {0.0f, 0.04f}}, 1.0f)};
	hull.creases = 1U << 4;
	const float bay0 = 8.9f, bay1 = 13.1f;
	hull.cuts = {-2.4f, -3.87f, -7.08f, -bay0, -bay1};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.86f && s < 7.09f && q.u < 2.0f) return hole();
		if (s > bay0 && s < bay1 && q.u > 7.0f) return hole();
		if (s < 2.4f) return skinPaint(rim, 0.55f);
		return skinPaint(tone(q.p, q.n), 0.44f, 0.1f);
	};
	const PaintFn section = bodyPaint(tone, 0.44f, 0.1f);
	const SkinFn wingPaint = [=](const SkinSpot& q) { return skinPaint(q.u < 0.05f || q.u > 0.97f ? rim : tone(q.p, q.n), 0.44f, 0.1f); };
	Foil wing;
	wing.st = {ws(8.75f, 2.10f, 0.12f, 6.85f, 0.042f), ws(10.35f, 3.55f, 0.09f, 4.95f, 0.04f), ws(12.30f, 5.30f, 0.06f, 2.64f, 0.036f), ws(13.62f, 6.50f, 0.04f, 1.06f, 0.036f), ws(14.05f, 7.05f, 0.04f, 0.52f, 0.036f)};
	Foil root; // the movable part of the wing root
	root.st = {ws(6.35f, 1.12f, 0.12f, 2.6f, 0.035f), ws(8.55f, 2.28f, 0.12f, 0.45f, 0.06f)};
	Foil tail;
	tail.st = {ws(15.55f, 2.02f, 0.05f, 3.35f, 0.042f), ws(17.0f, 3.35f, 0.04f, 2.55f, 0.036f), ws(18.75f, 4.95f, 0.03f, 1.28f, 0.03f), ws(19.35f, 5.35f, 0.03f, 0.62f, 0.03f)};
	Foil fin;
	const float cant = 26.0f * kPi / 180.0f;
	fin.up = {0.0f, std::cos(cant), -std::sin(cant)};
	fin.st = {ws(14.35f, 2.18f, 0.42f, 2.75f, 0.05f), ws(16.05f, 3.17f, 2.45f, 1.45f, 0.034f)};
	fin.cuts = {0.88f, 0.93f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.93f ? teal : (q.v > 0.88f ? saffron : (q.u < 0.05f || q.u > 0.96f ? rim : dark)), 0.44f, 0.1f); };

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.18f, 4.8f, hullPaint);
		const Section mouth{-7.85f, 1.42f, -0.42f, 0.52f, 0.42f, 0.46f, 8.0f, 0.55f, -0.30f};
		b.loft({mouth, {-9.2f, 1.42f, -0.42f, 0.56f, 0.44f, 0.46f, 7.0f, 0.1f}, {-12.0f, 1.42f, -0.30f, 0.60f, 0.50f, 0.52f, 3.6f}, {-15.0f, 1.42f, -0.10f, 0.62f, 0.56f, 0.56f, 2.4f}, {-17.7f, 1.42f, 0.05f, 0.56f, 0.55f, 0.55f, 2.0f}}, b.parts(6.0f), b.parts(32.0f), section, false, false);
		intake(b, mouth, {-10.6f, 1.42f, -0.25f, 0.44f, 0.44f, 0.44f, 2.0f}, rim);
		b.foil(wing, 0.0f, 0.10f, 0.0f, 1.0f, 2.0f, 13.0f, wingPaint);
		b.foil(wing, 0.10f, 1.0f, 0.0f, 0.79f, 4.0f, 12.0f, wingPaint);
		b.foil(wing, 1.0f, 1.10f, 0.0f, 1.0f, 2.0f, 13.0f, wingPaint);
		b.foil(wing, 1.10f, 2.0f, 0.0f, 0.77f, 4.0f, 11.0f, wingPaint);
		b.foil(wing, 2.0f, 4.0f, 0.0f, 1.0f, 3.0f, 12.0f, wingPaint);
		k.flap(wing, 0.10f, 1.0f, 0.79f, side, Drive::Flap, 0.0f, 0.18f, 0.0f, wingPaint);
		k.flap(wing, 1.10f, 2.0f, 0.77f, side, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(8.75f, 1.5f, 0.12f), {0.0f, 1.0f, 0.0f}, side, -0.22f, 0.0f, 0.0f, [&](MeshBuilder& m) { m.foil(root, 0.0f, 1.0f, 0.0f, 1.0f, 4.0f, 9.0f, wingPaint); });
		k.moving(Drive::Elevator, st(17.5f, 2.0f, 0.05f), {0.0f, 1.0f, 0.0f}, side, 0.40f, 0.16f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 3.0f, 0.0f, 1.0f, 3.0f, 11.0f, wingPaint); });
		// The whole fin turns; it stands on a fairing.
		b.loft({{-13.2f, 2.08f, 0.24f, 0.05f, 0.12f, 0.1f, 2.4f}, {-14.2f, 2.10f, 0.24f, 0.17f, 0.22f, 0.2f, 2.6f}, {-16.6f, 2.10f, 0.18f, 0.19f, 0.22f, 0.2f, 2.6f}, {-18.3f, 2.06f, 0.08f, 0.10f, 0.08f, 0.1f, 2.4f}}, b.parts(4.0f), b.parts(16.0f), section);
		k.moving(Drive::Rudder, st(15.9f, 2.20f, 0.44f), {0.0f, std::sin(cant), std::cos(cant)}, side, 0.0f, 0.0f, -0.35f, [&](MeshBuilder& m) { m.foil(fin, 0.0f, 1.0f, 0.0f, 1.0f, 6.0f, 12.0f, finPaint); });
		petals(k, side, st(17.5f, 1.42f, 0.05f), 0.55f, 0.41f, 1.75f, 16, hexColor(0x5C5852), 0.75f, 0.26f);
		trimmings(k, b, wing, 2.1f, side);
		weaponBay(k, b, side, hull, bay0, bay1, 0.12f, 2, Store::R77, pale, dull(hexColor(0xB9C0BE), 0.5f));
		if (!k.distant) {
			badge(b, onFoil(wing, 1.6f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.46f, true, hexColor(0x2C363F));
			stencil(b, "05", onFoil(root, 0.12f, side > 0.0f ? 0.72f : 0.48f, 1.0f, -side), {0.0f, 0.0f, 1.0f}, 0.42f, hexColor(0xD6DEE2));
			b.ellipsoid(st(4.6f, 0.90f, 0.12f), {0.35f, 0.05f, 0.12f}, 10, plain(skinPaint(rim)));
		}
		gear(k, side, st(11.5f, 2.02f, -0.10f), st(11.7f, 2.36f, -1.65f), 0.48f, 0.30f, false, pale);
	});
	gear(k, 1.0f, st(5.1f, 0.0f, -0.62f), st(5.35f, 0.0f, -1.83f), 0.30f, 0.17f, true, pale);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{3.86f, 0.555f}, {4.2f, 0.80f}, {4.6f, 1.05f}, {5.1f, 1.25f}, {5.7f, 1.32f}, {6.4f, 1.22f}, {7.08f, 1.035f}};
	c.bows = {{4.84f, 4.94f}, {6.35f, 6.45f}};
	c.sillFrame = 0.34f;
	c.tint = hexColor(0xA08C58);
	c.frame = skinPaint(dark);
	canopy(k, hull, c);
	Pit p;
	p.front = 4.0f; p.back = 6.4f; p.halfWidth = 0.44f; p.sill = 0.56f; p.floor = -0.32f;
	p.panelTop = 0.70f;
	p.seats = {{5.46f, 1.02f}};
	pit(k, p);
	if (!k.distant) {
		b.ellipsoid(st(3.55f, 0.20f, 0.52f), {0.13f, 0.12f, 0.14f}, 12, plain({hexColor(0x15191D), 0.3f, 0.06f}));
		b.tube(st(0.0f, 0.0f, -0.16f), st(-0.38f, 0.0f, -0.16f), 0.018f, 0.007f, 6, steelPaint(hexColor(0x8E9498)));
	}
	nozzles(k, 19.0f, 1.42f, 0.05f, 0.38f);
	k.info.wingtips = {k.at(14.5f, 7.0f, 0.04f), k.at(14.5f, -7.0f, 0.04f)};
	k.info.rails = {k.at(9.8f, 0.4f, -0.95f), k.at(9.8f, -0.4f, -0.95f)};
	k.info.racks = {k.at(10.8f, 0.14f, -0.75f), k.at(10.8f, -0.14f, -0.75f), k.at(10.8f, 0.32f, -0.72f), k.at(10.8f, -0.32f, -0.72f)};
	k.info.gun = k.at(6.6f, 0.95f, 0.45f);
	k.info.ground = -2.13f;
}

// ---- MiG-29 ---------------------------------------------------------------------------------------
// 17.32 m long with its probe, span 11.36 m, height 4.73 m; leading edges swept 42 degrees.

// Two greys and a green in large soft fields, as on many aircraft of the type.
Tone fields(const Color& one, const Color& two, const Color& under, float scale, float seed) {
	return [=](const Vec3& p, const Vec3& n) {
		if (n.z < -0.25f) return under;
		return lerp(one, two, smoothstep(-0.05f, 0.05f, noise2(p.x * scale + seed, p.y * scale + p.z * scale * 0.6f, 14)));
	};
}

void buildMig29(Craft& k) {
	const Color one = hexColor(0x7D8A8E), two = hexColor(0x5E6B62), under = hexColor(0x9FAEB6), rim = hexColor(0x8E979A);
	const Tone tone = fields(one, two, under, 0.36f, 3.0f);
	Skin hull;
	hull.ribs = {oval(0.9f, -0.20f, 0.012f, 0.012f, 0.012f, 9), oval(1.35f, -0.20f, 0.17f, 0.165f, 0.165f, 9), oval(2.2f, -0.17f, 0.40f, 0.39f, 0.39f, 9), oval(3.2f, -0.13f, 0.56f, 0.53f, 0.53f, 9),
		rib(4.0f, {{0.0f, 0.44f}, {0.05f, 0.438f}, {0.10f, 0.43f}, {0.46f, 0.23f}, {0.65f, -0.10f}, {0.61f, -0.37f}, {0.45f, -0.58f}, {0.24f, -0.68f}, {0.0f, -0.70f}}),
		rib(4.7f, {{0.0f, 0.50f}, {0.20f, 0.495f}, {0.41f, 0.47f}, {0.58f, 0.24f}, {0.71f, -0.05f}, {0.64f, -0.34f}, {0.47f, -0.57f}, {0.25f, -0.67f}, {0.0f, -0.69f}}, 0.3f),
		rib(5.6f, {{0.0f, 0.56f}, {0.22f, 0.555f}, {0.45f, 0.53f}, {0.65f, 0.31f}, {0.87f, 0.06f}, {0.68f, -0.28f}, {0.49f, -0.55f}, {0.25f, -0.65f}, {0.0f, -0.67f}}, 0.9f),
		rib(6.65f, {{0.0f, 0.985f}, {0.075f, 0.98f}, {0.15f, 0.95f}, {0.74f, 0.52f}, {1.38f, 0.14f}, {0.72f, -0.18f}, {0.50f, -0.50f}, {0.26f, -0.60f}, {0.0f, -0.62f}}, 1.0f),
		rib(8.2f, {{0.0f, 0.985f}, {0.20f, 0.95f}, {0.42f, 0.85f}, {0.95f, 0.51f}, {1.88f, 0.13f}, {0.80f, -0.03f}, {0.50f, -0.38f}, {0.26f, -0.48f}, {0.0f, -0.50f}}, 1.0f),
		rib(10.2f, {{0.0f, 0.84f}, {0.24f, 0.81f}, {0.50f, 0.73f}, {1.10f, 0.49f}, {1.96f, 0.12f}, {0.80f, 0.0f}, {0.50f, -0.22f}, {0.26f, -0.30f}, {0.0f, -0.32f}}, 1.0f),
		rib(12.5f, {{0.0f, 0.61f}, {0.25f, 0.595f}, {0.50f, 0.55f}, {1.14f, 0.45f}, {1.96f, 0.10f}, {0.75f, 0.0f}, {0.45f, -0.10f}, {0.25f, -0.15f}, {0.0f, -0.17f}}, 1.0f),
		rib(14.5f, {{0.0f, 0.40f}, {0.22f, 0.39f}, {0.42f, 0.35f}, {1.08f, 0.33f}, {1.80f, 0.08f}, {0.70f, 0.02f}, {0.40f, -0.03f}, {0.20f, -0.06f}, {0.0f, -0.07f}}, 1.0f),
		rib(15.6f, {{0.0f, 0.24f}, {0.14f, 0.235f}, {0.27f, 0.22f}, {0.38f, 0.17f}, {0.45f, 0.10f}, {0.38f, 0.05f}, {0.27f, 0.01f}, {0.14f, -0.01f}, {0.0f, -0.01f}}, 1.0f)};
	hull.creases = 1U << 4;
	hull.cuts = {-3.0f, -4.01f, -6.63f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 4.0f && s < 6.64f && q.u < 2.0f) return hole();
		if (s < 3.0f) return skinPaint(hexColor(0x6C7678), 0.55f);
		return skinPaint(tone(q.p, q.n), 0.52f);
	};
	const PaintFn section = bodyPaint(tone, 0.52f);
	const SkinFn wingPaint = foilPaint(tone, 0.52f);
	Foil wing;
	wing.st = {ws(8.55f, 1.85f, 0.10f, 4.95f, 0.045f), ws(10.35f, 3.85f, 0.03f, 2.95f, 0.042f), ws(11.84f, 5.50f, -0.03f, 1.32f, 0.04f), ws(12.10f, 5.68f, -0.04f, 0.92f, 0.04f)};
	Foil tail;
	tail.st = {ws(13.45f, 1.92f, 0.02f, 2.62f, 0.042f), ws(15.55f, 3.62f, -0.07f, 1.40f, 0.034f), ws(16.0f, 3.89f, -0.08f, 0.98f, 0.03f)};
	Foil fin;
	const float cant = 6.0f * kPi / 180.0f;
	fin.up = {0.0f, std::cos(cant), -std::sin(cant)};
	fin.st = {ws(10.75f, 1.86f, 0.28f, 4.25f, 0.035f), ws(12.15f, 1.93f, 0.92f, 2.72f, 0.04f), ws(14.25f, 2.13f, 2.78f, 1.10f, 0.032f)};
	fin.cuts = {1.88f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 1.88f ? vermilion : tone(q.p, {0.0f, 1.0f, 0.0f}), 0.52f); };

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.17f, 4.8f, hullPaint);
		const Section mouth{-6.55f, 0.99f, -0.52f, 0.40f, 0.43f, 0.43f, 7.0f, 0.62f};
		b.loft({mouth, {-7.7f, 0.99f, -0.50f, 0.43f, 0.45f, 0.45f, 6.0f, 0.15f}, {-10.0f, 1.0f, -0.36f, 0.50f, 0.48f, 0.50f, 3.4f}, {-12.6f, 1.0f, -0.18f, 0.55f, 0.52f, 0.52f, 2.4f}, {-15.0f, 0.99f, -0.06f, 0.50f, 0.49f, 0.49f, 2.0f}}, b.parts(6.0f), b.parts(30.0f), section, false, false);
		intake(b, mouth, {-9.0f, 0.99f, -0.34f, 0.38f, 0.38f, 0.38f, 2.0f}, rim);
		b.foil(wing, 0.0f, 0.12f, 0.0f, 1.0f, 2.0f, 12.0f, wingPaint);
		b.foil(wing, 0.12f, 1.0f, 0.0f, 0.77f, 4.0f, 11.0f, wingPaint);
		b.foil(wing, 1.0f, 1.90f, 0.0f, 0.74f, 4.0f, 11.0f, wingPaint);
		b.foil(wing, 1.90f, 3.0f, 0.0f, 1.0f, 3.0f, 12.0f, wingPaint);
		k.flap(wing, 0.12f, 1.0f, 0.77f, side, Drive::Flap, 0.0f, 0.08f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.90f, 0.74f, side, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(15.0f, 1.9f, 0.02f), {0.0f, 1.0f, -0.04f}, side, 0.40f, 0.15f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 3.0f, 10.0f, wingPaint); });
		b.loft({{-11.6f, 1.88f, 0.12f, 0.06f, 0.14f, 0.10f, 3.0f}, {-13.4f, 1.88f, 0.10f, 0.17f, 0.18f, 0.16f, 3.0f}, {-15.4f, 1.88f, 0.05f, 0.15f, 0.12f, 0.12f, 3.0f}, {-16.35f, 1.88f, 0.03f, 0.05f, 0.04f, 0.04f, 3.0f}}, b.parts(4.0f), b.parts(16.0f), section);
		b.foil(fin, 0.0f, 1.12f, 0.0f, 1.0f, 3.0f, 10.0f, finPaint);
		b.foil(fin, 1.12f, 1.78f, 0.0f, 0.72f, 4.0f, 9.0f, finPaint);
		b.foil(fin, 1.78f, 2.0f, 0.0f, 1.0f, 8.0f, 10.0f, finPaint);
		k.flap(fin, 1.12f, 1.78f, 0.72f, side, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
		petals(k, side, st(14.9f, 0.99f, -0.06f), 0.49f, 0.37f, 1.30f, 15, hexColor(0x625C55));
		pylon(b, 9.65f, 2.75f, 0.03f, 2.0f, 0.24f, under);
		buildStore(b, Store::R77, st(11.0f, 2.75f, -0.32f));
		pylon(b, 10.55f, 3.75f, 0.0f, 1.6f, 0.20f, under);
		buildStore(b, Store::R73, st(11.4f, 3.75f, -0.29f));
		pylon(b, 11.25f, 4.65f, -0.03f, 1.3f, 0.18f, under);
		buildStore(b, Store::R73, st(12.0f, 4.65f, -0.30f));
		trimmings(k, b, wing, 2.1f, side);
		if (!k.distant) {
			badge(b, onFoil(wing, 1.35f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.36f, false, vermilion);
			badge(b, onFoil(fin, 1.42f, side > 0.0f ? 0.42f : 0.42f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.26f, false, hexColor(0x2B2F30));
			// Slats over the top of the wing root that feed the engines on the ground
			for (int i = 0; i < 5; ++i) b.box(st(7.45f + 0.16f * static_cast<float>(i), 1.02f, 0.475f - 0.004f * static_cast<float>(i)), {0.045f, 0.17f, 0.012f}, dull(hexColor(0x30383A)));
		}
		gear(k, side, st(9.75f, 1.35f, -0.30f), st(10.0f, 1.55f, -1.53f), 0.42f, 0.28f, false, under);
	});
	gear(k, 1.0f, st(6.2f, 0.0f, -0.62f), st(6.45f, 0.0f, -1.67f), 0.28f, 0.14f, true, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{4.0f, 0.445f}, {4.3f, 0.75f}, {4.65f, 1.00f}, {5.0f, 1.11f}, {5.5f, 1.15f}, {6.1f, 1.08f}, {6.63f, 0.99f}};
	c.bows = {{4.70f, 4.745f}, {6.02f, 6.10f}};
	c.sillFrame = 0.38f;
	c.tint = hexColor(0x8C9C9A);
	c.frame = skinPaint(two, 0.5f);
	canopy(k, hull, c);
	Pit p;
	p.front = 4.12f; p.back = 6.0f; p.halfWidth = 0.40f; p.sill = 0.46f; p.floor = -0.38f;
	p.panelTop = 0.58f;
	p.seats = {{5.28f, 0.86f}};
	p.helmet = hexColor(0xE2E4E0);
	pit(k, p);
	b.tube(st(0.0f, 0.0f, -0.20f), st(0.95f, 0.0f, -0.20f), 0.008f, 0.03f, 8, steelPaint(hexColor(0x8E9498)));
	if (!k.distant) {
		b.ellipsoid(st(3.86f, 0.17f, 0.43f), {0.12f, 0.12f, 0.13f}, 12, plain({hexColor(0x15191D), 0.3f, 0.06f}));
		for (const float y : {-0.20f, 0.20f}) b.tube(st(0.52f, y * 0.4f, -0.20f), st(0.60f, y, -0.20f), 0.004f, 0.004f, 4, dull(kDark));
	}
	nozzles(k, 16.0f, 0.99f, -0.06f, 0.35f);
	k.info.wingtips = {k.at(12.9f, 5.68f, -0.04f), k.at(12.9f, -5.68f, -0.04f)};
	k.info.rails = {k.at(10.8f, 2.75f, -0.5f), k.at(10.8f, -2.75f, -0.5f)};
	k.info.gun = k.at(5.5f, -0.75f, 0.12f);
	k.info.ground = -1.95f;
}

// ---- Su-25 ----------------------------------------------------------------------------------------
// 15.53 m long with its probes, span 14.36 m, height 4.80 m; a nearly straight wing on the shoulders, an
// engine without afterburner on each side of an armoured fuselage, air brakes in pods at the wing tips.

// A plain jet pipe that does not move: an outer shell, the hot pipe inside it, and the end of the turbine.
void jetPipe(Craft& k, MeshBuilder& b, const Vec3& c, float r, float len, const Color& tone) {
	const int n = k.distant ? 12 : 40;
	turned(b, c, {-1.0f, 0.0f, 0.0f}, {{-0.04f, r * 1.10f}, {0.02f, r * 1.09f}, {len * 0.45f, r * 1.05f}, {len * 0.47f, r * 1.07f}, {len * 0.55f, r * 1.07f}, {len * 0.57f, r * 1.03f}, {len, r * 0.98f}, {len + 0.004f, r * 0.93f}},
		n, [&](size_t i) { return hot(lerp(tone, kBurnt, static_cast<float>(i) / 7.0f) * (i == 3 ? 0.7f : 1.0f)); });
	turned(b, c, {1.0f, 0.0f, 0.0f}, {{-len, r * 0.93f}, {-len * 0.4f, r * 0.88f}, {0.45f, r * 0.80f}}, n, [&](size_t) { return hot(hexColor(0x3A302B), 0.6f); });
	const Vec3 end = c + Vec3(0.45f, 0.0f, 0.0f);
	b.tube(end + Vec3(0.02f, 0.0f, 0.0f), end, r * 0.82f, r * 0.82f, n, lamp_(hexColor(0xE0581E), 0.16f), false, true);
	if (k.distant) return;
	turned(b, end, {-1.0f, 0.0f, 0.0f}, {{0.0f, r * 0.42f}, {0.10f, r * 0.38f}, {0.34f, r * 0.12f}, {0.40f, 0.001f}}, 24, [&](size_t) { return dull(hexColor(0x241C18)); });
	for (int i = 0; i < 9; ++i) { // struts that hold the cone
		const float a = kTau * static_cast<float>(i) / 9.0f;
		const Vec3 d(0.0f, std::cos(a), std::sin(a)), from = end - Vec3(0.10f, 0.0f, 0.0f);
		b.tube(from + d * (r * 0.35f), from + d * (r * 0.82f), 0.012f, 0.012f, 5, dull(hexColor(0x1A1512)), false, false);
	}
}

void buildSu25(Craft& k) {
	const Color sand = hexColor(0xA38D66), brown = hexColor(0x6B5038), green = hexColor(0x56603F), under = hexColor(0x8FA9B8), rim = hexColor(0x8E979A), bare = hexColor(0x77716A);
	const Tone tone = [=](const Vec3& p, const Vec3& n) {
		if (n.z < -0.30f) return under;
		const float one = noise2(p.x * 0.42f + 3.0f, p.y * 0.42f + p.z * 0.5f, 31), two = noise2(p.x * 0.38f - 9.0f, p.y * 0.38f - p.z * 0.4f, 32);
		return lerp(lerp(sand, green, smoothstep(-0.04f, 0.04f, one)), brown, smoothstep(0.12f, 0.20f, two));
	};
	Skin hull;
	hull.ribs = {
		rib(0.70f, {{0.0f, -0.40f}, {0.05f, -0.40f}, {0.10f, -0.40f}, {0.13f, -0.405f}, {0.135f, -0.415f}, {0.13f, -0.43f}, {0.10f, -0.437f}, {0.05f, -0.44f}, {0.0f, -0.44f}}, 0.6f),
		rib(0.98f, {{0.0f, -0.17f}, {0.09f, -0.17f}, {0.18f, -0.18f}, {0.25f, -0.24f}, {0.28f, -0.35f}, {0.26f, -0.46f}, {0.19f, -0.54f}, {0.10f, -0.57f}, {0.0f, -0.575f}}, 0.4f),
		rib(1.65f, {{0.0f, 0.02f}, {0.14f, 0.012f}, {0.28f, -0.03f}, {0.40f, -0.13f}, {0.45f, -0.32f}, {0.42f, -0.52f}, {0.31f, -0.66f}, {0.16f, -0.71f}, {0.0f, -0.72f}}),
		rib(2.35f, {{0.0f, 0.22f}, {0.16f, 0.215f}, {0.31f, 0.18f}, {0.46f, 0.02f}, {0.53f, -0.24f}, {0.50f, -0.52f}, {0.37f, -0.71f}, {0.19f, -0.78f}, {0.0f, -0.79f}}),
		rib(3.20f, {{0.0f, 0.31f}, {0.19f, 0.305f}, {0.37f, 0.27f}, {0.53f, 0.07f}, {0.60f, -0.22f}, {0.57f, -0.54f}, {0.43f, -0.75f}, {0.22f, -0.83f}, {0.0f, -0.84f}}),
		rib(4.20f, {{0.0f, 0.90f}, {0.12f, 0.88f}, {0.24f, 0.80f}, {0.50f, 0.32f}, {0.63f, -0.15f}, {0.60f, -0.54f}, {0.46f, -0.77f}, {0.24f, -0.86f}, {0.0f, -0.87f}}),
		rib(5.30f, {{0.0f, 0.90f}, {0.19f, 0.87f}, {0.36f, 0.78f}, {0.56f, 0.42f}, {0.64f, -0.08f}, {0.61f, -0.54f}, {0.47f, -0.79f}, {0.25f, -0.88f}, {0.0f, -0.89f}}),
		rib(7.00f, {{0.0f, 0.86f}, {0.21f, 0.84f}, {0.41f, 0.75f}, {0.58f, 0.42f}, {0.64f, -0.06f}, {0.61f, -0.54f}, {0.47f, -0.79f}, {0.25f, -0.88f}, {0.0f, -0.89f}}),
		rib(9.50f, {{0.0f, 0.80f}, {0.21f, 0.78f}, {0.40f, 0.69f}, {0.54f, 0.40f}, {0.58f, 0.0f}, {0.54f, -0.42f}, {0.41f, -0.64f}, {0.22f, -0.72f}, {0.0f, -0.73f}}),
		rib(12.0f, {{0.0f, 0.74f}, {0.17f, 0.72f}, {0.32f, 0.63f}, {0.43f, 0.42f}, {0.46f, 0.15f}, {0.42f, -0.14f}, {0.31f, -0.32f}, {0.16f, -0.38f}, {0.0f, -0.39f}}),
		rib(14.0f, {{0.0f, 0.64f}, {0.12f, 0.625f}, {0.22f, 0.57f}, {0.30f, 0.46f}, {0.32f, 0.30f}, {0.29f, 0.13f}, {0.21f, 0.02f}, {0.11f, -0.02f}, {0.0f, -0.03f}}),
		oval(15.05f, 0.42f, 0.17f, 0.17f, 0.17f, 9), oval(15.32f, 0.42f, 0.13f, 0.13f, 0.13f, 9)};
	hull.cuts = {-0.985f, -2.36f, -4.19f, -14.5f};
	const Paint window = {hexColor(0x10151A), 0.2f, 0.05f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s < 0.985f && q.u < 2.4f) return window; // the slanted pane of the laser rangefinder
		if (s > 2.355f && s < 4.195f && q.u < 2.0f) return hole();
		return skinPaint(tone(q.p, q.n), 0.62f);
	};
	const PaintFn section = [=](const Vec3& p, const Vec3& n) { return p.x < -10.6f ? hot(bare, 0.45f) : skinPaint(tone(p, n), 0.62f); };
	const PaintFn camo = bodyPaint(tone, 0.62f);
	const SkinFn wingPaint = foilPaint(tone, 0.62f);
	Foil wing; // the outer panel reaches a little further forward: the dog-tooth
	wing.st = {ws(5.86f, 0.50f, 0.47f, 3.25f, 0.105f), ws(6.93f, 3.58f, 0.335f, 2.34f, 0.105f), ws(6.84f, 3.62f, 0.333f, 2.43f, 0.105f), ws(8.02f, 6.90f, 0.19f, 1.26f, 0.10f)};
	Foil tail;
	tail.st = {ws(12.72f, 0.18f, 0.56f, 1.86f, 0.08f), ws(13.55f, 2.33f, 0.75f, 0.94f, 0.08f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(9.0f, 0.0f, 0.72f, 5.70f, 0.012f), ws(11.55f, 0.0f, 0.98f, 3.40f, 0.075f), ws(13.72f, 0.0f, 2.84f, 1.72f, 0.075f), ws(13.98f, 0.0f, 2.90f, 1.30f, 0.05f)};
	fin.cuts = {1.82f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return q.v > 1.82f ? skinPaint(saffron, 0.55f) : skinPaint(tone(q.p, {0.0f, 1.0f, 0.0f}), 0.62f); };

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.15f, 4.8f, hullPaint);
		// Engines in their own housings beside the fuselage
		const Section mouth{-4.98f, 1.02f, -0.08f, 0.40f, 0.44f, 0.46f, 2.4f, 0.14f};
		b.loft({mouth, {-5.6f, 1.02f, -0.09f, 0.47f, 0.52f, 0.54f, 2.4f, 0.04f}, {-7.2f, 1.02f, -0.11f, 0.53f, 0.57f, 0.60f, 2.5f}, {-9.0f, 1.0f, -0.11f, 0.52f, 0.54f, 0.58f, 2.4f}, {-10.4f, 0.98f, -0.10f, 0.46f, 0.47f, 0.48f, 2.1f}, {-11.3f, 0.97f, -0.10f, 0.385f, 0.385f, 0.385f, 2.0f}}, b.parts(7.0f), b.parts(34.0f), section, false, false);
		intake(b, mouth, {-7.0f, 1.0f, -0.10f, 0.38f, 0.40f, 0.40f, 2.0f}, rim);
		jetPipe(k, b, st(11.28f, 0.97f, -0.10f), 0.335f, 0.50f, bare);
		// Wing: slats of the leading edge stay closed; flaps inside, ailerons outside
		b.foil(wing, 0.0f, 0.16f, 0.0f, 1.0f, 2.0f, 13.0f, wingPaint);
		b.foil(wing, 0.16f, 0.98f, 0.0f, 0.70f, 4.0f, 12.0f, wingPaint);
		b.foil(wing, 0.98f, 2.02f, 0.0f, 1.0f, 40.0f, 13.0f, wingPaint);
		b.foil(wing, 2.02f, 2.30f, 0.0f, 0.70f, 4.0f, 12.0f, wingPaint);
		b.foil(wing, 2.30f, 2.94f, 0.0f, 0.71f, 4.0f, 12.0f, wingPaint);
		b.foil(wing, 2.94f, 3.0f, 0.0f, 1.0f, 8.0f, 13.0f, wingPaint);
		k.flap(wing, 0.16f, 0.98f, 0.70f, side, Drive::Flap, 0.0f, 0.05f, 0.0f, wingPaint);
		k.flap(wing, 2.02f, 2.30f, 0.70f, side, Drive::Flap, 0.0f, 0.05f, 0.0f, wingPaint);
		k.flap(wing, 2.30f, 2.94f, 0.71f, side, Drive::Flap, 0.0f, 0.38f, 0.0f, wingPaint);
		// Pods at the tips: a lamp in the nose, halves of the air brake behind
		b.loft({{-7.35f, 6.98f, 0.17f, 0.02f, 0.02f, 0.02f, 2.0f}, {-7.55f, 6.98f, 0.17f, 0.11f, 0.11f, 0.12f, 2.0f}, {-8.1f, 6.98f, 0.17f, 0.18f, 0.18f, 0.20f, 2.6f}, {-9.4f, 6.98f, 0.17f, 0.20f, 0.18f, 0.20f, 3.0f}, {-10.0f, 6.98f, 0.17f, 0.17f, 0.10f, 0.11f, 3.0f}, {-10.2f, 6.98f, 0.17f, 0.13f, 0.03f, 0.03f, 3.0f}}, b.parts(6.0f), b.parts(26.0f), camo);
		// Tailplane, fixed in flight, with elevators
		b.foil(tail, 0.0f, 0.10f, 0.0f, 1.0f, 4.0f, 11.0f, wingPaint);
		b.foil(tail, 0.10f, 0.95f, 0.0f, 0.66f, 6.0f, 10.0f, wingPaint);
		b.foil(tail, 0.95f, 1.0f, 0.0f, 1.0f, 8.0f, 11.0f, wingPaint);
		k.flap(tail, 0.10f, 0.95f, 0.66f, side, Drive::Elevator, 0.40f, 0.0f, 0.0f, wingPaint);
		// Five pylons under each wing
		const float at[5] = {2.02f, 2.78f, 3.52f, 4.42f, 5.42f};
		for (int i = 0; i < 5; ++i) {
			const float s = 6.30f + (at[i] - 0.5f) * 0.345f, z = 0.44f - (at[i] - 0.5f) * 0.044f, drop = i == 4 ? 0.20f : 0.30f;
			pylon(b, s + 0.25f, at[i], z - 0.02f, i == 4 ? 1.25f : 1.9f, drop, under);
			if (i == 0) buildStore(b, Store::Drop800, st(s + 1.05f, at[i], z - 0.66f));
			else if (i < 3) buildStore(b, Store::Fab500, st(s + 1.15f, at[i], z - 0.55f));
			else if (i == 3) buildStore(b, Store::B8, st(s + 1.10f, at[i], z - 0.59f));
			else buildStore(b, Store::R60, st(s + 0.75f, at[i], z - 0.31f));
		}
		if (!k.distant) {
			b.ellipsoid(st(7.62f, 7.10f, 0.17f), {0.09f, 0.05f, 0.05f}, 10, plain(lamp_(side > 0.0f ? hexColor(0x30FF80) : hexColor(0xFF3020), 6.0f)));
			for (const float e : {-1.0f, 1.0f}) b.box(st(9.55f, 6.98f, 0.17f + e * 0.004f), {0.60f, 0.205f, 0.004f}, dull(kDark)); // where the brake opens
			b.box(st(8.55f, 6.98f, 0.352f), {0.014f, 0.17f, 0.004f}, dull(kDark));
			badge(b, onFoil(wing, 2.45f, 0.36f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.34f, true, ivory);
			badge(b, onFoil(fin, 1.28f, 0.42f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.30f, true, ivory);
			stencil(b, "25", [&, side](float a, float c) { const Vec3 p = hull.spot(-(1.86f + (side > 0.0f ? 0.44f - a : a)), 3.75f - c * 2.0f); return p + Vec3(0.0f, 0.008f, 0.0f); }, {0.0f, 1.0f, 0.0f}, 0.34f, ivory);
			for (int i = 0; i < 4; ++i) { // wicks
				const Vec3 p = wing.spot(lerpf(2.35f, 2.9f, static_cast<float>(i) / 3.0f), 1.0f, 0.0f);
				b.tube(p + Vec3(0.02f, 0.0f, 0.0f), p - Vec3(0.12f, 0.0f, 0.0f), 0.006f, 0.003f, 4, dull(kDark));
			}
			// Cooling scoops on the engine housings, steps and grips below the cockpit
			for (const float s : {7.7f, 8.9f}) b.boxTapered(st(s, 1.08f, 0.47f), {0.16f, 0.07f, 0.045f}, 0.7f, 0.8f, camo({-s, 1.0f, 0.4f}, {0.0f, 0.0f, 1.0f}), dull(kDark));
			for (int i = 0; i < 3; ++i) b.box(hull.spot(-(3.35f + 0.10f * static_cast<float>(i)), 4.0f + 0.55f * static_cast<float>(i)), {0.09f, 0.012f, 0.03f}, dull(kDark));
			// Flare launchers on top beside the fin
			for (int i = 0; i < 8; ++i) b.tube(st(11.9f + 0.09f * static_cast<float>(i), 0.20f, 0.68f), st(11.9f + 0.09f * static_cast<float>(i), 0.21f, 0.735f), 0.034f, 0.034f, 10, steelPaint(hexColor(0x9A9EA2), 0.45f), false, true);
		}
		gear(k, side, st(7.95f, 1.16f, -0.50f), st(8.05f, 1.25f, -1.48f), 0.42f, 0.30f, false, under);
	});
	gear(k, 1.0f, st(4.40f, 0.0f, -0.72f), st(4.48f, 0.0f, -1.57f), 0.33f, 0.20f, false, under);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 1.0f, 0.0f, 1.0f, 5.0f, 12.0f, finPaint);
	b.foil(fin, 1.0f, 1.08f, 0.0f, 1.0f, 10.0f, 12.0f, finPaint);
	b.foil(fin, 1.08f, 1.78f, 0.0f, 0.70f, 6.0f, 10.0f, finPaint);
	b.foil(fin, 1.78f, 3.0f, 0.0f, 1.0f, 6.0f, 12.0f, finPaint);
	k.flap(fin, 1.08f, 1.46f, 0.70f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
	k.flap(fin, 1.46f, 1.78f, 0.70f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
	Canopy c;
	c.crown = {{2.36f, 0.225f}, {2.58f, 0.52f}, {2.84f, 0.84f}, {3.15f, 1.00f}, {3.52f, 1.05f}, {3.90f, 1.01f}, {4.19f, 0.91f}};
	c.bows = {{2.90f, 2.945f}, {3.76f, 4.185f}};
	c.sillFrame = 0.55f;
	c.shape = 2.3f;
	c.tint = hexColor(0x8C9C9A);
	c.frame = skinPaint(green, 0.55f);
	canopy(k, hull, c);
	Pit p;
	p.front = 2.44f; p.back = 3.98f; p.halfWidth = 0.37f; p.sill = 0.25f; p.floor = -0.55f;
	p.panelTop = 0.42f;
	p.seats = {{3.28f, 0.70f}};
	p.helmet = hexColor(0xE2E4E0);
	p.wall = hexColor(0x3E5A5C); // the blue-green of the type's cockpits
	pit(k, p);
	// Two booms with probes for the air data
	for (const float y : {-0.115f, 0.115f}) {
		const float tip = y > 0.0f ? 0.0f : 0.22f;
		b.tube(st(tip, y, -0.24f), st(tip + 0.35f, y, -0.24f), 0.007f, 0.017f, 8, steelPaint(hexColor(0x8E9498)));
		b.tube(st(tip + 0.35f, y, -0.24f), st(1.05f, y, -0.20f), 0.020f, 0.026f, 10, skinPaint(green));
		if (!k.distant) for (const float e : {-1.0f, 1.0f}) b.quad(st(tip + 0.36f, y, -0.24f), st(tip + 0.44f, y, -0.24f), st(tip + 0.47f, y, -0.24f + 0.075f * e), st(tip + 0.43f, y, -0.24f + 0.075f * e), {0.0f, y > 0.0f ? 1.0f : -1.0f, 0.0f}, steelPaint(hexColor(0x8E9498)));
	}
	if (!k.distant) {
		// The twin-barrelled gun lies under the left side of the nose
		b.boxTapered(st(2.55f, -0.26f, -0.80f), {0.80f, 0.13f, 0.07f}, 0.94f, 0.8f, skinPaint(under, 0.6f), skinPaint(under, 0.6f));
		for (const float y : {-0.30f, -0.22f}) {
			b.tube(st(1.36f, y, -0.79f), st(1.80f, y, -0.79f), 0.028f, 0.028f, 14, steelPaint(hexColor(0x44474A), 0.4f), false, false);
			b.tube(st(1.36f, y, -0.79f), st(1.363f, y, -0.79f), 0.028f, 0.018f, 14, dull(kDark), false, false);
			b.tube(st(1.42f, y, -0.79f), st(1.46f, y, -0.79f), 0.018f, 0.018f, 10, dull(kDark), false, true);
		}
		b.box(st(1.85f, -0.62f, -0.62f), {0.55f, 0.006f, 0.05f}, hot(hexColor(0x5C5650), 0.5f)); // plate against the blast
		blade(b, 5.7f, 0.0f, 0.88f, 0.34f, 0.26f, kDark);
		blade(b, 6.4f, 0.0f, -0.90f, 0.30f, -0.18f, kDark);
		b.ellipsoid(st(8.2f, 0.0f, 0.85f), {0.10f, 0.05f, 0.05f}, 10, plain(lamp_(hexColor(0xFF3020), 3.0f)));
		b.tube(st(15.31f, 0.0f, 0.42f), st(15.36f, 0.0f, 0.42f), 0.125f, 0.10f, 18, dull(hexColor(0x9A4030), 0.7f), false, true); // cover of the brake parachute
	}
	nozzles(k, 11.75f, 0.97f, -0.10f, 0.30f);
	k.info.reheat = false;
	k.info.wingtips = {k.at(10.1f, 7.0f, 0.17f), k.at(10.1f, -7.0f, 0.17f)};
	k.info.rails = {k.at(8.2f, 5.42f, -0.1f), k.at(8.2f, -5.42f, -0.1f)};
	k.info.gun = k.at(1.30f, -0.26f, -0.79f);
	k.info.ground = -1.90f;
}

// ---- Su-35S ---------------------------------------------------------------------------------------
// 21.9 m long, span 15.3 m over the wing-tip pods, height 5.9 m; leading edges swept 42 degrees.

void buildSu35(Craft& k) {
	const Color one = hexColor(0x3F4B54), two = hexColor(0x54626C), under = hexColor(0x8FA6B4), rim = hexColor(0x77858D);
	const Tone tone = fields(one, two, under, 0.28f, 11.0f);
	Skin hull;
	hull.ribs = {oval(0.0f, -0.58f, 0.012f, 0.012f, 0.012f, 9), oval(0.5f, -0.55f, 0.20f, 0.19f, 0.19f, 9), oval(1.5f, -0.45f, 0.46f, 0.44f, 0.44f, 9), oval(2.8f, -0.28f, 0.68f, 0.63f, 0.63f, 9),
		rib(4.3f, {{0.0f, 0.50f}, {0.05f, 0.498f}, {0.10f, 0.49f}, {0.55f, 0.25f}, {0.80f, -0.14f}, {0.76f, -0.46f}, {0.56f, -0.74f}, {0.30f, -0.88f}, {0.0f, -0.90f}}),
		rib(5.1f, {{0.0f, 0.58f}, {0.21f, 0.575f}, {0.43f, 0.55f}, {0.69f, 0.29f}, {0.86f, -0.08f}, {0.80f, -0.43f}, {0.59f, -0.73f}, {0.31f, -0.87f}, {0.0f, -0.89f}}, 0.2f),
		rib(6.3f, {{0.0f, 0.66f}, {0.24f, 0.655f}, {0.48f, 0.63f}, {0.77f, 0.38f}, {0.99f, 0.05f}, {0.84f, -0.36f}, {0.62f, -0.70f}, {0.32f, -0.83f}, {0.0f, -0.85f}}, 0.7f),
		rib(7.7f, {{0.0f, 1.13f}, {0.09f, 1.12f}, {0.18f, 1.09f}, {0.84f, 0.60f}, {1.32f, 0.15f}, {0.86f, -0.26f}, {0.61f, -0.64f}, {0.32f, -0.77f}, {0.0f, -0.79f}}, 1.0f),
		rib(9.2f, {{0.0f, 1.15f}, {0.22f, 1.11f}, {0.46f, 0.99f}, {1.02f, 0.58f}, {2.00f, 0.15f}, {1.00f, -0.04f}, {0.60f, -0.50f}, {0.32f, -0.65f}, {0.0f, -0.67f}}, 1.0f),
		rib(11.5f, {{0.0f, 1.0f}, {0.26f, 0.96f}, {0.54f, 0.86f}, {1.26f, 0.55f}, {2.42f, 0.13f}, {1.00f, 0.0f}, {0.60f, -0.34f}, {0.32f, -0.45f}, {0.0f, -0.47f}}, 1.0f),
		rib(14.0f, {{0.0f, 0.78f}, {0.28f, 0.76f}, {0.58f, 0.69f}, {1.35f, 0.53f}, {2.46f, 0.12f}, {1.00f, 0.0f}, {0.60f, -0.18f}, {0.32f, -0.27f}, {0.0f, -0.29f}}, 1.0f),
		rib(17.0f, {{0.0f, 0.50f}, {0.26f, 0.49f}, {0.50f, 0.45f}, {1.38f, 0.46f}, {2.36f, 0.10f}, {0.95f, 0.02f}, {0.55f, -0.05f}, {0.30f, -0.10f}, {0.0f, -0.12f}}, 1.0f),
		rib(18.4f, {{0.0f, 0.40f}, {0.20f, 0.385f}, {0.36f, 0.33f}, {0.48f, 0.24f}, {0.55f, 0.14f}, {0.46f, 0.04f}, {0.34f, -0.04f}, {0.20f, -0.08f}, {0.0f, -0.09f}}, 0.6f),
		rib(20.6f, {{0.0f, 0.30f}, {0.09f, 0.29f}, {0.17f, 0.26f}, {0.22f, 0.20f}, {0.24f, 0.14f}, {0.22f, 0.08f}, {0.17f, 0.02f}, {0.09f, -0.01f}, {0.0f, -0.02f}}),
		rib(21.9f, {{0.0f, 0.25f}, {0.05f, 0.24f}, {0.09f, 0.22f}, {0.12f, 0.18f}, {0.13f, 0.14f}, {0.12f, 0.10f}, {0.09f, 0.06f}, {0.05f, 0.04f}, {0.0f, 0.03f}})};
	hull.creases = 1U << 4;
	hull.cuts = {-2.6f, -4.32f, -7.68f, -21.2f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 4.31f && s < 7.69f && q.u < 2.0f) return hole();
		if (s < 2.6f || s > 21.2f) return skinPaint(hexColor(0xD2D5D3), 0.5f);
		return skinPaint(tone(q.p, q.n), 0.46f);
	};
	const PaintFn section = bodyPaint(tone);
	const SkinFn wingPaint = foilPaint(tone);
	Foil wing;
	wing.st = {ws(9.95f, 2.25f, 0.12f, 6.0f, 0.045f), ws(12.10f, 4.65f, 0.11f, 4.05f, 0.042f), ws(14.52f, 7.34f, 0.10f, 1.86f, 0.04f)};
	Foil tail;
	tail.st = {ws(16.75f, 2.40f, -0.02f, 3.25f, 0.04f), ws(19.0f, 4.75f, -0.02f, 1.62f, 0.032f), ws(19.4f, 4.95f, -0.02f, 1.10f, 0.03f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(14.25f, 2.32f, 0.10f, 4.05f, 0.045f), ws(17.02f, 2.32f, 3.40f, 1.86f, 0.034f), ws(17.40f, 2.32f, 3.65f, 1.38f, 0.03f)};
	fin.cuts = {0.88f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.88f ? vermilion : tone(q.p, {0.0f, 1.0f, 0.0f})); };

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.20f, 4.8f, hullPaint);
		const Section mouth{-8.15f, 1.36f, -0.62f, 0.50f, 0.58f, 0.58f, 8.0f, 0.60f};
		b.loft({mouth, {-9.6f, 1.36f, -0.58f, 0.53f, 0.58f, 0.60f, 7.0f, 0.15f}, {-12.4f, 1.34f, -0.44f, 0.60f, 0.58f, 0.62f, 3.4f}, {-15.4f, 1.32f, -0.26f, 0.66f, 0.62f, 0.62f, 2.4f}, {-18.2f, 1.32f, -0.12f, 0.62f, 0.61f, 0.61f, 2.0f}}, b.parts(6.0f), b.parts(32.0f), section, false, false);
		intake(b, mouth, {-11.0f, 1.36f, -0.40f, 0.46f, 0.46f, 0.46f, 2.0f}, rim);
		b.foil(wing, 0.0f, 0.08f, 0.0f, 1.0f, 2.0f, 12.0f, wingPaint);
		b.foil(wing, 0.08f, 1.0f, 0.0f, 0.78f, 5.0f, 11.0f, wingPaint);
		b.foil(wing, 1.0f, 1.55f, 0.0f, 0.74f, 4.0f, 11.0f, wingPaint);
		b.foil(wing, 1.55f, 2.0f, 0.0f, 1.0f, 4.0f, 12.0f, wingPaint);
		k.flap(wing, 0.08f, 1.0f, 0.78f, side, Drive::Flap, 0.0f, 0.22f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.55f, 0.74f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(18.6f, 2.4f, -0.02f), {0.0f, 1.0f, 0.0f}, side, 0.40f, 0.16f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 4.0f, 10.0f, wingPaint); });
		b.loft({{-13.8f, 2.34f, 0.08f, 0.06f, 0.10f, 0.10f, 3.0f}, {-15.6f, 2.34f, 0.04f, 0.20f, 0.20f, 0.22f, 3.0f}, {-18.4f, 2.34f, -0.01f, 0.18f, 0.16f, 0.16f, 3.0f}, {-19.7f, 2.34f, -0.02f, 0.05f, 0.05f, 0.05f, 3.0f}}, b.parts(4.0f), b.parts(16.0f), section);
		b.foil(fin, 0.0f, 0.22f, 0.0f, 1.0f, 4.0f, 11.0f, finPaint);
		b.foil(fin, 0.22f, 0.82f, 0.0f, 0.70f, 6.0f, 9.0f, finPaint);
		b.foil(fin, 0.82f, 2.0f, 0.0f, 1.0f, 6.0f, 11.0f, finPaint);
		k.flap(fin, 0.22f, 0.82f, 0.70f, side, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
		// Fins under the booms
		Foil keel;
		keel.up = {0.0f, 1.0f, 0.0f};
		keel.st = {ws(15.6f, 2.36f, -0.10f, 2.1f, 0.03f), ws(16.5f, 2.36f, -0.95f, 1.0f, 0.03f)};
		b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 2.0f, 7.0f, all(skinPaint(under)));
		petals(k, side, st(18.1f, 1.32f, -0.12f), 0.61f, 0.44f, 1.85f, 17, hexColor(0x5E5953), 0.75f, 0.26f);
		// Jammer pods on the wing tips
		b.loft({{-14.0f, 7.50f, 0.10f, 0.02f, 0.02f, 0.02f, 2.0f}, {-14.35f, 7.50f, 0.10f, 0.125f, 0.13f, 0.13f, 2.4f}, {-16.9f, 7.50f, 0.10f, 0.14f, 0.14f, 0.14f, 2.4f}, {-17.3f, 7.50f, 0.10f, 0.06f, 0.06f, 0.06f, 2.0f}}, b.parts(4.0f), b.parts(14.0f), section);
		pylon(b, 13.3f, 6.35f, 0.08f, 1.6f, 0.20f, under);
		buildStore(b, Store::R73, st(14.2f, 6.35f, -0.22f));
		pylon(b, 12.4f, 5.30f, 0.05f, 2.0f, 0.24f, under);
		buildStore(b, Store::R77, st(13.7f, 5.30f, -0.30f));
		pylon(b, 11.3f, 4.05f, 0.05f, 2.4f, 0.28f, under);
		buildStore(b, Store::R77, st(12.8f, 4.05f, -0.35f));
		buildStore(b, Store::R77, st(12.6f, 1.36f, -1.20f));
		trimmings(k, b, wing, 1.6f, side);
		if (!k.distant) {
			badge(b, onFoil(wing, 1.05f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.50f, false, vermilion);
			badge(b, onFoil(fin, 0.55f, 0.36f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.34f, false, hexColor(0xC9D0D2));
		}
		gear(k, side, st(12.6f, 2.0f, -0.10f), st(12.8f, 2.18f, -1.74f), 0.51f, 0.32f, false, under);
	});
	gear(k, 1.0f, st(6.8f, 0.0f, -0.75f), st(7.1f, 0.0f, -1.93f), 0.32f, 0.17f, true, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{4.31f, 0.505f}, {4.65f, 0.86f}, {5.05f, 1.17f}, {5.50f, 1.33f}, {6.1f, 1.39f}, {6.9f, 1.29f}, {7.69f, 1.135f}};
	c.bows = {{5.24f, 5.285f}, {6.85f, 6.94f}};
	c.sillFrame = 0.34f;
	c.tint = hexColor(0x9A9468);
	c.frame = skinPaint(one);
	canopy(k, hull, c);
	Pit p;
	p.front = 4.45f; p.back = 6.8f; p.halfWidth = 0.44f; p.sill = 0.56f; p.floor = -0.36f;
	p.panelTop = 0.70f;
	p.seats = {{5.90f, 1.08f}};
	p.helmet = hexColor(0xE2E4E0);
	pit(k, p);
	if (!k.distant) {
		b.ellipsoid(st(4.12f, 0.20f, 0.48f), {0.14f, 0.13f, 0.15f}, 12, plain({hexColor(0x15191D), 0.3f, 0.06f}));
		blade(b, 9.4f, 0.0f, 1.13f, 0.34f, 0.22f, kDark);
	}
	nozzles(k, 19.6f, 1.32f, -0.12f, 0.41f);
	k.info.wingtips = {k.at(16.6f, 7.5f, 0.10f), k.at(16.6f, -7.5f, 0.10f)};
	k.info.rails = {k.at(12.6f, 4.05f, -0.6f), k.at(12.6f, -4.05f, -0.6f)};
	k.info.gun = k.at(7.5f, 1.1f, 0.35f);
	k.info.ground = -2.25f;
}

// ---- MiG-31 ---------------------------------------------------------------------------------------
// 22.69 m long, span 13.46 m, height 6.15 m; a two-seat interceptor, all box intakes and engines.

void buildMig31(Craft& k) {
	const Color grey = hexColor(0x8B9498), under = hexColor(0x99A3A8), bare = hexColor(0x8A8782);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(under, grey, smoothstep(-0.4f, 0.1f, n.z + 0.2f * noise2(p.x * 0.5f, p.y, 6))); };
	Skin hull;
	hull.ribs = {oval(0.0f, -0.24f, 0.015f, 0.015f, 0.015f, 9), oval(0.6f, -0.23f, 0.21f, 0.21f, 0.21f, 9), oval(1.8f, -0.20f, 0.49f, 0.48f, 0.48f, 9), oval(3.1f, -0.16f, 0.67f, 0.64f, 0.64f, 9),
		rib(4.3f, {{0.0f, 0.50f}, {0.06f, 0.498f}, {0.12f, 0.49f}, {0.54f, 0.28f}, {0.74f, -0.08f}, {0.70f, -0.42f}, {0.53f, -0.67f}, {0.28f, -0.79f}, {0.0f, -0.81f}}),
		rib(5.2f, {{0.0f, 0.58f}, {0.21f, 0.575f}, {0.42f, 0.55f}, {0.67f, 0.32f}, {0.80f, -0.02f}, {0.75f, -0.40f}, {0.56f, -0.68f}, {0.30f, -0.80f}, {0.0f, -0.82f}}),
		rib(7.0f, {{0.0f, 0.66f}, {0.23f, 0.655f}, {0.46f, 0.63f}, {0.73f, 0.41f}, {0.86f, 0.05f}, {0.81f, -0.36f}, {0.62f, -0.69f}, {0.33f, -0.81f}, {0.0f, -0.83f}}),
		rib(8.6f, {{0.0f, 0.965f}, {0.10f, 0.96f}, {0.20f, 0.93f}, {0.82f, 0.62f}, {0.98f, 0.12f}, {0.92f, -0.36f}, {0.75f, -0.72f}, {0.40f, -0.85f}, {0.0f, -0.87f}}),
		rib(10.6f, {{0.0f, 1.0f}, {0.26f, 0.985f}, {0.54f, 0.94f}, {1.20f, 0.80f}, {1.50f, 0.36f}, {1.10f, -0.30f}, {0.90f, -0.74f}, {0.50f, -0.89f}, {0.0f, -0.91f}}),
		rib(14.0f, {{0.0f, 0.99f}, {0.30f, 0.98f}, {0.62f, 0.94f}, {1.25f, 0.80f}, {1.62f, 0.36f}, {1.15f, -0.30f}, {0.92f, -0.74f}, {0.50f, -0.88f}, {0.0f, -0.90f}}),
		rib(18.0f, {{0.0f, 0.84f}, {0.32f, 0.84f}, {0.64f, 0.83f}, {1.18f, 0.72f}, {1.52f, 0.30f}, {1.10f, -0.30f}, {0.85f, -0.66f}, {0.46f, -0.78f}, {0.0f, -0.78f}}),
		rib(20.4f, {{0.0f, 0.48f}, {0.30f, 0.60f}, {0.64f, 0.68f}, {1.12f, 0.60f}, {1.44f, 0.16f}, {1.12f, -0.34f}, {0.82f, -0.58f}, {0.42f, -0.52f}, {0.0f, -0.40f}})};
	hull.cuts = {-3.1f, -4.31f, -8.58f, -19.0f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 4.3f && s < 8.59f && q.u < 2.0f) return hole();
		if (s < 3.1f) return skinPaint(hexColor(0x3C4346), 0.5f);
		if (s > 19.0f) return hot(bare, 0.42f);
		return skinPaint(tone(q.p, q.n));
	};
	const PaintFn section = [=](const Vec3& p, const Vec3& n) { return p.x < -19.0f ? hot(bare, 0.42f) : skinPaint(tone(p, n)); };
	const SkinFn wingPaint = foilPaint(tone);
	Foil wing;
	wing.st = {ws(9.0f, 1.40f, 0.62f, 7.75f, 0.035f), ws(10.55f, 1.95f, 0.58f, 6.10f, 0.038f), ws(12.62f, 4.32f, 0.42f, 4.10f, 0.037f), ws(14.72f, 6.73f, 0.25f, 2.05f, 0.036f)};
	Foil tail;
	tail.st = {ws(17.15f, 1.42f, -0.18f, 4.10f, 0.038f), ws(20.55f, 4.40f, -0.22f, 1.55f, 0.03f)};
	Foil fin;
	const float cant = 8.0f * kPi / 180.0f;
	fin.up = {0.0f, std::cos(cant), -std::sin(cant)};
	fin.st = {ws(15.05f, 1.24f, 0.62f, 5.35f, 0.036f), ws(19.05f, 1.69f, 3.60f, 1.95f, 0.03f), ws(19.70f, 1.72f, 3.85f, 1.20f, 0.03f)};
	fin.cuts = {0.86f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.86f ? vermilion : tone(q.p, {0.0f, 1.0f, 0.0f})); };

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.20f, 4.8f, hullPaint);
		// Tall box intakes, their upper lip far ahead
		const Section mouth{-7.65f, 1.33f, -0.10f, 0.44f, 0.74f, 0.74f, 10.0f, 0.95f};
		b.loft({mouth, {-9.3f, 1.34f, -0.10f, 0.46f, 0.76f, 0.76f, 9.0f, 0.2f}, {-12.5f, 1.30f, -0.12f, 0.54f, 0.78f, 0.76f, 6.0f}, {-16.5f, 1.02f, -0.08f, 0.72f, 0.80f, 0.74f, 3.2f}, {-20.4f, 0.78f, -0.02f, 0.725f, 0.70f, 0.70f, 2.1f}}, b.parts(7.0f), b.parts(34.0f), section, false, false);
		intake(b, mouth, {-11.4f, 1.10f, -0.05f, 0.42f, 0.56f, 0.56f, 2.4f}, grey);
		b.foil(wing, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 13.0f, wingPaint);
		b.foil(wing, 1.0f, 2.0f, 0.0f, 0.79f, 4.0f, 11.0f, wingPaint);
		b.foil(wing, 2.0f, 2.85f, 0.0f, 0.75f, 4.0f, 11.0f, wingPaint);
		b.foil(wing, 2.85f, 3.0f, 0.0f, 1.0f, 6.0f, 12.0f, wingPaint);
		k.flap(wing, 1.0f, 2.0f, 0.79f, side, Drive::Flap, 0.0f, 0.12f, 0.0f, wingPaint);
		k.flap(wing, 2.0f, 2.85f, 0.75f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		// Fence on the wing
		b.quad(wing.spot(2.0f, 0.02f, 1.0f), wing.spot(2.0f, 0.55f, 1.0f), wing.spot(2.0f, 0.55f, 1.0f) + Vec3(0.0f, 0.0f, 0.13f), wing.spot(2.0f, 0.02f, 1.0f) + Vec3(-0.2f, 0.0f, 0.13f), {0.0f, 1.0f, 0.0f}, skinPaint(grey));
		b.quad(wing.spot(2.0f, 0.02f, 1.0f), wing.spot(2.0f, 0.55f, 1.0f), wing.spot(2.0f, 0.55f, 1.0f) + Vec3(0.0f, 0.0f, 0.13f), wing.spot(2.0f, 0.02f, 1.0f) + Vec3(-0.2f, 0.0f, 0.13f), {0.0f, -1.0f, 0.0f}, skinPaint(grey));
		k.moving(Drive::Elevator, st(19.4f, 1.45f, -0.18f), {0.0f, 1.0f, 0.0f}, side, 0.36f, 0.14f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 1.0f, 0.0f, 1.0f, 7.0f, 10.0f, wingPaint); });
		b.foil(fin, 0.0f, 0.12f, 0.0f, 1.0f, 6.0f, 11.0f, finPaint);
		b.foil(fin, 0.12f, 0.62f, 0.0f, 0.78f, 6.0f, 10.0f, finPaint);
		b.foil(fin, 0.62f, 2.0f, 0.0f, 1.0f, 5.0f, 11.0f, finPaint);
		k.flap(fin, 0.12f, 0.62f, 0.78f, side, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
		Foil keel;
		keel.up = normalize(Vec3(0.0f, 0.97f, 0.24f));
		keel.st = {ws(16.3f, 1.12f, -0.50f, 3.6f, 0.03f), ws(17.9f, 1.36f, -1.42f, 1.7f, 0.03f)};
		b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 8.0f, all(skinPaint(under)));
		petals(k, side, st(20.35f, 0.78f, -0.02f), 0.70f, 0.60f, 1.95f, 18, hexColor(0x6E675F), 0.6f);
		// Long-range missiles half sunk into the belly
		buildStore(b, Store::R33, st(10.9f, 0.48f, -0.98f));
		buildStore(b, Store::R33, st(15.4f, 0.48f, -0.96f));
		pylon(b, 12.7f, 3.9f, 0.38f, 2.4f, 0.30f, under);
		buildStore(b, Store::R73, st(14.0f, 3.9f, -0.02f));
		trimmings(k, b, wing, 2.88f, side);
		if (!k.distant) {
			badge(b, onFoil(wing, 2.35f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.50f, false, vermilion);
			badge(b, onFoil(fin, 0.42f, 0.42f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.36f, false, hexColor(0x34393B));
		}
		gear(k, side, {{st(13.0f, 1.45f, -0.60f), st(12.85f, 1.72f, -1.82f)}, {st(13.6f, 1.45f, -0.60f), st(13.9f, 1.95f, -1.82f)}}, 0.48f, 0.28f, false, under);
	});
	gear(k, 1.0f, st(6.9f, 0.0f, -0.78f), st(7.1f, 0.0f, -1.97f), 0.33f, 0.19f, true, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{4.3f, 0.505f}, {4.7f, 0.85f}, {5.1f, 1.07f}, {5.6f, 1.15f}, {6.4f, 1.13f}, {7.3f, 1.09f}, {8.0f, 1.03f}, {8.59f, 0.97f}};
	c.bows = {{5.10f, 5.145f}, {6.42f, 6.72f}, {7.75f, 8.58f}};
	c.sillFrame = 0.72f;
	c.tint = hexColor(0x84928E);
	c.frame = skinPaint(grey);
	canopy(k, hull, c);
	Pit p;
	p.front = 4.45f; p.back = 7.8f; p.halfWidth = 0.44f; p.sill = 0.55f; p.floor = -0.42f;
	p.panelTop = 0.66f;
	p.seats = {{5.72f, 0.88f}, {7.32f, 0.86f}};
	p.helmet = hexColor(0xE2E4E0);
	pit(k, p);
	b.tube(st(-0.0f, 0.0f, -0.24f), st(0.2f, 0.0f, -0.24f), 0.01f, 0.03f, 6, steelPaint(hexColor(0x8E9498)));
	nozzles(k, 22.0f, 0.78f, -0.02f, 0.56f);
	k.info.wingtips = {k.at(16.3f, 6.7f, 0.25f), k.at(16.3f, -6.7f, 0.25f)};
	k.info.rails = {k.at(11.5f, 0.6f, -1.2f), k.at(11.5f, -0.6f, -1.2f)};
	k.info.gun = k.at(12.0f, 1.75f, -0.5f);
	k.info.ground = -2.30f;
}

// ---- Tu-95MS --------------------------------------------------------------------------------------
// 49.13 m long, span 50.04 m, height 13.3 m; four engines, each with two propellers of 5.6 m that turn
// against each other; wings swept 35 degrees.

void buildTu95(Craft& k) {
	const Color grey = hexColor(0x9AA0A2), under = hexColor(0xB9BEBF), bare = hexColor(0xA7A9A8);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(under, grey, smoothstep(-0.5f, 0.0f, n.z + 0.15f * noise2(p.x * 0.3f, p.y * 0.3f, 5))); };
	Skin hull;
	hull.ribs = {oval(0.35f, -0.35f, 0.05f, 0.05f, 0.05f, 9), oval(0.65f, -0.35f, 0.46f, 0.44f, 0.46f, 9), oval(1.5f, -0.28f, 0.86f, 0.82f, 0.85f, 9), oval(2.8f, -0.12f, 1.18f, 1.14f, 1.16f, 9), oval(4.5f, 0.0f, 1.40f, 1.38f, 1.38f, 9), oval(7.0f, 0.0f, 1.45f, 1.45f, 1.45f, 9), oval(15.0f, 0.0f, 1.45f, 1.45f, 1.45f, 9), oval(27.0f, 0.0f, 1.45f, 1.45f, 1.45f, 9),
		oval(33.0f, 0.04f, 1.43f, 1.42f, 1.42f, 9), oval(39.0f, 0.24f, 1.18f, 1.20f, 1.18f, 9), oval(44.0f, 0.55f, 0.86f, 0.88f, 0.86f, 9), oval(47.0f, 0.78f, 0.66f, 0.70f, 0.66f, 9), oval(48.4f, 0.85f, 0.50f, 0.56f, 0.50f, 9), oval(48.75f, 0.86f, 0.28f, 0.34f, 0.30f, 9)};
	hull.cuts = {-1.9f, -2.98f, -3.20f, -5.25f, -47.0f, -47.8f};
	const Paint window = {hexColor(0x10151A), 0.2f, 0.06f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s < 1.9f) return skinPaint(hexColor(0x6A7072), 0.5f); // radar nose
		if (s > 3.198f && s < 5.252f && q.u < 2.0f) return hole(); // below the flight deck
		if (s > 2.978f && s < 3.202f && q.u < 1.6f) return dull(hexColor(0x141618), 0.88f);
		if (s > 47.0f && s < 47.8f && q.u > 1.2f && q.u < 3.6f) return window; // tail gunner
		return skinPaint(tone(q.p, q.n), 0.40f, 0.35f);
	};
	const PaintFn section = bodyPaint(tone, 0.40f, 0.35f);
	const SkinFn wingPaint = foilPaint(tone, 0.40f, 0.35f);
	Foil wing;
	wing.st = {ws(14.7f, 1.0f, 0.42f, 8.75f, 0.13f), ws(22.75f, 12.3f, -0.05f, 5.90f, 0.12f), ws(31.6f, 24.4f, -0.58f, 3.15f, 0.10f), ws(32.7f, 25.02f, -0.60f, 1.70f, 0.09f)};
	Foil tail;
	tail.st = {ws(40.9f, 0.6f, 1.15f, 5.6f, 0.09f), ws(46.0f, 7.0f, 1.42f, 2.5f, 0.08f), ws(46.75f, 7.39f, 1.44f, 1.5f, 0.08f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(33.8f, 0.0f, 1.25f, 13.2f, 0.018f), ws(39.6f, 0.0f, 2.55f, 7.65f, 0.07f), ws(45.45f, 0.0f, 8.55f, 3.10f, 0.08f), ws(46.0f, 0.0f, 8.80f, 2.0f, 0.07f)};
	fin.cuts = {1.86f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 1.86f ? vermilion : tone(q.p, {0.0f, 1.0f, 0.0f}), 0.40f, 0.35f); };

	auto propeller = [&](MeshBuilder& b, const Vec3& hub, float handed) {
		const Paint blackBlade = dull(hexColor(0x2C2F31), 0.4f), tip = dull(hexColor(0xC9A227), 0.5f);
		for (int i = 0; i < 4; ++i) {
			const float a = kTau * static_cast<float>(i) / 4.0f + (handed > 0.0f ? 0.0f : 0.39f);
			const Vec3 d(0.0f, std::cos(a), std::sin(a)), t(0.0f, -d.z, d.y);
			auto rail = [&](float r, float e) {
				const float w = 0.27f * smoothstep(0.35f, 1.2f, r) * (1.0f - 0.35f * smoothstep(2.0f, 2.8f, r)) + 0.09f, twist = lerpf(1.05f, 0.42f, r / 2.8f) * handed;
				return hub + d * r + (t * std::cos(twist) + Vec3(std::sin(twist), 0.0f, 0.0f)) * (w * e);
			};
			const int n = b.fineness < 0.9f ? 1 : 6;
			for (int s = 0; s < n; ++s) {
				const float r0 = lerpf(0.42f, 2.8f, static_cast<float>(s) / static_cast<float>(n)), r1 = lerpf(0.42f, 2.8f, static_cast<float>(s + 1) / static_cast<float>(n));
				const Vec3 p0 = rail(r0, -1.0f), p1 = rail(r0, 1.0f), p2 = rail(r1, 1.0f), p3 = rail(r1, -1.0f), out = normalize(cross(p1 - p0, p3 - p0));
				for (const float e : {-1.0f, 1.0f}) {
					const Vec3 lift = out * (0.02f * e);
					b.quad(p0 + lift, p1 + lift, p2 + lift, p3 + lift, out * e, s == n - 1 && n > 1 ? tip : blackBlade);
				}
			}
		}
		b.tube(hub + Vec3(0.24f, 0.0f, 0.0f), hub - Vec3(0.24f, 0.0f, 0.0f), 0.50f, 0.55f, std::max(10, b.parts(24.0f)), steelPaint(bare, 0.3f), false, false);
	};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.49f, 4.8f, hullPaint);
		b.foil(wing, 0.0f, 0.10f, 0.0f, 1.0f, 2.0f, 13.0f, wingPaint);
		b.foil(wing, 0.10f, 1.0f, 0.0f, 1.0f, 7.0f, 13.0f, wingPaint);
		b.foil(wing, 1.0f, 1.90f, 0.0f, 0.76f, 7.0f, 11.0f, wingPaint);
		b.foil(wing, 1.90f, 3.0f, 0.0f, 1.0f, 3.0f, 12.0f, wingPaint);
		k.flap(wing, 1.0f, 1.90f, 0.76f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		b.foil(tail, 0.0f, 1.0f, 0.0f, 0.70f, 6.0f, 10.0f, wingPaint);
		b.foil(tail, 1.0f, 2.0f, 0.0f, 1.0f, 3.0f, 10.0f, wingPaint);
		k.flap(tail, 0.06f, 1.0f, 0.70f, side, Drive::Elevator, 0.36f, 0.0f, 0.0f, wingPaint);
		// Fences over the wing
		for (const float v : {0.55f, 1.15f, 1.6f})
			for (const float e : {-1.0f, 1.0f}) b.quad(wing.spot(v, 0.04f, 1.0f), wing.spot(v, 0.80f, 1.0f), wing.spot(v, 0.80f, 1.0f) + Vec3(0.0f, 0.0f, 0.26f), wing.spot(v, 0.08f, 1.0f) + Vec3(0.0f, 0.0f, 0.28f), {0.0f, e, 0.0f}, skinPaint(grey));
		for (int i = 0; i < 2; ++i) {
			const float y = i == 0 ? 6.3f : 12.9f, s = i == 0 ? 13.85f : 18.75f, z = i == 0 ? 0.02f : -0.30f;
			b.loft({{-s, y, z, 0.56f, 0.56f, 0.56f, 2.0f}, {-s - 0.5f, y, z - 0.04f, 0.66f, 0.62f, 0.76f, 2.1f}, {-s - 2.2f, y, z - 0.04f, 0.74f, 0.70f, 0.84f, 2.2f}, {-s - 5.2f, y, z + 0.0f, 0.70f, 0.66f, 0.70f, 2.2f}, {-s - 8.5f, y, z + 0.05f, 0.40f, 0.34f, 0.40f, 2.0f}, {-s - 10.0f, y, z + 0.08f, 0.04f, 0.04f, 0.04f, 2.0f}}, b.parts(7.0f), b.parts(24.0f), section);
			// Air inlet around the shaft, cooler scoop below, exhausts at the sides
			b.ring(st(s + 0.02f, y, z), {1.0f, 0.0f, 0.0f}, 0.57f, 0.035f, std::max(10, b.parts(28.0f)), 6, hot(bare));
			b.boxTapered(st(s + 1.3f, y, z - 0.86f), {1.1f, 0.26f, 0.14f}, 0.95f, 0.8f, skinPaint(under), skinPaint(under));
			b.box(st(s + 0.19f, y, z - 0.86f), {0.02f, 0.21f, 0.09f}, dull(kDark));
			for (const float e : {-1.0f, 1.0f}) b.ellipsoid(st(s + 5.6f, y + e * 0.66f, z - 0.05f), {0.55f, 0.10f, 0.20f}, 10, plain(hot(hexColor(0x3A3430), 0.6f)));
			k.moving(Drive::Propeller, st(s - 0.32f, y * side, z), {1.0f, 0.0f, 0.0f}, 1.0f, 0.0f, 34.0f, 0.0f, [&](MeshBuilder& m) {
				m.mirror(false);
				const float yy = y * side;
				propeller(m, st(s - 0.32f, yy, z), 1.0f);
				m.loft({{-s + 1.55f, yy, z, 0.02f, 0.02f, 0.02f, 2.0f}, {-s + 1.25f, yy, z, 0.27f, 0.27f, 0.27f, 2.0f}, {-s + 0.55f, yy, z, 0.50f, 0.50f, 0.50f, 2.0f}}, m.parts(4.0f), m.parts(22.0f), plain(steelPaint(bare, 0.3f)));
			});
			k.moving(Drive::Propeller, st(s - 0.32f, y * side, z), {1.0f, 0.0f, 0.0f}, 1.0f, 0.0f, -34.0f, 0.0f, [&](MeshBuilder& m) {
				m.mirror(false);
				propeller(m, st(s + 0.0f, y * side, z), -1.0f);
			});
		}
		// The main wheels fold back into long pods behind the inner engines.
		b.loft({{-19.5f, 6.3f, -0.20f, 0.30f, 0.30f, 0.50f, 2.2f}, {-22.0f, 6.3f, -0.25f, 0.95f, 0.60f, 0.85f, 2.6f}, {-26.0f, 6.3f, -0.15f, 0.95f, 0.65f, 0.80f, 2.6f}, {-29.2f, 6.3f, 0.05f, 0.40f, 0.30f, 0.35f, 2.2f}, {-30.4f, 6.3f, 0.10f, 0.03f, 0.03f, 0.03f, 2.0f}}, b.parts(6.0f), b.parts(22.0f), section);
		trimmings(k, b, wing, 2.0f, side);
		if (!k.distant) {
			badge(b, onFoil(wing, 1.5f, 0.38f, 1.0f), {0.0f, 0.0f, 1.0f}, 1.35f, false, vermilion);
			badge(b, onFoil(fin, 1.35f, 0.42f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 1.0f, false, hexColor(0x3A4043));
			for (int i = 0; i < 5; ++i) { // blister and cabin windows
				const Vec3 p = hull.spot(-(5.6f + 0.55f * static_cast<float>(i)), 3.1f);
				b.ellipsoid(p, {0.13f, 0.05f, 0.13f}, 8, plain(window));
			}
			b.ellipsoid(hull.spot(-44.6f, 3.9f), {0.42f, 0.20f, 0.36f}, 14, plain(window));
		}
		gear(k, side, {{st(22.06f, 6.3f, -0.9f), st(21.55f, 6.3f, -3.75f)}, {st(22.74f, 6.3f, -0.9f), st(23.25f, 6.3f, -3.75f)}}, 0.75f, 0.45f, true, under, true);
	});
	gear(k, 1.0f, st(7.6f, 0.0f, -1.35f), st(7.8f, 0.0f, -3.95f), 0.55f, 0.32f, true, under);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 1.0f, 0.0f, 0.985f, 3.0f, 12.0f, finPaint);
	b.foil(fin, 1.0f, 1.80f, 0.0f, 0.72f, 7.0f, 10.0f, finPaint);
	b.foil(fin, 1.80f, 3.0f, 0.0f, 1.0f, 6.0f, 11.0f, finPaint);
	k.flap(fin, 1.02f, 1.80f, 0.72f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
	// Flight deck: a raised roof with a band of framed windows
	const std::vector<Section> deck = {{-2.75f, 0.0f, 0.70f, 0.80f, 0.10f, 0.4f, 2.4f}, {-3.55f, 0.0f, 0.78f, 0.98f, 0.82f, 0.5f, 2.8f}, {-4.9f, 0.0f, 0.78f, 1.08f, 0.90f, 0.5f, 2.8f}, {-7.2f, 0.0f, 0.75f, 0.92f, 0.74f, 0.5f, 2.6f}, {-9.4f, 0.0f, 0.75f, 0.40f, 0.40f, 0.5f, 2.2f}};
	if (k.distant) b.loft(deck, b.parts(8.0f), b.parts(48.0f), [=](const Vec3& p, const Vec3& n) { return p.x < -2.95f && p.x > -4.95f && p.z > 0.86f && n.z < 0.86f ? window : skinPaint(tone(p, n), 0.40f, 0.35f); });
	else {
		// Up close the windows are panes in frames, with the crew's room behind them.
		auto shape = [&](float s, float a, float in) {
			size_t i = 0;
			while (i + 2 < deck.size() && -deck[i + 1].x < s) ++i;
			const Section &p = deck[i], &q = deck[i + 1];
			const float t = (-s - p.x) / (q.x - p.x);
			return Section{-s, 0.0f, lerpf(p.z, q.z, t), lerpf(p.w, q.w, t) - in, lerpf(p.top, q.top, t) - in, lerpf(p.bottom, q.bottom, t), lerpf(p.shape, q.shape, t)}.at(a);
		};
		auto normal = [&](float s, float a, float in) {
			const Vec3 v = normalize(cross(shape(s, a + 0.02f, in) - shape(s, a - 0.02f, in), shape(s + 0.02f, a, in) - shape(s - 0.02f, a, in)), {0.0f, 0.0f, 1.0f}), c(-s, 0.0f, 0.75f);
			return dot(v, shape(s, a, in) - c) < 0.0f ? -v : v;
		};
		const float rows[] = {2.75f, 2.93f, 2.99f, 3.14f, 3.29f, 3.50f, 3.58f, 3.85f, 4.12f, 4.20f, 4.45f, 4.72f, 4.80f, 5.3f, 6.0f, 6.6f, 7.2f, 7.8f, 8.4f, 9.0f, 9.4f};
		const float edge[] = {-0.45f, 0.0f, 0.20f, 0.26f, 0.44f, 0.62f, 0.68f, 0.90f, 1.05f, 1.11f, 1.34f, 1.545f, kPi * 0.5f};
		std::vector<float> turn(edge, edge + 13);
		for (int i = 11; i >= 0; --i) turn.push_back(kPi - edge[i]);
		auto glazed = [](float s, float a) {
			a = std::min(a, kPi - a);
			if (s > 2.99f && s < 3.50f) return (a > 0.26f && a < 0.62f) || (a > 0.68f && a < 1.05f) || (a > 1.11f && a < 1.545f);
			return a > 0.26f && a < 1.05f && ((s > 3.58f && s < 4.12f) || (s > 4.20f && s < 4.72f));
		};
		const Paint glass = pane(hexColor(0x8FA3A6)), lining = dull(hexColor(0xB4C2BC), 0.75f), frame = dull(hexColor(0x8A9894), 0.7f);
		for (size_t i = 0; i + 1 < std::size(rows); ++i)
			for (size_t j = 0; j + 1 < turn.size(); ++j) {
				const float s0 = rows[i], s1 = rows[i + 1], a0 = turn[j], a1 = turn[j + 1], sm = (s0 + s1) * 0.5f, am = (a0 + a1) * 0.5f;
				const Vec3 pos[4] = {shape(s0, a0, 0.0f), shape(s0, a1, 0.0f), shape(s1, a1, 0.0f), shape(s1, a0, 0.0f)};
				const Vec3 nrm[4] = {normal(s0 + 0.03f, a0, 0.0f), normal(s0 + 0.03f, a1, 0.0f), normal(s1 - 0.03f, a1, 0.0f), normal(s1 - 0.03f, a0, 0.0f)};
				const bool clear = glazed(sm, am), room = sm > 2.93f && sm < 5.3f;
				b.quadSmooth(pos, nrm, clear ? glass : skinPaint(tone(shape(sm, am, 0.0f), normal(sm, am, 0.0f)), 0.40f, 0.35f));
				if (!room) continue;
				const float in = 0.035f;
				const Vec3 back[4] = {shape(s0, a0, in), shape(s0, a1, in), shape(s1, a1, in), shape(s1, a0, in)};
				if (!clear) {
					const Vec3 way[4] = {-nrm[0], -nrm[1], -nrm[2], -nrm[3]};
					b.quadSmooth(back, way, sm < 4.80f && am > 0.2f && am < kPi - 0.2f ? frame : lining);
					continue;
				}
				// The depth of the frame, where the next piece is not glass
				const Vec3 mid = shape(sm, am, in * 0.5f);
				const bool open[4] = {glazed(sm, a0 - 0.02f), glazed(s1 + 0.02f, am), glazed(sm, a1 + 0.02f), glazed(s0 - 0.02f, am)};
				const int e[4][2] = {{0, 3}, {3, 2}, {2, 1}, {1, 0}};
				for (int q = 0; q < 4; ++q)
					if (!open[q]) b.quad(pos[e[q][0]], pos[e[q][1]], back[e[q][1]], back[e[q][0]], mid - (pos[e[q][0]] + back[e[q][1]]) * 0.5f, frame);
			}
		// The wall behind the seats with its door, shelves between the seats and the sides, a pedestal in the middle
		const Paint wall = dull(hexColor(0x5E7470), 0.75f), trim = dull(hexColor(0x26302F), 0.7f);
		b.quad(st(5.28f, -1.06f, 0.2f), st(5.28f, 1.06f, 0.2f), st(5.28f, 1.06f, 1.72f), st(5.28f, -1.06f, 1.72f), {1.0f, 0.0f, 0.0f}, wall);
		b.box(st(5.26f, 0.0f, 0.90f), {0.012f, 0.30f, 0.66f}, trim);
		b.box(st(5.245f, 0.0f, 0.90f), {0.012f, 0.27f, 0.63f}, wall);
		b.quad(st(4.78f, -1.06f, 0.945f), st(5.28f, -1.06f, 0.945f), st(5.28f, 1.06f, 0.945f), st(4.78f, 1.06f, 0.945f), {0.0f, 0.0f, 1.0f}, trim);
		for (const float y : {-1.0f, 1.0f}) b.quad(st(3.20f, y * 0.70f, 0.952f), st(4.78f, y * 0.89f, 0.952f), st(4.78f, y * 1.08f, 0.952f), st(3.20f, y * 0.96f, 0.952f), {0.0f, 0.0f, 1.0f}, trim);
		b.box(st(4.02f, 0.0f, 0.65f), {0.78f, 0.045f, 0.312f}, trim);
		for (int i = 0; i < 4; ++i) { // four throttle levers, one for each engine
			const float y = (static_cast<float>(i) - 1.5f) * 0.022f;
			b.tube(st(3.75f, y, 0.96f), st(3.71f, y, 1.05f), 0.005f, 0.005f, 8, steelPaint(hexColor(0x8A8E90)));
			b.ellipsoid(st(3.71f, y, 1.055f), {0.014f, 0.0095f, 0.014f}, 10, plain(dull(hexColor(0x17191B), 0.45f)));
		}
		for (const float y : {-0.47f, 0.47f}) {
			Pit p;
			p.front = 3.22f; p.back = 4.8f; p.halfWidth = 0.42f; p.sill = 0.95f; p.floor = 0.07f;
			p.panelTop = 1.05f;
			p.seats = {{4.14f, 1.27f}};
			p.wall = hexColor(0x5E7470);
			p.helmet = hexColor(0xD8DAD4);
			p.sight = false;
			p.guest = y > 0.0f;
			p.aside = y;
			pit(k, p);
		}
	}
	if (!k.distant) {
		b.tube(st(-0.0f, 0.0f, 0.62f), st(2.6f, 0.0f, 0.92f), 0.055f, 0.14f, 12, skinPaint(under)); // refuelling probe
		b.ellipsoid(st(0.02f, 0.0f, 0.62f), {0.12f, 0.06f, 0.06f}, 8, plain(steelPaint(bare)));
		for (const float y : {-0.10f, 0.10f}) b.tube(st(48.5f, y, 0.86f), st(49.13f, y, 0.84f), 0.028f, 0.024f, 8, hot(hexColor(0x3B3E40)));
		blade(b, 11.0f, 0.0f, 1.44f, 0.6f, 0.4f, grey);
		blade(b, 28.0f, 0.0f, 1.44f, 0.5f, 0.35f, grey);
		b.ellipsoid(st(20.0f, 0.0f, -1.40f), {1.5f, 0.55f, 0.22f}, 16, plain(skinPaint(under)));
		// A drum launcher with cruise missiles shows as the closed doors of the weapon bay.
		for (const float y : {-0.55f, 0.0f, 0.55f}) b.box(st(24.6f, y, -1.455f + std::fabs(y) * 0.19f), {3.3f, 0.012f, 0.012f}, dull(hexColor(0x565C5E)));
	}
	k.info.wingtips = {k.at(33.6f, 25.0f, -0.6f), k.at(33.6f, -25.0f, -0.6f)};
	k.info.rails = {k.at(24.0f, 1.0f, -2.0f), k.at(24.0f, -1.0f, -2.0f)};
	k.info.gun = k.at(1.2f, 0.0f, -1.15f); // the player's; the tail guns are for show
	if (k.distant) k.info.eye = k.at(4.11f, -0.47f, 1.29f);
	k.info.nozzles = {k.at(19.9f, 6.3f, 0.0f), k.at(19.9f, -6.3f, 0.0f), k.at(24.8f, 12.9f, -0.3f), k.at(24.8f, -12.9f, -0.3f)};
	k.info.nozzleRadius = 0.0f; // propellers: smoke, but no flame
	k.info.ground = -4.50f;
}

// ---- S-70 Okhotnik ---------------------------------------------------------------------------------
// About 14 m long with a span of about 20 m; no sizes have been published by the maker. A flying wing
// with one engine: air comes in over the nose and leaves through a round nozzle.

void buildS70(Craft& k) {
	const Color top = hexColor(0x5C666D), under = hexColor(0x79848B), rim = hexColor(0x8D989E);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return n.z < -0.1f ? under : top * (1.0f + 0.05f * noise2(p.x * 0.5f, p.y * 0.5f, 2)); };
	const SkinFn wingPaint = [=](const SkinSpot& q) { return skinPaint(q.u < 0.03f || q.u > 0.975f ? rim : tone(q.p, q.n), 0.46f, 0.1f); };
	const PaintFn section = bodyPaint(tone, 0.46f, 0.1f);
	Foil wing;
	wing.st = {ws(0.0f, 0.0f, 0.0f, 13.2f, 0.115f), ws(1.05f, 1.0f, 0.0f, 12.35f, 0.115f), ws(3.65f, 3.5f, 0.0f, 7.75f, 0.11f), ws(6.75f, 6.5f, 0.0f, 5.40f, 0.09f), ws(10.05f, 9.7f, 0.0f, 2.75f, 0.075f), ws(11.05f, 10.0f, 0.0f, 1.5f, 0.07f)};
	k.both([&](MeshBuilder& b, float side) {
		b.foil(wing, 0.0f, 2.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 2.0f, 3.0f, 0.0f, 0.82f, 5.0f, 13.0f, wingPaint);
		b.foil(wing, 3.0f, 3.95f, 0.0f, 0.76f, 5.0f, 12.0f, wingPaint);
		b.foil(wing, 3.95f, 5.0f, 0.0f, 1.0f, 3.0f, 14.0f, wingPaint);
		k.flap(wing, 2.02f, 3.0f, 0.82f, side, Drive::Elevator, 0.30f, 0.12f, 0.0f, wingPaint);
		k.flap(wing, 3.0f, 3.95f, 0.76f, side, Drive::Flap, 0.16f, 0.34f, 0.0f, wingPaint);
		trimmings(k, b, wing, 4.0f, side);
		if (!k.distant) {
			badge(b, onFoil(wing, 2.9f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.52f, false, vermilion);
			b.tube(st(2.3f, 2.05f, 0.0f), st(1.35f, 2.05f, 0.0f), 0.03f, 0.008f, 6, steelPaint(hexColor(0x8E9498))); // air data probes
			// Toothed doors of the weapon bays
			for (int i = 0; i < 8; ++i) {
				const float s0 = 4.6f + 0.5f * static_cast<float>(i), zig = i % 2 ? 0.08f : 0.0f, zag = i % 2 ? 0.0f : 0.08f, z0 = -0.84f + 0.012f * static_cast<float>(i);
				b.quad(st(s0, 0.95f + zig, z0), st(s0 + 0.5f, 0.95f + zag, z0 + 0.012f), st(s0 + 0.5f, 0.98f + zag, z0 + 0.012f), st(s0, 0.98f + zig, z0), {0.0f, 0.0f, -1.0f}, dull(hexColor(0x3B4449), 0.6f));
			}
		}
		gear(k, side, st(7.4f, 1.9f, -0.5f), st(7.6f, 2.1f, -1.72f), 0.42f, 0.28f, false, under);
	});
	gear(k, 1.0f, st(3.0f, 0.0f, -0.6f), st(3.2f, 0.0f, -1.86f), 0.28f, 0.17f, true, under);
	MeshBuilder& b = k.body;
	const Section mouth{-2.35f, 0.0f, 0.86f, 0.78f, 0.36f, 0.34f, 2.8f, -0.75f};
	b.loft({mouth, {-3.6f, 0.0f, 0.78f, 1.02f, 0.52f, 0.5f, 2.6f, -0.2f}, {-6.0f, 0.0f, 0.62f, 1.20f, 0.60f, 0.8f, 2.5f}, {-9.0f, 0.0f, 0.40f, 1.05f, 0.55f, 0.9f, 2.4f}, {-11.6f, 0.0f, 0.22f, 0.76f, 0.58f, 0.72f, 2.2f}, {-12.6f, 0.0f, 0.18f, 0.62f, 0.60f, 0.60f, 2.0f}}, b.parts(6.0f), b.parts(34.0f), section, false, false);
	intake(b, mouth, {-5.2f, 0.0f, 0.42f, 0.45f, 0.45f, 0.45f, 2.0f}, rim);
	petals(k, 1.0f, st(12.5f, 0.0f, 0.18f), 0.60f, 0.45f, 1.5f, 16, hexColor(0x5E5953));
	if (!k.distant) {
		b.ellipsoid(st(1.35f, 0.0f, -0.42f), {0.22f, 0.17f, 0.16f}, 12, plain({hexColor(0x15191D), 0.3f, 0.06f}));
		blade(b, 7.6f, 0.0f, 1.16f, 0.30f, 0.18f, kDark);
	}
	k.info.nozzles = {k.at(13.8f, 0.0f, 0.18f)};
	k.info.nozzleRadius = 0.42f;
	k.info.wingtips = {k.at(12.4f, 9.95f, 0.0f), k.at(12.4f, -9.95f, 0.0f)};
	k.info.rails = {k.at(6.5f, 0.95f, -1.0f), k.at(6.5f, -0.95f, -1.0f)};
	k.info.gun = k.at(1.5f, 0.0f, -0.4f);
	k.info.eye = k.at(-0.05f, 0.0f, 0.0f); // the camera in the nose
	k.info.ground = -2.14f;
}
} // namespace

AircraftFacts aircraftFacts(ModelId id) {
	switch (id) {
	case ModelId::F16C: return {15.03f, 9.45f, 5.09f};
	case ModelId::Typhoon: return {15.96f, 10.95f, 5.28f};
	case ModelId::F15E: return {19.43f, 13.05f, 5.63f};
	case ModelId::F22A: return {18.92f, 13.56f, 5.08f};
	case ModelId::Su57: return {20.1f, 14.1f, 4.6f, true};
	case ModelId::S70: return {14.0f, 20.0f, 3.5f, true};
	case ModelId::MiG29: return {17.32f, 11.36f, 4.73f};
	case ModelId::MiG31: return {22.69f, 13.46f, 6.15f};
	case ModelId::Tu95: return {49.13f, 50.04f, 13.3f};
	case ModelId::Su35: return {21.9f, 15.3f, 5.9f};
	case ModelId::Su25: return {15.53f, 14.36f, 4.8f};
	default: return {};
	}
}

bool buildAircraft(ModelId id, AircraftMeshes& out) {
	struct Type { ModelId id; void (*build)(Craft&); float cg; };
	static const Type types[] = {
		{ModelId::F16C, buildF16, 8.75f}, {ModelId::Typhoon, buildTyphoon, 9.1f}, {ModelId::F15E, buildF15, 11.2f}, {ModelId::F22A, buildF22, 10.6f}, {ModelId::Su57, buildSu57, 11.4f},
		{ModelId::MiG29, buildMig29, 10.1f}, {ModelId::Su35, buildSu35, 12.6f}, {ModelId::MiG31, buildMig31, 13.2f}, {ModelId::Tu95, buildTu95, 23.6f}, {ModelId::S70, buildS70, 7.6f}, {ModelId::Su25, buildSu25, 7.6f},
	};
	for (const Type& t : types) {
		if (t.id != id) continue;
		Craft simple(out, out.distant, true, t.cg);
		t.build(simple);
		out.info = ModelInfo();
		out.parts.reserve(kPartsEach);
		Craft fine(out, out.body, false, t.cg);
		t.build(fine);
		for (const std::function<void()>& job : fine.later) job();
		out.body.finish();
		out.distant.finish();
		for (MeshData& p : out.parts) p.finish();
		out.info.radius = out.body.boundingRadius();
		return true;
	}
	return false;
}

} // namespace sg
