#include "SgAircraft.h"

#include <string>

#include "SgNoise.h"

namespace sg {

using palette::ivory, palette::saffron, palette::teal, palette::vermilion, palette::lamp, palette::leaf; // not all of it: "black" and "sand" mean something else here

namespace {

// Lengths are measured back from the tip of the nose, as in a drawing: station s lies at x = -s.
// A Craft moves everything so that the centre of gravity becomes the origin of the model.

Paint skinPaint(const Color& c, float rough = 0.46f, float metal = 0.0f) { return {c, metal, rough, 0.0f, Detail::Airframe}; }
Paint hot(const Color& c, float rough = 0.42f) { return {c, 0.88f, rough, 0.0f, Detail::Hot}; }
Paint dull(const Color& c, float rough = 0.8f) { return {c, 0.0f, rough}; }
Paint steelPaint(const Color& c, float rough = 0.35f) { return {c, 0.85f, rough}; }
Paint lamp_(const Color& c, float power) { return {c, 0.0f, 0.5f, power}; }
Paint pane(const Color& c) { return {c, 0.0f, 0.05f, 0.0f, Detail::Glass}; }
Paint display(float u, float v, int kind) { return {Color(u, v, static_cast<float>(kind) / 32.0f), 0.0f, 0.12f, 1.0f, Detail::Screen}; }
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

// The flat head of a screw or a rivet.
void stud(MeshBuilder& b, const Vec3& p, const Vec3& n, float r, const Paint& paint) {
	const Vec3 u = normalize(std::fabs(n.x) > 0.8f ? cross(n, Vec3(0.0f, 1.0f, 0.0f)) : cross(n, Vec3(1.0f, 0.0f, 0.0f))), v = cross(n, u), c = p + n * 0.0012f;
	auto rim = [&](int i) { const float a = kTau * static_cast<float>(i) / 6.0f; return p + (u * std::cos(a) + v * std::sin(a)) * r; };
	for (int i = 0; i < 6; ++i) b.tri(c, rim(i), rim(i + 1), n, paint);
}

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
	float mirrorZ = 0.0f;        // height of the mirrors on the first frame; 0: none
	bool topMirror = false;      // and two smaller ones above
	float mirrorSize = 0.85f;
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
	k.both([&](MeshBuilder& b, float) { // screws along the sill and along every bow
		const Paint head = steelPaint(hexColor(0x7C8386), 0.4f);
		const int count = static_cast<int>((back - front - 0.12f) / 0.075f);
		for (int i = 0; i <= count; ++i) {
			const float x = -lerpf(front + 0.06f, back - 0.06f, static_cast<float>(i) / static_cast<float>(count)), u = 6.0f - c.sillFrame * 0.5f;
			stud(b, s.spot(x, u), s.normal(x, u), 0.007f, head);
		}
		for (const Vec2& w : c.bows)
			for (const float x : {-(w.x + 0.012f), -(w.y - 0.012f)})
				for (int i = 0; i < 16; ++i) {
					const float u = 0.15f + 0.34f * static_cast<float>(i);
					stud(b, s.spot(x, u), s.normal(x, u), 0.005f, head);
				}
	});
	// The same frames as the pilot sees them.
	k.both([&](MeshBuilder& b, float) {
		auto strip = [&](float s0, float s1, float u0, float u1, bool sill) {
			const Vec3 e[4] = {s.spot(-s0, u0), s.spot(-s0, u1), s.spot(-s1, u1), s.spot(-s1, u0)};
			Vec3 in[4];
			for (int i = 0; i < 4; ++i) {
				const float x = i < 2 ? -s0 : -s1, u = i == 0 || i == 3 ? u0 : u1;
				in[i] = e[i] - s.normal(x, u) * (sill ? 0.022f : 0.042f);
			}
			b.quad(in[0], in[1], in[2], in[3], normalize(Vec3(0.0f, 0.0f, 0.3f) - (in[0] + in[2]) * 0.5f + Vec3((in[0].x + in[2].x) * 0.5f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, -1.0f)), dull(kDark, 0.7f));
			if (sill) { // only its upper edge shows
				b.quad(e[0], e[3], in[3], in[0], {0.0f, 0.0f, 1.0f}, dull(kDark, 0.7f));
				return;
			}
			b.quad(e[0], e[1], in[1], in[0], {1.0f, 0.0f, 0.0f}, dull(kDark, 0.7f));
			b.quad(e[3], e[2], in[2], in[3], {-1.0f, 0.0f, 0.0f}, dull(kDark, 0.7f));
		};
		for (const Vec2& w : c.bows) {
			const float x = -w.y;
			for (int i = 0; i < 24; ++i) { // bolts in the face of the bow, and the seal of the glass in front of them
				const float u0 = 0.25f * static_cast<float>(i), u1 = u0 + 0.25f;
				auto deep = [&](float u, float by) { return s.spot(x, u) - s.normal(x, u) * by - Vec3(0.0015f, 0.0f, 0.0f); };
				if (i % 2 == 0) b.tube(deep(u0 + 0.12f, 0.024f), deep(u0 + 0.12f, 0.024f) - Vec3(0.004f, 0.0f, 0.0f), 0.0065f, 0.0050f, 8, steelPaint(hexColor(0x9AA0A2), 0.35f), false, true);
				b.tube(deep(u0, 0.007f), deep(u1, 0.007f), 0.0045f, 0.0045f, 6, dull(hexColor(0x3A3D3E), 0.85f), false, false);
			}
			for (int i = 0; i < 24; ++i) strip(w.x, w.y, 0.25f * static_cast<float>(i), 0.25f * static_cast<float>(i + 1), false);
		}
		if (c.mirrorZ > 0.0f && !c.bows.empty()) { // hung on the inside of the first frame, turned a little inwards
			const float x = -c.bows[0].y;
			float u = 0.5f;
			while (u < 5.5f && s.spot(x, u).z > c.mirrorZ) u += 0.05f;
			auto mirror = [&](const Vec3& at, float turn, float hw, float hh) {
				const Vec3 n = normalize({-1.0f, turn, 0.06f}), right = normalize(cross(n, {0.0f, 0.0f, 1.0f})), up = cross(right, n);
				const Paint shell = dull(hexColor(0x17191B), 0.6f), glass{hexColor(0x8C969A), 1.0f, 0.10f};
				Vec3 f[4], r[4];
				for (int i = 0; i < 4; ++i) {
					const float a = i == 0 || i == 3 ? -1.0f : 1.0f, e = i < 2 ? -1.0f : 1.0f;
					f[i] = at + right * (a * hw) + up * (e * hh);
					r[i] = at - n * 0.022f + right * (a * hw * 0.8f) + up * (e * hh * 0.7f);
				}
				b.quad(f[0], f[1], f[2], f[3], n, shell);
				b.quad(r[0], r[1], r[2], r[3], -n, shell);
				for (int i = 0; i < 4; ++i) { const int j = (i + 1) % 4; b.quad(f[i], f[j], r[j], r[i], normalize((f[i] + f[j]) * 0.5f - at), shell); }
				const float k0 = 1.0f - 0.005f / hw, k1 = 1.0f - 0.005f / hh;
				b.quad(at + n * 0.001f - right * (hw * k0) - up * (hh * k1), at + n * 0.001f + right * (hw * k0) - up * (hh * k1), at + n * 0.001f + right * (hw * k0) + up * (hh * k1), at + n * 0.001f - right * (hw * k0) + up * (hh * k1), n, glass);
			};
			const Vec3 frame = s.spot(x, u) - s.normal(x, u) * 0.042f, at = frame - s.normal(x, u) * 0.035f - Vec3(0.045f, 0.0f, 0.0f);
			b.tube(frame, at + Vec3(0.02f, 0.0f, 0.0f), 0.006f, 0.005f, 8, dull(hexColor(0x17191B), 0.6f));
			mirror(at, at.y > 0.0f ? -0.22f : 0.22f, 0.046f * c.mirrorSize, 0.028f * c.mirrorSize);
			if (c.topMirror) {
				const Vec3 top = s.spot(x, 1.1f) - s.normal(x, 1.1f) * 0.060f - Vec3(0.045f, 0.0f, 0.0f);
				b.tube(s.spot(x, 1.1f) - s.normal(x, 1.1f) * 0.04f, top + Vec3(0.02f, 0.0f, 0.0f), 0.006f, 0.005f, 8, dull(hexColor(0x17191B), 0.6f));
				mirror(top, at.y > 0.0f ? -0.12f : 0.12f, 0.042f * c.mirrorSize, 0.020f * c.mirrorSize);
			}
		}
		const int n = 32;
		for (int i = 0; i < n; ++i) {
			const float a = lerpf(front + 0.05f, back - 0.05f, static_cast<float>(i) / static_cast<float>(n)), d = lerpf(front + 0.05f, back - 0.05f, static_cast<float>(i + 1) / static_cast<float>(n));
			strip(a, d, 6.0f - c.sillFrame, 6.0f, true);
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

// How the seat is fired: a striped loop between the knees, a striped handle on either side, two red loops, or no such seat.
enum class Pull : uint8_t { Loop, Sides, Twin, None };

// A pilot in an ejection seat. `eye` is the place of the eyes; the hands lie on the stick and the throttle.
void pilot(Craft& k, const Vec3& eye, float floorZ, const Color& helmet, const Vec3& stickAt, const Vec3& leverAt, bool visible, bool guest, Pull pull) {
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
	const Paint pullRed = dull(hexColor(0xB8241A), 0.45f), pullBlack = dull(hexColor(0x141618), 0.7f);
	if (pull == Pull::Twin) {
		b.box({head.x + 0.27f, 0.0f, hip - 0.03f}, {0.030f, 0.060f, 0.022f}, pullBlack);
		for (const float y : {-0.026f, 0.026f}) b.ring({head.x + 0.285f, y, hip + 0.02f}, {1.0f, 0.0f, 0.45f}, 0.040f, 0.0075f, 20, 8, pullRed);
	}
	if (pull == Pull::Sides)
		for (const float y : {-0.235f, 0.235f})
			for (int i = 0; i < 8; ++i) { // a flat loop that lies along the edge of the seat
				auto way = [&](int q) { const float a = kPi * static_cast<float>(q) / 8.0f; return Vec3(head.x + 0.18f + std::cos(a) * 0.065f, y, hip + 0.015f + std::sin(a) * 0.055f); };
				b.tube(way(i), way(i + 1), 0.0095f, 0.0095f, 8, dull(i % 2 ? hexColor(0xE0B020) : hexColor(0x141414), 0.6f), false, false);
			}
	if (pull == Pull::Loop) for (int i = 0; i < 10; ++i) { // the ejection handle, a striped loop between the knees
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

// ---- Instruments -----------------------------------------------------------------------------------
// What a glass or a dial shows. The renderers draw them all from sg::Gauges, by these numbers.
namespace show {
constexpr int Radar = 0, Flight = 1, Engines = 2, Stores = 3, Readout = 4, Ball = 5, Director = 6, Compass = 7, Airspeed = 8, Altimeter = 9, Climb = 10, Rpm = 11,
	Heat = 12, Pressure = 13, Load = 14, Warner = 15, WarnerEast = 16, Tapes = 17, Captions = 18, Clock = 19, Repeater = 20, Panorama = 21, Lines = 22, Scope = 23;
}

// Whose instruments they are. Layouts follow the arrangement of the real types; what is shown is the game's own.
enum class Office : uint8_t { F16, Typhoon, F15, F22, Su57, MiG29, Su35, Su25, MiG31, Tu95, B2, F14, Su34, MiG25, MiG23, MirageF1, MiG21, Su24, Mirage2000, Rafale, F18, F35, A10, F4, Gripen };

// An instrument panel that leans away from the pilot. Places on it: y to the right, d downwards from its top, `out` towards the pilot.
struct Board {
	MeshBuilder& b;
	float panel, top, low;
	Paint face, plate = dull(hexColor(0x1C1F21), 0.55f), key = dull(hexColor(0x2C3033), 0.5f);
	Paint white = dull(hexColor(0xC9CCC4), 0.5f), metal = steelPaint(hexColor(0x8D9294), 0.35f), black = dull(hexColor(0x141618), 0.88f);

	Vec3 on(float y, float d, float out) const { return st(panel - 0.10f * (d / std::max(top - low, 0.1f)) + out, y, top - 0.058f - d); }
	// A block standing out of the panel: centre, half sizes, from one height to another, with a bevelled face
	void block(float y, float d, float hw, float hh, float from, float to, const Paint& p, float bevel = 0.0f) const {
		const Vec3 f[4] = {on(y - hw + bevel, d - hh + bevel, to), on(y + hw - bevel, d - hh + bevel, to), on(y + hw - bevel, d + hh - bevel, to), on(y - hw + bevel, d + hh - bevel, to)};
		const Vec3 r[4] = {on(y - hw, d - hh, from), on(y + hw, d - hh, from), on(y + hw, d + hh, from), on(y - hw, d + hh, from)};
		b.quad(f[0], f[1], f[2], f[3], {-1.0f, 0.0f, 0.1f}, p);
		b.quad(r[0], r[1], f[1], f[0], {-bevel * 40.0f, 0.0f, 1.0f}, p);
		b.quad(r[3], r[2], f[2], f[3], {-bevel * 40.0f, 0.0f, -1.0f}, p);
		b.quad(r[0], r[3], f[3], f[0], {-bevel * 40.0f, -1.0f, 0.0f}, p);
		b.quad(r[1], r[2], f[2], f[1], {-bevel * 40.0f, 1.0f, 0.0f}, p);
	}
	void screw(float y, float d, float from) const { const Vec3 at = on(y, d, from); b.tube(at, at + Vec3(-0.0025f, 0.0f, 0.0f), 0.0035f, 0.003f, 6, metal, false, true); }
	void knob(float y, float d, float r, float from = 0.0f) const {
		const Vec3 at = on(y, d, from);
		turned(b, at, {-1.0f, 0.0f, 0.0f}, {{0.0f, r * 1.15f}, {0.005f, r * 1.1f}, {0.006f, r * 0.9f}, {0.018f, r * 0.8f}, {0.020f, r * 0.65f}, {0.020f, 0.0005f}}, 14, [&](size_t) { return key; });
		b.quad(at + Vec3(-0.0205f, -0.0012f, 0.0f), at + Vec3(-0.0205f, 0.0012f, 0.0f), at + Vec3(-0.0205f, 0.0012f, r * 0.62f), at + Vec3(-0.0205f, -0.0012f, r * 0.62f), {-1.0f, 0.0f, 0.0f}, white);
	}
	void toggle(float y, float d, bool up, float from = 0.0f) const {
		const Vec3 at = on(y, d, from);
		b.tube(at, at + Vec3(-0.006f, 0.0f, 0.0f), 0.0065f, 0.0055f, 8, metal, false, true);
		b.tube(at, at + Vec3(-0.024f, 0.0f, up ? 0.010f : -0.010f), 0.0025f, 0.0038f, 7, metal);
	}
	void toggles(float ya, float yb, float d, int n, float from = 0.0f) const { for (int i = 0; i < n; ++i) toggle(n > 1 ? lerpf(ya, yb, static_cast<float>(i) / static_cast<float>(n - 1)) : ya, d, latticeHash(i, static_cast<int>(d * 999.0f), 72) > 0.4f, from); }
	void glass(float y, float d, float hw, float hh, float out, int kind) const {
		const Vec3 g[4] = {on(y - hw, d - hh, out), on(y + hw, d - hh, out), on(y + hw, d + hh, out), on(y - hw, d + hh, out)}, n = normalize(Vec3(-1.0f, 0.0f, 0.12f)), nrm[4] = {n, n, n, n};
		const Paint pic[4] = {display(0.0f, 0.0f, kind), display(1.0f, 0.0f, kind), display(1.0f, 1.0f, kind), display(0.0f, 1.0f, kind)};
		b.patch(g, nrm, pic);
	}
	// A display in its frame: sunk glass, a bevelled bezel, keys on four sides
	void screen(float y, float d, float hw, float hh, int kind, bool keys, float out = 0.0f) const {
		const float rim = keys ? 0.022f : 0.008f, lip = out + 0.022f;
		glass(y, d, hw, hh, out + 0.010f, kind);
		struct Bar { float y0, y1, d0, d1; };
		const Bar bars[4] = {{y - hw - rim, y + hw + rim, d - hh - rim, d - hh}, {y - hw - rim, y + hw + rim, d + hh, d + hh + rim}, {y - hw - rim, y - hw, d - hh, d + hh}, {y + hw, y + hw + rim, d - hh, d + hh}};
		for (const Bar& r : bars) block((r.y0 + r.y1) * 0.5f, (r.d0 + r.d1) * 0.5f, (r.y1 - r.y0) * 0.5f, (r.d1 - r.d0) * 0.5f, out, lip, plate);
		const Vec3 g[4] = {on(y - hw, d - hh, out + 0.010f), on(y + hw, d - hh, out + 0.010f), on(y + hw, d + hh, out + 0.010f), on(y - hw, d + hh, out + 0.010f)};
		const Vec3 l[4] = {on(y - hw, d - hh, lip), on(y + hw, d - hh, lip), on(y + hw, d + hh, lip), on(y - hw, d + hh, lip)};
		const Vec3 way[4] = {{-0.3f, 0.0f, -1.0f}, {-0.3f, -1.0f, 0.0f}, {-0.3f, 0.0f, 1.0f}, {-0.3f, 1.0f, 0.0f}};
		for (int i = 0; i < 4; ++i) b.quad(l[i], l[(i + 1) % 4], g[(i + 1) % 4], g[i], way[i], black); // the slopes down to the glass
		if (!keys) return;
		const int across = std::max(5, static_cast<int>(hw / 0.017f)), down = std::max(5, static_cast<int>(hh / 0.017f));
		const float e = rim * 0.5f;
		for (int q = 0; q < across; ++q) for (const float o : {-1.0f, 1.0f}) block(y + ((static_cast<float>(q) + 0.5f) / static_cast<float>(across) * 2.0f - 1.0f) * hw * 0.9f, d + o * (hh + e), 0.0070f, 0.0055f, lip, lip + 0.006f, key, 0.0015f);
		for (int q = 0; q < down; ++q) for (const float o : {-1.0f, 1.0f}) block(y + o * (hw + e), d + ((static_cast<float>(q) + 0.5f) / static_cast<float>(down) * 2.0f - 1.0f) * hh * 0.9f, 0.0055f, 0.0070f, lip, lip + 0.006f, key, 0.0015f);
		for (const float oy : {-1.0f, 1.0f}) for (const float od : {-1.0f, 1.0f}) screw(y + oy * (hw + rim * 0.55f), d + od * (hh + rim * 0.55f), lip);
	}
	// A round instrument: glass behind a turned rim, on a square flange with four screws or, `east`, held by a clamp
	void dial(float y, float d, float r, int kind, bool east = false, float out = 0.0f) const {
		constexpr int n = 28;
		const Vec3 up = normalize(Vec3(-1.0f, 0.0f, 0.12f)), nrm[4] = {up, up, up, up}, mid = on(y, d, out + 0.007f);
		for (int i = 0; i < n; ++i) {
			auto rim = [&](int q) { const float a = kTau * static_cast<float>(q) / n; return Vec2(std::cos(a), std::sin(a)); };
			const Vec2 u = rim(i), v = rim(i + 1);
			const Vec3 pos[4] = {mid, on(y + u.x * r, d + u.y * r, out + 0.007f), on(y + v.x * r, d + v.y * r, out + 0.007f), mid};
			const Paint pic[4] = {display(0.5f, 0.5f, kind), display(0.5f + 0.5f * u.x, 0.5f + 0.5f * u.y, kind), display(0.5f + 0.5f * v.x, 0.5f + 0.5f * v.y, kind), display(0.5f, 0.5f, kind)};
			b.patch(pos, nrm, pic);
		}
		const float e = r * 1.13f;
		if (!east) block(y, d, e, e, out, out + 0.004f, plate, 0.001f);
		turned(b, on(y, d, out), {-1.0f, 0.0f, 0.0f}, {{0.0f, r * 1.12f}, {0.012f, r * 1.12f}, {0.015f, r * 1.07f}, {0.013f, r * 1.01f}, {0.007f, r * 0.985f}}, n, [&](size_t) { return east ? black : plate; });
		if (east) for (int i = 0; i < 3; ++i) { const float a = kPi * (0.5f + static_cast<float>(i) * 2.0f / 3.0f); screw(y + std::cos(a) * r * 1.22f, d + std::sin(a) * r * 1.22f, out); }
		else for (const float oy : {-1.0f, 1.0f}) for (const float od : {-1.0f, 1.0f}) screw(y + oy * e * 0.86f, d + od * e * 0.86f, out + 0.004f);
		if (r > 0.032f) knob(y - e * 0.80f, d + e * 0.80f, 0.0045f, out + 0.004f); // to set it
	}
	// Lamps under coloured caps: green, amber or red
	void lamps(float ya, float yb, float d, int n, uint32_t color, float power = 0.5f, float out = 0.0f) const {
		for (int i = 0; i < n; ++i) {
			const float y = n > 1 ? lerpf(ya, yb, static_cast<float>(i) / static_cast<float>(n - 1)) : ya;
			block(y, d, 0.0095f, 0.0062f, out, out + 0.005f, plate, 0.001f);
			block(y, d, 0.0078f, 0.0046f, out + 0.005f, out + 0.0075f, lamp_(hexColor(color), latticeHash(i, static_cast<int>(d * 977.0f), 66) > 0.55f ? power : power * 0.08f), 0.001f);
		}
	}
	void keypad(float y, float d, int cols, int rows, float stepY, float stepD, float out, bool pale = false) const {
		for (int i = 0; i < cols * rows; ++i) block(y + (static_cast<float>(i % cols) - 0.5f * static_cast<float>(cols - 1)) * stepY, d + (static_cast<float>(i / cols) - 0.5f * static_cast<float>(rows - 1)) * stepD, stepY * 0.38f, stepD * 0.36f, out, out + 0.006f, pale || i % 7 == 6 ? white : key, 0.0015f);
	}
	void gearHandle(float y, float d) const { // the lever with a small wheel on its end, and its three lamps
		block(y, d + 0.02f, 0.012f, 0.050f, 0.0f, 0.004f, black);
		b.tube(on(y, d, 0.0f), on(y, d - 0.006f, 0.050f), 0.005f, 0.005f, 8, metal);
		turned(b, on(y - 0.009f, d - 0.006f, 0.052f), {0.0f, 1.0f, 0.0f}, {{0.0f, 0.0005f}, {0.0f, 0.012f}, {0.004f, 0.017f}, {0.014f, 0.017f}, {0.018f, 0.012f}, {0.018f, 0.0005f}}, 18, [&](size_t) { return dull(hexColor(0xD8DAD4), 0.4f); });
		for (int i = 0; i < 3; ++i) block(y + (static_cast<float>(i) - 1.0f) * 0.016f, d + (i == 1 ? 0.078f : 0.090f), 0.006f, 0.005f, 0.0f, 0.004f, lamp_(hexColor(0x30E070), 0.25f), 0.001f);
	}
	void strip(float ya, float d0, float yb, float d1, float w, const Paint& p) const { // a painted line
		const float ly = yb - ya, ld = d1 - d0, l = std::max(std::sqrt(ly * ly + ld * ld), 1e-4f), oy = -ld / l * w, od = ly / l * w;
		b.quad(on(ya - oy, d0 - od, 0.0008f), on(ya + oy, d0 + od, 0.0008f), on(yb + oy, d1 + od, 0.0008f), on(yb - oy, d1 - od, 0.0008f), {-1.0f, 0.0f, 0.1f}, p);
	}
};

// A display in a keyed frame at any angle: `n` points out of the glass, `up` to its top.
void tablet(MeshBuilder& b, const Vec3& at, const Vec3& n, const Vec3& up, float hw, float hh, int kind) {
	const Vec3 z = normalize(n), x = normalize(cross(up, z)), y = cross(z, x);
	const Paint plate = dull(hexColor(0x1C1F21), 0.55f), key = dull(hexColor(0x343A3E), 0.5f);
	auto spot = [&](float u, float v, float o) { return at + x * u + y * v + z * o; };
	auto slab = [&](float u, float v, float a, float c, float from, float to, const Paint& p) {
		b.quad(spot(u - a, v - c, to), spot(u + a, v - c, to), spot(u + a, v + c, to), spot(u - a, v + c, to), z, p);
		for (const float e : {-1.0f, 1.0f}) {
			b.quad(spot(u - a, v + e * c, from), spot(u + a, v + e * c, from), spot(u + a, v + e * c, to), spot(u - a, v + e * c, to), y * e, p);
			b.quad(spot(u + e * a, v - c, from), spot(u + e * a, v + c, from), spot(u + e * a, v + c, to), spot(u + e * a, v - c, to), x * e, p);
		}
	};
	const float rim = 0.016f;
	slab(0.0f, 0.0f, hw + rim, hh + rim, -0.030f, -0.004f, plate);
	for (const float e : {-1.0f, 1.0f}) {
		slab(0.0f, e * (hh + rim * 0.5f), hw + rim, rim * 0.5f, -0.004f, 0.006f, plate);
		slab(e * (hw + rim * 0.5f), 0.0f, rim * 0.5f, hh, -0.004f, 0.006f, plate);
		for (int i = 0; i < 5; ++i) {
			const float t = (static_cast<float>(i) - 2.0f) * 0.40f;
			slab(t * hw, e * (hh + rim * 0.5f), 0.0065f, 0.0048f, 0.006f, 0.010f, key);
			slab(e * (hw + rim * 0.5f), t * hh, 0.0048f, 0.0065f, 0.006f, 0.010f, key);
		}
	}
	const Vec3 g[4] = {spot(-hw, hh, 0.0f), spot(hw, hh, 0.0f), spot(hw, -hh, 0.0f), spot(-hw, -hh, 0.0f)}, nrm[4] = {z, z, z, z};
	const Paint pic[4] = {display(0.0f, 0.0f, kind), display(1.0f, 0.0f, kind), display(1.0f, 1.0f, kind), display(0.0f, 1.0f, kind)};
	b.patch(g, nrm, pic);
}

// The front of each type's cockpit, and the back seat where there is one. h: half the width of the board.
#include "SgAircraftBoards.h"

void furnish(const Board& p, Office who, bool rear, float h) {
	using namespace show;
	auto shield = [&](float hw, uint32_t color) { for (const float y : {-1.0f, 1.0f}) p.lamps(y * hw - 0.022f, y * hw + 0.022f, -0.008f, 3, color, 0.7f, 0.006f); }; // warning lamps below the hood
	switch (who) {
	case Office::F16: {
		// A narrow pedestal of round dials between the knees, a small display on each side, a column of engine gauges on the right.
		shield(0.27f, 0xFF4020);
		p.block(0.0f, 0.035f, 0.078f, 0.056f, 0.0f, 0.045f, p.plate, 0.005f); // integrated control panel
		p.keypad(-0.016f, 0.046f, 4, 3, 0.022f, 0.020f, 0.045f);
		p.keypad(0.0f, 0.002f, 6, 1, 0.022f, 0.014f, 0.045f, true);
		p.knob(0.058f, 0.030f, 0.010f, 0.045f);
		p.knob(0.058f, 0.062f, 0.010f, 0.045f);
		p.screen(0.160f, 0.030f, 0.062f, 0.026f, Lines, false);
		p.dial(-0.160f, 0.034f, 0.034f, Warner);
		p.toggles(-0.235f, -0.215f, 0.034f, 2);
		for (const float y : {-1.0f, 1.0f}) p.screen(y * 0.172f, 0.150f, 0.051f, 0.051f, y < 0.0f ? Radar : Stores, true);
		p.block(0.0f, 0.245f, 0.092f, 0.135f, 0.0f, 0.010f, p.face, 0.004f); // the pedestal
		p.dial(-0.046f, 0.142f, 0.034f, Airspeed, false, 0.010f);
		p.dial(0.046f, 0.142f, 0.034f, Altimeter, false, 0.010f);
		p.dial(0.0f, 0.228f, 0.041f, Ball, false, 0.010f);
		p.screen(-0.070f, 0.228f, 0.010f, 0.038f, Tapes, false, 0.010f);
		p.screen(0.070f, 0.228f, 0.010f, 0.038f, Tapes, false, 0.010f);
		p.dial(0.0f, 0.326f, 0.045f, Compass, false, 0.010f);
		for (int i = 0; i < 4; ++i) p.dial(h - 0.055f, 0.066f + 0.070f * static_cast<float>(i), 0.027f, i == 0 ? Pressure : (i == 1 ? Pressure : (i == 2 ? Rpm : Heat)));
		p.dial(0.195f, 0.275f, 0.028f, Pressure);
		p.dial(0.195f, 0.345f, 0.024f, Clock);
		p.gearHandle(-h + 0.050f, 0.090f);
		p.toggles(-h + 0.02f, -h + 0.08f, 0.225f, 4);
		p.toggles(-0.235f, -0.115f, 0.262f, 6);
		p.keypad(-0.175f, 0.315f, 4, 2, 0.026f, 0.026f, 0.004f);
		p.lamps(-0.14f, 0.14f, 0.425f, 4, 0xFFB040, 0.4f);
		break;
	}
	case Office::F15:
		if (!rear) {
			shield(0.30f, 0xFF4020);
			p.block(0.0f, 0.062f, 0.088f, 0.080f, 0.0f, 0.036f, p.plate, 0.005f); // up-front control: six lines over a keypad
			p.glass(0.0f, 0.024f, 0.066f, 0.034f, 0.0372f, Lines);
			p.keypad(0.0f, 0.100f, 6, 3, 0.022f, 0.020f, 0.036f);
			for (const float y : {-1.0f, 1.0f}) p.screen(y * 0.200f, 0.122f, 0.076f, 0.076f, y < 0.0f ? Flight : Radar, true);
			p.screen(0.0f, 0.258f, 0.064f, 0.064f, Stores, true);
			p.dial(-0.262f, 0.272f, 0.032f, Airspeed);
			p.dial(-0.180f, 0.272f, 0.032f, Ball);
			p.dial(-0.138f, 0.350f, 0.030f, Altimeter);
			p.dial(-0.220f, 0.350f, 0.030f, Climb);
			p.dial(0.140f, 0.350f, 0.026f, Clock);
			p.screen(0.178f, 0.268f, 0.042f, 0.036f, Engines, false);
			p.dial(0.272f, 0.272f, 0.032f, Pressure);
			p.screen(h - 0.052f, 0.055f, 0.030f, 0.050f, Captions, false);
			p.dial(h - 0.052f, 0.168f, 0.026f, Pressure);
			p.dial(0.215f, 0.350f, 0.026f, Pressure);
			p.gearHandle(-h + 0.045f, 0.060f);
			p.toggles(-0.30f, -0.12f, 0.425f, 8);
			p.toggles(0.12f, 0.30f, 0.425f, 8);
		} else {
			// Four displays side by side
			for (const float y : {-1.0f, 1.0f}) {
				p.screen(y * 0.098f, 0.135f, 0.072f, 0.076f, y < 0.0f ? Radar : Flight, true);
				p.screen(y * 0.272f, 0.140f, 0.056f, 0.062f, y < 0.0f ? Stores : Engines, true);
			}
			p.block(0.0f, 0.300f, 0.088f, 0.058f, 0.0f, 0.030f, p.plate, 0.005f);
			p.glass(0.0f, 0.268f, 0.066f, 0.022f, 0.0312f, Lines);
			p.keypad(0.0f, 0.322f, 6, 2, 0.022f, 0.020f, 0.030f);
			p.dial(-0.235f, 0.290f, 0.030f, Airspeed);
			p.dial(-0.150f, 0.290f, 0.030f, Ball);
			p.dial(0.150f, 0.290f, 0.030f, Altimeter);
			p.dial(0.235f, 0.290f, 0.030f, Climb);
			p.toggles(-0.2f, 0.2f, 0.410f, 12);
		}
		break;
	case Office::F22: {
		// One large display, three smaller ones around it, two more beside the control panel. Not a single dial.
		p.block(0.0f, 0.036f, 0.072f, 0.056f, 0.0f, 0.038f, p.plate, 0.006f);
		p.glass(0.0f, 0.004f, 0.052f, 0.016f, 0.0392f, Readout);
		p.keypad(0.0f, 0.052f, 5, 3, 0.024f, 0.018f, 0.038f);
		p.screen(-0.142f, 0.032f, 0.050f, 0.038f, Captions, false);
		p.screen(0.142f, 0.032f, 0.050f, 0.038f, Ball, false);
		p.screen(0.0f, 0.220f, 0.102f, 0.102f, Radar, true);
		p.screen(-0.228f, 0.190f, 0.078f, 0.078f, Flight, true);
		p.screen(0.228f, 0.190f, 0.078f, 0.078f, Stores, true);
		p.screen(0.0f, 0.428f, 0.074f, 0.070f, Engines, true);
		p.gearHandle(-h + 0.040f, 0.020f);
		p.toggles(-0.30f, -0.16f, 0.330f, 5);
		p.toggles(0.16f, 0.30f, 0.330f, 5);
		p.keypad(-0.225f, 0.385f, 5, 2, 0.026f, 0.024f, 0.004f);
		p.keypad(0.225f, 0.385f, 5, 2, 0.026f, 0.024f, 0.004f);
		break;
	}
	case Office::Typhoon: {
		// Three equal colour displays in a row; keys on the left of the coaming, warnings on the right.
		p.block(0.0f, 0.018f, 0.088f, 0.042f, 0.0f, 0.036f, p.plate, 0.005f);
		p.glass(0.0f, 0.000f, 0.070f, 0.014f, 0.0372f, Readout);
		p.keypad(0.0f, 0.034f, 7, 1, 0.022f, 0.022f, 0.036f);
		p.block(-0.220f, 0.022f, 0.110f, 0.038f, 0.0f, 0.030f, p.plate, 0.005f);
		p.keypad(-0.250f, 0.022f, 4, 3, 0.023f, 0.020f, 0.030f);
		p.glass(-0.158f, 0.014f, 0.036f, 0.016f, 0.0312f, Lines);
		p.keypad(-0.158f, 0.045f, 3, 1, 0.023f, 0.016f, 0.030f, true);
		p.block(0.220f, 0.022f, 0.110f, 0.038f, 0.0f, 0.030f, p.plate, 0.005f);
		p.dial(0.142f, 0.022f, 0.021f, Ball, false, 0.030f);
		p.dial(0.195f, 0.022f, 0.021f, Altimeter, false, 0.030f);
		p.glass(0.278f, 0.022f, 0.046f, 0.030f, 0.0312f, Captions);
		p.screen(-0.226f, 0.165f, 0.076f, 0.080f, Radar, true);
		p.screen(0.0f, 0.180f, 0.076f, 0.080f, Flight, true);
		p.screen(0.226f, 0.165f, 0.076f, 0.080f, Engines, true);
		p.block(0.0f, 0.355f, 0.090f, 0.055f, 0.0f, 0.012f, p.plate, 0.004f);
		p.toggles(-0.06f, 0.06f, 0.340f, 4);
		p.lamps(-0.05f, 0.05f, 0.380f, 4, 0x40E070, 0.4f, 0.012f);
		p.gearHandle(-0.255f, 0.315f);
		p.keypad(0.235f, 0.330f, 4, 3, 0.026f, 0.026f, 0.004f);
		break;
	}
	case Office::Su57: case Office::Su35: {
		// Two displays of 15 inches fill the board from side to side.
		const bool su57 = who == Office::Su57;
		if (su57) {
			p.block(0.0f, 0.006f, 0.100f, 0.028f, 0.0f, 0.034f, p.plate, 0.005f);
			p.glass(0.0f, -0.002f, 0.060f, 0.012f, 0.0352f, Readout);
			p.keypad(0.0f, 0.022f, 8, 1, 0.022f, 0.014f, 0.034f);
			shield(0.235f, 0xFF4020);
		} else { // the control panel with a display of its own stands in front of the hood, under the head-up display
			p.block(0.0f, -0.030f, 0.104f, 0.066f, 0.0f, 0.104f, p.plate, 0.007f);
			p.block(0.0f, -0.050f, 0.060f, 0.037f, 0.100f, 0.107f, p.black, 0.002f);
			p.glass(0.0f, -0.050f, 0.054f, 0.032f, 0.1075f, Lines);
			for (const float y : {-1.0f, 1.0f}) p.keypad(y * 0.081f, -0.050f, 1, 4, 0.030f, 0.019f, 0.104f);
			p.keypad(0.0f, 0.004f, 7, 1, 0.025f, 0.018f, 0.104f, true);
			p.keypad(0.0f, 0.022f, 7, 1, 0.025f, 0.018f, 0.104f);
			for (const float y : {-1.0f, 1.0f}) for (const float d : {-0.087f, 0.027f}) p.screw(y * 0.095f, d, 0.104f);
			p.lamps(-0.215f, -0.145f, 0.016f, 4, 0xFF4020, 0.7f, 0.006f);
			p.lamps(0.145f, 0.205f, 0.016f, 3, 0xFFB040, 0.6f, 0.006f);
			p.screen(0.268f, 0.022f, 0.030f, 0.024f, Ball, true); // the standby display
			p.toggles(-0.300f, -0.250f, 0.018f, 3);
		}
		for (const float y : {-1.0f, 1.0f}) {
			p.screen(y * 0.1785f, 0.170f, 0.1505f, 0.112f, y < 0.0f ? Panorama : (su57 ? Panorama : Flight), false);
			for (int i = 0; i < 11; ++i) p.block(y * 0.1785f + (static_cast<float>(i) - 5.0f) * 0.026f, 0.299f, 0.0095f, 0.0060f, 0.0f, 0.012f, p.key, 0.0015f);
		}
		if (su57) {
			p.screen(0.205f, 0.385f, 0.070f, 0.052f, Engines, true); // a third display low on the right
			p.screen(-0.075f, 0.385f, 0.040f, 0.040f, Ball, false);
			p.keypad(-0.205f, 0.380f, 5, 3, 0.026f, 0.026f, 0.004f);
		} else {
			p.block(0.0f, 0.380f, 0.085f, 0.055f, 0.0f, 0.010f, p.plate, 0.004f);
			p.toggles(-0.060f, 0.060f, 0.350f, 5, 0.010f);
			p.keypad(0.0f, 0.392f, 5, 2, 0.026f, 0.024f, 0.010f);
			p.block(0.250f, 0.372f, 0.085f, 0.045f, 0.0f, 0.008f, p.plate, 0.004f);
			for (int i = 0; i < 3; ++i) p.knob(0.195f + 0.055f * static_cast<float>(i), 0.360f, 0.012f, 0.008f);
			p.toggles(0.18f, 0.32f, 0.395f, 6, 0.008f);
			p.lamps(-0.235f, -0.135f, 0.350f, 4, 0x40E070, 0.4f);
			p.toggles(-0.235f, -0.135f, 0.395f, 5);
		}
		p.gearHandle(-0.312f, 0.345f);
		break;
	}
	case Office::MiG29: case Office::Su25: case Office::MiG31: {
		// Round dials on a blue-green board, and a white line down its middle: with the stick held against it a spin stops.
		const bool mig29 = who == Office::MiG29, su25 = who == Office::Su25;
		if (who == Office::MiG31 && rear) { // the operator's place: three displays around the picture of the big radar
			p.screen(0.0f, 0.150f, 0.092f, 0.092f, Scope, true);
			p.screen(-0.215f, 0.120f, 0.066f, 0.066f, Radar, true);
			p.screen(0.215f, 0.120f, 0.066f, 0.066f, Stores, true);
			p.dial(-0.270f, 0.265f, 0.034f, Airspeed, true);
			p.dial(-0.180f, 0.265f, 0.034f, Altimeter, true);
			p.dial(0.180f, 0.265f, 0.034f, Compass, true);
			p.dial(0.270f, 0.265f, 0.030f, Clock, true);
			p.keypad(0.0f, 0.320f, 7, 3, 0.026f, 0.024f, 0.004f);
			p.lamps(-0.30f, -0.16f, 0.335f, 5, 0xFFB040);
			p.lamps(0.16f, 0.30f, 0.335f, 5, 0x40E070);
			p.toggles(-0.3f, 0.3f, 0.410f, 14);
			break;
		}
		p.strip(0.0f, 0.0f, 0.0f, 0.50f, 0.0065f, p.white);
		shield(0.24f, 0xFF4020);
		p.dial(0.0f, 0.090f, 0.056f, Director, true);
		p.dial(0.0f, 0.222f, 0.056f, Compass, true);
		p.dial(-0.112f, 0.062f, 0.039f, Airspeed, true);
		p.dial(-0.112f, 0.158f, 0.039f, Altimeter, true);
		p.dial(-0.112f, 0.252f, 0.036f, Pressure, true);
		p.dial(0.112f, 0.168f, 0.038f, Climb, true);
		p.dial(-0.200f, 0.075f, 0.036f, Load, true);
		if (mig29) {
			p.screen(0.196f, 0.072f, 0.058f, 0.054f, Repeater, false); // repeats the head-up display
			p.dial(0.198f, 0.186f, 0.036f, Rpm, true);
			p.dial(0.282f, 0.186f, 0.032f, Heat, true);
			p.dial(0.112f, 0.262f, 0.032f, Heat, true);
			p.screen(0.200f, 0.282f, 0.026f, 0.040f, Tapes, false);
			p.screen(0.292f, 0.305f, 0.050f, 0.050f, WarnerEast, false);
			p.dial(-0.200f, 0.170f, 0.032f, Clock, true);
			p.lamps(0.275f, 0.325f, 0.050f, 3, 0xFFB040);
		} else if (su25) {
			p.dial(0.112f, 0.062f, 0.037f, Rpm, true);
			p.dial(0.192f, 0.062f, 0.031f, Heat, true);
			p.dial(0.262f, 0.062f, 0.031f, Heat, true);
			p.dial(0.200f, 0.150f, 0.034f, Pressure, true);
			p.dial(0.112f, 0.262f, 0.030f, Pressure, true);
			p.screen(0.225f, 0.258f, 0.052f, 0.050f, WarnerEast, false);
			p.dial(-0.200f, 0.165f, 0.030f, Clock, true);
			p.block(-0.205f, 0.300f, 0.075f, 0.045f, 0.0f, 0.014f, p.plate, 0.003f); // which pylons are loaded
			p.lamps(-0.265f, -0.145f, 0.282f, 5, 0x40E070, 0.6f, 0.014f);
			p.lamps(-0.265f, -0.145f, 0.300f, 5, 0xFFB040, 0.4f, 0.014f);
			for (int i = 0; i < 3; ++i) p.knob(-0.255f + 0.05f * static_cast<float>(i), 0.326f, 0.009f, 0.014f);
		} else {
			p.screen(0.196f, 0.075f, 0.058f, 0.058f, Radar, true); // the display of the modernised type
			p.dial(0.190f, 0.200f, 0.036f, Rpm, true);
			p.dial(0.275f, 0.200f, 0.036f, Rpm, true);
			p.dial(0.112f, 0.262f, 0.032f, Heat, true);
			p.dial(0.190f, 0.290f, 0.032f, Heat, true);
			p.dial(0.275f, 0.290f, 0.032f, Pressure, true);
			p.dial(-0.200f, 0.172f, 0.034f, Airspeed, true);
			p.dial(-0.200f, 0.262f, 0.030f, Clock, true);
		}
		p.gearHandle(-h + 0.050f, 0.060f);
		p.lamps(-h + 0.025f, -h + 0.075f, 0.205f, 3, 0x40E070, 0.6f);
		p.toggles(-0.31f, -0.05f, 0.385f, 9);
		p.toggles(0.05f, 0.31f, 0.385f, 9);
		p.lamps(-0.30f, -0.05f, 0.425f, 8, 0xFFB040, 0.4f);
		p.lamps(0.05f, 0.30f, 0.425f, 8, 0x40E070, 0.4f);
		break;
	}
	case Office::Tu95: {
		// Two rows of flight instruments, the same in front of both pilots.
		p.dial(-0.105f, 0.060f, 0.044f, Airspeed, true);
		p.dial(0.0f, 0.062f, 0.053f, Director, true);
		p.dial(0.105f, 0.060f, 0.044f, Altimeter, true);
		p.dial(-0.105f, 0.165f, 0.044f, Pressure, true);
		p.dial(0.0f, 0.180f, 0.053f, Compass, true);
		p.dial(0.105f, 0.165f, 0.044f, Climb, true);
		p.dial(-0.200f, 0.060f, 0.036f, Load, true);
		p.dial(-0.200f, 0.150f, 0.036f, Clock, true);
		p.dial(0.200f, 0.060f, 0.036f, Compass, true);
		p.dial(0.200f, 0.150f, 0.036f, Pressure, true);
		p.dial(-0.285f, 0.100f, 0.032f, Pressure, true);
		p.dial(0.285f, 0.100f, 0.032f, Pressure, true);
		p.lamps(-0.31f, 0.31f, 0.0f, 12, 0xFFB040, 0.4f);
		p.lamps(-0.30f, 0.30f, 0.255f, 14, 0x40E070, 0.4f);
		p.toggles(-0.30f, 0.30f, 0.300f, 16);
		break;
	}
	case Office::B2: {
		// Four square displays for each of the two
		p.screen(-0.206f, 0.105f, 0.076f, 0.076f, Radar, true);
		p.screen(0.0f, 0.105f, 0.076f, 0.076f, Flight, true);
		p.screen(0.206f, 0.105f, 0.076f, 0.076f, Stores, true);
		p.screen(0.0f, 0.310f, 0.076f, 0.076f, Engines, true);
		p.keypad(-0.215f, 0.290f, 6, 4, 0.026f, 0.026f, 0.004f);
		p.block(0.215f, 0.285f, 0.085f, 0.060f, 0.0f, 0.012f, p.plate, 0.004f);
		p.glass(0.215f, 0.258f, 0.065f, 0.018f, 0.0132f, Readout);
		p.keypad(0.215f, 0.310f, 6, 2, 0.024f, 0.022f, 0.012f);
		p.toggles(-0.30f, 0.30f, 0.420f, 14);
		break;
	}
	case Office::F14:
		if (!rear) {
			// Displays in the middle and to the right of it, engine tapes and small dials on the left.
			shield(0.29f, 0xFF4020);
			p.block(0.0f, 0.034f, 0.090f, 0.050f, 0.0f, 0.030f, p.plate, 0.005f); // switches for a dogfight, under the glass
			p.toggles(-0.068f, 0.068f, 0.012f, 5);
			p.lamps(-0.068f, 0.068f, 0.040f, 6, 0xFFB040, 0.5f, 0.030f);
			p.keypad(0.0f, 0.064f, 6, 1, 0.024f, 0.018f, 0.030f);
			p.screen(0.0f, 0.176f, 0.066f, 0.066f, Flight, true);
			p.screen(0.186f, 0.150f, 0.064f, 0.064f, Radar, true);
			p.screen(0.0f, 0.350f, 0.062f, 0.062f, Stores, true);
			p.dial(-0.128f, 0.058f, 0.032f, Altimeter);
			p.dial(-0.212f, 0.058f, 0.032f, Airspeed);
			p.dial(-0.212f, 0.142f, 0.032f, Climb);
			p.dial(-0.128f, 0.142f, 0.032f, Load);
			p.screen(-0.170f, 0.262f, 0.066f, 0.066f, Tapes, false); // three pairs of tapes: speed, heat, fuel flow
			p.dial(-0.288f, 0.262f, 0.028f, Pressure);
			p.dial(-0.288f, 0.335f, 0.028f, Pressure);
			p.dial(0.302f, 0.062f, 0.034f, Warner);
			p.dial(0.302f, 0.148f, 0.034f, Ball);
			p.dial(0.302f, 0.232f, 0.030f, Compass);
			p.dial(0.150f, 0.274f, 0.028f, Clock);
			p.dial(0.222f, 0.274f, 0.028f, Pressure);
			p.screen(0.225f, 0.360f, 0.070f, 0.036f, Captions, false);
			p.gearHandle(-h + 0.045f, 0.080f);
		} else {
			// The radar officer: a large round picture of the sky low in the middle, the raw radar above it.
			p.screen(0.0f, 0.052f, 0.070f, 0.046f, Repeater, true);
			p.block(0.0f, 0.270f, 0.142f, 0.142f, 0.0f, 0.020f, p.plate, 0.010f);
			p.dial(0.0f, 0.270f, 0.114f, Scope, true, 0.020f);
			p.screen(0.225f, 0.075f, 0.060f, 0.060f, Radar, true);
			p.dial(-0.150f, 0.050f, 0.030f, Airspeed);
			p.dial(-0.225f, 0.050f, 0.030f, Altimeter);
			p.dial(-0.225f, 0.130f, 0.030f, Ball);
			p.dial(-0.300f, 0.090f, 0.030f, Compass);
			p.dial(0.235f, 0.215f, 0.032f, Warner);
			p.keypad(-0.235f, 0.300f, 4, 5, 0.026f, 0.026f, 0.004f);
			p.keypad(0.235f, 0.325f, 4, 4, 0.026f, 0.026f, 0.004f);
		}
		break;
	case Office::Su34: {
		// Two tall colour displays in front of each of the two, a fifth one between them (see the middle board).
		p.block(0.0f, 0.012f, 0.100f, 0.030f, 0.0f, 0.030f, p.plate, 0.005f);
		p.glass(0.0f, 0.004f, 0.060f, 0.012f, 0.0312f, Readout);
		p.keypad(0.0f, 0.030f, 8, 1, 0.022f, 0.014f, 0.030f);
		shield(0.245f, 0xFF4020);
		p.screen(-0.108f, 0.180f, 0.078f, 0.100f, Radar, true);
		p.screen(0.108f, 0.180f, 0.078f, 0.100f, Flight, true);
		p.dial(-0.270f, 0.080f, 0.036f, Airspeed, true);
		p.dial(-0.270f, 0.170f, 0.036f, Director, true);
		p.dial(-0.270f, 0.260f, 0.036f, Altimeter, true);
		p.dial(0.270f, 0.080f, 0.034f, Climb, true);
		p.dial(0.270f, 0.165f, 0.032f, Clock, true);
		p.screen(0.274f, 0.258f, 0.040f, 0.040f, WarnerEast, false);
		p.toggles(-0.30f, 0.30f, 0.365f, 14);
		p.lamps(-0.30f, 0.30f, 0.410f, 14, 0x40E070, 0.4f);
		break;
	}
	default: furnishMore(p, who, rear, h); break;
	}
	for (const float y : {-h * 0.985f, h * 0.985f}) for (int q = 0; q < 5; ++q) p.screw(y, 0.02f + 0.1f * static_cast<float>(q), 0.0f);
}

void middleBoard(MeshBuilder& b, float seat, float eye, float half, Office who, const Color& color);

struct Seat { float s, z; };                   // place of the eyes
struct Pit {
	float front, back;         // stations of the tub
	float halfWidth, sill, floor;
	std::vector<Seat> seats;
	Office office = Office::F16;
	bool sideStick = false;
	Color helmet = hexColor(0xC9CCC8), wall = hexColor(0x4A5054), board = hexColor(0x2B2F32);
	float panelTop = 0.0f;     // height of the top of the instrument panel
	bool sight = true;         // with a head-up display
	float glass = 0.088f;      // half the width of its glass
	float posts = 0.0035f;     // thickness of the posts that hold it
	bool yoke = false;         // a wheel on a column instead of a stick
	int levers = 2;            // of the throttle
	bool guest = false;        // for the second pilot, whose head stays when the camera takes the place of the first
	float aside = 0.0f;        // to the right of the middle
};

// The room under the canopy. Every switch is geometry; the displays are drawn live by the materials.
Pull pullOf(Office who) {
	switch (who) {
	case Office::F15: case Office::F22: case Office::B2: case Office::A10: return Pull::Sides;
	case Office::F16: case Office::F14: case Office::Typhoon: case Office::MirageF1: case Office::Mirage2000: case Office::Rafale: case Office::F18: case Office::F35: case Office::F4: case Office::Gripen: return Pull::Loop;
	case Office::Tu95: return Pull::None;
	default: return Pull::Twin;
	}
}

// What stands on the hood, hangs on the walls and is particular to the type.
void outfit(MeshBuilder& b, const Pit& c, const Seat& seat, const Board& desk, float top, bool first) {
	const Paint plate = dull(hexColor(0x1C1F21), 0.55f), black = dull(hexColor(0x141618), 0.88f), metal = steelPaint(hexColor(0x8D9294), 0.35f), white = dull(hexColor(0xC9CCC4), 0.5f), grey = dull(hexColor(0x6A7276), 0.55f);
	const Paint yellow = dull(hexColor(0xD8A81C), 0.5f), red = dull(hexColor(0xB8241A), 0.45f);
	const bool east = c.office == Office::Su57 || c.office == Office::MiG29 || c.office == Office::Su35 || c.office == Office::Su25 || c.office == Office::MiG31 || c.office == Office::Tu95 || c.office == Office::Su34 || c.office == Office::MiG25 || c.office == Office::MiG23 || c.office == Office::MiG21 || c.office == Office::Su24;
	const float w = c.halfWidth, high = seat.z - 0.62f, panel = seat.s - 0.74f;
	auto wallAt = [&](float s) { return w * lerpf(0.72f, 1.0f, (s - c.front) / (c.back - c.front)) - 0.012f; };
	// A box on a wall, with its lid towards the pilot, screws in the corners and a plate with its name
	auto box = [&](float y, float s, float z, float hs, float hz, float deep, const Paint& p) {
		const float at = y * (wallAt(s) - deep * 0.5f), face = y * (wallAt(s) - deep - 0.001f);
		b.box(st(s, at, z), {hs, deep * 0.5f, hz}, p);
		for (const float a : {-1.0f, 1.0f}) for (const float e : {-1.0f, 1.0f}) b.tube(st(s + a * (hs - 0.010f), face, z + e * (hz - 0.010f)), st(s + a * (hs - 0.010f), face - y * 0.0025f, z + e * (hz - 0.010f)), 0.0042f, 0.0035f, 6, metal, false, true);
		b.quad(st(s - hs * 0.45f, face - y * 0.0004f, z + hz * 0.62f), st(s + hs * 0.45f, face - y * 0.0004f, z + hz * 0.62f), st(s + hs * 0.45f, face - y * 0.0004f, z + hz * 0.42f), st(s - hs * 0.45f, face - y * 0.0004f, z + hz * 0.42f), {0.0f, -y, 0.0f}, white);
	};
	const float mid = (c.sill - 0.035f + high) * 0.5f, tall = std::clamp((c.sill - 0.035f - high) * 0.42f, 0.025f, 0.075f);
	const Paint lid = dull(lerp(c.wall, hexColor(0x202426), 0.35f), 0.55f);
	for (const float y : {-1.0f, 1.0f}) {
		for (int i = 0; i < 3; ++i) { // equipment on the walls
			const float s = panel + 0.20f + 0.19f * static_cast<float>(i);
			box(y, s, mid, 0.075f, tall, 0.022f + 0.008f * latticeHash(i, y > 0.0f ? 1 : 2, 81), i == 1 ? plate : lid);
			const float face = y * (wallAt(s) - 0.034f);
			if (i == 2) // circuit breakers: rows of black buttons in pale collars
				for (int q = 0; q < 10; ++q) {
					const Vec3 at = st(s - 0.054f + 0.027f * static_cast<float>(q % 5), face, mid - tall * 0.05f - tall * 0.55f * static_cast<float>(q / 5));
					b.tube(at, at + Vec3(0.0f, -y * 0.004f, 0.0f), 0.0085f, 0.0080f, 10, metal, false, true);
					b.tube(at, at + Vec3(0.0f, -y * 0.012f, 0.0f), 0.0055f, 0.0050f, 8, q % 7 == 3 ? white : black, false, true);
				}
			else if (i == 1)
				for (int q = 0; q < 4; ++q) {
					const Vec3 at = st(s - 0.045f + 0.030f * static_cast<float>(q), face, mid - tall * 0.2f);
					b.tube(at, at + Vec3(0.0f, -y * 0.006f, 0.0f), 0.0065f, 0.0055f, 8, metal, false, true);
					b.tube(at, at + Vec3(0.0f, -y * 0.022f, q % 2 ? 0.010f : -0.010f), 0.0025f, 0.0040f, 7, metal);
				}
		}
		for (const float s : {panel + 0.12f, seat.s + 0.10f}) { // vents that turn in their sockets
			const Vec3 at = st(s, y * (wallAt(s) - 0.010f), c.sill - 0.055f), out = normalize({-0.4f, -y, 0.2f});
			turned(b, at, out, {{0.0f, 0.026f}, {0.012f, 0.025f}, {0.016f, 0.020f}, {0.012f, 0.014f}, {0.004f, 0.0005f}}, 16, [&](size_t q) { return q < 2 ? grey : black; });
		}
		// a small lamp on a bent neck
		const Vec3 foot = st(seat.s - 0.16f, y * (wallAt(seat.s - 0.16f) - 0.004f), c.sill - 0.03f), bend = foot + Vec3(0.02f, -y * 0.030f, 0.035f), tip = bend + Vec3(0.05f, -y * 0.020f, -0.004f);
		b.tube(foot, bend, 0.0045f, 0.0045f, 8, black, false, false);
		b.tube(bend, tip, 0.0045f, 0.0045f, 8, black, false, false);
		b.tube(tip, tip + Vec3(0.024f, -y * 0.006f, -0.010f), 0.008f, 0.012f, 12, plate);
	}
	{ // the ribbed hose of the oxygen mask, and the plug of the pressure suit, on the left
		const Vec3 p[5] = {st(seat.s + 0.02f, -(wallAt(seat.s) - 0.05f), high + 0.03f), st(seat.s - 0.04f, -(wallAt(seat.s) - 0.09f), high + 0.10f), st(seat.s - 0.03f, -0.21f, high + 0.13f), st(seat.s + 0.02f, -0.14f, high + 0.15f), st(seat.s + 0.04f, -0.08f, high + 0.20f)};
		for (int i = 0; i < 4; ++i) for (int q = 0; q < 6; ++q) {
			const Vec3 a = lerp(p[i], p[i + 1], static_cast<float>(q) / 6.0f), e = lerp(p[i], p[i + 1], static_cast<float>(q + 1) / 6.0f);
			b.tube(a, e, 0.017f, 0.013f, 10, dull(hexColor(0x3A4036), 0.8f), false, false);
		}
		b.tube(p[0] - Vec3(0.0f, 0.0f, 0.03f), p[0] + Vec3(0.0f, 0.0f, 0.012f), 0.022f, 0.019f, 14, metal);
	}
	{ // the lever that locks the canopy on the right sill, and on the left the one that throws it off
		const Vec3 lock = st(seat.s - 0.34f, wallAt(seat.s - 0.34f) - 0.012f, c.sill - 0.045f), off = st(seat.s - 0.36f, -(wallAt(seat.s - 0.36f) - 0.012f), c.sill - 0.045f);
		b.tube(lock, lock + Vec3(0.0f, -0.018f, 0.0f), 0.012f, 0.012f, 12, metal);
		b.tube(lock + Vec3(0.0f, -0.018f, 0.0f), lock + Vec3(0.085f, -0.022f, 0.012f), 0.0065f, 0.0085f, 10, east ? red : grey);
		for (int i = 0; i < 6; ++i) b.tube(off + Vec3(0.016f * static_cast<float>(i), -0.0f, 0.0f) + Vec3(0.0f, 0.020f, 0.0f), off + Vec3(0.016f * static_cast<float>(i + 1), 0.0f, 0.0f) + Vec3(0.0f, 0.020f, 0.0f), 0.0080f, 0.0080f, 8, i % 2 ? (east ? white : yellow) : (east ? red : black), false, i == 5);
		b.tube(off, off + Vec3(0.0f, 0.020f, 0.0f), 0.007f, 0.007f, 8, metal);
	}
	if (!first) return;
	// ---- On the hood
	auto standby = [&](float y) { // the small compass that needs no current
		desk.block(y, -0.105f, 0.026f, 0.024f, -0.05f, 0.012f, plate, 0.003f);
		desk.dial(y, -0.105f, 0.020f, show::Compass, true, 0.012f);
	};
	auto indexer = [&](float y, const uint32_t (&lit)[3]) { // three lamps beside the glass: approach too slow, right, too fast
		desk.block(y, -0.115f, 0.013f, 0.034f, 0.0f, 0.030f, plate, 0.002f);
		for (int i = 0; i < 3; ++i) desk.block(y, -0.137f + 0.022f * static_cast<float>(i), 0.0085f, 0.0085f, 0.030f, 0.033f, lamp_(i == 1 ? hexColor(lit[i]) : lerp(hexColor(lit[i]), hexColor(0x0C0D0E), 0.78f), i == 1 ? 0.45f : 0.02f), 0.002f);
	};
	const float beside = c.glass + 0.036f;
	switch (c.office) {
	case Office::F16: indexer(-beside, {0xFF4020, 0x40E070, 0xFFB040}); indexer(beside, {0x50A0FF, 0x40E070, 0xFFB040}); break;
	case Office::F14: indexer(-beside, {0x40E070, 0xFFB040, 0xFF4020}); standby(beside + 0.012f); break;
	case Office::F18: indexer(-beside, {0x40E070, 0xFFB040, 0xFF4020}); standby(beside + 0.012f); break;
	case Office::A10: indexer(-beside, {0xFF4020, 0x40E070, 0xFFB040}); standby(beside + 0.012f); break;
	case Office::F4: indexer(-beside, {0x40E070, 0xFFB040, 0xFF4020}); indexer(beside, {0x40E070, 0xFFB040, 0xFF4020}); break;
	case Office::F15: case Office::MirageF1: case Office::Mirage2000: case Office::Su24: standby(beside + 0.012f); break;
	case Office::Typhoon: case Office::F22: case Office::Gripen: break;
	case Office::MiG29: case Office::MiG31: case Office::Su25: case Office::MiG21: case Office::MiG23: case Office::MiG25: standby(beside + 0.012f); indexer(-beside, {0xFF4020, 0x40E070, 0xFFB040}); break; // the angle-of-attack lamps
	case Office::Tu95: standby(0.0f); break;
	default: break;
	}
	if (east && c.office != Office::Su35 && c.office != Office::Su57) { // a small fan in its cage, for the pilot's face
		const Vec3 hub = st(seat.s - 0.50f, wallAt(seat.s - 0.50f) - 0.055f, c.sill + 0.035f), n = normalize({-1.0f, -0.55f, 0.1f}), u = normalize(cross(n, {0.0f, 0.0f, 1.0f})), v = cross(u, n);
		b.tube(st(seat.s - 0.50f, wallAt(seat.s - 0.50f) - 0.02f, c.sill - 0.03f), hub - n * 0.03f, 0.006f, 0.006f, 8, black);
		b.tube(hub - n * 0.040f, hub, 0.016f, 0.013f, 14, black);
		for (const float r : {0.026f, 0.044f}) b.ring(hub + n * 0.004f, n, r, 0.0014f, 24, 5, metal);
		for (int i = 0; i < 3; ++i) {
			const float a = kTau * static_cast<float>(i) / 3.0f, e = a + 0.9f;
			b.quad(hub, hub + (u * std::cos(a) + v * std::sin(a)) * 0.040f + n * 0.004f, hub + (u * std::cos((a + e) * 0.5f) + v * std::sin((a + e) * 0.5f)) * 0.042f, hub + (u * std::cos(e) + v * std::sin(e)) * 0.036f - n * 0.004f, n, dull(hexColor(0x17191B), 0.5f));
			for (int q = 0; q < 3; ++q) { const float t = a + kTau * static_cast<float>(q) / 9.0f; b.tube(hub, hub + (u * std::cos(t) + v * std::sin(t)) * 0.044f + n * 0.006f, 0.0011f, 0.0011f, 5, metal, false, false); }
		}
	}
	// ---- Handles at the foot of the board: stores away in an emergency, and the wheel brake for standing
	const float low = top - (seat.z - 0.86f);
	for (const float y : {-1.0f, 1.0f}) {
		const float at = y * w * 0.62f, d = low - 0.065f;
		desk.block(at, d, 0.030f, 0.020f, 0.0f, 0.006f, plate, 0.002f);
		b.tube(desk.on(at, d, 0.0f), desk.on(at, d, 0.034f), 0.005f, 0.005f, 8, metal);
		for (int i = 0; i < 4; ++i) b.tube(desk.on(at + (static_cast<float>(i) - 2.0f) * 0.012f, d, 0.036f), desk.on(at + (static_cast<float>(i) - 1.0f) * 0.012f, d, 0.036f), 0.0070f, 0.0070f, 8, y < 0.0f ? (i % 2 ? yellow : black) : (east ? red : grey), i == 0, i == 3);
	}
}

void pit(Craft& k, const Pit& c) {
	if (k.distant) return;
	MeshBuilder& b = k.body;
	k.aside = c.aside;
	b.parent({0.0f, c.aside, 0.0f});
	const Paint wall = dull(c.wall, 0.72f), black = dull(hexColor(0x141618), 0.88f), board = dull(c.board, 0.6f), plate = dull(hexColor(0x1C1F21), 0.55f), key = dull(hexColor(0x2C3033), 0.5f), metal = steelPaint(hexColor(0x8D9294), 0.35f);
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
	b.quad(st(c.front, -w * 0.74f, c.floor), st(c.front, w * 0.74f, c.floor), st(c.front, w * 0.74f, c.sill), st(c.front, -w * 0.74f, c.sill), {-1.0f, 0.0f, 0.0f}, black); // the bulkhead beyond the pedals
	for (size_t i = 0; i < c.seats.size(); ++i) {
		const Seat& seat = c.seats[i];
		const float panel = seat.s - 0.74f, top = i == 0 ? c.panelTop : seat.z - 0.24f, half = w * 0.84f, low = seat.z - 0.86f;
		const Vec3 stickAt = c.sideStick ? st(seat.s - 0.46f, 0.29f, seat.z - 0.45f) : st(seat.s - 0.43f, 0.0f, seat.z - 0.46f), leverAt = st(seat.s - 0.42f, -0.29f, seat.z - 0.47f), wheelAt = st(seat.s - 0.47f, 0.150f, seat.z - 0.40f);
		pilot(k, st(seat.s, 0.0f, seat.z), c.floor, c.helmet, c.yoke ? wheelAt : stickAt, c.yoke ? st(seat.s - 0.47f, -0.150f, seat.z - 0.40f) : leverAt, i == 0, c.guest, pullOf(c.office));

		const Board desk{b, panel, top, low, board};
		// The hood over the instruments: a across it from left to right, t from its front to its lip
		auto hood = [&](float a, float t) {
			const float y = lerpf(-1.0f, 1.0f, a), f = smooth01(t), wide = lerpf(w * 0.40f, half * 1.03f, std::pow(t, 0.75f)), arch = 1.0f - y * y * (0.55f + 0.45f * y * y);
			const float base = lerpf(c.sill + 0.005f, top - 0.018f, f), crown = lerpf(c.sill + 0.03f, top + 0.012f, f);
			return st(lerpf(c.front - 0.02f, panel + 0.085f, t), y * wide, lerpf(base, crown, arch));
		};
		{ // the board itself, up to the underside of the hood
			const int n = 14;
			const float t = (panel - c.front + 0.02f) / (panel + 0.105f - c.front), wide = lerpf(w * 0.40f, half * 1.03f, std::pow(t, 0.75f));
			auto edge = [&](float y) { return i > 0 ? -0.05f : std::max(-0.05f, top - 0.058f + 0.006f - hood(clampf(0.5f + 0.5f * y / wide, 0.0f, 1.0f), t).z); };
			for (int q = 0; q < n; ++q) {
				const float ya = lerpf(-half, half, static_cast<float>(q) / n), yb = lerpf(-half, half, static_cast<float>(q + 1) / n);
				b.quad(desk.on(ya, edge(ya), 0.0f), desk.on(yb, edge(yb), 0.0f), desk.on(yb, top - low, 0.0f), desk.on(ya, top - low, 0.0f), {-1.0f, 0.0f, 0.1f}, board);
			}
		}
		furnish(desk, c.office, i > 0 || (c.guest && c.office == Office::Su24), half);
		outfit(b, c, seat, desk, top, i == 0);

		// ---- Glare shield: a hood with a rounded lip, in matt cloth
		if (i == 0) {
			constexpr int na = 18, nt = 8;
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
			const float side = std::max(w * lerpf(0.72f, 1.0f, (panel + 0.085f - c.front) / (c.back - c.front)), half * 0.9f);
			for (const float y : {-1.0f, 1.0f}) { // shelves beside the hood, down to the sill
				b.quad(st(c.front - 0.02f, y * w * 0.40f, c.sill + 0.005f), st(panel + 0.085f, y * half * 1.03f, top - 0.018f), st(panel + 0.085f, y * side, c.sill - 0.02f), st(c.front, y * w * 0.72f, c.sill - 0.01f), {0.0f, y * 0.4f, 1.0f}, black);
				b.quad(st(panel + 0.085f, y * half * 1.0f, top - 0.018f), st(panel + 0.085f, y * side, c.sill - 0.02f), st(panel, y * side, low), st(panel, y * half, low), {-1.0f, 0.0f, 0.0f}, black);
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
		if (c.office == Office::Su35) { // mirrors on the bow
			for (const float y : {-1.0f, 1.0f}) {
				const Vec3 at = st(5.315f, y * 0.300f, seat.z - 0.005f);
				b.box(at, {0.010f, 0.046f, 0.030f}, black);
				b.quad(at + Vec3(-0.0110f, -0.041f, -0.025f), at + Vec3(-0.0110f, 0.041f, -0.025f), at + Vec3(-0.0110f, 0.041f, 0.025f), at + Vec3(-0.0110f, -0.041f, 0.025f), {-1.0f, -y * 0.25f, 0.05f}, {hexColor(0x8C969A), 1.0f, 0.10f});
			}
		}
		if (c.office == Office::Su35) tablet(b, st(seat.s - 0.56f, -w * 0.80f, seat.z - 0.535f), {-0.55f, 0.42f, 0.72f}, {0.72f, 0.0f, 0.55f}, 0.050f, 0.062f, show::Stores);
		// ---- Stick and throttle, which follow the pilot's hands
		const Paint grip = dull(hexColor(0x17191B), 0.45f);
		const Vec3 foot = c.sideStick ? stickAt - Vec3(0.02f, 0.0f, 0.14f) : st(seat.s - 0.36f, 0.0f, c.floor + 0.05f);
		const float play = c.sideStick ? 0.10f : 0.16f;
		if (c.yoke) { // a wheel on a column that comes up between the knees
			const Vec3 hub = st(seat.s - 0.47f, 0.0f, seat.z - 0.44f), base = st(seat.s - 0.52f, 0.0f, c.floor + 0.05f);
			k.moving(Drive::Stick, base, {0.0f, 1.0f, 0.0f}, 1.0f, 0.13f, 0.0f, 0.0f, [&](MeshBuilder& m) {
				m.tube(base, hub + Vec3(0.02f, 0.0f, -0.02f), 0.026f, 0.022f, 14, dull(hexColor(0x2A2E30), 0.5f));
				m.tube(hub + Vec3(0.05f, 0.0f, 0.0f), hub + Vec3(-0.03f, 0.0f, 0.0f), 0.030f, 0.034f, 18, black);
				for (const float y : {-1.0f, 1.0f}) { // two horns, open at the top
					const Vec3 line[4] = {hub, hub + Vec3(0.0f, y * 0.115f, -0.030f), hub + Vec3(0.0f, y * 0.155f, 0.010f), hub + Vec3(-0.006f, y * 0.150f, 0.105f)};
					for (int q = 0; q < 3; ++q) m.tube(line[q], line[q + 1], q == 2 ? 0.017f : 0.014f, q == 2 ? 0.015f : 0.014f, 12, grip);
					m.ellipsoid(line[1], {0.0145f, 0.0145f, 0.0145f}, 10, plain(grip));
					m.ellipsoid(line[2], {0.0165f, 0.0165f, 0.0165f}, 10, plain(grip));
					m.ellipsoid(line[3], {0.0165f, 0.0165f, 0.012f}, 10, plain(grip));
					m.tube(line[3] + Vec3(-0.004f, 0.0f, 0.006f), line[3] + Vec3(-0.008f, 0.0f, 0.016f), 0.006f, 0.005f, 8, dull(hexColor(0xA02418), 0.4f));
				}
				m.box(hub + Vec3(-0.032f, 0.0f, 0.0f), {0.003f, 0.018f, 0.018f}, dull(hexColor(0x5A2A20), 0.5f));
			});
		} else
		k.moving(Drive::Stick, foot, {0.0f, 1.0f, 0.0f}, 1.0f, play, play, 0.0f, [&](MeshBuilder& m) {
			m.tube(foot, stickAt - Vec3(0.0f, 0.0f, 0.055f), 0.016f, 0.014f, 12, dull(hexColor(0x2A2E30), 0.5f));
			turned(m, foot, {0.0f, 0.0f, 1.0f}, {{0.0f, 0.045f}, {0.02f, 0.040f}, {0.03f, 0.030f}, {0.05f, 0.026f}, {0.06f, 0.018f}}, 14, [&](size_t) { return black; });
			turned(m, stickAt - Vec3(0.0f, 0.0f, 0.06f), {0.10f, 0.0f, 1.0f}, {{0.0f, 0.027f}, {0.012f, 0.022f}, {0.05f, 0.018f}, {0.09f, 0.020f}, {0.115f, 0.026f}, {0.128f, 0.022f}, {0.130f, 0.001f}}, 16, [&](size_t) { return grip; });
			m.ellipsoid(stickAt + Vec3(-0.012f, 0.0f, 0.072f), {0.008f, 0.008f, 0.007f}, 8, plain(dull(hexColor(0xA02418), 0.4f)));
			m.tube(stickAt + Vec3(0.006f, 0.014f, 0.068f), stickAt + Vec3(-0.002f, 0.016f, 0.084f), 0.007f, 0.006f, 8, key);
			m.box(stickAt + Vec3(0.026f, 0.0f, 0.030f), {0.005f, 0.005f, 0.014f}, dull(hexColor(0x6A6E70), 0.4f)); // trigger
		});
		k.moving(Drive::Lever, leverAt - Vec3(0.0f, 0.0f, 0.16f), {0.0f, 1.0f, 0.0f}, 1.0f, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			for (int q = 0; q < c.levers; ++q) {
				const float y = c.levers > 1 ? (static_cast<float>(q) - 0.5f * static_cast<float>(c.levers - 1)) * 0.034f : 0.0f;
				m.tube(leverAt + Vec3(0.0f, y, -0.16f), leverAt + Vec3(0.0f, y, -0.02f), 0.007f, 0.007f, 8, metal);
				m.boxTapered(leverAt + Vec3(0.0f, y, 0.0f), {0.040f, c.levers > 1 ? 0.016f : 0.027f, 0.024f}, 0.85f, 0.85f, grip, grip);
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
		const float hudTop = seat.z + (c.office == Office::Su35 ? 0.075f : 0.05f);
		if (!c.guest) k.info.sight = {std::atan(c.glass / 0.79f), std::atan((hudTop - seat.z - 0.02f) / 0.87f)};
		b.boxTapered(st(panel - 0.035f, 0.0f, top + 0.014f), {0.085f, c.glass + 0.010f, 0.028f}, 0.86f, 0.92f, plate, plate);
		b.tube(st(panel - 0.01f, 0.0f, top + 0.040f), st(panel - 0.01f, 0.0f, top + 0.046f), 0.062f, 0.058f, 24, black);
		b.tube(st(panel - 0.01f, 0.0f, top + 0.0455f), st(panel - 0.01f, 0.0f, top + 0.0470f), 0.052f, 0.052f, 24, {hexColor(0x122018), 0.6f, 0.04f});
		const Vec3 a = st(panel + 0.03f, 0.0f, top + 0.05f), e = st(panel - 0.10f, 0.0f, hudTop);
		for (const float y : {-1.0f, 1.0f}) {
			b.tube(a + Vec3(0.0f, y * c.glass, 0.0f), e + Vec3(0.0f, y * c.glass, 0.0f), c.posts, c.posts * 0.75f, 8, black);
			b.tube(st(panel - 0.09f, y * c.glass, top + 0.045f), lerp(a, e, 0.45f) + Vec3(0.0f, y * c.glass, 0.0f), c.posts, c.posts * 0.85f, 8, black);
		}
		b.tube(e + Vec3(0.0f, -c.glass, 0.0f), e + Vec3(0.0f, c.glass, 0.0f), c.posts * 0.75f, c.posts * 0.75f, 8, black);
		const Paint clear = pane(hexColor(0x7FA08C));
		for (const float s : {-1.0f, 1.0f}) b.quad(a + Vec3(0.0f, -c.glass - 0.003f, 0.0f), a + Vec3(0.0f, c.glass - 0.003f, 0.0f), e + Vec3(0.0f, c.glass - 0.003f, 0.0f), e + Vec3(0.0f, -c.glass - 0.003f, 0.0f), Vec3(s, 0.0f, s * 0.6f), clear);
	}
	k.aside = 0.0f;
	b.parent({});
	if (!c.guest) k.info.eye = k.at(c.seats[0].s, c.aside, c.seats[0].z) + Vec3(0.03f, 0.0f, 0.02f);
}

// Engine nozzles. They open and close with the throttle. How each family is built:
// Plates: the AL-31, two slotted rings and then rows of plates, each coloured by its own share of heat;
// Feathers: broad outer flaps that lap over one another (F110, F404, EJ200, M88, F135, RD-33, D-30);
// Links: the F100 without its outer covers: narrow flaps in the open, with the ring and the rods that pull them;
// Ejector: a ring of flaps deep inside a second, wider one, with a gap for cooling air (J79, Atar, M53, R-25, R-35, R-15, AL-21).
enum class Burner { Plates, Feathers, Links, Ejector };

// `c` is the centre where the flaps start; `count` of them; `vectoring` is how far the whole nozzle turns with the elevators.
void petals(Craft& k, float side, const Vec3& c, float r0, float r1, float len, int count, const Color& tone, Burner kind, float glowDepth = 0.75f, float vectoring = 0.0f, bool teeth = false) {
	MeshBuilder& whole = k.body;
	const bool rough = k.distant, tiled = kind == Burner::Plates, ejector = kind == Burner::Ejector, links = kind == Burner::Links;
	const int n = rough ? 10 : count, steps = rough ? 1 : (tiled ? 10 : 8);
	auto burnt = [&](int i, int j) { // straw, tan, blue-grey or soot, plate by plate
		static const uint32_t hues[8] = {0xC2A884, 0xA08A6E, 0x8A7E70, 0xB49C78, 0x8296A4, 0x6E6458, 0x6A8092, 0x7A6A58};
		const Color q = hexColor(hues[static_cast<int>(latticeHash(i, j, 91) * 7.99f)]);
		return lerp(q, tone, 0.18f) * (0.80f + 0.30f * latticeHash(i, j, 92));
	};
	auto ring = [&](float a, float t, float r) { return c + Vec3(-t * len, std::cos(a) * r, std::sin(a) * r); };
	auto outer = [&](float t) { return lerpf(r0, r1, t * t * (1.7f - 0.7f * t)); };
	// The way out for the gas: it narrows to a throat and widens again.
	const float throat = ejector ? 0.60f : 0.36f, narrow = ejector ? r1 * 0.80f : r1 * 0.83f, mouth = ejector ? r1 * 0.965f : r1 * 0.955f;
	auto inner = [&](float t) {
		if (t < throat) return lerpf(r0 * 0.82f, narrow, smoothstep(0.0f, 1.0f, t / throat));
		return ejector ? r1 * 0.84f : lerpf(narrow, mouth, std::pow((t - throat) / (1.0f - throat), 0.8f));
	};
	const Paint black = dull(hexColor(0x15110F)), steel = steelPaint(hexColor(0x4A4744), 0.4f), rod = steelPaint(hexColor(0x8A8883), 0.32f);
	k.info.vectoring = std::max(k.info.vectoring, vectoring);
	k.moving(Drive::Nozzle, c, {0.0f, 1.0f, 0.0f}, side, vectoring, 0.0f, 0.0f, [&](MeshBuilder& b) {
		// One flap seen from outside: flat across, with thick edges, laid over the seals beside it.
		auto flap = [&](int i, float a0, float a1, float gap, float lift, float tip) {
			const float am = 0.5f * (a0 + a1), dw = a1 - a0;
			const Vec3 mid = normalize(ring(am, 0.0f, 1.0f) - c);
			for (int j = 0; j < steps; ++j) {
				const float t0 = static_cast<float>(j) / static_cast<float>(steps), t1 = static_cast<float>(j + 1) / static_cast<float>(steps);
				auto at = [&](float x, float t, float h) { // x: -1..1 across the flap; its end is cut to a shallow curve
					const float a = am + (0.5f * dw - gap) * x, r = outer(t) + h, flat = r * std::cos(0.5f * dw) / std::cos(a - am);
					return ring(a, t < 1.0f ? t : 1.0f - tip * x * x, lerpf(r, flat, 0.55f) + 0.003f);
				};
				const Color shade = lerp(lerp(tone, kBurnt, t0 * 0.45f) * (0.60f + 0.26f * latticeHash(i, count, 21)), burnt(i, j / 3), 0.07f) * (j == steps - 1 ? 0.66f : 1.0f); // dark, heat-stained metal
				for (int x = 0; x < 4; ++x) {
					const float x0 = -1.0f + 0.5f * static_cast<float>(x), x1 = x0 + 0.5f;
					const Vec3 pos[4] = {at(x0, t0, lift), at(x1, t0, lift), at(x1, t1, lift), at(x0, t1, lift)};
					auto way = [&](float q) { return normalize(lerp(normalize(ring(am + 0.5f * dw * q, 0.0f, 1.0f) - c), mid, 0.6f) + Vec3((outer(t1) - outer(t0)) * static_cast<float>(steps) / len, 0.0f, 0.0f)); };
					const Vec3 nrm[4] = {way(x0), way(x1), way(x1), way(x0)};
					b.quadSmooth(pos, nrm, hot(shade));
				}
				for (const float e : {-1.0f, 1.0f}) b.quad(at(e, t0, lift), at(e, t1, lift), at(e, t1, -0.012f), at(e, t0, -0.012f), {0.0f, -std::sin(am) * e, std::cos(am) * e}, hot(shade * 0.55f));
				if (j == steps - 1) for (int x = 0; x < 4; ++x) { // the thickness of the end
					const float x0 = -1.0f + 0.5f * static_cast<float>(x), x1 = x0 + 0.5f;
					b.quad(at(x0, 1.0f, lift), at(x1, 1.0f, lift), at(x1, 1.0f, -0.014f), at(x0, 1.0f, -0.014f), {-1.0f, 0.0f, 0.0f}, hot(kBurnt * 0.45f));
				}
			}
			for (const float t : {0.035f, 0.30f, 0.62f}) // rows of rivets, and a doubler plate at the hinge
				for (const float x : {-0.32f, -0.11f, 0.11f, 0.32f}) stud(b, ring(am + dw * x, t, outer(t) + lift + 0.002f), mid, 0.005f, steel);
			const float h = lift + 0.007f;
			b.quad(ring(am - dw * 0.24f, 0.08f, outer(0.08f) + h), ring(am + dw * 0.24f, 0.08f, outer(0.08f) + h), ring(am + dw * 0.12f, 0.24f, outer(0.24f) + h - 0.004f), ring(am - dw * 0.12f, 0.24f, outer(0.24f) + h - 0.004f), mid, hot(tone * 0.72f));
		};
		for (int i = 0; i < n; ++i) {
			const float a0 = kTau * static_cast<float>(i) / static_cast<float>(n), a1 = kTau * static_cast<float>(i + 1) / static_cast<float>(n), am = 0.5f * (a0 + a1), dw = a1 - a0;
			const float gap = dw * (links ? 0.19f : (tiled || rough ? 0.10f : 0.055f));
			const float shade = 0.82f + 0.36f * latticeHash(i, count, 21);
			const Vec3 mid = normalize(ring(am, 0.0f, 1.0f) - c);
			auto way = [&](float a) { return Vec3(-(r1 - r0) / len, std::cos(a), std::sin(a)); };
			if (!tiled && !rough) flap(i, a0, a1, gap, links ? 0.004f : 0.006f + 0.006f * static_cast<float>(i % 2), teeth ? 0.0f : (ejector ? 0.012f : 0.035f));
			for (int j = 0; j < steps; ++j) {
				const float t0 = static_cast<float>(j) / static_cast<float>(steps), t1 = static_cast<float>(j + 1) / static_cast<float>(steps);
				if (tiled || rough) {
					const int plate = j < 2 ? j : (j < 5 ? 2 : (j < 8 ? 3 : 4));
					const Color hue = tiled && !rough ? burnt(i, plate) * (j == 9 ? 0.75f : 1.0f) : lerp(tone, kBurnt, t0 * 0.7f) * shade;
					const Vec3 pos[4] = {ring(a0 + gap, t0, outer(t0)), ring(a1 - gap, t0, outer(t0)), ring(a1 - gap, t1, outer(t1)), ring(a0 + gap, t1, outer(t1))};
					const Vec3 nrm[4] = {lerp(way(a0), mid, 0.4f), lerp(way(a1), mid, 0.4f), lerp(way(a1), mid, 0.4f), lerp(way(a0), mid, 0.4f)};
					b.quadSmooth(pos, nrm, hot(hue));
					if (!rough) {
						auto inlay = [&](float ta, float tb, float half, float lift, const Paint& paint) {
							b.quad(ring(am - dw * half, ta, outer(ta) + lift), ring(am + dw * half, ta, outer(ta) + lift), ring(am + dw * half, tb, outer(tb) + lift), ring(am - dw * half, tb, outer(tb) + lift), mid, paint);
						};
						if (j < 2) inlay(lerpf(t0, t1, 0.34f), lerpf(t0, t1, 0.66f), 0.15f, 0.0025f, hot(hexColor(0x1C1815), 0.6f)); // a slot through each plate of the two rings
						if (j > 1 && j < 5) inlay(t0, t1, 0.27f, 0.004f, hot(hexColor(i % 2 ? 0x3A332D : (i % 4 ? 0x5F7484 : 0x7E8E98)), 0.42f)); // the actuator's guide
						if (j == 0 || j == 2 || j == 5 || j == 8) { // the raised edge where one plate overlaps the next
							const float h = j < 3 ? 0.014f : 0.007f;
							const Vec3 e[4] = {ring(a0, t0, outer(t0) - 0.004f), ring(a1, t0, outer(t0) - 0.004f), ring(a1, t0, outer(t0) + h), ring(a0, t0, outer(t0) + h)};
							const float tb = t0 + 0.022f;
							b.quad(e[0], e[1], e[2], e[3], {1.0f, 0.0f, 0.0f}, hot(hue * 0.6f));
							b.quad(e[3], e[2], ring(a1, tb, outer(tb) + h), ring(a0, tb, outer(tb) + h), mid, hot(hue * 1.12f));
							b.quad(ring(a0, tb, outer(tb) + h), ring(a1, tb, outer(tb) + h), ring(a1, tb, outer(tb) - 0.004f), ring(a0, tb, outer(tb) - 0.004f), {-1.0f, 0.0f, 0.0f}, hot(hue * 0.4f));
							for (const float x : {-0.30f, 0.0f, 0.30f}) stud(b, ring(am + dw * x, t0 + 0.011f, outer(t0 + 0.011f) + h), mid, 0.006f, steel);
						}
					}
				}
				// Seals between the flaps lie deeper.
				const float deep = links ? 0.026f : 0.012f, end = tiled || rough ? 1.0f : 0.965f, s0 = t0 * end, s1 = t1 * end;
				b.quad(ring(a1 - gap * 1.3f, s0, outer(s0) - deep), ring(a1 + gap * 1.3f, s0, outer(s0) - deep), ring(a1 + gap * 1.3f, s1, outer(s1) - deep * 0.6f), ring(a1 - gap * 1.3f, s1, outer(s1) - deep * 0.6f), way(a1), hot((tiled || rough ? lerp(tone, kBurnt, t0) * 0.30f : lerp(tone, kBurnt, t0) * 0.42f), 0.5f));
				if (rough) {
					const Vec3 in[4] = {ring(a0, t0, r0 * 0.8f), ring(a1, t0, r0 * 0.8f), ring(a1, t1, r1 * 0.95f), ring(a0, t1, r1 * 0.95f)}, inWay[4] = {-way(a0), -way(a1), -way(a1), -way(a0)};
					b.quadSmooth(in, inWay, hot(hexColor(0x3A322C), 0.55f));
				} else if (ejector) { // the wall of the wide ring, behind the gap
					b.quad(ring(a0, t0, outer(t0) - 0.030f), ring(a1, t0, outer(t0) - 0.030f), ring(a1, t1, outer(t1) - 0.018f), ring(a0, t1, outer(t1) - 0.018f), -mid, hot(lerp(hexColor(0x221F1D), hexColor(0x6E6963), t1) * shade, 0.55f));
				}
			}
			if (rough) continue;
			// Inside, seen from behind: flaps and the seals between them, pale where the lining is clean, sooty at the throat.
			const int rows = 12;
			const float last = ejector ? 0.72f : 1.0f;
			for (int j = 0; j < rows; ++j) {
				const float t0 = last * static_cast<float>(j) / static_cast<float>(rows), t1 = last * static_cast<float>(j + 1) / static_cast<float>(rows), tm = 0.5f * (t0 + t1);
				const float soot = 0.55f + 0.45f * smoothstep(0.02f, 0.30f, std::fabs(tm - throat)), streak = 0.80f + 0.35f * latticeHash(i * 3, j / 4, 77);
				const Color lining = (tiled ? lerp(hexColor(0x2C3854), hexColor(0xB4A99C), smoothstep(0.2f, 1.0f, tm)) : lerp(hexColor(0x2E2A28), links ? hexColor(0x85807A) : hexColor(0x9C9892), smoothstep(0.1f, 0.95f, tm))) * (soot * streak);
				auto wall = [&](float from, float to, float up, const Color& hue) {
					const Vec3 p[4] = {ring(from, t0, inner(t0) - up), ring(to, t0, inner(t0) - up), ring(to, t1, inner(t1) - up), ring(from, t1, inner(t1) - up)};
					const Vec3 lean((inner(t1) - inner(t0)) / std::max(t1 - t0, 0.01f) / len, 0.0f, 0.0f);
					auto in = [&](float a) { return normalize(-lerp(way(a), mid, 0.55f) * 1.0f - lean); };
					const Vec3 w[4] = {in(from), in(to), in(to), in(from)};
					b.quadSmooth(p, w, hot(hue, 0.55f));
				};
				wall(a0 + dw * 0.17f, a1 - dw * 0.17f, 0.0f, lining);
				wall(a1 - dw * 0.19f, a1 + dw * 0.19f, -0.010f, lining * 0.62f);
				for (const float e : {-1.0f, 1.0f}) { // the edge of the flap casts a line
					const float a = am + dw * 0.33f * e;
					b.quad(ring(a, t0, inner(t0)), ring(a, t1, inner(t1)), ring(a, t1, inner(t1) + 0.012f), ring(a, t0, inner(t0) + 0.012f), {0.0f, -std::sin(a) * e, std::cos(a) * e}, black);
				}
				if (ejector && tm > 0.12f) b.quad(ring(a0 + dw * 0.05f, t0, inner(t0) + 0.016f), ring(a1 - dw * 0.05f, t0, inner(t0) + 0.016f), ring(a1 - dw * 0.05f, t1, inner(t1) + 0.014f), ring(a0 + dw * 0.05f, t1, inner(t1) + 0.014f), mid, hot(hexColor(0x3B342E) * shade, 0.5f)); // the back of the inner ring
			}
			if (ejector) {
				b.quad(ring(a0 + dw * 0.05f, last, inner(last) + 0.014f), ring(a1 - dw * 0.05f, last, inner(last) + 0.014f), ring(a1 - dw * 0.05f, last, inner(last)), ring(a0 + dw * 0.05f, last, inner(last)), {-1.0f, 0.0f, 0.0f}, hot(kBurnt * 0.8f));
				b.tube(ring(am, 0.30f, inner(0.30f) + 0.02f), ring(am, 0.62f, outer(0.62f) - 0.03f), 0.008f, 0.008f, 5, steel, false, false); // struts across the gap
			}
			b.quad(ring(a0, tiled ? 1.0f : 0.965f, r1 - (tiled ? 0.0f : 0.010f)), ring(a1, tiled ? 1.0f : 0.965f, r1 - (tiled ? 0.0f : 0.010f)), ring(a1, tiled ? 1.0f : 0.965f, r1 * 0.95f), ring(a0, tiled ? 1.0f : 0.965f, r1 * 0.95f), {-1.0f, 0.0f, 0.0f}, hot(kBurnt * 0.6f));
			if (teeth) b.tri(ring(a0 + gap, 0.99f, r1 + 0.004f), ring(a1 - gap, 0.99f, r1 + 0.004f), ring(am, 1.0f + 0.16f / len, r1 * 0.985f), mid, hot(tone * 0.7f)), b.tri(ring(a0 + gap, 0.99f, r1 - 0.012f), ring(a1 - gap, 0.99f, r1 - 0.012f), ring(am, 1.0f + 0.16f / len, r1 * 0.975f), -mid, hot(hexColor(0x9A8E80)));
			if (links) { // what the covers used to hide: two ribs on every flap, cross-pieces, and the rods from the ring
				for (const float x : {-0.17f, 0.17f}) {
					const Vec3 p = ring(am + dw * x, 0.10f, outer(0.10f) + 0.014f), q = ring(am + dw * x, 0.55f, outer(0.55f) + 0.016f), z = ring(am + dw * x, 0.96f, outer(0.96f) + 0.006f);
					b.tube(p, q, 0.009f, 0.010f, 5, hot(tone * 0.8f), false, false);
					b.tube(q, z, 0.010f, 0.005f, 5, hot(tone * 0.7f), false, true);
				}
				for (const float t : {0.34f, 0.55f, 0.76f}) b.tube(ring(am - dw * 0.26f, t, outer(t) + 0.010f), ring(am + dw * 0.26f, t, outer(t) + 0.010f), 0.009f, 0.009f, 5, hot(tone * 0.85f));
				const Vec3 pull = ring(a1, 0.02f, r0 + 0.030f), eye = ring(a1, 0.40f, outer(0.40f) + 0.022f);
				b.tube(pull, eye, 0.013f, 0.011f, 7, rod, false, false);
				b.ellipsoid(eye, {0.024f, 0.020f, 0.020f}, 7, plain(steel));
				b.ellipsoid(pull, {0.026f, 0.022f, 0.022f}, 7, plain(steel));
				b.tube(eye, ring(a1 - dw * 0.30f, 0.44f, outer(0.44f) + 0.006f), 0.008f, 0.008f, 5, steel, false, false);
				b.tube(eye, ring(a1 + dw * 0.30f, 0.44f, outer(0.44f) + 0.006f), 0.008f, 0.008f, 5, steel, false, false);
			}
		}
		if (links && !rough) for (const float t : {0.015f, 0.20f}) b.ring(c - Vec3(t * len, 0.0f, 0.0f), {1.0f, 0.0f, 0.0f}, outer(t) + 0.024f, 0.013f, 48, 6, rod);
	}, 0.0f, 0.10f);
	// Jet pipe, darker towards the turbine; its lining is a row of shallow waves
	std::vector<Vec2> pipe;
	const int waves = rough ? 1 : 16;
	for (int i = 0; i <= waves; ++i) {
		const float t = static_cast<float>(i) / static_cast<float>(waves);
		pipe.push_back({lerpf(glowDepth, 0.0f, t) * len, r0 * (lerpf(0.76f, 0.82f, t) - (i % 2 ? 0.018f : 0.0f))});
	}
	turned(whole, c, {1.0f, 0.0f, 0.0f}, pipe, rough ? n : 40, [&](size_t i) { return hot(lerp(hexColor(0x241D1A), hexColor(0x5A4C42), static_cast<float>(i) / static_cast<float>(waves)), 0.6f); }, 0.3f);
	const Vec3 disc = c + Vec3(glowDepth * len, 0.0f, 0.0f);
	whole.tube(disc + Vec3(0.02f, 0.0f, 0.0f), disc, r0 * 0.76f, r0 * 0.76f, std::max(10, whole.parts(24.0f)), lamp_(hexColor(0xE0581E), 0.16f), false, true);
	if (rough) return;
	whole.tube(disc + Vec3(0.04f, 0.0f, 0.0f), c, r0 * 0.88f, r0 * 0.90f, 32, black, true, false); // the casing around the pipe
	for (int i = 0; i < 40; ++i) { // and what closes the space between the pipe and the outer flaps
		const float a0 = kTau * static_cast<float>(i) / 40.0f, a1 = kTau * static_cast<float>(i + 1) / 40.0f;
		whole.quad(ring(a0, 0.0f, r0 * 0.815f), ring(a1, 0.0f, r0 * 0.815f), ring(a1, 0.0f, r0 * 1.01f), ring(a0, 0.0f, r0 * 1.01f), {-1.0f, 0.0f, 0.0f}, black);
	}
	for (int i = 0; i < 48; ++i) {
		const float a = kTau * static_cast<float>(i) / 48.0f;
		const Vec3 d(0.0f, std::cos(a), std::sin(a));
		stud(whole, c + Vec3(0.05f, 0.0f, 0.0f) + d * (r0 * 1.016f), d, 0.008f, steel);
	}
	turned(whole, c, {-1.0f, 0.0f, 0.0f}, {{-0.10f, r0 * 1.015f}, {0.0f, r0 * 1.015f}, {0.05f, r0 * 0.96f}}, 40, [&](size_t) { return hot(tone * 0.7f, 0.4f); }); // the collar that the petals slide under
	// The last wheel of the turbine, and in front of it the gutters that hold the flame
	for (int i = 0; i < 36; ++i) {
		const float a = kTau * static_cast<float>(i) / 36.0f, w = 0.055f;
		auto spot = [&](float r, float turn, float x) { return disc + Vec3(-x, std::cos(a + turn) * r, std::sin(a + turn) * r); };
		whole.quad(spot(r0 * 0.20f, -w, 0.012f), spot(r0 * 0.20f, w, 0.045f), spot(r0 * 0.74f, w * 0.9f, 0.050f), spot(r0 * 0.74f, -w * 0.6f, 0.012f), {-1.0f, 0.0f, 0.0f}, hot(hexColor(0x5A4A3E), 0.45f));
	}
	for (const float at : {0.58f, 0.34f}) {
		const Vec3 rim = disc - Vec3(0.17f, 0.0f, 0.0f);
		turned(whole, rim, {-1.0f, 0.0f, 0.0f}, {{0.05f, r0 * at - 0.030f}, {0.0f, r0 * at}, {0.05f, r0 * at + 0.030f}}, 36, [&](size_t) { return black; });
		whole.ring(rim - Vec3(0.05f, 0.0f, 0.0f), {1.0f, 0.0f, 0.0f}, r0 * at, 0.012f, 30, 5, dull(hexColor(0x2A231E)));
	}
	for (int i = 0; i < 16; ++i) {
		const float a = kTau * (static_cast<float>(i) + 0.5f) / 16.0f;
		const Vec3 d(0.0f, std::cos(a), std::sin(a));
		whole.tube(disc - Vec3(0.13f, 0.0f, 0.0f) + d * (r0 * (i % 2 ? 0.32f : 0.05f)), disc - Vec3(0.17f, 0.0f, 0.0f) + d * (r0 * 0.75f), 0.012f, 0.012f, 5, black, false, false);
	}
	whole.ellipsoid(disc, {0.26f, r0 * 0.19f, r0 * 0.19f}, 16, plain(hot(hexColor(0x3A302A), 0.5f)));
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
		const std::vector<float> real = z; // the skin as it is, before the doors are smoothed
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
		// Where the skin curves away from the smooth sheet there is no opening to show.
		auto flush = [&](int i, int j) {
			for (const int q : {j * (na + 1) + i, j * (na + 1) + i + 1, (j + 1) * (na + 1) + i, (j + 1) * (na + 1) + i + 1})
				if (std::fabs(real[static_cast<size_t>(q)] - z[static_cast<size_t>(q)]) > 0.035f) return false;
			return true;
		};
		c.moving(Drive::LegWell, Vec3(), {0.0f, 1.0f, 0.0f}, side, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			for (int j = 0; j < nt; ++j)
				for (int i = 0; i < na; ++i) {
					if (!flush(i, j)) continue;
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
	if (b.fineness < 0.9f) return;
	// Arms that steady the load, the hooks between them, a seam and the screws of the side panels
	const Paint steel = steelPaint(hexColor(0x8E9498), 0.4f), dark = dull(kDark, 0.6f);
	const float z = zWing - drop, mid = s + len * 0.5f;
	for (const float e : {-1.0f, 1.0f}) {
		for (const float d : {-0.20f, 0.20f}) {
			b.tube(st(mid + d, y + e * 0.045f, z + 0.035f), st(mid + d, y + e * 0.095f, z - 0.005f), 0.014f, 0.012f, 8, steel);
			b.tube(st(mid + d, y + e * 0.095f, z - 0.020f), st(mid + d, y + e * 0.095f, z + 0.012f), 0.016f, 0.016f, 10, steel);
		}
		for (int i = 0; i < 9; ++i) stud(b, st(s + 0.30f + (len * 0.68f - 0.32f) * static_cast<float>(i) / 8.0f, y + e * 0.0552f, zWing - drop * 0.5f), {0.0f, e, 0.0f}, 0.007f, steel);
	}
	b.box(st(mid, y, z - 0.004f), {0.30f, 0.022f, 0.012f}, dark);
	for (const float d : {-0.18f, 0.18f}) b.ring(st(mid + d, y, z - 0.016f), {0.0f, 1.0f, 0.0f}, 0.022f, 0.007f, 14, 6, steel);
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

// Large painted numbers with an outline, drawn with strokes whose corners are cut.
void numerals(MeshBuilder& b, const std::string& text, const Sheet& on, const Vec3& outward, float high, const Color& fill, const Color& rim) {
	static const std::vector<Vec2> shapes[10] = {
		{{0.2f, 0.0f}, {0.8f, 0.0f}, {1.0f, 0.25f}, {1.0f, 1.55f}, {0.8f, 1.8f}, {0.2f, 1.8f}, {0.0f, 1.55f}, {0.0f, 0.25f}, {0.2f, 0.0f}}, {{0.2f, 1.45f}, {0.55f, 1.8f}, {0.55f, 0.0f}},
		{{0.0f, 1.45f}, {0.2f, 1.8f}, {0.8f, 1.8f}, {1.0f, 1.55f}, {1.0f, 1.15f}, {0.0f, 0.0f}, {1.0f, 0.0f}}, {{0.0f, 1.8f}, {1.0f, 1.8f}, {0.45f, 1.05f}, {0.8f, 1.05f}, {1.0f, 0.8f}, {1.0f, 0.25f}, {0.8f, 0.0f}, {0.0f, 0.0f}},
		{{0.75f, 0.0f}, {0.75f, 1.8f}, {0.0f, 0.5f}, {1.05f, 0.5f}}, {{1.0f, 1.8f}, {0.05f, 1.8f}, {0.0f, 1.0f}, {0.8f, 1.0f}, {1.0f, 0.78f}, {1.0f, 0.25f}, {0.8f, 0.0f}, {0.0f, 0.0f}},
		{{0.9f, 1.8f}, {0.2f, 1.8f}, {0.0f, 1.55f}, {0.0f, 0.25f}, {0.2f, 0.0f}, {0.8f, 0.0f}, {1.0f, 0.25f}, {1.0f, 0.8f}, {0.8f, 1.02f}, {0.0f, 1.02f}}, {{0.0f, 1.8f}, {1.0f, 1.8f}, {0.4f, 0.0f}},
		{{0.2f, 1.0f}, {0.0f, 1.25f}, {0.0f, 1.55f}, {0.2f, 1.8f}, {0.8f, 1.8f}, {1.0f, 1.55f}, {1.0f, 1.25f}, {0.8f, 1.0f}, {0.2f, 1.0f}, {0.0f, 0.75f}, {0.0f, 0.25f}, {0.2f, 0.0f}, {0.8f, 0.0f}, {1.0f, 0.25f}, {1.0f, 0.75f}, {0.8f, 1.0f}},
		{{0.1f, 0.0f}, {0.8f, 0.0f}, {1.0f, 0.25f}, {1.0f, 1.55f}, {0.8f, 1.8f}, {0.2f, 1.8f}, {0.0f, 1.55f}, {0.0f, 1.0f}, {0.2f, 0.78f}, {1.0f, 0.78f}}};
	const float unit = high / 1.8f;
	for (int layer = 0; layer < 2; ++layer) {
		const float half = layer ? 0.115f : 0.185f, lift = layer ? 0.002f : 0.0f;
		const Paint p = dull(layer ? fill : rim, 0.55f);
		float x = 0.0f;
		for (const char ch : text) {
			if (ch < '0' || ch > '9') continue;
			const std::vector<Vec2>& line = shapes[ch - '0'];
			for (size_t i = 0; i + 1 < line.size(); ++i) {
				const Vec2 d = (line[i + 1] - line[i]) * (1.0f / std::max(length(line[i + 1] - line[i]), 1e-4f)), n(-d.y, d.x);
				const Vec2 a = line[i] - d * (half * 0.42f), e = line[i + 1] + d * (half * 0.42f);
				const int cut = std::max(1, static_cast<int>(length(e - a) / 0.5f + 0.5f)); // short pieces follow the skin
				auto spot = [&](const Vec2& q) { return on(x + q.x * unit, q.y * unit) + outward * lift; };
				for (int c = 0; c < cut; ++c) {
					const Vec2 u = lerp(a, e, static_cast<float>(c) / static_cast<float>(cut)), v = lerp(a, e, static_cast<float>(c + 1) / static_cast<float>(cut));
					b.quad(spot(u - n * half), spot(u + n * half), spot(v + n * half), spot(v - n * half), outward, p);
				}
			}
			x += unit * 1.55f;
		}
	}
}
// A sheet on a fuselage skin: `a` runs aft (forward if `way` is -1), `b` up from the line u.
Sheet onHull(const Skin& hull, float s, float u, float way) {
	const float per = std::max(distance(hull.spot(-s, u + 0.1f), hull.spot(-s, u - 0.1f)) / 0.2f, 0.05f);
	return [&hull, s, u, way, per](float a, float b) { const float x = -(s + a * way), v = u - b / per; return hull.spot(x, v) + hull.normal(x, v) * 0.006f; };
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

// ---- Shared by the types below --------------------------------------------------------------------

using Tone = std::function<Color(const Vec3& p, const Vec3& n)>;
PaintFn bodyPaint(const Tone& t, float rough = 0.46f, float metal = 0.0f) { return [=](const Vec3& p, const Vec3& n) { return skinPaint(t(p, n), rough, metal); }; }
SkinFn foilPaint(const Tone& t, float rough = 0.46f, float metal = 0.0f) { return [=](const SkinSpot& q) { return skinPaint(t(q.p, q.n), rough, metal); }; }

// Bare metal shells around an engine, aft of station `from`: every plate has taken the heat differently.
PaintFn cowling(const PaintFn& ahead, float from, float y, float z, const Color& metal) {
	return [=](const Vec3& p, const Vec3& n) {
		if (-p.x < from) return ahead(p, n);
		const int along = static_cast<int>(-p.x * 2.4f), around = static_cast<int>(std::atan2(p.z - z, std::fabs(p.y) - y) * 4.0f + 20.0f);
		return hot(metal * (0.72f + 0.55f * latticeHash(along, around, 94)), 0.42f);
	};
}
// The number of an aircraft on both sides of its nose; s: its forward end, u: the line of the skin below it.
void noseNumber(MeshBuilder& b, const Skin& hull, const std::string& text, float s, float u, float side, float high, const Color& fill, const Color& rim) {
	const float wide = high / 1.8f * (1.55f * static_cast<float>(text.size()) - 0.55f);
	numerals(b, text, onHull(hull, side > 0.0f ? s + wide : s, u, side > 0.0f ? -1.0f : 1.0f), hull.normal(-(s + wide * 0.5f), u - 0.35f), high, fill, rim);
}

// A thin upright aerial.
void blade(MeshBuilder& b, float s, float y, float z, float len, float high, const Color& c) {
	Foil f;
	f.up = {0.0f, 1.0f, 0.0f};
	f.st = {ws(s - len * 0.5f, y, z - 0.02f, len, 0.10f), ws(s - len * 0.10f, y, z + high, len * 0.55f, 0.10f)};
	b.foil(f, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 9.0f, all(dull(c, 0.55f)));
	for (int i = 0; i < 4; ++i)
		for (const float e : {-1.0f, 1.0f}) stud(b, st(s + len * (0.30f * static_cast<float>(i) - 0.45f), y + e * (len * 0.05f + 0.022f), z + 0.004f), {0.0f, 0.0f, 1.0f}, 0.007f, steelPaint(hexColor(0x7C8386), 0.4f));
}

// ---- Fittings ------------------------------------------------------------------------------------
// The small hardware of an airframe, built as real pieces: access panels with their screws, louvres,
// flare launchers, probes, scoops, hinges. Each lies on an area of a skin, of a foil or of a loft.

struct Area {
	Face at;  // a from 0 to 1 across, t from front to back
	Vec3 out; // which way is outside
	Vec3 normal(float a, float t) const {
		const float e = 0.03f, a0 = std::max(a - e, 0.0f), a1 = std::min(a + e, 1.0f), t0 = std::max(t - e, 0.0f), t1 = std::min(t + e, 1.0f);
		const Vec3 n = normalize(cross(at(a1, t) - at(a0, t), at(a, t1) - at(a, t0)), out);
		return dot(n, out) < 0.0f ? -n : n;
	}
	Vec3 above(float a, float t, float lift) const { return at(a, t) + normal(a, t) * lift; }
	float wide() const { return distance(at(0.0f, 0.5f), at(0.5f, 0.5f)) + distance(at(0.5f, 0.5f), at(1.0f, 0.5f)); }
	float deep() const { return distance(at(0.5f, 0.0f), at(0.5f, 0.5f)) + distance(at(0.5f, 0.5f), at(0.5f, 1.0f)); }
};
Area onSkin(const Skin& s, float s0, float s1, float u0, float u1) {
	return {[&s, s0, s1, u0, u1](float a, float t) { return s.spot(-lerpf(s0, s1, t), lerpf(u0, u1, a)); }, s.normal(-0.5f * (s0 + s1), 0.5f * (u0 + u1))};
}
// Across the middle of the back (or of the belly, with `u` near 8), from one side to the other.
Area onSpine(const Skin& s, float s0, float s1, float u, bool belly = false) {
	return {[&s, s0, s1, u, belly](float a, float t) {
		const float k = a * 2.0f - 1.0f;
		Vec3 p = s.spot(-lerpf(s0, s1, t), belly ? 8.0f - std::fabs(k) * (8.0f - u) : std::fabs(k) * u);
		p.y = std::fabs(p.y) * signf(k);
		return p;
	}, {0.0f, 0.0f, belly ? -1.0f : 1.0f}};
}
Area onWing(const Foil& f, float v0, float v1, float u0, float u1, float side) {
	return {[&f, v0, v1, u0, u1, side](float a, float t) { return f.spot(lerpf(v0, v1, a), lerpf(u0, u1, t), side); }, f.normal(0.5f * (v0 + v1), 0.5f * (u0 + u1), side)};
}
// Between two angles of a loft; 0 is right, a quarter turn is up.
Area onLoft(const std::vector<Section>& all, float s0, float s1, float a0, float a1) {
	auto spot = [&all](float s, float angle) {
		size_t i = 0;
		while (i + 2 < all.size() && all[i + 1].x > -s) ++i;
		const Section &a = all[i > 0 ? i - 1 : 0], &b = all[i], &c = all[i + 1], &d = all[std::min(i + 2, all.size() - 1)];
		const float t = clampf((-s - b.x) / (c.x - b.x), 0.0f, 1.0f);
		Section r;
		r.x = -s;
		r.y = catmull(a.y, b.y, c.y, d.y, t);
		r.z = catmull(a.z, b.z, c.z, d.z, t);
		r.w = catmull(a.w, b.w, c.w, d.w, t);
		r.top = catmull(a.top, b.top, c.top, d.top, t);
		r.bottom = catmull(a.bottom, b.bottom, c.bottom, d.bottom, t);
		r.shape = lerpf(b.shape, c.shape, t);
		r.curl = lerpf(b.curl, c.curl, t);
		return r.at(angle); // the lean of a mouth is left out: use this behind it
	};
	const float am = 0.5f * (a0 + a1), sm = 0.5f * (s0 + s1);
	// Box-like sections crowd their points into the corners, so the way around is measured in metres.
	std::vector<float> run{0.0f};
	constexpr int n = 48;
	for (int i = 0; i < n; ++i) run.push_back(run.back() + distance(spot(sm, lerpf(a0, a1, static_cast<float>(i) / n)), spot(sm, lerpf(a0, a1, static_cast<float>(i + 1) / n))));
	auto turn = [run, a0, a1](float a) {
		const float want = clampf(a, 0.0f, 1.0f) * run.back();
		size_t i = 0;
		while (i + 2 < run.size() && run[i + 1] < want) ++i;
		return lerpf(a0, a1, (static_cast<float>(i) + (want - run[i]) / std::max(run[i + 1] - run[i], 1e-6f)) / n);
	};
	return {[spot, turn, s0, s1](float a, float t) { return spot(lerpf(s0, s1, t), turn(a)); }, normalize(cross(spot(sm, am + 0.03f) - spot(sm, am - 0.03f), {1.0f, 0.0f, 0.0f}), {0.0f, std::cos(am), std::sin(am)})};
}

// An access panel: a plate that stands a little proud, a dark gap around it, screws along its edge.
void hatch(MeshBuilder& b, const Area& on, const PaintFn& paint, float every = 0.10f, float lift = 0.004f) {
	const float wide = on.wide(), deep = on.deep(), ga = 0.010f / std::max(wide, 0.02f), gt = 0.010f / std::max(deep, 0.02f);
	const int na = std::max(2, std::min(6, static_cast<int>(wide / 0.12f + 1.0f))), nt = std::max(2, std::min(8, static_cast<int>(deep / 0.20f + 1.0f)));
	const Paint gap = dull(hexColor(0x2B2F31), 0.8f);
	auto inside = [&](float a, float t) { return on.above(lerpf(ga, 1.0f - ga, a), lerpf(gt, 1.0f - gt, t), lift); };
	auto shade = [&](const Vec3& p, const Vec3& n) { Paint q = paint(p, n); q.c = q.c * 0.93f; q.rough = std::min(q.rough + 0.05f, 1.0f); return q; };
	for (int i = 0; i < na; ++i)
		for (int j = 0; j < nt; ++j) {
			const float a[4] = {static_cast<float>(i) / static_cast<float>(na), static_cast<float>(i + 1) / static_cast<float>(na), static_cast<float>(i + 1) / static_cast<float>(na), static_cast<float>(i) / static_cast<float>(na)};
			const float t[4] = {static_cast<float>(j) / static_cast<float>(nt), static_cast<float>(j) / static_cast<float>(nt), static_cast<float>(j + 1) / static_cast<float>(nt), static_cast<float>(j + 1) / static_cast<float>(nt)};
			Vec3 p[4], n[4];
			Paint c[4];
			for (int q = 0; q < 4; ++q) {
				p[q] = inside(a[q], t[q]);
				n[q] = on.normal(a[q], t[q]);
				c[q] = shade(p[q], n[q]);
			}
			b.patch(p, n, c);
			auto edge = [&](int q, int r, float da, float dt) {
				const Vec3 e = on.above(a[q] + da, t[q] + dt, 0.0012f), f = on.above(a[r] + da, t[r] + dt, 0.0012f);
				b.quad(p[q], p[r], f, e, on.normal(a[q], t[q]), gap);
			};
			if (j == 0) edge(0, 1, 0.0f, 0.0f);
			if (j == nt - 1) edge(2, 3, 0.0f, 0.0f);
			if (i == 0) edge(3, 0, 0.0f, 0.0f);
			if (i == na - 1) edge(1, 2, 0.0f, 0.0f);
		}
	const Paint head = steelPaint(hexColor(0x6F7678), 0.45f);
	const float ia = std::min(0.030f / wide, 0.3f), it = std::min(0.030f / deep, 0.3f);
	const int ca = std::max(2, static_cast<int>(wide / every + 0.5f)), ct = std::max(2, static_cast<int>(deep / every + 0.5f));
	for (int i = 0; i <= ca; ++i)
		for (const float t : {it, 1.0f - it}) {
			const float a = lerpf(ia, 1.0f - ia, static_cast<float>(i) / static_cast<float>(ca));
			stud(b, on.above(a, t, lift), on.normal(a, t), 0.007f, head);
		}
	for (int j = 1; j < ct; ++j)
		for (const float a : {ia, 1.0f - ia}) {
			const float t = lerpf(it, 1.0f - it, static_cast<float>(j) / static_cast<float>(ct));
			stud(b, on.above(a, t, lift), on.normal(a, t), 0.007f, head);
		}
}
// A row of rivets with raised heads along a line of an area.
void rivets(MeshBuilder& b, const Area& on, float a0, float t0, float a1, float t1, float every, const Paint& paint, float r = 0.006f) {
	const int n = std::max(1, static_cast<int>(distance(on.at(a0, t0), on.at(a1, t1)) / every));
	for (int i = 0; i <= n; ++i) {
		const float k = static_cast<float>(i) / static_cast<float>(n), a = lerpf(a0, a1, k), t = lerpf(t0, t1, k);
		stud(b, on.above(a, t, 0.001f), on.normal(a, t), r, paint);
	}
}
// Slats that lean back over a dark opening.
void louvres(MeshBuilder& b, const Area& on, int count, const PaintFn& paint, float high = 0.018f) {
	const Paint dark = dull(hexColor(0x101213), 0.9f);
	constexpr int across = 4;
	for (int i = 0; i < across; ++i) {
		const float a0 = static_cast<float>(i) / across, a1 = static_cast<float>(i + 1) / across;
		for (int j = 0; j < count; ++j) {
			const float t0 = static_cast<float>(j) / static_cast<float>(count), t1 = static_cast<float>(j + 1) / static_cast<float>(count), tm = lerpf(t0, t1, 0.72f);
			b.quad(on.above(a0, t0, 0.003f), on.above(a1, t0, 0.003f), on.above(a1, t1, 0.003f), on.above(a0, t1, 0.003f), on.normal(a0, t0), dark);
			const Vec3 n = on.normal(0.5f * (a0 + a1), t0);
			const Vec3 p[4] = {on.above(a0, t0, 0.004f), on.above(a1, t0, 0.004f), on.above(a1, tm, high), on.above(a0, tm, high)};
			b.quad(p[0], p[1], p[2], p[3], n, paint(p[0], n));
			b.quad(p[0], p[1], p[2], p[3], -n, dark);
		}
	}
	for (const float a : {0.0f, 1.0f}) { // the cheeks
		const Vec3 p = on.above(a, 0.0f, 0.0f), q = on.above(a, 1.0f, 0.0f), n = on.normal(a, 0.5f);
		for (const float e : {-1.0f, 1.0f}) b.quad(p, q, q + n * high, p + n * high, cross(n, normalize(q - p)) * e, paint(p, n));
	}
}
// Tubes for flares and chaff, sunk in a frame.
void cells(MeshBuilder& b, const Area& on, int na, int nt, bool tubes = false) {
	const Paint frame = steelPaint(hexColor(0x9A9EA2), 0.45f), dark = dull(hexColor(0x17191B), 0.8f), lid = dull(hexColor(0x8C8F8C), 0.6f);
	b.quad(on.above(0.0f, 0.0f, 0.004f), on.above(1.0f, 0.0f, 0.004f), on.above(1.0f, 1.0f, 0.004f), on.above(0.0f, 1.0f, 0.004f), on.out, frame);
	for (int i = 0; i < na; ++i)
		for (int j = 0; j < nt; ++j) {
			const float ca = (static_cast<float>(i) + 0.5f) / static_cast<float>(na), ct = (static_cast<float>(j) + 0.5f) / static_cast<float>(nt), ha = 0.40f / static_cast<float>(na), ht = 0.40f / static_cast<float>(nt);
			if (tubes) {
				const Vec3 p = on.above(ca, ct, 0.002f), n = on.normal(ca, ct);
				const float r = 0.42f * std::min(on.wide() / static_cast<float>(na), on.deep() / static_cast<float>(nt));
				b.tube(p, p + n * 0.030f, r, r, 12, frame, false, false);
				b.tube(p, p + n * 0.022f, r * 0.86f, r * 0.86f, 12, dark, false, true);
				continue;
			}
			b.quad(on.above(ca - ha, ct - ht, 0.0055f), on.above(ca + ha, ct - ht, 0.0055f), on.above(ca + ha, ct + ht, 0.0055f), on.above(ca - ha, ct + ht, 0.0055f), on.out, dark);
			b.quad(on.above(ca - ha * 0.8f, ct - ht * 0.8f, 0.007f), on.above(ca + ha * 0.8f, ct - ht * 0.8f, 0.007f), on.above(ca + ha * 0.8f, ct + ht * 0.8f, 0.007f), on.above(ca - ha * 0.8f, ct + ht * 0.8f, 0.007f), on.out, lid);
		}
}
// A strip that glows in the dark, for flying in formation.
void glow(MeshBuilder& b, const Area& on) {
	constexpr int n = 6;
	const Paint light = lamp_(hexColor(0xC9E27A), 0.55f), frame = dull(hexColor(0x4A5054), 0.6f);
	for (int i = 0; i < n; ++i) {
		const float t0 = static_cast<float>(i) / n, t1 = static_cast<float>(i + 1) / n;
		b.quad(on.above(0.0f, t0, 0.004f), on.above(1.0f, t0, 0.004f), on.above(1.0f, t1, 0.004f), on.above(0.0f, t1, 0.004f), on.out, frame);
		b.quad(on.above(0.14f, lerpf(0.03f, 0.97f, t0), 0.007f), on.above(0.86f, lerpf(0.03f, 0.97f, t0), 0.007f), on.above(0.86f, lerpf(0.03f, 0.97f, t1), 0.007f), on.above(0.14f, lerpf(0.03f, 0.97f, t1), 0.007f), on.out, light);
	}
}
// An air data probe with a bent foot, and a vane that turns into the wind.
void probe(MeshBuilder& b, const Vec3& p, const Vec3& n, float len = 0.16f) {
	const Paint metal = steelPaint(hexColor(0x9CA2A5));
	const Vec3 knee = p + n * 0.075f;
	b.tube(p, p + n * 0.006f, 0.035f, 0.032f, 14, metal, false, true);
	b.tube(p, knee, 0.014f, 0.010f, 10, metal, false, true);
	b.tube(knee - Vec3(0.01f, 0.0f, 0.0f), knee + Vec3(len, 0.0f, 0.0f), 0.010f, 0.005f, 10, metal);
}
void vane(MeshBuilder& b, const Vec3& p, const Vec3& n) {
	const Paint metal = steelPaint(hexColor(0x9CA2A5)), dark = dull(kDark);
	const Vec3 side = normalize(cross(n, Vec3(1.0f, 0.0f, 0.0f)));
	b.tube(p, p + n * 0.008f, 0.045f, 0.042f, 16, metal, false, true);
	for (const float e : {-1.0f, 1.0f}) {
		b.quad(p + n * 0.008f + Vec3(0.02f, 0.0f, 0.0f), p + n * 0.075f + Vec3(0.005f, 0.0f, 0.0f), p + n * 0.075f - Vec3(0.075f, 0.0f, 0.0f) + side * (0.008f * e), p + n * 0.008f - Vec3(0.055f, 0.0f, 0.0f) + side * (0.008f * e), side * e, dark);
	}
	b.quad(p + n * 0.008f - Vec3(0.055f, 0.0f, 0.0f) + side * 0.008f, p + n * 0.075f - Vec3(0.075f, 0.0f, 0.0f) + side * 0.008f, p + n * 0.075f - Vec3(0.075f, 0.0f, 0.0f) - side * 0.008f, p + n * 0.008f - Vec3(0.055f, 0.0f, 0.0f) - side * 0.008f, {-1.0f, 0.0f, 0.0f}, dark);
}
// A small scoop that catches air: open in front, sloping down to the skin behind.
void scoop(MeshBuilder& b, const Vec3& p, const Vec3& n, float len, float w, float h, const Paint& paint) {
	const Vec3 side = normalize(cross(n, Vec3(1.0f, 0.0f, 0.0f))) * (w * 0.5f), back(-len, 0.0f, 0.0f), x(0.03f, 0.0f, 0.0f);
	constexpr int steps = 5;
	auto high = [&](float t) { return h * (1.0f - t * t); };
	for (int i = 0; i < steps; ++i) {
		const float t0 = static_cast<float>(i) / steps, t1 = static_cast<float>(i + 1) / steps;
		const Vec3 a = p + back * t0, c = p + back * t1, u0 = n * high(t0), u1 = n * high(t1);
		b.quad(a - side * 0.86f + u0, a + side * 0.86f + u0, c + side * 0.86f + u1, c - side * 0.86f + u1, n, paint);
		for (const float e : {-1.0f, 1.0f}) b.quad(a + side * (0.86f * e) + u0, a + side * e, c + side * e, c + side * (0.86f * e) + u1, side * e, paint);
	}
	const Vec3 lip = n * (h * 0.14f);
	b.quad(p - side * 0.74f + lip, p + side * 0.74f + lip, p + side * 0.66f + n * h - lip, p - side * 0.66f + n * h - lip, {1.0f, 0.0f, 0.0f}, dull(hexColor(0x0C0D0E), 0.9f));
	for (const float e : {-1.0f, 1.0f}) b.quad(p + side * e, p + side * (0.74f * e) + lip, p + side * (0.66f * e) + n * h - lip, p + side * (0.86f * e) + n * h, {1.0f, 0.0f, 0.0f}, paint);
	b.quad(p - side * 0.86f + n * h, p + side * 0.86f + n * h, p + side * 0.66f + n * h - lip, p - side * 0.66f + n * h - lip, {1.0f, 0.0f, 0.0f}, paint);
	b.quad(p - side + x * 0.0f, p + side, p + side * 0.74f + lip, p - side * 0.74f + lip, {1.0f, 0.0f, 0.0f}, paint);
}
// Fairings over the jacks that move a flap, on one side of the wing.
void jacks(MeshBuilder& b, const Foil& f, std::initializer_list<float> at, float u, float side, float len, const Paint& paint, float w = 0.045f, float h = 0.055f) {
	for (const float v : at) {
		const Vec3 p = f.spot(v, u, side), n = f.normal(v, clampf(u, 0.02f, 0.98f), side);
		const float x = p.x, z = p.z + n.z * h * 0.35f;
		if (std::fabs(n.z) < 0.5f) continue;
		b.loft({{x + len * 0.55f, p.y, z, 0.006f, 0.006f, 0.006f, 2.0f}, {x + len * 0.30f, p.y, z, w * 0.75f, h * 0.7f, h * 0.7f, 2.2f}, {x, p.y, z, w, h, h, 2.4f}, {x - len * 0.25f, p.y, z, w * 0.72f, h * 0.72f, h * 0.72f, 2.2f}, {x - len * 0.45f, p.y, z, 0.008f, 0.012f, 0.012f, 2.0f}}, 3, 14, plain(paint));
	}
}
// Hinge brackets that show in the gap before a flap or a rudder.
void hinges(MeshBuilder& b, const Foil& f, float v0, float v1, float u, int count, const Paint& paint) {
	for (int i = 0; i < count; ++i) {
		const float v = lerpf(v0, v1, (static_cast<float>(i) + 0.5f) / static_cast<float>(count));
		for (const float side : {-1.0f, 1.0f}) {
			const Vec3 p = f.spot(v, u - 0.012f, side), q = f.spot(v, u + 0.022f, side), n = f.normal(v, u, side);
			b.tube(p + n * 0.002f, q + n * 0.002f, 0.012f, 0.012f, 8, paint);
		}
	}
}
// A wing whose leading edge is a separate slat, with a real gap behind it.
void slatted(Craft& k, MeshBuilder& b, const Foil& f, float v0, float v1, float u, float u1, float bands, float steps, const SkinFn& paint) {
	if (k.distant) return b.foil(f, v0, v1, 0.0f, u1, bands, steps, paint);
	b.foil(f, v0, v1, 0.0f, u - 0.002f, bands, 9.0f, paint);
	b.foil(f, v0, v1, u + 0.002f, u1, bands, steps, paint);
}
void beacon(MeshBuilder& b, const Vec3& p, const Color& c, float power = 3.0f, float r = 0.03f) {
	b.tube(p - Vec3(0.0f, 0.0f, 0.01f), p + Vec3(0.0f, 0.0f, 0.006f), r * 1.5f, r * 1.4f, 14, steelPaint(hexColor(0x8E9498)), true, true);
	b.ellipsoid(p, {r * 1.4f, r, r * 1.1f}, 12, plain(lamp_(c, power)));
}
// The hook that catches the wire at the end of a runway.
void hook(MeshBuilder& b, const Vec3& from, const Vec3& to) {
	const Paint striped = dull(hexColor(0xD8DAD6), 0.5f), black = dull(kDark, 0.5f);
	for (int i = 0; i < 8; ++i) b.tube(lerp(from, to, static_cast<float>(i) / 8.0f), lerp(from, to, static_cast<float>(i + 1) / 8.0f), 0.030f, 0.030f, 12, i % 2 ? black : striped, i == 0, i == 7);
	b.boxTapered(to - Vec3(0.03f, 0.0f, 0.015f), {0.07f, 0.055f, 0.03f}, 0.7f, 0.9f, steelPaint(hexColor(0x6E7276)), steelPaint(hexColor(0x6E7276)));
	b.tube(from - Vec3(0.0f, 0.06f, 0.0f), from + Vec3(0.0f, 0.06f, 0.0f), 0.022f, 0.022f, 10, steelPaint(hexColor(0x6E7276)));
}
// The muzzle of a gun in a trough of steel that stands the heat.
void muzzle(MeshBuilder& b, const Vec3& p, const Vec3& n, float r, float trough, int barrels) {
	const Paint plate = hot(hexColor(0x5C5852), 0.45f), dark = dull(hexColor(0x0D0E0F), 0.9f);
	const Vec3 side = normalize(cross(n, Vec3(1.0f, 0.0f, 0.0f)));
	constexpr int steps = 8;
	auto lip = [&](float t, float e) { return p + Vec3(trough * t, 0.0f, 0.0f) + side * (r * 1.25f * e * (1.0f - 0.35f * t)) + n * 0.006f; };
	for (int i = 0; i < steps; ++i) {
		const float t0 = static_cast<float>(i) / steps, t1 = static_cast<float>(i + 1) / steps;
		b.quad(lip(t0, -0.72f), lip(t0, 0.72f), lip(t1, 0.72f), lip(t1, -0.72f), n, dark);
		for (const float e : {-1.0f, 1.0f}) b.quad(lip(t0, 0.72f * e), lip(t0, e) - n * 0.004f, lip(t1, e) - n * 0.004f, lip(t1, 0.72f * e), n, plate);
	}
	b.tube(p - Vec3(0.12f, 0.0f, 0.0f), p, r * 1.15f, r * 1.15f, 20, plate, false, true);
	for (int i = 0; i < barrels; ++i) {
		const float a = kTau * static_cast<float>(i) / static_cast<float>(barrels) + 0.5f, d = barrels > 1 ? r * 0.62f : 0.0f, q = barrels > 1 ? r * 0.26f : r * 0.6f;
		const Vec3 c = p + side * (std::cos(a) * d) + n * (std::sin(a) * d);
		b.tube(c, c + Vec3(0.05f, 0.0f, 0.0f), q, q, 12, steelPaint(hexColor(0x3C3F42), 0.4f), false, false);
		b.tube(c, c + Vec3(0.046f, 0.0f, 0.0f), q * 0.7f, q * 0.7f, 10, dark, false, true);
	}
}
// Lines of rivets over the spars, on both sides of a foil.
void spars(MeshBuilder& b, const Foil& f, float v0, float v1, std::initializer_list<float> at, float every = 0.14f, float r = 0.0055f) {
	const Paint head = steelPaint(hexColor(0x767D80), 0.45f);
	for (const float side : {1.0f, -1.0f}) {
		const Area on = onWing(f, v0, v1, 0.0f, 1.0f, side);
		for (const float u : at) rivets(b, on, 0.0f, u, 1.0f, u, every, head, r);
	}
}
// Where the boom of a tanker plugs in: a slide that leads to a dark opening, with marks on both sides.
void receptacle(MeshBuilder& b, const Area& on, const Color& c) {
	const Paint slide = steelPaint(lerp(c, hexColor(0xA0A6A9), 0.4f), 0.4f), dark = dull(hexColor(0x141617), 0.9f), mark = dull(hexColor(0xD8DAD6), 0.6f);
	constexpr int n = 6;
	for (int i = 0; i < n; ++i) {
		const float t0 = static_cast<float>(i) / n, t1 = static_cast<float>(i + 1) / n;
		b.quad(on.above(0.18f, t0, 0.004f), on.above(0.82f, t0, 0.004f), on.above(0.82f, t1, 0.004f), on.above(0.18f, t1, 0.004f), on.out, slide);
		for (const float a : {0.0f, 0.92f}) b.quad(on.above(a, t0, 0.004f), on.above(a + 0.08f, t0, 0.004f), on.above(a + 0.08f, t1, 0.004f), on.above(a, t1, 0.004f), on.out, mark);
	}
	b.quad(on.above(0.32f, 0.58f, 0.007f), on.above(0.68f, 0.58f, 0.007f), on.above(0.68f, 0.90f, 0.007f), on.above(0.32f, 0.90f, 0.007f), on.out, dark);
	for (const float a : {0.18f, 0.82f}) rivets(b, on, a, 0.04f, a, 0.96f, 0.06f, steelPaint(hexColor(0x7C8386), 0.4f));
}
// Access panels given as a table: from station, to station, from place, to place around the skin.
struct Panel { float s0, s1, u0, u1; };
void hatches(MeshBuilder& b, const Skin& hull, const PaintFn& paint, std::initializer_list<Panel> list) {
	for (const Panel& q : list) hatch(b, onSkin(hull, q.s0, q.s1, q.u0, q.u1), paint);
}
void hatches(MeshBuilder& b, const Foil& f, float side, const PaintFn& paint, std::initializer_list<Panel> list) { // v0, v1, u0, u1
	for (const Panel& q : list) hatch(b, onWing(f, q.s0, q.s1, q.u0, q.u1, side), paint);
}
void hatches(MeshBuilder& b, const std::vector<Section>& duct, const PaintFn& paint, std::initializer_list<Panel> list) { // s0, s1, angles in degrees
	for (const Panel& q : list) hatch(b, onLoft(duct, q.s0, q.s1, q.u0 * kPi / 180.0f, q.u1 * kPi / 180.0f), paint);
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
	case Store::Aim54: { // 4.01 m, 0.38 m, with long low wings
		body(b, c, 4.01f, 0.19f, 0.80f, dull(hexColor(0xC9C7B8), 0.4f), white);
		blades(b, c, 0.185f, 0.05f, -1.22f, 0.455f, -0.92f, -1.22f, q, white);
		blades(b, c, 0.175f, -1.50f, -1.93f, 0.455f, -1.70f, -1.95f, q, grey);
		band(1.02f, 0.05f, 0.19f, hexColor(0x8E9498)); band(0.62f, 0.06f, 0.19f, hexColor(0xC9A227)); band(-0.35f, 0.06f, 0.19f, hexColor(0x7A5230)); band(-1.34f, 0.04f, 0.19f, hexColor(0x8E9498));
		break;
	}
	case Store::R3: // R-13M: 2.87 m long, 0.127 m thick
		body(b, c, 2.87f, 0.0635f, 0.13f, glassy, white, true);
		blades(b, c, 0.06f, 1.10f, 0.92f, 0.265f, 0.98f, 0.92f, q, dark);
		blades(b, c, 0.06f, -0.98f, -1.42f, 0.315f, -1.20f, -1.42f, q, white);
		band(0.60f, 0.05f, 0.0635f, hexColor(0xC9A227)); band(-0.25f, 0.05f, 0.0635f, hexColor(0x7A5230));
		break;
	case Store::R24: // 4.49 m, 0.223 m; four wings in front of the middle of the body, small fins behind them
		body(b, c, 4.49f, 0.1115f, 0.85f, white, white);
		blades(b, c, 0.11f, 1.50f, 1.22f, 0.24f, 1.30f, 1.22f, q, grey);
		blades(b, c, 0.11f, 0.28f, -0.62f, 0.50f, -0.42f, -0.72f, q, white);
		blades(b, c, 0.11f, -1.72f, -2.12f, 0.38f, -1.94f, -2.18f, q, white);
		band(1.05f, 0.05f, 0.1115f, hexColor(0x3C4043)); band(-0.95f, 0.05f, 0.1115f, hexColor(0xC9A227));
		break;
	case Store::R40: // 6.22 m, 0.31 m; very large, with its own rounded nose of ceramic
		body(b, c, 6.22f, 0.155f, 1.35f, dull(hexColor(0x8C9490), 0.4f), white);
		blades(b, c, 0.15f, 2.02f, 1.56f, 0.31f, 1.72f, 1.56f, q, grey);
		blades(b, c, 0.15f, 0.10f, -2.05f, 0.72f, -1.60f, -2.15f, q, white);
		blades(b, c, 0.15f, -2.30f, -2.86f, 0.62f, -2.52f, -2.90f, q, grey);
		band(1.20f, 0.06f, 0.155f, hexColor(0x3C4043)); band(0.45f, 0.06f, 0.155f, hexColor(0xC9A227));
		break;
	case Store::Magic: // 2.75 m, 0.157 m; two sets of small fins close behind the nose
		body(b, c, 2.75f, 0.0785f, 0.20f, glassy, grey, true);
		blades(b, c, 0.076f, 0.98f, 0.86f, 0.185f, 0.92f, 0.86f, q, dark);
		blades(b, c, 0.076f, 0.76f, 0.56f, 0.235f, 0.62f, 0.52f, q, grey);
		blades(b, c, 0.076f, -0.98f, -1.34f, 0.33f, -1.12f, -1.36f, q, grey);
		band(0.38f, 0.05f, 0.0785f, hexColor(0xC9A227));
		break;
	case Store::Super530: // 3.80 m, 0.27 m, with very long low wings
		body(b, c, 3.80f, 0.135f, 0.85f, white, white);
		blades(b, c, 0.13f, 0.35f, -1.28f, 0.31f, -0.62f, -1.28f, q, white);
		blades(b, c, 0.13f, -1.46f, -1.84f, 0.45f, -1.66f, -1.88f, q, grey);
		band(0.62f, 0.06f, 0.135f, hexColor(0xC9A227)); band(-0.20f, 0.05f, 0.135f, hexColor(0x7A5230));
		break;
	case Store::Mica: // 3.10 m, 0.16 m
		body(b, c, 3.10f, 0.080f, 0.36f, dark, grey);
		blades(b, c, 0.078f, 0.42f, -0.72f, 0.155f, 0.20f, -0.72f, q, grey);
		blades(b, c, 0.078f, -1.14f, -1.46f, 0.28f, -1.28f, -1.50f, q, grey);
		band(0.72f, 0.05f, 0.080f, hexColor(0xC9A227));
		break;
	case Store::Aim7: // 3.66 m, 0.203 m, its wings at the middle
		body(b, c, 3.66f, 0.1015f, 0.72f, white, white);
		blades(b, c, 0.10f, 0.42f, -0.12f, 0.51f, -0.02f, -0.12f, q, white);
		blades(b, c, 0.10f, -1.28f, -1.74f, 0.405f, -1.62f, -1.74f, q, white);
		band(0.98f, 0.05f, 0.1015f, hexColor(0xC9A227)); band(-0.55f, 0.05f, 0.1015f, hexColor(0x7A5230));
		break;
	case Store::Agm65: // 2.49 m, 0.305 m; a camera behind a glass dome, broad wings far back
		body(b, c, 2.49f, 0.1525f, 0.24f, glassy, olive, true);
		blades(b, c, 0.15f, 0.42f, -0.92f, 0.355f, -0.70f, -0.92f, q, olive);
		blades(b, c, 0.15f, -1.00f, -1.22f, 0.355f, -1.02f, -1.22f, q, olive);
		band(0.92f, 0.03f, 0.1525f, hexColor(0x9A9EA2)); band(0.62f, 0.05f, 0.1525f, hexColor(0xC9A227));
		break;
	case Store::Kh31: { // 4.70 m, 0.36 m; four ramjet intakes along the rear half
		body(b, c, 4.70f, 0.18f, 0.85f, dull(hexColor(0xC4C6BE), 0.4f), white);
		for (int i = 0; i < 4; ++i) {
			const float a = kPi * 0.5f * static_cast<float>(i);
			const Vec3 d(0.0f, std::cos(a), std::sin(a));
			const int n = std::max(8, b.parts(20.0f));
			b.tube(c + Vec3(0.42f, 0.0f, 0.0f) + d * 0.235f, c + Vec3(0.02f, 0.0f, 0.0f) + d * 0.235f, 0.030f, 0.088f, n, metal, true, false); // the cone in the mouth
			b.tube(c + Vec3(0.20f, 0.0f, 0.0f) + d * 0.235f, c + Vec3(-1.95f, 0.0f, 0.0f) + d * 0.235f, 0.098f, 0.092f, n, white, false, false);
			b.tube(c + Vec3(-1.95f, 0.0f, 0.0f) + d * 0.235f, c + Vec3(-2.28f, 0.0f, 0.0f) + d * 0.215f, 0.092f, 0.030f, n, grey, false, true);
			if (fine) b.ring(c + Vec3(0.20f, 0.0f, 0.0f) + d * 0.235f, {1.0f, 0.0f, 0.0f}, 0.094f, 0.006f, 20, 6, metal);
		}
		blades(b, c, 0.17f, -0.55f, -1.15f, 0.44f, -0.95f, -1.15f, q, white);
		blades(b, c, 0.17f, -1.72f, -2.12f, 0.57f, -1.95f, -2.14f, q, grey);
		band(1.30f, 0.05f, 0.18f, hexColor(0x2C3033));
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
		if (s < 2.65f) return dull(nose, 0.45f);
		if (s < 3.9f && q.u < 2.6f) return dull(hexColor(0x4C5357), 0.7f);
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

	const Section mouth{-5.02f, 0.0f, -0.77f, 0.63f, 0.25f, 0.28f, 2.7f, -0.10f};
	const std::vector<Section> duct = {mouth, {-5.6f, 0.0f, -0.76f, 0.66f, 0.27f, 0.30f, 2.8f, -0.05f}, {-7.4f, 0.0f, -0.70f, 0.74f, 0.34f, 0.36f, 3.2f}, {-9.0f, 0.0f, -0.63f, 0.74f, 0.33f, 0.36f, 3.0f}, {-10.6f, 0.0f, -0.50f, 0.70f, 0.32f, 0.31f, 2.7f}, {-12.2f, 0.0f, -0.40f, 0.58f, 0.22f, 0.27f, 2.4f}, {-13.4f, 0.0f, -0.35f, 0.40f, 0.12f, 0.21f, 2.2f}};

	k.both([&](MeshBuilder& b, float side_) {
		b.skin(hull, 0.16f, 4.8f, hullPaint);
		// Shelves beside the nozzle, which open as speed brakes
		b.loft({{-12.9f, 0.84f, 0.04f, 0.30f, 0.14f, 0.12f, 4.0f}, {-13.7f, 0.84f, 0.035f, 0.29f, 0.12f, 0.11f, 4.0f}, {-14.5f, 0.83f, 0.03f, 0.27f, 0.03f, 0.03f, 4.0f}}, b.parts(3.0f), b.parts(18.0f), section);
		b.foil(wing, 0.0f, 0.25f, 0.0f, 1.0f, 5.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.25f, 2.0f, 0.14f, 0.77f, 6.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 2.0f, 3.0f, 0.14f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.25f, 2.0f, 0.77f, side_, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(13.5f, 1.12f, 0.02f), {0.0f, 1.0f, 0.0f}, side_, 0.38f, 0.16f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 5.0f, 18.0f, wingPaint); });
		// Ventral fins
		Foil keel;
		keel.st = {ws(11.35f, 0.52f, -0.47f, 1.55f, 0.03f), ws(11.72f, 0.68f, -1.02f, 1.0f, 0.025f)};
		keel.up = normalize(Vec3(0.0f, 0.96f, 0.28f));
		b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 12.0f, all(skinPaint(under)));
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
		if (!k.distant) {
			hatches(b, hull, section, {{2.74f, 3.30f, 2.85f, 3.85f}, {2.74f, 3.28f, 4.9f, 6.3f}, {3.48f, 4.35f, 2.75f, 3.70f}, {3.45f, 4.60f, 4.7f, 6.2f}, {5.25f, 5.95f, 2.70f, 3.55f}, {7.10f, 7.95f, 2.15f, 3.25f}, {9.05f, 10.0f, 2.15f, 3.30f}, {10.3f, 11.2f, 2.15f, 3.30f}, {11.5f, 12.5f, 2.20f, 3.25f}, {12.75f, 13.6f, 1.1f, 2.3f}, {9.2f, 10.2f, 0.55f, 1.7f}, {10.6f, 11.6f, 0.60f, 1.7f}});
			hatches(b, duct, section, {{6.0f, 6.9f, -52.0f, -8.0f}, {7.2f, 8.2f, -52.0f, -10.0f}, {5.9f, 6.8f, -86.0f, -60.0f}, {8.0f, 8.8f, -86.0f, -62.0f}, {10.4f, 11.3f, -80.0f, -40.0f}});
			hatches(b, wing, 1.0f, bodyPaint(grey), {{0.35f, 0.75f, 0.24f, 0.38f}, {1.05f, 1.45f, 0.30f, 0.46f}, {1.55f, 1.90f, 0.56f, 0.72f}});
			hatches(b, wing, -1.0f, bodyPaint(grey), {{0.30f, 0.80f, 0.50f, 0.68f}, {1.35f, 1.80f, 0.24f, 0.40f}, {2.15f, 2.55f, 0.30f, 0.55f}});
			hatches(b, fin, 1.0f, plain(skinPaint(side)), {{0.08f, 0.22f, 0.20f, 0.34f}, {0.30f, 0.44f, 0.36f, 0.52f}, {0.66f, 0.78f, 0.24f, 0.44f}});
			spars(b, wing, 0.3f, 2.9f, {0.20f, 0.48f, 0.74f});
			hinges(b, wing, 0.3f, 1.95f, 0.77f, 5, dull(kDark, 0.6f));
			hinges(b, fin, 0.08f, 0.82f, 0.74f, 5, dull(kDark, 0.6f));
			jacks(b, wing, {0.62f, 1.5f}, 0.77f, -1.0f, 0.55f, skinPaint(under), 0.035f, 0.040f);
			louvres(b, onSkin(hull, 8.30f, 8.72f, 2.3f, 3.1f), 8, section);
			if (side_ < 0.0f) louvres(b, onSkin(hull, 6.15f, 6.60f, 2.65f, 3.35f), 9, section, 0.012f); // lets the gas of the gun out
			cells(b, onSkin(hull, 12.05f, 12.40f, 5.15f, 6.0f), 5, 6);
			vane(b, hull.spot(-2.55f, 3.95f), hull.normal(-2.55f, 3.95f));
			probe(b, hull.spot(-3.02f, 4.55f), hull.normal(-3.02f, 4.55f), 0.13f);
			scoop(b, hull.spot(-9.75f, 1.95f), hull.normal(-9.75f, 1.95f), 0.42f, 0.20f, 0.075f, section(hull.spot(-9.75f, 1.95f), {0.0f, 0.0f, 1.0f}));
			const Area lampOn = onLoft(duct, 5.75f, 5.85f, -0.30f, -0.18f); // position lights on the flanks of the intake
			b.ellipsoid(lampOn.at(0.5f, 0.5f), {0.05f, 0.02f, 0.03f}, 12, plain(lamp_(side_ > 0.0f ? hexColor(0x30FF80) : hexColor(0xFF3020), 5.0f)));
		}
		gear(k, side_, st(9.85f, 0.62f, -0.72f), st(9.95f, 1.18f, -1.52f), 0.33f, 0.22f, false, under);
	});
	gear(k, 1.0f, st(6.2f, 0.0f, -0.90f), st(6.35f, 0.0f, -1.62f), 0.23f, 0.15f, false, under);

	MeshBuilder& b = k.body;
	b.loft(duct,
		b.parts(5.0f), b.parts(34.0f), section, false, true);
	intake(b, mouth, {-7.6f, 0.0f, -0.36f, 0.42f, 0.42f, 0.42f, 2.0f}, hexColor(0x8F979A));
	b.foil(fin, 0.0f, 0.03f, 0.0f, 1.0f, 2.0f, 18.0f, finPaint);
	b.foil(fin, 0.03f, 0.84f, 0.0f, 0.74f, 9.0f, 18.0f, finPaint);
	b.foil(fin, 0.84f, 1.0f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	b.foil(fillet, 0.0f, 1.0f, 0.0f, 1.0f, 5.0f, 12.0f, finPaint);
	k.flap(fin, 0.03f, 0.84f, 0.74f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	b.loft({{-11.6f, 0.0f, 0.78f, 0.05f, 0.05f, 0.1f, 2.5f}, {-12.3f, 0.0f, 0.78f, 0.135f, 0.17f, 0.2f, 2.5f}, {-14.0f, 0.0f, 0.74f, 0.13f, 0.17f, 0.2f, 2.5f}, {-14.5f, 0.0f, 0.74f, 0.06f, 0.10f, 0.1f, 2.5f}}, b.parts(3.0f), b.parts(12.0f), section);
	petals(k, 1.0f, st(13.9f, 0.0f, 0.01f), 0.585f, 0.455f, 1.05f, 12, hexColor(0x6D6A66), Burner::Feathers);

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
	p.office = Office::F16; p.levers = 1; p.glass = 0.094f;
	p.wall = hexColor(0x5B6266); p.board = hexColor(0x565D61);
	pit(k, p);
	b.tube(st(0.0f, 0.0f, 0.0f), st(0.56f, 0.0f, 0.0f), 0.008f, 0.018f, 8, steelPaint(hexColor(0x8E9498)));
	if (!k.distant) {
		for (const float s : {3.05f, 3.13f, 3.21f}) b.box(st(s, 0.0f, 0.51f + (s - 3.05f) * 0.2f), {0.02f, 0.012f, 0.05f}, dull(hexColor(0x51585C)));
		b.boxTapered(st(8.4f, 0.0f, 0.90f), {0.12f, 0.012f, 0.08f}, 0.6f, 1.0f, dull(kDark), dull(kDark));
	}
	if (!k.distant) {
		receptacle(b, onSpine(hull, 7.35f, 8.15f, 1.3f), side);
		hook(b, st(11.85f, 0.0f, -0.74f), st(13.75f, 0.0f, -0.67f));
		blade(b, 7.3f, 0.0f, -1.27f, 0.26f, 0.22f, kDark);
		blade(b, 5.9f, 0.0f, -1.20f, 0.16f, 0.14f, hexColor(0xD0D4D2));
		beacon(b, st(13.75f, 0.0f, 3.22f), hexColor(0xFF3020));
		b.tube(st(14.5f, 0.0f, 0.74f), st(14.53f, 0.0f, 0.74f), 0.055f, 0.04f, 14, lamp_(hexColor(0xF4F2E8), 3.0f), false, true);
	}
	k.info.nozzles = {k.at(14.85f, 0.0f, 0.01f)};
	k.info.nozzleRadius = 0.43f;
	k.info.wingtips = {k.at(11.6f, 4.75f, 0.02f), k.at(11.6f, -4.75f, 0.02f)};
	k.info.rails = {k.at(9.9f, 2.85f, -0.6f), k.at(9.9f, -2.85f, -0.6f)};
	k.info.gun = k.at(4.7f, -0.66f, 0.30f);
	k.info.ground = -1.85f;
}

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
		if (s < 1.9f) return dull(nose, 0.45f);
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

	Section mouth{-6.02f, 0.0f, -0.99f, 0.98f, 0.27f, 0.30f, 3.0f, 0.62f};
	mouth.curl = 0.20f;
	Section mid{-7.4f, 0.0f, -0.92f, 1.0f, 0.34f, 0.32f, 3.4f, 0.2f};
	mid.curl = 0.14f;
	const std::vector<Section> duct = {mouth, mid, {-9.4f, 0.0f, -0.72f, 0.99f, 0.5f, 0.36f, 3.6f}, {-11.6f, 0.0f, -0.62f, 0.93f, 0.4f, 0.32f, 3.2f}, {-13.6f, 0.0f, -0.45f, 0.72f, 0.3f, 0.26f, 2.8f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.16f, 4.8f, hullPaint);
		// Flaperons run along the whole trailing edge, in two pieces.
		slatted(k, b, wing, 0.0f, 1.0f, 0.12f, 0.84f, 6.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 1.0f, 2.0f, 0.13f, 0.74f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 2.0f, 3.0f, 0.0f, 1.0f, 5.0f, 18.0f, wingPaint);
		k.flap(wing, 0.05f, 1.0f, 0.84f, side, Drive::Flap, 0.10f, 0.26f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 2.0f, 0.74f, side, Drive::Flap, 0.10f, 0.32f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(4.55f, 0.6f, -0.10f), {0.0f, 1.0f, -0.23f}, side, -0.42f, 0.0f, 0.0f, [&](MeshBuilder& m) { m.foil(fore, 0.0f, 1.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint); });
		// Pods on the wing tips
		b.loft({{-10.85f, 5.36f, -0.35f, 0.01f, 0.01f, 0.01f, 2.0f}, {-11.3f, 5.36f, -0.35f, 0.095f, 0.105f, 0.105f, 2.2f}, {-13.6f, 5.36f, -0.35f, 0.11f, 0.12f, 0.12f, 2.4f}, {-14.5f, 5.36f, -0.35f, 0.05f, 0.05f, 0.05f, 2.0f}}, b.parts(4.0f), b.parts(14.0f), section);
		// Strakes beside the cockpit
		Foil strake;
		strake.st = {ws(5.1f, 0.78f, 0.17f, 1.0f, 0.03f), ws(5.65f, 1.08f, 0.21f, 0.4f, 0.03f)};
		b.foil(strake, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 12.0f, wingPaint);
		petals(k, side, st(14.45f, 0.445f, 0.02f), 0.435f, 0.355f, 1.25f, 15, hexColor(0x5F5A55), Burner::Feathers);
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
		if (!k.distant) {
			hatches(b, hull, section, {{2.05f, 2.75f, 2.7f, 3.45f}, {2.05f, 2.70f, 3.9f, 4.9f}, {2.05f, 2.75f, 5.3f, 6.5f}, {2.98f, 3.45f, 2.6f, 3.5f}, {3.0f, 4.1f, 5.0f, 6.3f}, {4.35f, 5.2f, 5.0f, 6.3f}, {5.35f, 6.0f, 2.6f, 3.4f}, {7.85f, 8.7f, 2.2f, 3.3f}, {9.0f, 10.0f, 2.2f, 3.3f}, {10.35f, 11.3f, 2.2f, 3.3f}, {11.7f, 12.6f, 2.2f, 3.3f}, {12.9f, 13.8f, 1.0f, 2.1f}, {12.95f, 13.8f, 2.4f, 3.3f}});
			hatches(b, duct, section, {{7.7f, 8.7f, -75.0f, -48.0f}, {7.6f, 8.6f, -40.0f, -8.0f}, {10.2f, 11.2f, -86.0f, -66.0f}, {11.5f, 12.4f, -80.0f, -55.0f}});
			hatches(b, wing, 1.0f, section, {{0.25f, 0.48f, 0.22f, 0.36f}, {0.55f, 0.82f, 0.46f, 0.62f}, {1.2f, 1.5f, 0.52f, 0.68f}});
			hatches(b, wing, -1.0f, section, {{0.22f, 0.50f, 0.52f, 0.70f}, {0.62f, 0.88f, 0.24f, 0.40f}, {1.25f, 1.6f, 0.26f, 0.44f}});
			hatches(b, fin, 1.0f, section, {{0.04f, 0.16f, 0.16f, 0.30f}, {0.20f, 0.32f, 0.42f, 0.60f}, {0.70f, 0.82f, 0.24f, 0.46f}});
			spars(b, wing, 0.05f, 1.95f, {0.17f, 0.42f, 0.70f});
			hinges(b, wing, 0.08f, 0.98f, 0.84f, 4, dull(kDark, 0.6f));
			hinges(b, wing, 1.03f, 1.97f, 0.74f, 4, dull(kDark, 0.6f));
			hinges(b, fin, 0.05f, 0.84f, 0.72f, 5, dull(kDark, 0.6f));
			jacks(b, wing, {0.22f, 0.72f}, 0.85f, -1.0f, 1.10f, skinPaint(under), 0.055f, 0.075f);
			jacks(b, wing, {1.15f, 1.72f}, 0.76f, -1.0f, 0.85f, skinPaint(under), 0.045f, 0.060f);
			glow(b, onSkin(hull, 3.52f, 3.95f, 4.55f, 4.95f));
			glow(b, onWing(fin, 0.60f, 0.65f, 0.20f, 0.40f, 1.0f));
			for (const float u : {3.5f, 5.0f}) probe(b, hull.spot(-1.95f, u), hull.normal(-1.95f, u), 0.12f);
			louvres(b, onSkin(hull, 11.42f, 11.68f, 0.7f, 1.7f), 5, section);
			if (side > 0.0f) muzzle(b, hull.spot(-6.55f, 3.55f), hull.normal(-6.55f, 3.55f), 0.055f, 0.75f, 1);
			cells(b, onWing(wing, 1.02f, 1.10f, 0.52f, 0.68f, -1.0f), 4, 5);
			for (const float s : {10.95f, 14.42f}) b.ellipsoid(st(s, 5.36f, -0.35f), {0.05f, 0.045f, 0.045f}, 12, plain(dull(hexColor(0x4A5054), 0.4f)));
		}
		gear(k, side, st(10.05f, 1.25f, -0.40f), st(10.15f, 1.75f, -1.68f), 0.36f, 0.24f, false, under);
	});
	gear(k, 1.0f, st(6.8f, 0.0f, -1.0f), st(6.95f, 0.0f, -1.79f), 0.25f, 0.18f, false, under);
	MeshBuilder& b = k.body;
	// The chin intake is one wide smile, split in the middle.
	b.loft(duct, b.parts(5.0f), b.parts(40.0f), section, false, true);
	intake(b, mouth, {-8.3f, 0.0f, -0.55f, 0.86f, 0.36f, 0.36f, 3.0f}, hexColor(0x8C959B));
	b.boxTapered(st(6.65f, 0.0f, -1.0f), {0.62f, 0.028f, 0.29f}, 1.0f, 1.0f, skinPaint(under), skinPaint(under));
	b.foil(fin, 0.0f, 0.86f, 0.0f, 0.72f, 9.0f, 18.0f, finPaint);
	b.foil(fin, 0.86f, 1.0f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	k.flap(fin, 0.02f, 0.86f, 0.72f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	// Air scoop at the foot of the fin
	const Section scoop{-9.55f, 0.0f, 1.06f, 0.11f, 0.09f, 0.10f, 2.6f, 0.3f};
	b.loft({scoop, {-10.4f, 0.0f, 1.04f, 0.12f, 0.12f, 0.16f, 2.6f}, {-11.8f, 0.0f, 1.0f, 0.06f, 0.1f, 0.2f, 2.4f}}, b.parts(4.0f), b.parts(14.0f), section, false, true);
	intake(b, scoop, {-9.9f, 0.0f, 1.05f, 0.05f, 0.05f, 0.05f, 2.0f}, under, 0.02f);

	Canopy c;
	c.crown = {{2.86f, 0.48f}, {3.2f, 0.73f}, {3.65f, 0.97f}, {4.2f, 1.15f}, {4.8f, 1.225f}, {5.5f, 1.17f}, {6.33f, 0.99f}};
	c.bows = {{3.95f, 4.03f}, {5.75f, 5.83f}};
	c.mirrorZ = 0.96f; c.topMirror = true;
	c.sillFrame = 0.34f;
	c.tint = hexColor(0x8E9C9C);
	c.frame = skinPaint(top);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.0f; p.back = 5.7f; p.halfWidth = 0.43f; p.sill = 0.49f; p.floor = -0.36f;
	p.panelTop = 0.62f;
	p.seats = {{4.72f, 0.94f}};
	p.office = Office::Typhoon; p.glass = 0.118f; p.posts = 0.0045f;
	p.wall = hexColor(0x4A4F52); p.board = hexColor(0x4A5054);
	pit(k, p);
	if (!k.distant) {
		b.ellipsoid(st(2.72f, -0.24f, 0.45f), {0.15f, 0.11f, 0.13f}, 12, plain({hexColor(0x14181C), 0.3f, 0.06f})); // infrared sensor
		b.tube(st(-0.42f, 0.0f, -0.12f), st(0.05f, 0.0f, -0.12f), 0.006f, 0.014f, 6, steelPaint(hexColor(0x8E9498)));
		blade(b, 7.6f, 0.0f, 0.99f, 0.26f, 0.16f, kDark);
	}
	if (!k.distant) {
		hatch(b, onSpine(hull, 7.75f, 9.30f, 1.55f), section, 0.14f); // the air brake behind the cockpit
		for (const float s : {7.9f, 8.0f, 8.1f}) b.quad(st(s, -0.10f, 1.012f), st(s, 0.10f, 1.012f), st(s + 0.03f, 0.10f, 1.012f), st(s + 0.03f, -0.10f, 1.012f), {0.0f, 0.0f, 1.0f}, dull(kDark));
		hook(b, st(12.7f, 0.0f, -0.83f), st(14.35f, 0.0f, -0.70f));
		blade(b, 9.0f, 0.0f, -1.24f, 0.24f, 0.18f, kDark);
		beacon(b, hull.spot(-10.2f, 0.9f), hexColor(0xFF3020));
		beacon(b, st(8.6f, 0.0f, -1.28f), hexColor(0xFF3020));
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
		if (s < 2.2f) return dull(hexColor(0x474E54), 0.45f);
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
		const std::vector<Section> duct = {mouth, {-7.9f, 1.29f, -0.12f, 0.46f, 0.63f, 0.63f, 8.0f, 0.3f}, {-9.4f, 1.27f, -0.13f, 0.52f, 0.62f, 0.63f, 5.0f}, {-12.0f, 1.12f, -0.13f, 0.63f, 0.56f, 0.60f, 3.0f}, {-14.6f, 0.90f, -0.08f, 0.66f, 0.54f, 0.58f, 2.3f}, {-17.3f, 0.665f, 0.02f, 0.585f, 0.565f, 0.565f, 2.0f}};
		b.loft(duct, b.parts(9.0f), b.parts(40.0f), cowling(section, 15.3f, 0.78f, -0.02f, hexColor(0x8C8780)), false, false);
		intake(b, mouth, {-9.6f, 1.15f, -0.10f, 0.42f, 0.42f, 0.42f, 2.0f}, dark);
		b.box(st(6.6f, 0.86f, -0.02f), {0.55f, 0.02f, 0.45f}, skinPaint(light));
		// Conformal tanks hug the sides
		b.loft({{-7.75f, 1.80f, -0.10f, 0.02f, 0.10f, 0.15f, 2.2f}, {-8.6f, 1.88f, -0.14f, 0.26f, 0.40f, 0.42f, 2.6f}, {-11.0f, 1.90f, -0.18f, 0.38f, 0.48f, 0.46f, 2.8f}, {-13.6f, 1.82f, -0.14f, 0.36f, 0.42f, 0.42f, 2.6f}, {-15.6f, 1.62f, 0.0f, 0.10f, 0.16f, 0.18f, 2.2f}}, b.parts(5.0f), b.parts(22.0f), section);
		// Booms that carry the tail
		b.loft({{-13.4f, 1.72f, 0.25f, 0.18f, 0.18f, 0.2f, 3.0f}, {-15.6f, 1.72f, 0.18f, 0.30f, 0.20f, 0.26f, 3.0f}, {-17.8f, 1.72f, 0.16f, 0.26f, 0.16f, 0.18f, 3.0f}, {-18.75f, 1.76f, 0.16f, 0.14f, 0.07f, 0.07f, 3.0f}}, b.parts(4.0f), b.parts(18.0f), section);
		b.foil(wing, 0.0f, 0.08f, 0.0f, 1.0f, 2.0f, 18.0f, wingPaint);
		b.foil(wing, 0.08f, 0.96f, 0.0f, 0.77f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 0.96f, 1.1f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		b.foil(wing, 1.1f, 2.0f, 0.0f, 0.77f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 2.0f, 4.0f, 0.0f, 1.0f, 5.0f, 18.0f, wingPaint);
		k.flap(wing, 0.08f, 0.96f, 0.77f, side, Drive::Flap, 0.0f, 0.10f, 0.0f, wingPaint);
		k.flap(wing, 1.1f, 2.0f, 0.77f, side, Drive::Flap, 0.0f, 0.38f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(17.3f, 1.95f, 0.16f), {0.0f, 1.0f, 0.0f}, side, 0.38f, 0.15f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 3.0f, 0.0f, 1.0f, 5.0f, 18.0f, wingPaint); });
		b.foil(fin, 0.0f, 0.16f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
		b.foil(fin, 0.16f, 0.62f, 0.0f, 0.68f, 9.0f, 18.0f, finPaint);
		b.foil(fin, 0.62f, 1.0f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
		k.flap(fin, 0.16f, 0.62f, 0.68f, side, Drive::Rudder, 0.0f, 0.0f, -0.45f, finPaint);
		const float pod = side > 0.0f ? 0.075f : 0.12f;
		b.loft({{-16.45f, 1.92f, 3.44f, 0.01f, 0.01f, 0.01f, 2.0f}, {-16.8f, 1.92f, 3.44f, pod, pod, pod, 2.0f}, {-17.7f, 1.92f, 3.44f, pod, pod, pod, 2.0f}, {-18.1f, 1.92f, 3.44f, 0.03f, 0.03f, 0.03f, 2.0f}}, b.parts(4.0f), b.parts(12.0f), section);
		petals(k, side, st(17.2f, 0.665f, 0.02f), 0.565f, 0.45f, 1.35f, 15, hexColor(0x6F6A64), Burner::Links);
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
		if (!k.distant) {
			hatches(b, hull, section, {{2.35f, 2.95f, 2.6f, 3.35f}, {2.35f, 2.95f, 3.7f, 4.7f}, {2.4f, 3.3f, 5.1f, 6.4f}, {3.1f, 3.55f, 2.4f, 3.3f}, {3.6f, 4.8f, 5.1f, 6.3f}, {4.15f, 5.0f, 2.75f, 3.65f}, {5.1f, 6.1f, 5.1f, 6.3f}, {5.4f, 6.4f, 2.75f, 3.6f}, {8.2f, 9.0f, 0.5f, 1.7f}, {9.3f, 10.6f, 2.15f, 3.25f}, {11.0f, 12.2f, 2.2f, 3.4f}, {12.6f, 13.7f, 0.5f, 1.8f}, {12.6f, 13.8f, 2.2f, 3.4f}, {14.1f, 15.2f, 0.5f, 1.8f}, {14.2f, 15.3f, 2.2f, 3.4f}, {15.6f, 16.7f, 1.6f, 2.8f}, {10.6f, 11.9f, 6.8f, 7.8f}, {13.2f, 14.4f, 6.7f, 7.8f}});
			hatches(b, duct, section, {{8.05f, 9.0f, -88.0f, -58.0f}, {12.4f, 13.4f, -105.0f, -72.0f}, {14.2f, 15.4f, -100.0f, -60.0f}, {15.8f, 16.8f, -110.0f, -60.0f}});
			hatches(b, wing, 1.0f, section, {{0.15f, 0.55f, 0.18f, 0.32f}, {0.55f, 0.90f, 0.46f, 0.62f}, {1.15f, 1.5f, 0.20f, 0.38f}, {1.55f, 1.9f, 0.50f, 0.68f}, {2.1f, 2.6f, 0.22f, 0.45f}});
			hatches(b, wing, -1.0f, section, {{0.15f, 0.55f, 0.50f, 0.68f}, {1.35f, 1.75f, 0.22f, 0.40f}, {2.1f, 2.6f, 0.45f, 0.70f}});
			hatches(b, fin, 1.0f, section, {{0.03f, 0.14f, 0.20f, 0.42f}, {0.20f, 0.32f, 0.14f, 0.34f}, {0.64f, 0.76f, 0.24f, 0.55f}});
			spars(b, wing, 0.05f, 3.9f, {0.14f, 0.42f, 0.74f});
			spars(b, fin, 0.03f, 0.86f, {0.12f, 0.44f});
			hinges(b, wing, 0.1f, 0.95f, 0.77f, 4, dull(kDark, 0.6f));
			hinges(b, wing, 1.12f, 1.98f, 0.77f, 4, dull(kDark, 0.6f));
			hinges(b, fin, 0.18f, 0.60f, 0.68f, 3, dull(kDark, 0.6f));
			louvres(b, onLoft(duct, 8.15f, 8.75f, 1.15f, 2.0f), 10, section); // where slow air leaves the intake
			glow(b, onSkin(hull, 3.62f, 4.05f, 3.25f, 3.45f));
			glow(b, onWing(fin, 0.655f, 0.70f, 0.60f, 0.82f, 1.0f));
			glow(b, onWing(wing, 3.0f, 3.12f, 0.20f, 0.55f, 1.0f));
			vane(b, hull.spot(-2.28f, 4.0f), hull.normal(-2.28f, 4.0f));
			for (const float u : {4.7f, 5.3f}) probe(b, hull.spot(-3.02f, u), hull.normal(-3.02f, u), 0.13f);
			cells(b, onSkin(hull, 12.15f, 12.75f, 6.85f, 7.7f), 5, 10);
			if (side > 0.0f) muzzle(b, st(8.95f, 1.48f, 0.60f), normalize(Vec3(0.0f, 0.10f, 1.0f)), 0.085f, 0.55f, 6);
			else receptacle(b, onSkin(hull, 8.55f, 9.15f, 2.55f, 3.45f), light);
			for (const float s : {8.9f, 10.4f, 11.9f, 13.0f}) scoop(b, st(s, 2.02f, 0.26f), normalize(Vec3(0.0f, 0.75f, 0.65f)), 0.22f, 0.12f, 0.045f, skinPaint(light));
		}
		gear(k, side, st(11.5f, 1.30f, -0.60f), st(11.6f, 1.38f, -1.72f), 0.45f, 0.26f, false, light);
	});
	gear(k, 1.0f, st(5.95f, 0.0f, -0.72f), st(6.1f, 0.0f, -1.89f), 0.28f, 0.20f, false, light);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{3.61f, 0.505f}, {4.0f, 0.86f}, {4.4f, 1.16f}, {4.9f, 1.38f}, {5.6f, 1.50f}, {6.4f, 1.50f}, {7.1f, 1.36f}, {7.83f, 1.095f}};
	c.bows = {{4.64f, 4.74f}, {5.72f, 5.80f}, {7.35f, 7.45f}};
	c.mirrorZ = 1.17f; c.topMirror = true;
	c.sillFrame = 0.30f;
	c.tint = hexColor(0x86948F);
	c.frame = skinPaint(dark);
	c.shape = 2.15f;
	canopy(k, hull, c);
	Pit p;
	p.front = 3.75f; p.back = 7.35f; p.halfWidth = 0.46f; p.sill = 0.55f; p.floor = -0.40f;
	p.panelTop = 0.87f;
	p.seats = {{5.25f, 1.17f}, {6.75f, 1.23f}};
	p.office = Office::F15; p.glass = 0.112f; p.posts = 0.0045f;
	p.wall = hexColor(0x5B6266); p.board = hexColor(0x50575B);
	pit(k, p);
	if (!k.distant) {
		b.tube(st(-0.35f, 0.0f, -0.26f), st(0.05f, 0.0f, -0.26f), 0.006f, 0.014f, 6, steelPaint(hexColor(0x8E9498)));
		blade(b, 9.3f, 0.0f, 1.06f, 0.30f, 0.20f, kDark);
		blade(b, 4.9f, 0.0f, -0.92f, 0.28f, 0.18f, kDark);
		hatch(b, onSpine(hull, 9.9f, 12.1f, 1.45f), section, 0.14f); // the air brake
		hook(b, st(15.6f, 0.0f, -0.36f), st(17.9f, 0.0f, -0.22f));
		blade(b, 7.4f, 0.0f, -0.96f, 0.24f, 0.18f, hexColor(0xD0D4D2));
		beacon(b, st(8.55f, 0.0f, 1.10f), hexColor(0xFF3020));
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
void weaponBay(Craft& k, MeshBuilder& b, float side, const Skin& hull, float bay0, float bay1, float roof, int missiles, Store store, const Color& colour, const Paint& pale, float first = 0.14f, float low = 0.35f) {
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
			const float y = first + 0.185f * static_cast<float>(i), z = roof - (i == 1 ? 0.24f : low), middle = 0.5f * (bay0 + bay1);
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
		hatches(b, hull, section, {{2.45f, 3.3f, 2.4f, 3.2f}, {2.4f, 3.35f, 4.8f, 6.2f}, {3.85f, 4.5f, 5.0f, 6.2f}, {5.5f, 6.2f, 5.0f, 6.2f}, {7.75f, 8.5f, 1.2f, 2.3f}, {9.6f, 10.8f, 0.5f, 1.8f}, {9.8f, 11.0f, 2.2f, 3.3f}, {11.2f, 12.4f, 0.5f, 1.8f}, {11.4f, 12.4f, 2.2f, 3.2f}, {13.2f, 14.4f, 0.5f, 1.7f}, {13.0f, 14.2f, 5.4f, 7.6f}});
		hatches(b, wing, 1.0f, section, {{0.25f, 0.55f, 0.20f, 0.34f}, {0.60f, 0.90f, 0.46f, 0.62f}, {1.2f, 1.6f, 0.24f, 0.44f}});
		hatches(b, wing, -1.0f, section, {{0.25f, 0.60f, 0.46f, 0.64f}, {0.70f, 0.95f, 0.24f, 0.42f}, {1.2f, 1.6f, 0.28f, 0.50f}});
		hatches(b, fin, 1.0f, section, {{0.02f, 0.09f, 0.30f, 0.50f}, {0.14f, 0.28f, 0.14f, 0.32f}, {0.44f, 0.58f, 0.16f, 0.36f}});
		hinges(b, wing, 0.09f, 0.97f, 0.79f, 4, dull(kDark, 0.6f));
		hinges(b, wing, 1.15f, 1.97f, 0.77f, 4, dull(kDark, 0.6f));
		hinges(b, fin, 0.13f, 0.84f, 0.70f, 5, dull(kDark, 0.6f));
		for (const float u : {3.75f, 4.7f}) probe(b, hull.spot(-3.58f, u), hull.normal(-3.58f, u), 0.12f);
		if (side > 0.0f) hatch(b, onSkin(hull, 7.6f, 8.3f, 2.5f, 3.2f), section); // the door that hides the gun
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
	p.office = Office::F22; p.glass = 0.112f; p.posts = 0.0022f;
	p.wall = hexColor(0x43484B); p.board = hexColor(0x3A4044);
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
		if (s < 2.4f) return dull(rim, 0.45f);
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
		const std::vector<Section> duct = {mouth, {-9.2f, 1.42f, -0.42f, 0.56f, 0.44f, 0.46f, 7.0f, 0.1f}, {-12.0f, 1.42f, -0.30f, 0.60f, 0.50f, 0.52f, 3.6f}, {-15.0f, 1.42f, -0.10f, 0.62f, 0.56f, 0.56f, 2.4f}, {-17.7f, 1.42f, 0.05f, 0.56f, 0.55f, 0.55f, 2.0f}};
		b.loft(duct, b.parts(9.0f), b.parts(40.0f), cowling(section, 16.5f, 1.42f, 0.05f, hexColor(0x5E6A78)), false, false);
		intake(b, mouth, {-10.6f, 1.42f, -0.25f, 0.44f, 0.44f, 0.44f, 2.0f}, rim);
		b.foil(wing, 0.0f, 0.10f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.10f, 1.0f, 0.1f, 0.79f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 1.0f, 1.10f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 1.10f, 2.0f, 0.12f, 0.77f, 6.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 2.0f, 4.0f, 0.14f, 1.0f, 5.0f, 18.0f, wingPaint);
		k.flap(wing, 0.10f, 1.0f, 0.79f, side, Drive::Flap, 0.0f, 0.18f, 0.0f, wingPaint);
		k.flap(wing, 1.10f, 2.0f, 0.77f, side, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(8.75f, 1.5f, 0.12f), {0.0f, 1.0f, 0.0f}, side, -0.22f, 0.0f, 0.0f, [&](MeshBuilder& m) { m.foil(root, 0.0f, 1.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint); });
		k.moving(Drive::Elevator, st(17.5f, 2.0f, 0.05f), {0.0f, 1.0f, 0.0f}, side, 0.40f, 0.16f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 3.0f, 0.0f, 1.0f, 5.0f, 18.0f, wingPaint); });
		// The whole fin turns; it stands on a fairing.
		b.loft({{-13.2f, 2.08f, 0.24f, 0.05f, 0.12f, 0.1f, 2.4f}, {-14.2f, 2.10f, 0.24f, 0.17f, 0.22f, 0.2f, 2.6f}, {-16.6f, 2.10f, 0.18f, 0.19f, 0.22f, 0.2f, 2.6f}, {-18.3f, 2.06f, 0.08f, 0.10f, 0.08f, 0.1f, 2.4f}}, b.parts(4.0f), b.parts(16.0f), section);
		k.moving(Drive::Rudder, st(15.9f, 2.20f, 0.44f), {0.0f, std::sin(cant), std::cos(cant)}, side, 0.0f, 0.0f, -0.35f, [&](MeshBuilder& m) { m.foil(fin, 0.0f, 1.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint); });
		petals(k, side, st(17.5f, 1.42f, 0.05f), 0.55f, 0.43f, 1.75f, 28, hexColor(0x8A8074), Burner::Plates, 0.75f, 0.26f);
		trimmings(k, b, wing, 2.1f, side);
		weaponBay(k, b, side, hull, bay0, bay1, 0.12f, 2, Store::R77, pale, dull(hexColor(0xB9C0BE), 0.5f));
		if (!k.distant) {
			noseNumber(b, hull, "05", 2.75f, 4.4f, side, 0.34f, hexColor(0xE8ECEA), hexColor(0x3A4650));
			badge(b, onFoil(wing, 1.6f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.46f, true, hexColor(0x2C363F));
			stencil(b, "05", onFoil(root, 0.12f, side > 0.0f ? 0.72f : 0.48f, 1.0f, -side), {0.0f, 0.0f, 1.0f}, 0.42f, hexColor(0xD6DEE2));
			b.ellipsoid(st(4.6f, 0.90f, 0.12f), {0.35f, 0.05f, 0.12f}, 10, plain(skinPaint(rim)));
		}
		if (!k.distant) {
			hatches(b, hull, section, {{2.55f, 3.45f, 2.7f, 3.6f}, {2.55f, 3.6f, 4.9f, 6.3f}, {3.95f, 4.75f, 4.8f, 6.0f}, {5.5f, 6.5f, 4.9f, 6.2f}, {7.35f, 8.3f, 0.5f, 1.7f}, {7.4f, 8.5f, 2.3f, 3.4f}, {8.8f, 10.0f, 0.4f, 1.7f}, {9.0f, 10.4f, 2.2f, 3.3f}, {10.4f, 11.7f, 0.4f, 1.7f}, {10.8f, 12.2f, 2.2f, 3.3f}, {12.2f, 13.5f, 0.4f, 1.7f}, {12.6f, 13.8f, 2.2f, 3.3f}, {14.0f, 15.2f, 0.4f, 1.7f}, {15.6f, 16.8f, 0.4f, 1.6f}});
			hatches(b, duct, section, {{9.5f, 10.7f, -105.0f, -75.0f}, {9.6f, 10.8f, -35.0f, 5.0f}, {11.2f, 12.6f, -115.0f, -65.0f}, {13.1f, 14.5f, -115.0f, -65.0f}, {12.6f, 14.0f, -55.0f, -15.0f}, {14.9f, 16.2f, -115.0f, -65.0f}, {15.0f, 16.4f, -55.0f, -15.0f}});
			hatches(b, wing, 1.0f, section, {{0.25f, 0.55f, 0.22f, 0.36f}, {0.60f, 0.90f, 0.48f, 0.64f}, {1.2f, 1.55f, 0.26f, 0.44f}, {1.6f, 1.9f, 0.52f, 0.70f}});
			hatches(b, wing, -1.0f, section, {{0.70f, 0.95f, 0.24f, 0.42f}, {1.2f, 1.55f, 0.30f, 0.50f}, {2.1f, 2.6f, 0.30f, 0.58f}});
			hinges(b, wing, 0.14f, 0.98f, 0.79f, 4, dull(kDark, 0.6f));
			hinges(b, wing, 1.13f, 1.97f, 0.77f, 4, dull(kDark, 0.6f));
			jacks(b, wing, {0.40f, 0.85f}, 0.80f, -1.0f, 1.10f, skinPaint(pale, 0.44f, 0.1f), 0.060f, 0.080f);
			jacks(b, wing, {1.30f, 1.80f}, 0.78f, -1.0f, 0.90f, skinPaint(pale, 0.44f, 0.1f), 0.050f, 0.065f);
			// The narrow bay for a short-range missile, under the root of the wing
			const std::vector<Section> bay = {{-9.0f, 3.02f, 0.00f, 0.02f, 0.03f, 0.03f, 2.4f}, {-9.6f, 3.02f, -0.02f, 0.14f, 0.09f, 0.13f, 2.8f}, {-10.4f, 3.02f, -0.03f, 0.19f, 0.10f, 0.19f, 3.2f}, {-12.3f, 3.02f, -0.02f, 0.19f, 0.10f, 0.18f, 3.2f}, {-13.2f, 3.02f, 0.00f, 0.12f, 0.08f, 0.10f, 2.6f}, {-13.9f, 3.02f, 0.02f, 0.02f, 0.02f, 0.02f, 2.2f}};
			b.loft(bay, 5, 30, section);
			hatches(b, bay, section, {{9.9f, 12.9f, -88.0f, -25.0f}, {9.9f, 12.9f, -155.0f, -92.0f}});
			louvres(b, onSkin(hull, 13.95f, 14.55f, 2.35f, 3.1f), 9, section);
			vane(b, hull.spot(-2.95f, 4.35f), hull.normal(-2.95f, 4.35f));
			for (const float u : {3.75f, 4.7f}) probe(b, hull.spot(-3.72f, u), hull.normal(-3.72f, u), 0.13f);
			cells(b, onSkin(hull, 17.05f, 17.65f, 0.5f, 2.0f), 4, 7, true);
			if (side > 0.0f) muzzle(b, hull.spot(-6.70f, 2.95f), hull.normal(-6.70f, 2.95f), 0.060f, 0.70f, 1);
			for (const float u : {2.35f, 5.6f}) b.ellipsoid(hull.spot(-3.70f, u), {0.05f, 0.045f, 0.045f}, 14, plain({hexColor(0x15191D), 0.3f, 0.06f})); // eyes that warn of missiles
		}
		gear(k, side, st(11.5f, 2.02f, -0.10f), st(11.7f, 2.36f, -1.65f), 0.48f, 0.30f, false, pale);
	});
	gear(k, 1.0f, st(5.1f, 0.0f, -0.62f), st(5.35f, 0.0f, -1.83f), 0.30f, 0.17f, true, pale);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{3.86f, 0.555f}, {4.2f, 0.80f}, {4.6f, 1.05f}, {5.1f, 1.25f}, {5.7f, 1.32f}, {6.4f, 1.22f}, {7.08f, 1.035f}};
	c.bows = {{4.84f, 4.94f}, {6.35f, 6.45f}};
	c.mirrorZ = 1.03f;
	c.sillFrame = 0.34f;
	c.tint = hexColor(0xA08C58);
	c.frame = skinPaint(dark);
	canopy(k, hull, c);
	Pit p;
	p.front = 4.0f; p.back = 6.4f; p.halfWidth = 0.44f; p.sill = 0.56f; p.floor = -0.32f;
	p.panelTop = 0.70f;
	p.seats = {{5.46f, 1.02f}};
	p.office = Office::Su57; p.glass = 0.122f; p.posts = 0.0040f;
	p.wall = hexColor(0x3D4346); p.board = hexColor(0x3A3F42);
	pit(k, p);
	if (!k.distant) {
		b.ellipsoid(st(3.55f, 0.20f, 0.52f), {0.13f, 0.12f, 0.14f}, 12, plain({hexColor(0x15191D), 0.3f, 0.06f}));
		b.tube(st(0.0f, 0.0f, -0.16f), st(-0.38f, 0.0f, -0.16f), 0.018f, 0.007f, 6, steelPaint(hexColor(0x8E9498)));
	}
	if (!k.distant) {
		b.tube(st(7.55f, 0.0f, 1.00f), st(7.55f, 0.0f, 1.07f), 0.11f, 0.10f, 24, skinPaint(dark), false, true); // a turret that blinds missiles
		b.ellipsoid(st(7.55f, 0.0f, 1.08f), {0.085f, 0.085f, 0.08f}, 18, plain({hexColor(0x1B1F22), 0.3f, 0.06f}));
		blade(b, 9.4f, 0.0f, 0.99f, 0.30f, 0.12f, hexColor(0x39434C));
		beacon(b, st(8.4f, 0.0f, 1.035f), hexColor(0xFF3020));
		b.tube(st(19.98f, 0.0f, 0.11f), st(20.05f, 0.0f, 0.11f), 0.045f, 0.03f, 14, lamp_(hexColor(0xF4F2E8), 3.0f), false, true);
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
		if (s < 3.0f) return dull(hexColor(0x6C7678), 0.45f);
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
		const std::vector<Section> duct = {mouth, {-7.7f, 0.99f, -0.50f, 0.43f, 0.45f, 0.45f, 6.0f, 0.15f}, {-10.0f, 1.0f, -0.36f, 0.50f, 0.48f, 0.50f, 3.4f}, {-12.6f, 1.0f, -0.18f, 0.55f, 0.52f, 0.52f, 2.4f}, {-15.0f, 0.99f, -0.06f, 0.50f, 0.49f, 0.49f, 2.0f}};
		b.loft(duct, b.parts(9.0f), b.parts(38.0f), cowling(section, 13.9f, 0.99f, -0.06f, hexColor(0x7C7F82)), false, false);
		intake(b, mouth, {-9.0f, 0.99f, -0.34f, 0.38f, 0.38f, 0.38f, 2.0f}, rim);
		b.foil(wing, 0.0f, 0.12f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.12f, 1.0f, 0.11f, 0.77f, 6.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 1.0f, 1.90f, 0.13f, 0.74f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 1.90f, 3.0f, 0.0f, 1.0f, 5.0f, 18.0f, wingPaint);
		k.flap(wing, 0.12f, 1.0f, 0.77f, side, Drive::Flap, 0.0f, 0.08f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.90f, 0.74f, side, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(15.0f, 1.9f, 0.02f), {0.0f, 1.0f, -0.04f}, side, 0.40f, 0.15f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 5.0f, 18.0f, wingPaint); });
		b.loft({{-11.6f, 1.88f, 0.12f, 0.06f, 0.14f, 0.10f, 3.0f}, {-13.4f, 1.88f, 0.10f, 0.17f, 0.18f, 0.16f, 3.0f}, {-15.4f, 1.88f, 0.05f, 0.15f, 0.12f, 0.12f, 3.0f}, {-16.35f, 1.88f, 0.03f, 0.05f, 0.04f, 0.04f, 3.0f}}, b.parts(4.0f), b.parts(16.0f), section);
		b.foil(fin, 0.0f, 1.12f, 0.0f, 1.0f, 5.0f, 18.0f, finPaint);
		b.foil(fin, 1.12f, 1.78f, 0.0f, 0.72f, 6.0f, 18.0f, finPaint);
		b.foil(fin, 1.78f, 2.0f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
		k.flap(fin, 1.12f, 1.78f, 0.72f, side, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
		petals(k, side, st(14.9f, 0.99f, -0.06f), 0.49f, 0.37f, 1.30f, 16, hexColor(0x625C55), Burner::Feathers);
		pylon(b, 9.65f, 2.75f, 0.03f, 2.0f, 0.24f, under);
		buildStore(b, Store::R77, st(11.0f, 2.75f, -0.32f));
		pylon(b, 10.55f, 3.75f, 0.0f, 1.6f, 0.20f, under);
		buildStore(b, Store::R73, st(11.4f, 3.75f, -0.29f));
		pylon(b, 11.25f, 4.65f, -0.03f, 1.3f, 0.18f, under);
		buildStore(b, Store::R73, st(12.0f, 4.65f, -0.30f));
		trimmings(k, b, wing, 2.1f, side);
		if (!k.distant) {
			noseNumber(b, hull, "18", 3.30f, 4.55f, side, 0.36f, vermilion, hexColor(0xE8ECEA));
			badge(b, onFoil(wing, 1.35f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.36f, false, vermilion);
			badge(b, onFoil(fin, 1.42f, side > 0.0f ? 0.42f : 0.42f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.26f, false, hexColor(0x2B2F30));
			// Slats over the top of the wing root that feed the engines on the ground
			for (int i = 0; i < 5; ++i) b.box(st(7.45f + 0.16f * static_cast<float>(i), 1.02f, 0.475f - 0.004f * static_cast<float>(i)), {0.045f, 0.17f, 0.012f}, dull(hexColor(0x30383A)));
		}
		if (!k.distant) {
			hatches(b, hull, section, {{3.08f, 3.85f, 2.6f, 3.5f}, {3.08f, 3.8f, 4.2f, 4.8f}, {3.1f, 3.95f, 5.1f, 6.4f}, {4.15f, 4.95f, 4.9f, 6.2f}, {4.25f, 4.85f, 2.6f, 3.5f}, {5.05f, 5.8f, 4.9f, 6.2f}, {6.85f, 7.7f, 0.5f, 1.7f}, {7.95f, 9.0f, 0.4f, 1.7f}, {8.75f, 9.7f, 2.15f, 3.2f}, {9.3f, 10.4f, 0.4f, 1.7f}, {10.0f, 11.1f, 2.15f, 3.2f}, {10.8f, 11.9f, 0.4f, 1.7f}, {11.5f, 12.6f, 2.15f, 3.2f}, {12.3f, 13.4f, 0.4f, 1.7f}, {13.0f, 14.0f, 2.1f, 3.1f}, {13.8f, 14.8f, 0.4f, 1.6f}});
			hatches(b, duct, section, {{8.0f, 9.0f, -105.0f, -75.0f}, {10.4f, 11.6f, -115.0f, -65.0f}, {12.0f, 13.2f, -115.0f, -65.0f}, {11.6f, 12.8f, -55.0f, -18.0f}, {13.5f, 14.5f, -115.0f, -65.0f}, {13.2f, 14.3f, -55.0f, -15.0f}});
			hatches(b, wing, 1.0f, section, {{0.20f, 0.50f, 0.22f, 0.38f}, {0.55f, 0.90f, 0.46f, 0.64f}, {1.15f, 1.55f, 0.48f, 0.68f}});
			hatches(b, wing, -1.0f, section, {{0.20f, 0.42f, 0.44f, 0.64f}, {0.70f, 0.92f, 0.24f, 0.44f}, {1.62f, 1.86f, 0.28f, 0.58f}});
			hatches(b, fin, 1.0f, section, {{1.10f, 1.25f, 0.20f, 0.40f}, {1.55f, 1.72f, 0.20f, 0.50f}});
			spars(b, wing, 0.14f, 2.0f, {0.18f, 0.40f, 0.70f});
			spars(b, fin, 1.02f, 1.85f, {0.12f, 0.46f, 0.68f});
			hinges(b, wing, 0.14f, 0.98f, 0.77f, 4, dull(kDark, 0.6f));
			hinges(b, wing, 1.03f, 1.88f, 0.74f, 4, dull(kDark, 0.6f));
			hinges(b, fin, 1.14f, 1.76f, 0.72f, 3, dull(kDark, 0.6f));
			jacks(b, wing, {0.55f}, 0.78f, -1.0f, 0.85f, skinPaint(under, 0.52f), 0.050f, 0.060f);
			jacks(b, wing, {1.22f, 1.60f}, 0.75f, -1.0f, 0.65f, skinPaint(under, 0.52f), 0.040f, 0.050f);
			for (const float e : {1.0f, -1.0f}) cells(b, onWing(fin, 0.30f, 0.62f, 0.20f, 0.46f, e), 3, 10, true); // thirty flares in the foot of each fin
			vane(b, hull.spot(-3.98f, 4.1f), hull.normal(-3.98f, 4.1f));
			for (const float u : {3.75f, 5.0f}) probe(b, hull.spot(-3.02f, u), hull.normal(-3.02f, u), 0.12f);
			louvres(b, onLoft(duct, 9.3f, 9.85f, -1.95f, -1.20f), 9, section);
			if (side < 0.0f) {
				muzzle(b, hull.spot(-5.45f, 3.25f), hull.normal(-5.45f, 3.25f), 0.055f, 0.80f, 1);
				louvres(b, onSkin(hull, 5.75f, 6.30f, 2.75f, 3.45f), 10, section, 0.012f);
			}
			scoop(b, hull.spot(-8.1f, 2.0f), hull.normal(-8.1f, 2.0f), 0.38f, 0.18f, 0.07f, section(hull.spot(-8.1f, 2.0f), {0.0f, 0.0f, 1.0f}));
			b.ellipsoid(st(16.36f, 1.88f, 0.03f), {0.06f, 0.035f, 0.035f}, 12, plain(lamp_(hexColor(0xF4F2E8), 3.0f)));
		}
		gear(k, side, st(9.75f, 1.18f, -0.42f), st(10.0f, 1.55f, -1.53f), 0.42f, 0.28f, false, under);
	});
	gear(k, 1.0f, st(6.2f, 0.0f, -0.62f), st(6.45f, 0.0f, -1.67f), 0.28f, 0.14f, true, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{4.0f, 0.445f}, {4.3f, 0.75f}, {4.65f, 1.00f}, {5.0f, 1.11f}, {5.5f, 1.15f}, {6.1f, 1.08f}, {6.63f, 0.99f}};
	c.bows = {{4.70f, 4.745f}, {6.02f, 6.10f}};
	c.mirrorZ = 0.88f; c.topMirror = true;
	c.sillFrame = 0.38f;
	c.tint = hexColor(0x8C9C9A);
	c.frame = skinPaint(two, 0.5f);
	canopy(k, hull, c);
	Pit p;
	p.front = 4.12f; p.back = 6.0f; p.halfWidth = 0.40f; p.sill = 0.46f; p.floor = -0.38f;
	p.panelTop = 0.58f;
	p.seats = {{5.28f, 0.86f}};
	p.helmet = hexColor(0xE2E4E0);
	p.office = Office::MiG29; p.glass = 0.080f; p.posts = 0.0060f;
	p.wall = hexColor(0x47787C); p.board = hexColor(0x4E8086);
	pit(k, p);
	b.tube(st(0.0f, 0.0f, -0.20f), st(0.95f, 0.0f, -0.20f), 0.008f, 0.03f, 8, steelPaint(hexColor(0x8E9498)));
	if (!k.distant) {
		b.ellipsoid(st(3.86f, 0.17f, 0.43f), {0.12f, 0.12f, 0.13f}, 12, plain({hexColor(0x15191D), 0.3f, 0.06f}));
		for (const float y : {-0.20f, 0.20f}) b.tube(st(0.52f, y * 0.4f, -0.20f), st(0.60f, y, -0.20f), 0.004f, 0.004f, 4, dull(kDark));
	}
	if (!k.distant) {
		blade(b, 8.9f, 0.0f, 0.955f, 0.32f, 0.20f, hexColor(0x4A5554));
		blade(b, 7.6f, 0.0f, -0.71f, 0.26f, 0.18f, hexColor(0x4A5554));
		beacon(b, hull.spot(-10.6f, 0.0f), hexColor(0xFF3020));
		b.tube(st(15.59f, 0.0f, 0.105f), st(15.68f, 0.0f, 0.105f), 0.115f, 0.09f, 20, skinPaint(two, 0.52f), false, true); // cover of the brake parachute
		b.ring(st(15.62f, 0.0f, 0.105f), {1.0f, 0.0f, 0.0f}, 0.115f, 0.008f, 24, 6, steelPaint(hexColor(0x7C8386)));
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
	turned(b, c, {1.0f, 0.0f, 0.0f}, {{0.45f, r * 0.80f}, {-len * 0.4f, r * 0.88f}, {-len, r * 0.93f}}, n, [&](size_t) { return hot(hexColor(0x3A302B), 0.6f); });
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
		const std::vector<Section> duct = {mouth, {-5.6f, 1.02f, -0.09f, 0.47f, 0.52f, 0.54f, 2.4f, 0.04f}, {-7.2f, 1.02f, -0.11f, 0.53f, 0.57f, 0.60f, 2.5f}, {-9.0f, 1.0f, -0.11f, 0.52f, 0.54f, 0.58f, 2.4f}, {-10.4f, 0.98f, -0.10f, 0.46f, 0.47f, 0.48f, 2.1f}, {-11.3f, 0.97f, -0.10f, 0.385f, 0.385f, 0.385f, 2.0f}};
		b.loft(duct, b.parts(7.0f), b.parts(34.0f), section, false, false);
		intake(b, mouth, {-7.0f, 1.0f, -0.10f, 0.38f, 0.40f, 0.40f, 2.0f}, rim);
		jetPipe(k, b, st(11.28f, 0.97f, -0.10f), 0.335f, 0.50f, bare);
		// Wing: slats of the leading edge stay closed; flaps inside, ailerons outside
		b.foil(wing, 0.0f, 0.16f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.16f, 0.98f, 0.12f, 0.70f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 0.98f, 2.02f, 0.0f, 1.0f, 40.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 2.02f, 2.30f, 0.13f, 0.70f, 6.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 2.30f, 2.94f, 0.13f, 0.71f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 2.94f, 3.0f, 0.0f, 1.0f, 8.0f, 18.0f, wingPaint);
		k.flap(wing, 0.16f, 0.98f, 0.70f, side, Drive::Flap, 0.0f, 0.05f, 0.0f, wingPaint);
		k.flap(wing, 2.02f, 2.30f, 0.70f, side, Drive::Flap, 0.0f, 0.05f, 0.0f, wingPaint);
		k.flap(wing, 2.30f, 2.94f, 0.71f, side, Drive::Flap, 0.0f, 0.38f, 0.0f, wingPaint);
		// Pods at the tips: a lamp in the nose, halves of the air brake behind
		b.loft({{-7.35f, 6.98f, 0.17f, 0.02f, 0.02f, 0.02f, 2.0f}, {-7.55f, 6.98f, 0.17f, 0.11f, 0.11f, 0.12f, 2.0f}, {-8.1f, 6.98f, 0.17f, 0.18f, 0.18f, 0.20f, 2.6f}, {-9.4f, 6.98f, 0.17f, 0.20f, 0.18f, 0.20f, 3.0f}, {-10.0f, 6.98f, 0.17f, 0.17f, 0.10f, 0.11f, 3.0f}, {-10.2f, 6.98f, 0.17f, 0.13f, 0.03f, 0.03f, 3.0f}}, b.parts(6.0f), b.parts(26.0f), camo);
		// Tailplane, fixed in flight, with elevators
		b.foil(tail, 0.0f, 0.10f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		b.foil(tail, 0.10f, 0.95f, 0.0f, 0.66f, 9.0f, 18.0f, wingPaint);
		b.foil(tail, 0.95f, 1.0f, 0.0f, 1.0f, 8.0f, 18.0f, wingPaint);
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
		if (!k.distant) {
			hatches(b, hull, camo, {{1.70f, 2.28f, 1.0f, 2.2f}, {1.05f, 1.55f, 2.6f, 3.8f}, {2.48f, 3.25f, 2.4f, 3.35f}, {2.35f, 2.95f, 4.3f, 5.0f}, {3.05f, 3.75f, 5.0f, 6.0f}, {3.95f, 4.75f, 2.3f, 3.3f}, {4.35f, 5.15f, 0.5f, 1.6f}, {5.4f, 6.4f, 0.5f, 1.6f}, {6.7f, 7.7f, 0.5f, 1.6f}, {7.95f, 8.9f, 0.5f, 1.6f}, {5.2f, 6.3f, 6.6f, 7.7f}, {8.6f, 9.8f, 6.4f, 7.7f}, {10.3f, 11.4f, 4.9f, 6.2f}, {11.75f, 12.55f, 2.4f, 3.5f}, {11.8f, 12.6f, 4.6f, 5.9f}, {12.85f, 13.75f, 2.6f, 4.6f}, {12.9f, 13.8f, 5.2f, 6.6f}, {14.55f, 14.98f, 2.6f, 5.2f}});
			hatches(b, duct, camo, {{5.5f, 6.4f, -48.0f, -8.0f}, {6.6f, 7.6f, -48.0f, -8.0f}, {6.0f, 7.1f, -112.0f, -70.0f}, {8.6f, 9.5f, -60.0f, -15.0f}, {9.0f, 10.0f, -115.0f, -72.0f}, {9.7f, 10.5f, -45.0f, 5.0f}, {9.0f, 9.9f, 20.0f, 60.0f}});
			hatches(b, wing, 1.0f, camo, {{0.24f, 0.48f, 0.20f, 0.42f}, {0.55f, 0.85f, 0.44f, 0.64f}, {2.08f, 2.26f, 0.44f, 0.64f}, {2.52f, 2.72f, 0.24f, 0.56f}});
			hatches(b, wing, -1.0f, camo, {{0.36f, 0.52f, 0.20f, 0.60f}, {0.62f, 0.76f, 0.20f, 0.60f}, {2.12f, 2.20f, 0.20f, 0.60f}, {2.66f, 2.84f, 0.24f, 0.58f}});
			hatches(b, fin, 1.0f, camo, {{1.02f, 1.14f, 0.18f, 0.44f}, {1.45f, 1.62f, 0.20f, 0.46f}, {0.45f, 0.80f, 0.40f, 0.62f}});
			spars(b, wing, 0.17f, 0.97f, {0.16f, 0.42f, 0.66f}, 0.11f, 0.0065f);
			spars(b, wing, 2.03f, 2.93f, {0.17f, 0.42f, 0.67f}, 0.11f, 0.0065f);
			spars(b, fin, 1.02f, 1.95f, {0.10f, 0.40f, 0.67f}, 0.11f, 0.0065f);
			spars(b, tail, 0.12f, 0.93f, {0.12f, 0.40f, 0.62f}, 0.11f, 0.0065f);
			hinges(b, wing, 0.18f, 0.96f, 0.70f, 4, dull(kDark, 0.6f));
			hinges(b, wing, 2.32f, 2.92f, 0.71f, 4, dull(kDark, 0.6f));
			hinges(b, tail, 0.12f, 0.93f, 0.66f, 4, dull(kDark, 0.6f));
			hinges(b, fin, 1.10f, 1.76f, 0.70f, 5, dull(kDark, 0.6f));
			jacks(b, wing, {0.33f, 0.80f, 2.08f, 2.27f}, 0.72f, -1.0f, 0.80f, skinPaint(under, 0.62f), 0.050f, 0.065f);
			jacks(b, wing, {2.62f}, 0.73f, -1.0f, 0.55f, skinPaint(under, 0.62f), 0.040f, 0.050f);
			rivets(b, onLoft(duct, 5.35f, 10.6f, -1.0f, 1.2f), 0.0f, 0.02f, 1.0f, 0.02f, 0.07f, steelPaint(hexColor(0x767D80), 0.45f), 0.0065f);
			rivets(b, onLoft(duct, 5.35f, 10.6f, -1.0f, 1.2f), 0.0f, 0.98f, 1.0f, 0.98f, 0.07f, steelPaint(hexColor(0x767D80), 0.45f), 0.0065f);
			louvres(b, onLoft(duct, 10.05f, 10.40f, 0.95f, 1.75f), 7, camo);
			vane(b, hull.spot(-1.95f, 4.0f), hull.normal(-1.95f, 4.0f));
			probe(b, hull.spot(-2.20f, 3.4f), hull.normal(-2.20f, 3.4f), 0.11f);
			// A step that folds out of the side, and the grips above it
			for (const float u : {2.75f, 3.45f}) {
				const Vec3 grip = hull.spot(-3.52f, u), out = hull.normal(-3.52f, u);
				b.tube(grip + Vec3(0.08f, 0.0f, 0.0f) + out * 0.02f, grip - Vec3(0.08f, 0.0f, 0.0f) + out * 0.02f, 0.007f, 0.007f, 8, steelPaint(hexColor(0x8E9498)));
				for (const float e : {-0.08f, 0.08f}) b.tube(grip + Vec3(e, 0.0f, 0.0f), grip + Vec3(e, 0.0f, 0.0f) + out * 0.02f, 0.007f, 0.007f, 8, steelPaint(hexColor(0x8E9498)));
			}
			// Landing light in the pod, and louvres where its brake is moved
			b.tube(st(8.02f, 6.98f, -0.02f), st(8.02f, 6.98f, -0.055f), 0.07f, 0.075f, 18, steelPaint(hexColor(0x9CA2A5)), false, false);
			b.tube(st(8.02f, 6.98f, -0.02f), st(8.02f, 6.98f, -0.045f), 0.066f, 0.066f, 18, lamp_(hexColor(0xFFF4DC), 1.2f), false, true);
		}
		gear(k, side, st(7.95f, 1.16f, -0.50f), st(8.05f, 1.25f, -1.48f), 0.42f, 0.30f, false, under);
	});
	gear(k, 1.0f, st(4.40f, 0.0f, -0.72f), st(4.48f, 0.0f, -1.57f), 0.33f, 0.20f, false, under);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 1.0f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	b.foil(fin, 1.0f, 1.08f, 0.0f, 1.0f, 10.0f, 18.0f, finPaint);
	b.foil(fin, 1.08f, 1.78f, 0.0f, 0.70f, 9.0f, 18.0f, finPaint);
	b.foil(fin, 1.78f, 3.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	k.flap(fin, 1.08f, 1.46f, 0.70f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
	k.flap(fin, 1.46f, 1.78f, 0.70f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
	Canopy c;
	c.crown = {{2.36f, 0.225f}, {2.58f, 0.52f}, {2.84f, 0.84f}, {3.15f, 1.00f}, {3.52f, 1.05f}, {3.90f, 1.01f}, {4.19f, 0.91f}};
	c.bows = {{2.90f, 2.945f}, {3.76f, 4.185f}};
	c.mirrorZ = 0.76f; c.mirrorSize = 0.55f;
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
	p.office = Office::Su25; p.glass = 0.066f; p.posts = 0.0075f;
	p.board = hexColor(0x4A7472);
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
	const Color one = hexColor(0x9DB9CB), two = hexColor(0x6A90AE), under = hexColor(0xA9C0CE), rim = hexColor(0x8FA3AF);
	const Color radome = hexColor(0x8C959B), aerial = hexColor(0x676D70), titan = hexColor(0x3C5680);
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
	hull.cuts = {-2.6f, -4.32f, -7.68f, -16.3f, -21.2f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 4.31f && s < 7.69f && q.u < 2.0f) return hole();
		if (s < 2.6f) return dull(radome, 0.42f); // one smooth shell for the radar to look through
		if (s > 21.2f) return dull(hexColor(0xD2D5D3), 0.5f);
		if (s > 16.3f && s < 18.4f && q.u > 2.2f && q.u < 3.6f) return hot(titan * (0.75f + 0.5f * latticeHash(static_cast<int>(s * 2.6f), static_cast<int>(q.u * 5.0f), 93)), 0.42f); // bare titanium around the engines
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
	fin.cuts = {0.82f, 0.88f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.88f || (q.u < 0.13f && q.v > 0.06f && q.v < 0.52f) ? aerial : (q.v > 0.82f ? vermilion : tone(q.p, {0.0f, 1.0f, 0.0f}))); };
	const PaintFn cowl = cowling(section, 16.2f, 1.32f, -0.12f, titan);

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.20f, 4.8f, hullPaint);
		const Section mouth{-8.15f, 1.36f, -0.62f, 0.50f, 0.58f, 0.58f, 8.0f, 0.60f};
		const std::vector<Section> duct = {mouth, {-9.6f, 1.36f, -0.58f, 0.53f, 0.58f, 0.60f, 7.0f, 0.15f}, {-12.4f, 1.34f, -0.44f, 0.60f, 0.58f, 0.62f, 3.4f}, {-15.4f, 1.32f, -0.26f, 0.66f, 0.62f, 0.62f, 2.4f}, {-18.2f, 1.32f, -0.12f, 0.62f, 0.61f, 0.61f, 2.0f}};
		b.loft(duct, b.parts(9.0f), b.parts(40.0f), cowl, false, false);
		intake(b, mouth, {-11.0f, 1.36f, -0.40f, 0.46f, 0.46f, 0.46f, 2.0f}, rim);
		b.foil(wing, 0.0f, 0.08f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.08f, 1.0f, 0.11f, 0.78f, 8.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 1.0f, 1.55f, 0.14f, 0.74f, 6.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 1.55f, 2.0f, 0.15f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.08f, 1.0f, 0.78f, side, Drive::Flap, 0.0f, 0.22f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.55f, 0.74f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(18.6f, 2.4f, -0.02f), {0.0f, 1.0f, 0.0f}, side, 0.40f, 0.16f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint); });
		b.loft({{-13.8f, 2.34f, 0.08f, 0.06f, 0.10f, 0.10f, 3.0f}, {-15.6f, 2.34f, 0.04f, 0.20f, 0.20f, 0.22f, 3.0f}, {-18.4f, 2.34f, -0.01f, 0.18f, 0.16f, 0.16f, 3.0f}, {-19.7f, 2.34f, -0.02f, 0.05f, 0.05f, 0.05f, 3.0f}}, b.parts(4.0f), b.parts(16.0f), section);
		b.foil(fin, 0.0f, 0.22f, 0.0f, 1.0f, 6.0f, 18.0f, finPaint);
		b.foil(fin, 0.22f, 0.82f, 0.0f, 0.70f, 9.0f, 18.0f, finPaint);
		b.foil(fin, 0.82f, 2.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
		k.flap(fin, 0.22f, 0.82f, 0.70f, side, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
		// Fins under the booms
		Foil keel;
		keel.up = {0.0f, 1.0f, 0.0f};
		keel.st = {ws(15.6f, 2.36f, -0.10f, 2.1f, 0.03f), ws(16.5f, 2.36f, -0.95f, 1.0f, 0.03f)};
		b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 12.0f, all(skinPaint(under)));
		petals(k, side, st(18.1f, 1.32f, -0.12f), 0.61f, 0.47f, 1.85f, 30, hexColor(0x9A8C7A), Burner::Plates, 0.75f, 0.26f);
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
			noseNumber(b, hull, "24", 3.90f, 4.55f, side, 0.44f, vermilion, hexColor(0xE8ECEA));
			numerals(b, "24", onFoil(fin, 0.74f, side > 0.0f ? 0.62f : 0.40f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.20f, vermilion, hexColor(0xE8ECEA));
			// Windows in the hot shells around the engines, each in its own bright frame
			const PaintFn frame = [](const Vec3&, const Vec3&) { return steelPaint(hexColor(0xB9AE9C), 0.35f); };
			hatches(b, duct, frame, {{17.15f, 17.40f, 40.0f, 58.0f}, {17.15f, 17.40f, 70.0f, 88.0f}, {17.55f, 17.85f, 52.0f, 76.0f}, {17.2f, 17.5f, 8.0f, 24.0f}, {17.6f, 17.9f, 20.0f, 36.0f}, {17.3f, 17.6f, -48.0f, -30.0f}});
			badge(b, onFoil(fin, 0.55f, 0.36f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.34f, false, hexColor(0xC9D0D2));
		}
		if (!k.distant) {
			hatches(b, hull, section, {{2.75f, 3.7f, 2.6f, 3.5f}, {2.75f, 3.6f, 4.0f, 4.8f}, {2.8f, 4.0f, 5.1f, 6.4f}, {3.95f, 4.25f, 2.7f, 3.6f}, {4.4f, 5.6f, 2.55f, 3.35f}, {4.35f, 5.5f, 4.9f, 6.2f}, {5.8f, 6.9f, 4.9f, 6.2f}, {5.85f, 6.7f, 2.55f, 3.4f}, {7.95f, 8.9f, 0.5f, 1.7f}, {9.7f, 10.9f, 0.4f, 1.7f}, {10.2f, 11.4f, 2.15f, 3.2f}, {11.2f, 12.4f, 0.4f, 1.7f}, {11.8f, 13.0f, 2.15f, 3.2f}, {12.8f, 14.0f, 0.4f, 1.7f}, {13.4f, 14.6f, 2.15f, 3.0f}, {14.4f, 15.6f, 0.4f, 1.7f}, {15.0f, 16.2f, 2.0f, 2.9f}, {16.0f, 16.9f, 0.4f, 1.5f}, {17.3f, 18.2f, 0.5f, 1.7f}, {19.75f, 20.5f, 1.0f, 3.0f}});
			hatches(b, duct, section, {{9.9f, 10.9f, -38.0f, 8.0f}, {12.1f, 13.5f, -60.0f, -18.0f}, {13.6f, 15.0f, -115.0f, -65.0f}, {14.0f, 15.2f, -55.0f, -15.0f}, {15.4f, 16.7f, -115.0f, -65.0f}, {15.6f, 16.9f, -55.0f, -12.0f}, {17.0f, 17.8f, -110.0f, -60.0f}});
			hatches(b, wing, 1.0f, section, {{0.14f, 0.36f, 0.20f, 0.33f}, {0.42f, 0.66f, 0.44f, 0.58f}, {0.72f, 0.94f, 0.22f, 0.38f}, {1.12f, 1.4f, 0.48f, 0.68f}, {1.62f, 1.88f, 0.30f, 0.58f}});
			hatches(b, wing, -1.0f, section, {{0.14f, 0.36f, 0.46f, 0.62f}, {0.60f, 0.72f, 0.24f, 0.44f}, {1.05f, 1.2f, 0.24f, 0.50f}, {1.62f, 1.88f, 0.34f, 0.60f}});
			hatches(b, fin, 1.0f, section, {{0.02f, 0.15f, 0.20f, 0.40f}, {0.25f, 0.38f, 0.14f, 0.32f}, {0.66f, 0.78f, 0.24f, 0.56f}});
			spars(b, wing, 0.05f, 1.95f, {0.18f, 0.42f, 0.72f});
			spars(b, fin, 0.02f, 0.86f, {0.10f, 0.42f, 0.67f});
			spars(b, tail, 0.12f, 0.95f, {0.16f, 0.46f, 0.76f});
			hinges(b, wing, 0.1f, 0.98f, 0.78f, 5, dull(kDark, 0.6f));
			hinges(b, wing, 1.02f, 1.53f, 0.74f, 3, dull(kDark, 0.6f));
			hinges(b, fin, 0.24f, 0.80f, 0.70f, 4, dull(kDark, 0.6f));
			jacks(b, wing, {0.35f, 0.80f}, 0.79f, -1.0f, 0.95f, skinPaint(under), 0.055f, 0.065f);
			jacks(b, wing, {1.14f, 1.42f}, 0.75f, -1.0f, 0.70f, skinPaint(under), 0.045f, 0.055f);
			louvres(b, onLoft(duct, 9.75f, 10.55f, -1.98f, -1.17f), 14, section); // extra air for the engines on the ground
			louvres(b, onSkin(hull, 9.05f, 9.55f, 2.35f, 3.1f), 9, section);
			cells(b, onSkin(hull, 18.75f, 19.55f, 0.6f, 2.6f), 3, 10, true);
			vane(b, hull.spot(-3.85f, 4.05f), hull.normal(-3.85f, 4.05f));
			for (const float u : {3.75f, 4.95f}) probe(b, hull.spot(-2.70f, u), hull.normal(-2.70f, u), 0.14f);
			if (side > 0.0f) {
				muzzle(b, hull.spot(-7.35f, 3.15f), hull.normal(-7.35f, 3.15f), 0.055f, 0.85f, 1);
				louvres(b, onSkin(hull, 7.75f, 8.25f, 2.7f, 3.4f), 9, section, 0.012f);
			}
			for (const float u : {2.35f, 5.7f}) b.ellipsoid(hull.spot(-4.12f, u), {0.05f, 0.05f, 0.05f}, 14, plain({hexColor(0x15191D), 0.3f, 0.06f}));
			for (const float s : {13.98f, 17.32f}) b.ellipsoid(st(s, 7.50f, 0.10f), {0.05f, 0.055f, 0.055f}, 14, plain(dull(hexColor(0xD2D5D3), 0.4f)));
		}
		gear(k, side, st(12.6f, 2.0f, -0.10f), st(12.8f, 2.18f, -1.74f), 0.51f, 0.32f, false, under);
	});
	gear(k, 1.0f, st(6.8f, 0.0f, -0.75f), st(7.1f, 0.0f, -1.93f), 0.32f, 0.17f, true, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{4.31f, 0.505f}, {4.65f, 0.86f}, {5.05f, 1.17f}, {5.50f, 1.33f}, {6.1f, 1.39f}, {6.9f, 1.29f}, {7.69f, 1.135f}};
	c.bows = {{5.215f, 5.295f}, {6.85f, 6.94f}};
	c.sillFrame = 0.34f;
	c.tint = hexColor(0x9A9468);
	c.frame = skinPaint(one);
	canopy(k, hull, c);
	Pit p;
	p.front = 4.45f; p.back = 6.8f; p.halfWidth = 0.44f; p.sill = 0.56f; p.floor = -0.36f;
	p.panelTop = 0.70f;
	p.seats = {{5.90f, 1.08f}};
	p.helmet = hexColor(0xE2E4E0);
	p.office = Office::Su35; p.glass = 0.122f; p.posts = 0.0050f;
	p.wall = hexColor(0x587A9C); p.board = hexColor(0x4C6B8A);
	pit(k, p);
	if (!k.distant) {
		b.ellipsoid(st(4.12f, 0.20f, 0.48f), {0.14f, 0.13f, 0.15f}, 12, plain({hexColor(0x15191D), 0.3f, 0.06f}));
		blade(b, 9.4f, 0.0f, 1.13f, 0.34f, 0.22f, kDark);
	}
	if (!k.distant) {
		hatch(b, onSpine(hull, 18.95f, 19.6f, 0.45f), section);
		blade(b, 12.1f, 0.0f, 0.955f, 0.30f, 0.16f, kDark);
		blade(b, 8.6f, 0.0f, -0.92f, 0.30f, 0.20f, kDark);
		beacon(b, st(8.4f, 0.0f, 1.16f), hexColor(0xFF3020));
		beacon(b, st(10.2f, 0.0f, -0.62f), hexColor(0xFF3020));
		for (const float s : {21.18f, 20.62f}) b.ring(st(s, 0.0f, 0.14f), {1.0f, 0.0f, 0.0f}, s > 21.0f ? 0.165f : 0.215f, 0.007f, 28, 6, steelPaint(hexColor(0x7C8386)));
	}
	nozzles(k, 19.6f, 1.32f, -0.12f, 0.44f);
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
		if (s < 3.1f) return dull(hexColor(0x3C4346), 0.42f);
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
		const std::vector<Section> duct = {mouth, {-9.3f, 1.34f, -0.10f, 0.46f, 0.76f, 0.76f, 9.0f, 0.2f}, {-12.5f, 1.30f, -0.12f, 0.54f, 0.78f, 0.76f, 6.0f}, {-16.5f, 1.02f, -0.08f, 0.72f, 0.80f, 0.74f, 3.2f}, {-20.4f, 0.78f, -0.02f, 0.725f, 0.70f, 0.70f, 2.1f}};
		b.loft(duct, b.parts(9.0f), b.parts(42.0f), cowling(section, 18.4f, 0.78f, -0.02f, hexColor(0x8E8A84)), false, false);
		intake(b, mouth, {-11.4f, 1.10f, -0.05f, 0.42f, 0.56f, 0.56f, 2.4f}, grey);
		b.foil(wing, 0.0f, 1.0f, 0.0f, 1.0f, 5.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 1.0f, 2.0f, 0.1f, 0.79f, 6.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 2.0f, 2.85f, 0.13f, 0.75f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 2.85f, 3.0f, 0.0f, 1.0f, 9.0f, 18.0f, wingPaint);
		k.flap(wing, 1.0f, 2.0f, 0.79f, side, Drive::Flap, 0.0f, 0.12f, 0.0f, wingPaint);
		k.flap(wing, 2.0f, 2.85f, 0.75f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		// Fence on the wing
		b.quad(wing.spot(2.0f, 0.02f, 1.0f), wing.spot(2.0f, 0.55f, 1.0f), wing.spot(2.0f, 0.55f, 1.0f) + Vec3(0.0f, 0.0f, 0.13f), wing.spot(2.0f, 0.02f, 1.0f) + Vec3(-0.2f, 0.0f, 0.13f), {0.0f, 1.0f, 0.0f}, skinPaint(grey));
		b.quad(wing.spot(2.0f, 0.02f, 1.0f), wing.spot(2.0f, 0.55f, 1.0f), wing.spot(2.0f, 0.55f, 1.0f) + Vec3(0.0f, 0.0f, 0.13f), wing.spot(2.0f, 0.02f, 1.0f) + Vec3(-0.2f, 0.0f, 0.13f), {0.0f, -1.0f, 0.0f}, skinPaint(grey));
		k.moving(Drive::Elevator, st(19.4f, 1.45f, -0.18f), {0.0f, 1.0f, 0.0f}, side, 0.36f, 0.14f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 1.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint); });
		b.foil(fin, 0.0f, 0.12f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
		b.foil(fin, 0.12f, 0.62f, 0.0f, 0.78f, 9.0f, 18.0f, finPaint);
		b.foil(fin, 0.62f, 2.0f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
		k.flap(fin, 0.12f, 0.62f, 0.78f, side, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
		Foil keel;
		keel.up = normalize(Vec3(0.0f, 0.97f, 0.24f));
		keel.st = {ws(16.3f, 1.12f, -0.50f, 3.6f, 0.03f), ws(17.9f, 1.36f, -1.42f, 1.7f, 0.03f)};
		b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 5.0f, 12.0f, all(skinPaint(under)));
		petals(k, side, st(20.35f, 0.78f, -0.02f), 0.70f, 0.60f, 1.95f, 18, hexColor(0x6E675F), Burner::Feathers, 0.6f);
		// Long-range missiles half sunk into the belly
		buildStore(b, Store::R33, st(10.9f, 0.48f, -0.98f));
		buildStore(b, Store::R33, st(15.4f, 0.48f, -0.96f));
		pylon(b, 12.7f, 3.9f, 0.38f, 2.4f, 0.30f, under);
		buildStore(b, Store::R73, st(14.0f, 3.9f, -0.02f));
		trimmings(k, b, wing, 2.88f, side);
		if (!k.distant) {
			noseNumber(b, hull, "52", 3.60f, 4.55f, side, 0.44f, vermilion, hexColor(0xE8ECEA));
			badge(b, onFoil(wing, 2.35f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.50f, false, vermilion);
			badge(b, onFoil(fin, 0.42f, 0.42f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.36f, false, hexColor(0x34393B));
		}
		if (!k.distant) {
			hatches(b, hull, section, {{3.25f, 4.15f, 2.6f, 3.5f}, {3.25f, 4.1f, 3.9f, 4.8f}, {3.3f, 4.5f, 5.1f, 6.4f}, {4.5f, 5.4f, 2.7f, 3.6f}, {4.8f, 6.0f, 5.0f, 6.3f}, {5.7f, 6.7f, 2.7f, 3.6f}, {6.3f, 7.4f, 5.0f, 6.3f}, {6.95f, 7.6f, 2.7f, 3.5f}, {8.75f, 9.9f, 0.5f, 1.7f}, {10.1f, 11.4f, 0.4f, 1.7f}, {11.7f, 13.0f, 0.4f, 1.7f}, {13.3f, 14.7f, 0.4f, 1.7f}, {15.0f, 16.3f, 0.4f, 1.7f}, {16.6f, 17.9f, 0.4f, 1.7f}, {18.1f, 18.9f, 0.6f, 1.8f}, {12.9f, 14.2f, 6.7f, 7.8f}, {17.4f, 18.4f, 6.4f, 7.7f}});
			hatches(b, duct, section, {{8.7f, 9.9f, -12.0f, 12.0f}, {9.6f, 10.8f, -110.0f, -70.0f}, {10.3f, 11.6f, -14.0f, 10.0f}, {14.6f, 15.8f, -45.0f, -8.0f}, {15.2f, 16.6f, -100.0f, -62.0f}, {16.2f, 17.6f, -45.0f, -5.0f}, {17.8f, 18.8f, -50.0f, -5.0f}});
			hatches(b, wing, 1.0f, section, {{0.30f, 0.85f, 0.18f, 0.32f}, {1.12f, 1.40f, 0.22f, 0.36f}, {1.55f, 1.88f, 0.44f, 0.60f}, {2.45f, 2.72f, 0.54f, 0.72f}});
			hatches(b, wing, -1.0f, section, {{1.15f, 1.45f, 0.46f, 0.64f}, {1.98f, 2.3f, 0.24f, 0.44f}, {2.4f, 2.75f, 0.46f, 0.70f}});
			hatches(b, fin, 1.0f, section, {{0.02f, 0.10f, 0.30f, 0.50f}, {0.15f, 0.28f, 0.16f, 0.32f}, {0.30f, 0.38f, 0.52f, 0.72f}, {0.66f, 0.78f, 0.24f, 0.54f}});
			spars(b, wing, 1.05f, 2.98f, {0.15f, 0.40f, 0.70f}, 0.16f, 0.0065f);
			spars(b, fin, 0.02f, 0.84f, {0.12f, 0.40f, 0.72f}, 0.16f, 0.0065f);
			spars(b, tail, 0.10f, 0.95f, {0.16f, 0.46f, 0.76f}, 0.16f, 0.0065f);
			hinges(b, wing, 1.03f, 1.98f, 0.79f, 5, dull(kDark, 0.6f));
			hinges(b, wing, 2.03f, 2.83f, 0.75f, 4, dull(kDark, 0.6f));
			hinges(b, fin, 0.14f, 0.60f, 0.78f, 4, dull(kDark, 0.6f));
			jacks(b, wing, {1.25f, 1.65f}, 0.80f, -1.0f, 1.10f, skinPaint(under), 0.060f, 0.075f);
			jacks(b, wing, {2.2f, 2.65f}, 0.76f, -1.0f, 0.80f, skinPaint(under), 0.050f, 0.060f);
			louvres(b, onLoft(duct, 11.9f, 12.5f, -0.14f, 0.12f), 9, section);
			for (const float s : {9.4f, 9.75f, 10.1f}) scoop(b, hull.spot(-s, 2.45f), hull.normal(-s, 2.45f), 0.22f, 0.15f, 0.05f, skinPaint(grey));
			cells(b, onSkin(hull, 18.2f, 18.85f, 6.4f, 7.6f), 5, 6, true);
			vane(b, hull.spot(-4.62f, 4.2f), hull.normal(-4.62f, 4.2f));
			for (const float u : {3.7f, 4.95f}) probe(b, hull.spot(-3.18f, u), hull.normal(-3.18f, u), 0.15f);
			if (side > 0.0f) {
				const Area flank = onLoft(duct, 11.6f, 11.8f, -0.22f, -0.12f);
				muzzle(b, flank.at(0.5f, 0.5f), flank.normal(0.5f, 0.5f), 0.075f, 0.65f, 6);
			}
			b.boxTapered(hull.spot(-12.4f, 0.0f) + Vec3(0.0f, 0.0f, 0.02f), {3.2f, 0.10f, 0.045f}, 0.98f, 0.7f, skinPaint(grey), skinPaint(grey)); // the duct for cables along the back
		}
		gear(k, side, {{st(13.0f, 1.45f, -0.60f), st(12.85f, 1.72f, -1.82f)}, {st(13.6f, 1.45f, -0.60f), st(13.9f, 1.95f, -1.82f)}}, 0.48f, 0.28f, false, under);
	});
	gear(k, 1.0f, st(6.9f, 0.0f, -0.78f), st(7.1f, 0.0f, -1.97f), 0.33f, 0.19f, true, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{4.3f, 0.505f}, {4.7f, 0.85f}, {5.1f, 1.07f}, {5.6f, 1.15f}, {6.4f, 1.13f}, {7.3f, 1.09f}, {8.0f, 1.03f}, {8.59f, 0.97f}};
	c.bows = {{5.10f, 5.145f}, {6.42f, 6.72f}, {7.75f, 8.58f}};
	c.mirrorZ = 0.90f;
	c.sillFrame = 0.72f;
	c.tint = hexColor(0x84928E);
	c.frame = skinPaint(grey);
	canopy(k, hull, c);
	Pit p;
	p.front = 4.45f; p.back = 7.8f; p.halfWidth = 0.44f; p.sill = 0.55f; p.floor = -0.42f;
	p.panelTop = 0.66f;
	p.seats = {{5.72f, 0.88f}, {7.32f, 0.86f}};
	p.helmet = hexColor(0xE2E4E0);
	p.office = Office::MiG31; p.glass = 0.084f; p.posts = 0.0060f;
	p.wall = hexColor(0x47787C); p.board = hexColor(0x4E8086);
	pit(k, p);
	b.tube(st(-0.0f, 0.0f, -0.24f), st(0.2f, 0.0f, -0.24f), 0.01f, 0.03f, 6, steelPaint(hexColor(0x8E9498)));
	if (!k.distant) {
		b.ellipsoid(st(4.05f, 0.0f, -0.80f), {0.55f, 0.15f, 0.12f}, 20, plain(skinPaint(grey))); // the infrared sensor folds into this fairing
		blade(b, 10.6f, 0.0f, 1.06f, 0.42f, 0.24f, hexColor(0x596064));
		blade(b, 7.6f, 0.0f, -1.10f, 0.36f, 0.26f, hexColor(0x596064));
		beacon(b, st(14.9f, 0.0f, 1.07f), hexColor(0xFF3020));
		beacon(b, st(9.2f, 0.0f, -0.90f), hexColor(0xFF3020));
		b.tube(st(20.35f, 0.0f, 0.05f), st(20.55f, 0.0f, 0.05f), 0.22f, 0.17f, 24, skinPaint(grey), false, true); // cover of the brake parachute
	}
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
		if (s < 1.9f) return dull(hexColor(0x6A7072), 0.45f); // radar nose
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
			// Each blade is a twisted aerofoil: thick at the round root, thin and square at the tip.
			auto skinOf = [&](float r, float k_, float e) { // k_ from the leading to the trailing edge
				const float w = 0.27f * smoothstep(0.35f, 1.2f, r) * (1.0f - 0.35f * smoothstep(2.0f, 2.8f, r)) + 0.09f, twist = lerpf(1.05f, 0.42f, r / 2.8f) * handed;
				const Vec3 along = t * std::cos(twist) + Vec3(std::sin(twist), 0.0f, 0.0f), out = normalize(cross(along, d));
				const float thick = lerpf(0.085f, 0.014f, smoothstep(0.42f, 1.5f, r));
				return hub + d * r + along * (w * (k_ * 2.0f - 1.0f)) + out * (e * thick * std::sqrt(std::max(0.0f, k_ * (1.0f - k_))) * 2.0f * (1.25f - 0.5f * k_));
			};
			const bool rough = b.fineness < 0.9f;
			const int n = rough ? 1 : 12, chord = rough ? 1 : 6;
			for (int s = 0; s < n; ++s) {
				const float r0 = lerpf(0.42f, 2.8f, static_cast<float>(s) / static_cast<float>(n)), r1 = lerpf(0.42f, 2.8f, static_cast<float>(s + 1) / static_cast<float>(n));
				const Vec3 flat = normalize(cross(skinOf(r0, 1.0f, 0.0f) - skinOf(r0, 0.0f, 0.0f), d));
				for (const float e : {-1.0f, 1.0f})
					for (int q = 0; q < chord; ++q) {
						const float k0 = static_cast<float>(q) / static_cast<float>(chord), k1 = static_cast<float>(q + 1) / static_cast<float>(chord);
						const Vec3 p[4] = {skinOf(r0, k0, e), skinOf(r0, k1, e), skinOf(r1, k1, e), skinOf(r1, k0, e)};
						b.quad(p[0], p[1], p[2], p[3], flat * e, s >= n - 1 && n > 1 ? tip : (s == 2 || q > 0 || rough ? blackBlade : steelPaint(hexColor(0x5C6062), 0.4f)));
					}
			}
			if (!rough) b.tube(hub + d * 0.40f, hub + d * 0.62f, 0.135f, 0.11f, 18, steelPaint(bare, 0.35f), false, true); // the cuff that turns the blade
		}
		b.tube(hub + Vec3(0.24f, 0.0f, 0.0f), hub - Vec3(0.24f, 0.0f, 0.0f), 0.50f, 0.55f, std::max(10, b.parts(24.0f)), steelPaint(bare, 0.3f), false, false);
	};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.49f, 4.8f, hullPaint);
		b.foil(wing, 0.0f, 0.10f, 0.0f, 1.0f, 3.0f, 20.0f, wingPaint);
		b.foil(wing, 0.10f, 1.0f, 0.0f, 1.0f, 11.0f, 20.0f, wingPaint);
		b.foil(wing, 1.0f, 1.90f, 0.0f, 0.76f, 11.0f, 20.0f, wingPaint);
		b.foil(wing, 1.90f, 3.0f, 0.0f, 1.0f, 5.0f, 20.0f, wingPaint);
		k.flap(wing, 1.0f, 1.90f, 0.76f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		b.foil(tail, 0.0f, 1.0f, 0.0f, 0.70f, 9.0f, 20.0f, wingPaint);
		b.foil(tail, 1.0f, 2.0f, 0.0f, 1.0f, 5.0f, 20.0f, wingPaint);
		k.flap(tail, 0.06f, 1.0f, 0.70f, side, Drive::Elevator, 0.36f, 0.0f, 0.0f, wingPaint);
		// Fences over the wing
		for (const float v : {0.55f, 1.15f, 1.6f})
			for (const float e : {-1.0f, 1.0f}) b.quad(wing.spot(v, 0.04f, 1.0f), wing.spot(v, 0.80f, 1.0f), wing.spot(v, 0.80f, 1.0f) + Vec3(0.0f, 0.0f, 0.26f), wing.spot(v, 0.08f, 1.0f) + Vec3(0.0f, 0.0f, 0.28f), {0.0f, e, 0.0f}, skinPaint(grey));
		for (int i = 0; i < 2; ++i) {
			const float y = i == 0 ? 6.3f : 12.9f, s = i == 0 ? 13.85f : 18.75f, z = i == 0 ? 0.02f : -0.30f;
			const std::vector<Section> pod = {{-s, y, z, 0.56f, 0.56f, 0.56f, 2.0f}, {-s - 0.5f, y, z - 0.04f, 0.66f, 0.62f, 0.76f, 2.1f}, {-s - 2.2f, y, z - 0.04f, 0.74f, 0.70f, 0.84f, 2.2f}, {-s - 5.2f, y, z + 0.0f, 0.70f, 0.66f, 0.70f, 2.2f}, {-s - 8.5f, y, z + 0.05f, 0.40f, 0.34f, 0.40f, 2.0f}, {-s - 10.0f, y, z + 0.08f, 0.04f, 0.04f, 0.04f, 2.0f}};
			b.loft(pod, b.parts(9.0f), b.parts(40.0f), section);
			// Air inlet around the shaft, cooler scoop below, exhausts at the sides
			b.ring(st(s + 0.02f, y, z), {1.0f, 0.0f, 0.0f}, 0.57f, 0.035f, std::max(10, b.parts(28.0f)), 6, hot(bare));
			b.boxTapered(st(s + 1.3f, y, z - 0.86f), {1.1f, 0.26f, 0.14f}, 0.95f, 0.8f, skinPaint(under), skinPaint(under));
			b.box(st(s + 0.19f, y, z - 0.86f), {0.02f, 0.21f, 0.09f}, dull(kDark));
			for (const float e : {-1.0f, 1.0f}) { // two exhaust pipes on each side, cut off at a slant
				b.ellipsoid(st(s + 5.4f, y + e * 0.64f, z - 0.05f), {0.70f, 0.10f, 0.22f}, 18, plain(hot(hexColor(0x4A443E), 0.55f)));
				if (k.distant) continue;
				for (const float up : {-0.12f, 0.08f}) {
					const Vec3 root = st(s + 5.45f, y + e * 0.62f, z + up), mouthAt = st(s + 5.85f, y + e * 0.86f, z + up - 0.02f);
					b.tube(root, mouthAt, 0.105f, 0.095f, 20, hot(hexColor(0x5C544C), 0.45f), false, false);
					b.tube(root, lerp(root, mouthAt, 0.92f), 0.085f, 0.085f, 20, dull(hexColor(0x0E0D0C), 0.95f), false, true);
					b.ring(mouthAt, normalize(mouthAt - root), 0.095f, 0.010f, 20, 6, hot(hexColor(0x6E645A), 0.4f));
				}
			}
			if (!k.distant) {
				hatches(b, pod, section, {{s + 1.0f, s + 2.1f, 20.0f, 70.0f}, {s + 1.0f, s + 2.1f, 110.0f, 160.0f}, {s + 2.4f, s + 3.6f, 20.0f, 80.0f}, {s + 2.4f, s + 3.6f, 100.0f, 160.0f}, {s + 2.7f, s + 4.1f, -80.0f, -25.0f}, {s + 2.7f, s + 4.1f, -155.0f, -100.0f}, {s + 6.3f, s + 7.6f, -80.0f, -30.0f}, {s + 6.3f, s + 7.6f, -150.0f, -100.0f}});
				louvres(b, onLoft(pod, s + 4.3f, s + 4.9f, -1.25f, -0.55f), 9, section, 0.03f);
				louvres(b, onLoft(pod, s + 4.3f, s + 4.9f, -2.59f, -1.89f), 9, section, 0.03f);
				for (const float d : {0.72f, 2.25f, 3.9f}) rivets(b, onLoft(pod, s + d, s + d + 0.02f, -2.9f, 2.9f), 0.0f, 0.5f, 1.0f, 0.5f, 0.11f, steelPaint(hexColor(0x7C8386), 0.4f), 0.010f);
				for (int q = 0; q < 24; ++q) { // guide vanes in the inlet
					const float w = kTau * static_cast<float>(q) / 24.0f;
					const Vec3 d(0.0f, std::cos(w), std::sin(w));
					b.tube(st(s + 0.16f, y, z) + d * 0.40f, st(s + 0.16f, y, z) + d * 0.55f, 0.010f, 0.010f, 5, steelPaint(hexColor(0x6E7276)), false, false);
				}
				for (const float up : {-0.93f, -0.86f, -0.79f}) b.box(st(s + 0.175f, y, z + up), {0.012f, 0.20f, 0.008f}, steelPaint(hexColor(0x8E9498))); // grille of the cooler
			}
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
		if (!k.distant) {
			hatches(b, hull, section, {{2.0f, 2.75f, 3.0f, 4.0f}, {5.7f, 6.7f, 4.2f, 5.3f}, {8.6f, 9.5f, 3.2f, 4.6f}, {10.2f, 11.8f, 0.8f, 2.0f}, {12.4f, 13.6f, 3.0f, 4.2f}, {13.0f, 14.4f, 0.8f, 2.0f}, {15.5f, 17.0f, 4.8f, 6.0f}, {18.0f, 19.5f, 0.8f, 2.0f}, {23.5f, 25.0f, 0.8f, 2.0f}, {26.8f, 28.2f, 2.6f, 3.8f}, {29.5f, 31.0f, 2.8f, 4.2f}, {32.0f, 33.2f, 5.2f, 6.6f}, {34.5f, 36.0f, 2.6f, 4.0f}, {37.5f, 38.8f, 4.6f, 6.2f}, {41.0f, 42.2f, 4.4f, 6.0f}, {45.4f, 46.5f, 4.6f, 6.4f}});
			hatches(b, wing, 1.0f, section, {{0.25f, 0.36f, 0.20f, 0.34f}, {0.68f, 0.80f, 0.22f, 0.38f}, {0.84f, 0.95f, 0.50f, 0.66f}, {1.2f, 1.32f, 0.22f, 0.40f}, {1.42f, 1.54f, 0.52f, 0.70f}, {1.7f, 1.82f, 0.24f, 0.44f}});
			hatches(b, wing, -1.0f, section, {{0.22f, 0.34f, 0.24f, 0.40f}, {0.72f, 0.84f, 0.26f, 0.44f}, {1.2f, 1.32f, 0.26f, 0.48f}, {1.45f, 1.57f, 0.26f, 0.48f}, {1.7f, 1.82f, 0.28f, 0.52f}});
			hatches(b, fin, 1.0f, section, {{0.30f, 0.55f, 0.55f, 0.66f}, {1.08f, 1.22f, 0.20f, 0.38f}, {1.55f, 1.70f, 0.24f, 0.46f}});
			spars(b, wing, 0.12f, 1.88f, {0.16f, 0.42f, 0.70f}, 0.34f, 0.011f);
			spars(b, tail, 0.08f, 0.98f, {0.14f, 0.42f, 0.66f}, 0.26f, 0.010f);
			spars(b, fin, 1.04f, 1.85f, {0.12f, 0.42f, 0.68f}, 0.26f, 0.010f);
			hinges(b, wing, 1.03f, 1.88f, 0.76f, 9, dull(kDark, 0.6f));
			hinges(b, tail, 0.08f, 0.98f, 0.70f, 6, dull(kDark, 0.6f));
			hinges(b, fin, 1.04f, 1.78f, 0.72f, 6, dull(kDark, 0.6f));
			jacks(b, wing, {0.32f, 0.76f, 1.12f, 1.38f, 1.62f}, 0.80f, -1.0f, 2.2f, skinPaint(under, 0.40f, 0.35f), 0.13f, 0.17f);
			for (int i = 0; i < 5; ++i) { // round frames of the cabin windows
				const Vec3 at = hull.spot(-(5.6f + 0.55f * static_cast<float>(i)), 3.1f), n = hull.normal(at.x, 3.1f);
				b.ring(at + n * 0.01f, n, 0.145f, 0.016f, 24, 8, steelPaint(bare, 0.35f));
			}
			{ // the ribs of the observation blister, and the frames of the tail gunner's windows
				const Vec3 at = hull.spot(-44.6f, 3.9f), n = hull.normal(at.x, 3.9f);
				b.ring(at + n * 0.03f, n, 0.40f, 0.024f, 32, 8, steelPaint(bare, 0.35f));
				for (const float s : {47.0f, 47.27f, 47.53f, 47.8f})
					for (int i = 0; i < 12; ++i) b.tube(hull.spot(-s, lerpf(1.2f, 3.6f, static_cast<float>(i) / 12.0f)), hull.spot(-s, lerpf(1.2f, 3.6f, static_cast<float>(i + 1) / 12.0f)), 0.022f, 0.022f, 8, skinPaint(grey), false, false);
				for (const float u : {1.2f, 2.4f, 3.6f})
					for (int i = 0; i < 4; ++i) b.tube(hull.spot(-lerpf(47.0f, 47.8f, static_cast<float>(i) / 4.0f), u), hull.spot(-lerpf(47.0f, 47.8f, static_cast<float>(i + 1) / 4.0f), u), 0.022f, 0.022f, 8, skinPaint(grey), false, false);
			}
			cells(b, onSkin(hull, 39.2f, 40.4f, 5.6f, 6.8f), 5, 10, true);
			for (const float u : {3.2f, 4.8f}) probe(b, hull.spot(-2.3f, u), hull.normal(-2.3f, u), 0.26f);
			const Vec3 light = wing.spot(0.6f, 0.012f, -1.0f);
			b.ellipsoid(light, {0.10f, 0.12f, 0.08f}, 16, plain(lamp_(hexColor(0xFFF4DC), 1.5f)));
		}
		gear(k, side, {{st(22.06f, 6.3f, -0.9f), st(21.55f, 6.3f, -3.75f)}, {st(22.74f, 6.3f, -0.9f), st(23.25f, 6.3f, -3.75f)}}, 0.75f, 0.45f, true, under, true);
	});
	gear(k, 1.0f, st(7.6f, 0.0f, -1.35f), st(7.8f, 0.0f, -3.95f), 0.55f, 0.32f, true, under);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 1.0f, 0.0f, 0.985f, 5.0f, 20.0f, finPaint);
	b.foil(fin, 1.0f, 1.80f, 0.0f, 0.72f, 11.0f, 20.0f, finPaint);
	b.foil(fin, 1.80f, 3.0f, 0.0f, 1.0f, 9.0f, 20.0f, finPaint);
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
			p.office = Office::Tu95; p.yoke = true; p.board = hexColor(0x4E625E);
			pit(k, p);
		}
		middleBoard(b, 4.14f, 1.27f, 0.112f, Office::Tu95, hexColor(0x4E625E));
	}
	if (!k.distant) {
		b.tube(st(-0.0f, 0.0f, 0.62f), st(2.6f, 0.0f, 0.92f), 0.055f, 0.14f, 12, skinPaint(under)); // refuelling probe
		b.ellipsoid(st(0.02f, 0.0f, 0.62f), {0.12f, 0.06f, 0.06f}, 8, plain(steelPaint(bare)));
		for (const float y : {-0.10f, 0.10f}) b.tube(st(48.5f, y, 0.86f), st(49.13f, y, 0.84f), 0.028f, 0.024f, 8, hot(hexColor(0x3B3E40)));
		blade(b, 11.0f, 0.0f, 1.44f, 0.6f, 0.4f, grey);
		blade(b, 28.0f, 0.0f, 1.44f, 0.5f, 0.35f, grey);
		b.ellipsoid(st(20.0f, 0.0f, -1.40f), {1.5f, 0.55f, 0.22f}, 16, plain(skinPaint(under)));
		// The closed doors of the weapon bay, behind which a drum carries cruise missiles
		for (const float s : {20.6f, 24.5f}) hatch(b, onSpine(hull, s, s + 3.8f, 6.75f, true), section, 0.30f);
		for (int i = 0; i < 26; ++i) stud(b, st(20.7f + 0.3f * static_cast<float>(i), 0.0f, -1.458f), {0.0f, 0.0f, -1.0f}, 0.016f, steelPaint(hexColor(0x6E7276)));
		b.tube(st(48.62f, 0.0f, 0.85f), st(48.86f, 0.0f, 0.85f), 0.24f, 0.17f, 28, skinPaint(grey), false, true); // the mounting of the tail guns
		b.ellipsoid(st(46.6f, 0.0f, 1.62f), {0.50f, 0.22f, 0.20f}, 20, plain(dull(hexColor(0xC9CCCA), 0.5f))); // the radar that aims them
		beacon(b, st(16.0f, 0.0f, 1.46f), hexColor(0xFF3020), 3.0f, 0.06f);
		beacon(b, st(18.0f, 0.0f, -1.47f), hexColor(0xFF3020), 3.0f, 0.06f);
		blade(b, 34.5f, 0.0f, -1.42f, 0.5f, 0.35f, grey);
		for (const float y : {-0.62f, 0.62f}) { // wires of the long-wave radio, from the back to the fin
			b.tube(st(12.4f, y, 1.30f), st(12.4f, y, 1.62f), 0.02f, 0.014f, 8, steelPaint(hexColor(0x8E9498)));
			b.tube(st(12.4f, y, 1.60f), st(40.4f, y * 0.06f, 3.6f), 0.006f, 0.006f, 4, dull(kDark), false, false);
		}
		for (int i = 0; i < 8; ++i) b.ring(st(0.55f + 0.24f * static_cast<float>(i), 0.0f, 0.62f + (0.55f + 0.24f * static_cast<float>(i)) * 0.115f), {1.0f, 0.0f, 0.0f}, 0.060f + 0.0078f * static_cast<float>(i) * 1.0f, 0.004f, 18, 5, steelPaint(hexColor(0x7C8386)));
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
	// The middle, a metre to each side, is a skin of its own, so that the weapon bays can be cut out of it.
	const float bay0 = 4.6f, bay1 = 8.6f;
	Skin centre;
	for (const float s : {0.03f, 0.08f, 0.18f, 0.35f, 0.55f, 0.75f, 0.944f, 0.97f, 1.02f, 1.10f, 1.25f, 1.45f, 1.75f, 2.2f, 2.8f, 3.6f, bay0, 6.5f, bay1, 10.0f, 11.4f, 12.4f, 13.15f}) {
		const float w = std::min(0.9f, s / 1.05f), edge = s < 0.944f ? 0.97f * w : w;
		auto high = [&](float y, float e) { return Vec2(y, wing.spot(y, clampf((s - 1.05f * y) / (13.2f - 0.85f * y), 0.0f, 1.0f), e).z); };
		centre.ribs.push_back(rib(s, {high(0.0f, 1.0f), high(0.4f * w, 1.0f), high(0.8f * w, 1.0f), high(edge, 1.0f), {s < 0.944f ? w : 0.88f, 0.0f}, high(edge, -1.0f), high(0.95f * w, -1.0f), high(0.88f * w, -1.0f), high(0.0f, -1.0f)}, 1.0f));
	}
	centre.creases = (1U << 3) | (1U << 5);
	centre.cuts = {-bay0, -bay1};
	const SkinFn bellyPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > bay0 && s < bay1 && q.u > 7.0f) return hole();
		return skinPaint(s - 1.05f * q.p.y < 0.36f || s > 12.85f ? rim : tone(q.p, q.n), 0.46f, 0.1f);
	};
	const Paint pale = dull(hexColor(0xC4C9C9), 0.5f);
	const Section mouth{-2.35f, 0.0f, 0.86f, 0.78f, 0.36f, 0.34f, 2.8f, -0.75f};
	const std::vector<Section> duct = {mouth, {-3.6f, 0.0f, 0.78f, 1.02f, 0.52f, 0.5f, 2.6f, -0.2f}, {-6.0f, 0.0f, 0.62f, 1.20f, 0.60f, 0.60f, 2.5f}, {-9.0f, 0.0f, 0.40f, 1.05f, 0.55f, 0.55f, 2.4f}, {-11.6f, 0.0f, 0.22f, 0.76f, 0.58f, 0.72f, 2.2f}, {-12.6f, 0.0f, 0.18f, 0.62f, 0.60f, 0.60f, 2.0f}};
	k.both([&](MeshBuilder& b, float side) {
		b.skin(centre, 0.20f, 6.0f, bellyPaint);
		b.foil(wing, 0.9f, 2.0f, 0.0f, 1.0f, 9.0f, 26.0f, wingPaint);
		b.foil(wing, 2.0f, 3.0f, 0.0f, 0.82f, 8.0f, 20.0f, wingPaint);
		b.foil(wing, 3.0f, 3.95f, 0.0f, 0.76f, 8.0f, 20.0f, wingPaint);
		b.foil(wing, 3.95f, 5.0f, 0.0f, 1.0f, 5.0f, 20.0f, wingPaint);
		k.flap(wing, 2.02f, 3.0f, 0.82f, side, Drive::Elevator, 0.30f, 0.12f, 0.0f, wingPaint);
		k.flap(wing, 3.0f, 3.95f, 0.76f, side, Drive::Flap, 0.16f, 0.34f, 0.0f, wingPaint);
		trimmings(k, b, wing, 4.0f, side);
		if (!k.distant) {
			badge(b, onFoil(wing, 2.9f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.52f, false, vermilion);
			b.tube(st(2.3f, 2.05f, 0.0f), st(1.35f, 2.05f, 0.0f), 0.03f, 0.008f, 6, steelPaint(hexColor(0x8E9498))); // air data probes
			hatches(b, centre, section, {{1.15f, 1.75f, 5.95f, 7.4f}, {9.0f, 10.1f, 7.05f, 7.9f}, {10.4f, 11.2f, 7.05f, 7.6f}, {0.9f, 1.6f, 0.6f, 2.2f}});
			hatches(b, duct, section, {{4.2f, 5.4f, 48.0f, 84.0f}, {5.8f, 7.1f, 45.0f, 84.0f}, {7.5f, 8.8f, 45.0f, 84.0f}, {9.2f, 10.4f, 40.0f, 84.0f}, {10.8f, 11.9f, 25.0f, 80.0f}});
			hatches(b, wing, 1.0f, section, {{1.15f, 1.45f, 0.14f, 0.24f}, {1.2f, 1.6f, 0.34f, 0.46f}, {1.3f, 1.75f, 0.56f, 0.68f}, {2.15f, 2.5f, 0.18f, 0.32f}, {2.45f, 2.85f, 0.50f, 0.66f}, {3.15f, 3.5f, 0.22f, 0.40f}, {3.55f, 3.85f, 0.48f, 0.66f}});
			hatches(b, wing, -1.0f, section, {{1.55f, 1.9f, 0.16f, 0.28f}, {1.75f, 1.98f, 0.40f, 0.56f}, {1.45f, 1.7f, 0.70f, 0.82f}, {2.2f, 2.6f, 0.22f, 0.38f}, {2.4f, 2.8f, 0.50f, 0.68f}, {3.2f, 3.6f, 0.26f, 0.50f}});
			hinges(b, wing, 2.05f, 2.97f, 0.82f, 5, dull(kDark, 0.6f));
			hinges(b, wing, 3.03f, 3.92f, 0.76f, 5, dull(kDark, 0.6f));
			jacks(b, wing, {2.25f, 2.75f}, 0.83f, -1.0f, 1.0f, skinPaint(under, 0.46f, 0.1f), 0.060f, 0.075f);
			jacks(b, wing, {3.25f, 3.70f}, 0.77f, -1.0f, 0.85f, skinPaint(under, 0.46f, 0.1f), 0.050f, 0.060f);
			louvres(b, onLoft(duct, 9.35f, 9.95f, 0.25f, 0.62f), 9, section);
			louvres(b, onWing(wing, 1.2f, 1.5f, 0.76f, 0.81f, 1.0f), 9, section);
			glow(b, onWing(wing, 3.55f, 3.62f, 0.16f, 0.36f, 1.0f));
			b.quad(st(2.02f, 0.80f, 0.60f), st(3.1f, 0.96f, 0.62f), st(3.1f, 0.96f, 0.78f), st(2.02f, 0.80f, 0.68f), {0.2f, 1.0f, 0.0f}, dull(hexColor(0x15181A), 0.9f)); // the gap that keeps slow air out of the intake
			for (const float v : {1.35f, 2.4f}) b.ellipsoid(wing.spot(v, 0.05f, -1.0f), {0.07f, 0.06f, 0.05f}, 14, plain({hexColor(0x15191D), 0.3f, 0.06f}));
			for (int i = 0; i < 3; ++i) b.tube(wing.spot(1.95f, 0.0f, 0.0f) - Vec3(0.02f, 0.05f * static_cast<float>(i), 0.0f), wing.spot(1.95f, 0.0f, 0.0f) + Vec3(0.10f, -0.05f * static_cast<float>(i), 0.0f), 0.010f, 0.006f, 10, steelPaint(hexColor(0x8E9498)));
		}
		weaponBay(k, b, side, centre, bay0, bay1, -0.20f, 1, Store::Kab500, under, pale, 0.42f, 0.27f);
		gear(k, side, st(7.4f, 1.9f, -0.5f), st(7.6f, 2.1f, -1.72f), 0.42f, 0.28f, false, under);
	});
	gear(k, 1.0f, st(3.0f, 0.0f, -0.6f), st(3.2f, 0.0f, -1.86f), 0.28f, 0.17f, true, under);
	MeshBuilder& b = k.body;
	b.loft(duct, b.parts(9.0f), b.parts(72.0f), section, false, false);
	intake(b, mouth, {-5.2f, 0.0f, 0.42f, 0.45f, 0.45f, 0.45f, 2.0f}, rim);
	petals(k, 1.0f, st(12.5f, 0.0f, 0.18f), 0.60f, 0.45f, 1.5f, 30, hexColor(0x8A8074), Burner::Plates);
	if (!k.distant) {
		b.ellipsoid(st(1.35f, 0.0f, -0.42f), {0.22f, 0.17f, 0.16f}, 12, plain({hexColor(0x15191D), 0.3f, 0.06f}));
		blade(b, 7.6f, 0.0f, 1.10f, 0.30f, 0.18f, kDark);
		blade(b, 9.6f, 0.0f, 0.92f, 0.24f, 0.14f, kDark);
		beacon(b, st(6.3f, 0.0f, 1.205f), hexColor(0xFF3020));
		b.tube(st(1.35f, 0.0f, -0.30f), st(1.35f, 0.0f, -0.40f), 0.19f, 0.18f, 28, skinPaint(under), false, false); // the collar of the camera
		b.ellipsoid(st(1.35f, 0.0f, 0.42f), {0.16f, 0.10f, 0.07f}, 18, plain(skinPaint(rim)));
	}
	k.info.nozzles = {k.at(13.8f, 0.0f, 0.18f)};
	k.info.nozzleRadius = 0.42f;
	k.info.wingtips = {k.at(12.4f, 9.95f, 0.0f), k.at(12.4f, -9.95f, 0.0f)};
	k.info.rails = {k.at(6.5f, 0.95f, -1.0f), k.at(6.5f, -0.95f, -1.0f)};
	k.info.racks = {k.at(6.6f, 0.42f, -0.80f), k.at(6.6f, -0.42f, -0.80f)};
	k.info.gun = k.at(1.5f, 0.0f, -0.4f);
	k.info.eye = k.at(-0.05f, 0.0f, 0.0f); // the camera in the nose
	k.info.ground = -2.14f;
}
// ---- F-14D ----------------------------------------------------------------------------------------
// 19.1 m long, span 19.54 m spread and 11.65 m swept, height 4.88 m. The outer wings turn on pivots 2.72 m from the middle.

void buildF14(Craft& k) {
	const Color dark = hexColor(0x7D868D), light = hexColor(0x9AA3A8), under = hexColor(0xA9B1B4);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return n.z < -0.25f ? under : lerp(light, dark, smoothstep(-0.25f, 0.25f, noise2(p.x * 0.32f, std::fabs(p.y) * 0.5f, 14) + 0.3f * n.z)); };
	Skin hull;
	hull.ribs = {oval(0.45f, -0.34f, 0.012f, 0.012f, 0.012f, 9), oval(0.9f, -0.31f, 0.19f, 0.185f, 0.185f, 9), oval(1.7f, -0.24f, 0.43f, 0.41f, 0.42f, 9), oval(2.6f, -0.15f, 0.60f, 0.56f, 0.57f, 9),
		rib(3.6f, {{0.0f, 0.48f}, {0.05f, 0.478f}, {0.10f, 0.47f}, {0.48f, 0.29f}, {0.70f, -0.07f}, {0.66f, -0.38f}, {0.49f, -0.62f}, {0.25f, -0.73f}, {0.0f, -0.75f}}),
		rib(4.3f, {{0.0f, 0.56f}, {0.21f, 0.555f}, {0.43f, 0.53f}, {0.64f, 0.32f}, {0.78f, -0.02f}, {0.72f, -0.37f}, {0.54f, -0.64f}, {0.28f, -0.76f}, {0.0f, -0.78f}}),
		rib(5.5f, {{0.0f, 0.64f}, {0.25f, 0.635f}, {0.50f, 0.61f}, {0.72f, 0.38f}, {0.88f, 0.05f}, {0.79f, -0.36f}, {0.58f, -0.66f}, {0.30f, -0.78f}, {0.0f, -0.80f}}, 0.2f),
		rib(6.6f, {{0.0f, 0.69f}, {0.24f, 0.685f}, {0.48f, 0.66f}, {0.76f, 0.47f}, {1.28f, 0.34f}, {0.86f, -0.10f}, {0.62f, -0.62f}, {0.32f, -0.77f}, {0.0f, -0.79f}}, 0.9f),
		rib(7.85f, {{0.0f, 1.07f}, {0.075f, 1.065f}, {0.15f, 1.04f}, {0.80f, 0.66f}, {1.88f, 0.40f}, {1.00f, 0.10f}, {0.66f, -0.52f}, {0.36f, -0.70f}, {0.0f, -0.73f}}, 1.0f),
		rib(9.4f, {{0.0f, 1.05f}, {0.20f, 1.01f}, {0.42f, 0.91f}, {1.02f, 0.68f}, {2.62f, 0.42f}, {1.10f, 0.16f}, {0.66f, -0.36f}, {0.36f, -0.50f}, {0.0f, -0.53f}}, 1.0f),
		rib(10.1f, {{0.0f, 1.01f}, {0.22f, 0.98f}, {0.46f, 0.89f}, {1.06f, 0.67f}, {2.92f, 0.42f}, {1.10f, 0.16f}, {0.62f, -0.28f}, {0.34f, -0.40f}, {0.0f, -0.43f}}, 1.0f),
		rib(12.0f, {{0.0f, 0.89f}, {0.24f, 0.87f}, {0.50f, 0.80f}, {1.10f, 0.65f}, {2.90f, 0.40f}, {1.08f, 0.14f}, {0.58f, -0.16f}, {0.32f, -0.24f}, {0.0f, -0.26f}}, 1.0f),
		rib(13.7f, {{0.0f, 0.76f}, {0.26f, 0.75f}, {0.54f, 0.71f}, {1.12f, 0.61f}, {2.48f, 0.34f}, {1.02f, 0.10f}, {0.54f, -0.04f}, {0.30f, -0.09f}, {0.0f, -0.11f}}, 1.0f),
		rib(15.6f, {{0.0f, 0.60f}, {0.28f, 0.595f}, {0.56f, 0.57f}, {1.10f, 0.51f}, {2.02f, 0.27f}, {0.95f, 0.08f}, {0.50f, 0.03f}, {0.26f, 0.01f}, {0.0f, 0.0f}}, 1.0f),
		rib(17.1f, {{0.0f, 0.43f}, {0.28f, 0.43f}, {0.54f, 0.42f}, {0.84f, 0.36f}, {1.08f, 0.25f}, {0.80f, 0.13f}, {0.50f, 0.09f}, {0.26f, 0.08f}, {0.0f, 0.08f}}, 1.0f),
		rib(18.15f, {{0.0f, 0.29f}, {0.25f, 0.29f}, {0.44f, 0.28f}, {0.54f, 0.255f}, {0.58f, 0.23f}, {0.54f, 0.205f}, {0.44f, 0.18f}, {0.25f, 0.17f}, {0.0f, 0.17f}}, 1.0f)};
	hull.creases = 1U << 4;
	hull.cuts = {-2.5f, -3.62f, -7.83f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.61f && s < 7.84f && q.u < 2.0f) return hole();
		if (s < 2.5f) return dull(hexColor(0x8B8F8C), 0.45f);
		if (s < 3.95f && q.u < 2.6f) return dull(hexColor(0x25292C), 0.7f);
		return skinPaint(tone(q.p, q.n));
	};
	const PaintFn section = bodyPaint(tone);
	const SkinFn wingPaint = foilPaint(tone);
	// The outer wing, spread. Its root stays hidden in the glove at every angle.
	Foil wing;
	wing.st = {ws(9.44f, 2.20f, 0.42f, 3.20f, 0.085f), ws(10.79f, 5.90f, 0.40f, 2.26f, 0.09f), ws(12.06f, 9.40f, 0.38f, 1.34f, 0.08f), ws(12.52f, 9.77f, 0.38f, 0.72f, 0.07f)};
	Foil tail;
	tail.st = {ws(14.75f, 1.95f, 0.10f, 3.35f, 0.04f), ws(17.72f, 4.75f, 0.10f, 1.28f, 0.03f), ws(18.05f, 4.985f, 0.10f, 0.82f, 0.03f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(14.15f, 1.58f, 0.40f, 3.95f, 0.045f), ws(16.72f, 1.80f, 2.90f, 1.45f, 0.032f)};
	fin.cuts = {0.88f, 0.92f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.92f ? teal : (q.v > 0.88f ? saffron : tone(q.p, {0.0f, 1.0f, 0.0f}))); };
	const Section mouth{-6.98f, 1.55f, -0.14f, 0.43f, 0.60f, 0.64f, 9.0f, 0.52f};
	const std::vector<Section> duct = {mouth, {-8.0f, 1.55f, -0.16f, 0.45f, 0.62f, 0.65f, 8.0f, 0.2f}, {-10.0f, 1.52f, -0.16f, 0.53f, 0.61f, 0.66f, 5.0f}, {-12.5f, 1.46f, -0.12f, 0.62f, 0.59f, 0.64f, 3.2f}, {-15.0f, 1.40f, -0.04f, 0.62f, 0.58f, 0.60f, 2.4f}, {-17.2f, 1.37f, 0.02f, 0.58f, 0.57f, 0.57f, 2.0f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.17f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(42.0f), cowling(section, 16.3f, 1.37f, 0.02f, hexColor(0x7E7C78)), false, false);
		intake(b, mouth, {-10.4f, 1.48f, -0.12f, 0.43f, 0.43f, 0.43f, 2.0f}, dark);
		b.box(st(7.0f, 0.95f, 0.02f), {0.62f, 0.02f, 0.40f}, skinPaint(light)); // the plate that keeps slow air away from the intake
		k.moving(Drive::Sweep, st(10.25f, 2.72f, 0.42f), {0.0f, 0.0f, 1.0f}, side, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			m.foil(wing, 0.0f, 0.24f, 0.0f, 1.0f, 8.0f, 18.0f, wingPaint);
			slatted(k, m, wing, 0.24f, 1.94f, 0.12f, 0.72f, 8.0f, 18.0f, wingPaint);
			m.foil(wing, 0.24f, 0.90f, 0.725f, 1.0f, 8.0f, 6.0f, wingPaint);
			m.foil(wing, 0.905f, 1.94f, 0.725f, 1.0f, 8.0f, 6.0f, wingPaint);
			m.foil(wing, 1.94f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
			trimmings(k, m, wing, 1.0f, side);
			if (k.distant) return;
			noseNumber(b, hull, "107", 2.80f, 4.4f, side, 0.34f, hexColor(0x2B3136), hexColor(0x8E969A));
			badge(m, onFoil(wing, 1.12f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.52f, true, hexColor(0x3A4248));
			hatches(m, wing, 1.0f, section, {{0.30f, 0.50f, 0.20f, 0.36f}, {0.62f, 0.86f, 0.24f, 0.40f}, {1.42f, 1.62f, 0.24f, 0.44f}, {1.70f, 1.90f, 0.24f, 0.46f}});
			hatches(m, wing, -1.0f, section, {{0.30f, 0.54f, 0.24f, 0.44f}, {0.68f, 0.94f, 0.26f, 0.48f}, {1.10f, 1.34f, 0.26f, 0.50f}, {1.50f, 1.74f, 0.28f, 0.54f}});
			for (const float v : {0.30f, 0.62f, 0.94f, 1.28f}) hatch(m, onWing(wing, v, v + 0.29f, 0.56f, 0.70f, 1.0f), section, 0.12f, 0.006f); // four spoilers steer the roll
			spars(m, wing, 0.26f, 2.0f, {0.15f, 0.44f, 0.71f});
			hinges(m, wing, 0.28f, 0.88f, 0.725f, 4, dull(kDark, 0.6f));
			hinges(m, wing, 0.93f, 1.92f, 0.725f, 6, dull(kDark, 0.6f));
			jacks(m, wing, {0.46f, 0.78f, 1.12f, 1.46f, 1.78f}, 0.74f, -1.0f, 0.62f, skinPaint(under), 0.040f, 0.050f);
			glow(m, onWing(wing, 2.02f, 2.20f, 0.20f, 0.60f, 1.0f));
		}, 0.838f);
		k.moving(Drive::Elevator, st(16.7f, 1.95f, 0.10f), {0.0f, 1.0f, 0.0f}, side, 0.36f, 0.20f, 0.0f, [&](MeshBuilder& m) {
			m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint);
			if (!k.distant) spars(m, tail, 0.06f, 0.96f, {0.16f, 0.46f, 0.76f});
		});
		b.foil(fin, 0.0f, 0.12f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
		b.foil(fin, 0.12f, 0.80f, 0.0f, 0.71f, 10.0f, 18.0f, finPaint);
		b.foil(fin, 0.80f, 1.0f, 0.0f, 1.0f, 10.0f, 18.0f, finPaint);
		k.flap(fin, 0.12f, 0.80f, 0.71f, side, Drive::Rudder, 0.0f, 0.0f, -0.44f, finPaint);
		Foil strake; // below the engines
		strake.up = {0.0f, 1.0f, 0.0f};
		strake.st = {ws(14.5f, 1.62f, -0.50f, 2.5f, 0.03f), ws(15.35f, 1.80f, -0.98f, 1.5f, 0.03f)};
		b.foil(strake, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 12.0f, all(skinPaint(under)));
		petals(k, side, st(17.15f, 1.37f, 0.02f), 0.565f, 0.45f, 1.45f, 12, hexColor(0x67625C), Burner::Feathers);
		// Four Phoenix missiles in the tunnel between the engines, Sidewinders below the gloves
		for (const float s : {11.25f, 15.30f}) {
			const float z = s < 12.0f ? -0.72f : -0.40f;
			buildStore(b, Store::Aim54, st(s, 0.43f, z));
			b.loft({{-s + 1.55f, 0.43f, z + 0.25f, 0.05f, 0.05f, 0.06f, 3.0f}, {-s + 1.1f, 0.43f, z + 0.27f, 0.15f, 0.13f, 0.10f, 4.0f}, {-s - 1.2f, 0.43f, z + 0.29f, 0.15f, 0.15f, 0.12f, 4.0f}, {-s - 1.6f, 0.43f, z + 0.30f, 0.05f, 0.06f, 0.06f, 3.0f}}, b.parts(4.0f), b.parts(18.0f), section);
		}
		pylon(b, 8.75f, 2.12f, 0.34f, 1.9f, 0.42f, dark);
		buildStore(b, Store::Aim9, st(9.55f, 2.12f, -0.19f));
		buildStore(b, Store::Aim9, st(9.30f, 2.36f, 0.02f));
		b.box(st(9.45f, 2.26f, 0.02f), {0.85f, 0.045f, 0.030f}, skinPaint(dark));
		if (!k.distant) {
			stencil(b, "LF", onFoil(fin, 0.56f, side > 0.0f ? 0.58f : 0.18f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.52f, hexColor(0x2B3136));
			hatches(b, hull, section, {{2.65f, 3.2f, 2.6f, 3.4f}, {2.65f, 3.3f, 5.1f, 6.4f}, {3.65f, 4.7f, 5.1f, 6.3f}, {4.1f, 4.9f, 2.75f, 3.6f}, {5.0f, 6.0f, 5.1f, 6.3f}, {5.3f, 6.2f, 2.75f, 3.5f}, {8.1f, 8.9f, 0.5f, 1.7f}, {8.3f, 9.2f, 2.2f, 3.0f}, {9.3f, 10.4f, 0.5f, 1.7f}, {10.6f, 11.8f, 0.5f, 1.7f}, {10.3f, 11.6f, 2.15f, 3.1f}, {12.1f, 13.3f, 0.5f, 1.8f}, {12.0f, 13.2f, 2.2f, 3.1f}, {13.8f, 14.9f, 2.1f, 2.9f}, {15.2f, 16.3f, 2.1f, 2.9f}, {17.2f, 17.9f, 1.4f, 2.8f}});
			hatches(b, duct, section, {{8.2f, 9.4f, -60.0f, -20.0f}, {9.7f, 10.8f, -50.0f, -12.0f}, {11.1f, 12.3f, -112.0f, -66.0f}, {12.6f, 13.9f, -115.0f, -65.0f}, {13.2f, 14.4f, -52.0f, -14.0f}, {14.2f, 15.4f, -80.0f, -40.0f}, {15.7f, 16.8f, -112.0f, -66.0f}, {15.6f, 16.7f, -48.0f, -12.0f}});
			hatches(b, fin, 1.0f, section, {{0.03f, 0.11f, 0.20f, 0.42f}, {0.18f, 0.32f, 0.14f, 0.34f}, {0.64f, 0.76f, 0.22f, 0.54f}});
			spars(b, fin, 0.03f, 0.86f, {0.12f, 0.44f, 0.68f});
			hinges(b, fin, 0.14f, 0.78f, 0.71f, 4, dull(kDark, 0.6f));
			louvres(b, onLoft(duct, 8.15f, 8.75f, 1.15f, 2.0f), 9, section); // where slow air leaves the intake
			glow(b, onSkin(hull, 3.62f, 4.05f, 3.25f, 3.45f));
			glow(b, onWing(fin, 0.82f, 0.865f, 0.55f, 0.84f, 1.0f));
			glow(b, onWing(fin, 0.82f, 0.865f, 0.55f, 0.84f, -1.0f));
			vane(b, hull.spot(-2.75f, 4.0f), hull.normal(-2.75f, 4.0f));
			for (const float u : {4.7f, 5.3f}) probe(b, hull.spot(-3.35f, u), hull.normal(-3.35f, u), 0.13f);
			cells(b, onSkin(hull, 17.3f, 17.9f, 5.4f, 7.2f), 4, 8);
			if (side < 0.0f) { // the gun in the port cheek, with its gas vents
				muzzle(b, hull.spot(-3.45f, 4.45f), hull.normal(-3.45f, 4.45f), 0.085f, 0.75f, 6);
				louvres(b, onSkin(hull, 4.35f, 4.85f, 4.25f, 4.75f), 7, section, 0.014f);
			} else hatch(b, onSkin(hull, 3.72f, 4.55f, 2.35f, 2.72f), section); // the door over the refuelling probe
			for (int i = 0; i < 3; ++i) { // the seals where the wing slides over the body
				const float s = 12.9f + 0.55f * static_cast<float>(i);
				rivets(b, onSkin(hull, s, s + 0.1f, 2.1f, 3.7f), 0.0f, 0.5f, 1.0f, 0.5f, 0.09f, steelPaint(hexColor(0x7C8386), 0.4f));
			}
			for (const float s : {9.9f, 11.4f, 13.0f}) scoop(b, st(s, 0.80f, 0.77f), normalize(Vec3(0.0f, 0.35f, 1.0f)), 0.20f, 0.11f, 0.045f, skinPaint(light));
		}
		gear(k, side, st(12.35f, 2.05f, -0.10f), st(12.6f, 2.42f, -1.51f), 0.47f, 0.28f, false, under);
	});
	gear(k, 1.0f, st(5.9f, 0.0f, -0.62f), st(5.75f, 0.0f, -1.70f), 0.28f, 0.16f, true, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{3.61f, 0.485f}, {4.0f, 0.80f}, {4.45f, 1.10f}, {5.0f, 1.34f}, {5.7f, 1.46f}, {6.45f, 1.45f}, {7.15f, 1.31f}, {7.83f, 1.075f}};
	c.bows = {{4.60f, 4.70f}, {5.82f, 5.89f}, {7.35f, 7.45f}};
	c.mirrorZ = 1.13f; c.topMirror = true;
	c.sillFrame = 0.30f;
	c.tint = hexColor(0x8C9A95);
	c.frame = skinPaint(dark);
	c.shape = 2.15f;
	canopy(k, hull, c);
	Pit p;
	p.front = 3.75f; p.back = 7.35f; p.halfWidth = 0.46f; p.sill = 0.53f; p.floor = -0.42f;
	p.panelTop = 0.84f;
	p.seats = {{5.25f, 1.13f}, {6.80f, 1.18f}};
	p.office = Office::F14; p.glass = 0.100f; p.posts = 0.0016f;
	p.wall = hexColor(0x5B6266); p.board = hexColor(0x4C5357);
	pit(k, p);
	b.tube(st(0.0f, 0.0f, -0.34f), st(0.55f, 0.0f, -0.34f), 0.007f, 0.030f, 10, steelPaint(hexColor(0x8E9498)));
	// The camera and the infrared eye below the nose
	b.loft({{-1.62f, 0.0f, -0.70f, 0.10f, 0.12f, 0.10f, 2.2f}, {-1.75f, 0.0f, -0.72f, 0.20f, 0.14f, 0.13f, 2.6f}, {-2.5f, 0.0f, -0.74f, 0.19f, 0.14f, 0.13f, 2.6f}, {-3.0f, 0.0f, -0.74f, 0.04f, 0.05f, 0.04f, 2.0f}}, b.parts(5.0f), b.parts(26.0f), section);
	if (!k.distant) {
		for (const float y : {-0.095f, 0.095f}) b.ellipsoid(st(1.64f, y, -0.73f), {0.06f, 0.078f, 0.078f}, 18, plain({hexColor(0x15191D), 0.4f, 0.05f}));
		b.ring(st(0.95f, 0.0f, -0.31f), {1.0f, 0.0f, 0.0f}, 0.21f, 0.006f, 28, 6, steelPaint(hexColor(0x7C8386)));
		blade(b, 9.0f, 0.0f, 1.05f, 0.34f, 0.22f, kDark);
		blade(b, 11.6f, 0.0f, 0.90f, 0.28f, 0.16f, kDark);
		blade(b, 4.6f, 0.0f, -0.93f, 0.28f, 0.18f, kDark);
		blade(b, 7.4f, 0.0f, -0.92f, 0.24f, 0.18f, hexColor(0xD0D4D2));
		hatch(b, onSpine(hull, 15.75f, 16.95f, 1.75f), section, 0.12f); // the air brake
		hook(b, st(15.9f, 0.0f, -0.02f), st(18.3f, 0.0f, 0.06f));
		beacon(b, st(8.35f, 0.0f, 1.08f), hexColor(0xFF3020));
		beacon(b, st(8.4f, 0.0f, -0.70f), hexColor(0xFF3020));
		b.tube(st(18.05f, 0.0f, 0.23f), st(18.42f, 0.0f, 0.23f), 0.055f, 0.045f, 14, skinPaint(light), false, true); // fuel dump
	}
	nozzles(k, 18.55f, 1.37f, 0.02f, 0.42f);
	k.info.wingtips = {k.at(13.1f, 9.75f, 0.38f), k.at(13.1f, -9.75f, 0.38f)};
	k.info.rails = {k.at(9.0f, 2.2f, -0.5f), k.at(9.0f, -2.2f, -0.5f)};
	k.info.gun = k.at(3.2f, -0.72f, -0.18f);
	k.info.ground = -1.98f;
}

// A roof with windows over a crew that sits side by side. `shape` gives the right half: a station and a place
// counted from the middle outwards. `rows` and `edges` hold the lines of every frame; `glazed` tells which cells are panes.
struct Glasshouse {
	std::function<Vec3(float s, float e)> shape;
	std::vector<float> rows, edges;
	std::function<bool(float s, float e)> glazed;
	float room0, room1;  // stations between which the inside can be seen
	float middle;        // height that counts as inside
	Color tint = hexColor(0x8FA3A6);
	Paint frame;         // window frames, outside
	PaintFn skin;
};
void glasshouse(Craft& k, const Glasshouse& g) {
	const Paint lining = dull(hexColor(0x7C8683), 0.8f), post = dull(kDark, 0.7f), far = {hexColor(0x10151A), 0.2f, 0.06f};
	const float low = g.edges.front(), high = g.edges.back();
	auto normal = [&](float s, float e) {
		const float e0 = std::max(e - 0.02f, low), e1 = std::min(e + 0.02f, high);
		const Vec3 p = g.shape(s, e), v = normalize(cross(g.shape(s, e1) - g.shape(s, e0), g.shape(s + 0.02f, e) - g.shape(s - 0.02f, e)), {0.0f, 0.0f, 1.0f});
		return dot(v, p - st(s, 0.0f, g.middle)) < 0.0f ? -v : v;
	};
	auto between = [](const std::vector<float>& lines, float step) { // finer steps between the lines
		std::vector<float> all;
		for (size_t i = 0; i + 1 < lines.size(); ++i) {
			const int n = std::max(1, static_cast<int>(std::ceil((lines[i + 1] - lines[i]) / step)));
			for (int q = 0; q < n; ++q) all.push_back(lerpf(lines[i], lines[i + 1], static_cast<float>(q) / static_cast<float>(n)));
		}
		all.push_back(lines.back());
		return all;
	};
	const float wide = high - low;
	const std::vector<float> rows = k.distant ? g.rows : between(g.rows, 0.14f), edges = k.distant ? g.edges : between(g.edges, wide / 22.0f);
	k.both([&](MeshBuilder& b, float) {
		for (size_t i = 0; i + 1 < rows.size(); ++i)
			for (size_t j = 0; j + 1 < edges.size(); ++j) {
				const float s0 = rows[i], s1 = rows[i + 1], e0 = edges[j], e1 = edges[j + 1], sm = 0.5f * (s0 + s1), em = 0.5f * (e0 + e1);
				const Vec3 pos[4] = {g.shape(s0, e0), g.shape(s0, e1), g.shape(s1, e1), g.shape(s1, e0)}, nrm[4] = {normal(s0, e0), normal(s0, e1), normal(s1, e1), normal(s1, e0)};
				const bool clear = g.glazed(sm, em);
				bool near = false; // next to a pane
				for (const float d : {-0.07f, 0.07f}) near = near || g.glazed(sm + d, em) || g.glazed(sm, em + d * wide * 0.45f);
				b.quadSmooth(pos, nrm, clear ? (k.distant ? far : pane(g.tint)) : (near ? g.frame : g.skin(g.shape(sm, em), normal(sm, em))));
				if (k.distant || sm < g.room0 || sm > g.room1) continue;
				const float in = 0.032f;
				const Vec3 back[4] = {pos[0] - nrm[0] * in, pos[1] - nrm[1] * in, pos[2] - nrm[2] * in, pos[3] - nrm[3] * in};
				if (!clear) {
					const Vec3 way[4] = {-nrm[0], -nrm[1], -nrm[2], -nrm[3]};
					b.quadSmooth(back, way, near ? post : lining);
					continue;
				}
				const Vec3 mid = (pos[0] + back[2]) * 0.5f;
				const bool open[4] = {g.glazed(sm, e0 - 0.004f * wide), g.glazed(s1 + 0.004f, em), g.glazed(sm, e1 + 0.004f * wide), g.glazed(s0 - 0.004f, em)};
				const int side[4][2] = {{0, 3}, {3, 2}, {2, 1}, {1, 0}};
				for (int q = 0; q < 4; ++q) // the depth of the frame
					if (!open[q]) b.quad(pos[side[q][0]], pos[side[q][1]], back[side[q][1]], back[side[q][0]], mid - (pos[side[q][0]] + back[side[q][1]]) * 0.5f, post);
			}
		if (k.distant) return;
		const Paint head = steelPaint(hexColor(0x7C8386), 0.4f);
		for (size_t i = 0; i + 1 < g.rows.size(); ++i) // screws in the frames, along both edges of every pane
			for (size_t j = 0; j + 1 < g.edges.size(); ++j) {
				if (!g.glazed(0.5f * (g.rows[i] + g.rows[i + 1]), 0.5f * (g.edges[j] + g.edges[j + 1]))) continue;
				const float gap = 0.018f, du = gap / std::max(distance(g.shape(g.rows[i], g.edges[j]), g.shape(g.rows[i], g.edges[j + 1])), 0.05f) * (g.edges[j + 1] - g.edges[j]);
				for (int q = 0; q <= 14; ++q) {
					const float t = static_cast<float>(q) / 14.0f, e = lerpf(g.edges[j], g.edges[j + 1], t), s = lerpf(g.rows[i], g.rows[i + 1], t);
					for (const float at : {g.rows[i] - gap, g.rows[i + 1] + gap}) stud(b, g.shape(at, e), normal(at, e), 0.006f, head);
					for (const float at : {g.edges[j] - du, g.edges[j + 1] + du}) if (at > low && at < high) stud(b, g.shape(s, at), normal(s, at), 0.006f, head);
				}
			}
	});
}

// The part of the instrument panel between two pilots.
void middleBoard(MeshBuilder& b, float seat, float eye, float half, Office who, const Color& color) {
	const Board p{b, seat - 0.74f, eye - 0.22f, eye - 0.86f, dull(color, 0.6f)};
	b.quad(p.on(-half - 0.01f, -0.05f, -0.002f), p.on(half + 0.01f, -0.05f, -0.002f), p.on(half + 0.01f, 0.50f, -0.002f), p.on(-half - 0.01f, 0.50f, -0.002f), {-1.0f, 0.0f, 0.1f}, p.face);
	b.boxTapered(st(p.panel + 0.02f, 0.0f, p.top - 0.006f), {0.10f, half + 0.02f, 0.012f}, 0.96f, 1.0f, p.black, p.black); // the hood goes on across it
	if (who == Office::Tu95) { // four engines: a column of dials for each
		for (int i = 0; i < 16; ++i) p.dial((static_cast<float>(i % 4) - 1.5f) * 0.054f, 0.045f + 0.062f * static_cast<float>(i / 4), 0.0225f, i < 4 ? show::Rpm : (i < 8 ? show::Heat : show::Pressure), true);
		p.lamps(-0.081f, 0.081f, 0.290f, 4, 0xFF4020, 0.5f);
	} else if (who == Office::B2) {
		p.dial(-0.050f, 0.050f, 0.034f, show::Ball);
		p.dial(0.050f, 0.050f, 0.034f, show::Altimeter);
		p.dial(-0.050f, 0.135f, 0.034f, show::Airspeed);
		p.dial(0.050f, 0.135f, 0.034f, show::Compass);
		p.gearHandle(-0.050f, 0.215f);
		p.screen(0.045f, 0.245f, 0.042f, 0.050f, show::Captions, false);
	} else if (who == Office::Su24) { // no colour display in the seventies: a column of dials for each of the two engines
		for (int i = 0; i < 8; ++i) p.dial((static_cast<float>(i % 2) - 0.5f) * 0.092f, 0.050f + 0.074f * static_cast<float>(i / 2), 0.030f, i < 2 ? show::Rpm : (i < 4 ? show::Heat : show::Pressure), true);
		p.lamps(-0.08f, 0.08f, 0.335f, 5, 0xFFB040, 0.5f);
	} else {
		p.screen(0.0f, 0.120f, 0.078f, 0.100f, show::Engines, true);
		for (int i = 0; i < 3; ++i) p.dial((static_cast<float>(i) - 1.0f) * 0.072f, 0.285f, 0.027f, i == 0 ? show::Rpm : (i == 1 ? show::Heat : show::Pressure), true);
		p.lamps(-0.08f, 0.08f, 0.335f, 5, 0xFFB040, 0.5f);
	}
}

// The room for two next to each other: bulkhead, shelves, a pedestal with the throttles, two places.
struct Cabin {
	float front, back;     // stations
	float seat, eye;       // station and height of the eyes
	float half, top;       // of the bulkhead: half width and height
	float shelf;           // height of the shelves beside the seats
	Color wall, helmet;
	bool sight = false;    // head-up display for the pilot
	int engines = 2;
	Office office = Office::Su34;
	Color board = hexColor(0x4C5E63);
};
void cabin(Craft& k, const Cabin& c) {
	if (k.distant) return;
	MeshBuilder& b = k.body;
	const Paint wall = dull(c.wall, 0.75f), trim = dull(hexColor(0x26302F), 0.7f), black = dull(hexColor(0x141618), 0.88f);
	const float floor = c.eye - 1.30f, behind = c.seat + 0.66f;
	b.quad(st(c.back, -c.half, floor), st(c.back, c.half, floor), st(c.back, c.half * 0.72f, c.top), st(c.back, -c.half * 0.72f, c.top), {1.0f, 0.0f, 0.0f}, wall);
	b.box(st(c.back - 0.02f, 0.0f, 0.5f * (c.shelf + c.top) - 0.04f), {0.014f, 0.27f, 0.5f * (c.top - c.shelf) - 0.08f}, trim); // the door
	b.quad(st(behind, -c.half, c.shelf), st(c.back, -c.half, c.shelf), st(c.back, c.half, c.shelf), st(behind, c.half, c.shelf), {0.0f, 0.0f, 1.0f}, trim);
	for (const float y : {-1.0f, 1.0f}) {
		b.quad(st(c.front, y * 0.70f, c.shelf), st(behind, y * 0.89f, c.shelf), st(behind, y * c.half, c.shelf), st(c.front, y * c.half * 0.80f, c.shelf), {0.0f, 0.0f, 1.0f}, trim);
		for (int i = 0; i < 5; ++i) { // boxes with guarded switches on the shelves
			const float s = lerpf(c.front + 0.30f, behind - 0.10f, static_cast<float>(i) / 4.0f);
			b.box(st(s, y * (c.half * 0.5f + 0.46f), c.shelf + 0.012f), {0.09f, 0.045f, 0.014f}, dull(hexColor(0x1C1F21), 0.55f));
			for (int q = 0; q < 4; ++q) b.tube(st(s - 0.054f + 0.036f * static_cast<float>(q), y * (c.half * 0.5f + 0.46f), c.shelf + 0.026f), st(s - 0.050f + 0.036f * static_cast<float>(q), y * (c.half * 0.5f + 0.46f), c.shelf + 0.044f), 0.0035f, 0.003f, 6, steelPaint(hexColor(0x8A8E90)));
		}
	}
	b.box(st(c.seat - 0.12f, 0.0f, c.shelf - 0.16f), {0.60f, 0.045f, 0.165f}, black);
	for (int i = 0; i < c.engines; ++i) { // one lever for each engine
		const float y = (static_cast<float>(i) - 0.5f * static_cast<float>(c.engines - 1)) * 0.022f;
		b.tube(st(c.seat - 0.38f, y, c.shelf), st(c.seat - 0.42f, y, c.shelf + 0.09f), 0.005f, 0.005f, 8, steelPaint(hexColor(0x8A8E90)));
		b.ellipsoid(st(c.seat - 0.42f, y, c.shelf + 0.095f), {0.014f, 0.0095f, 0.014f}, 10, plain(dull(hexColor(0x17191B), 0.45f)));
	}
	for (int i = 0; i < 6; ++i) b.box(st(c.seat - 0.20f + 0.055f * static_cast<float>(i), 0.0f, c.shelf + 0.008f), {0.018f, 0.030f, 0.006f}, dull(hexColor(i % 3 == 1 ? 0x6A5A2A : 0x2C3033), 0.5f));
	for (const float y : {-0.47f, 0.47f}) {
		Pit p;
		p.front = c.front; p.back = behind; p.halfWidth = 0.42f; p.sill = c.shelf - 0.005f; p.floor = floor;
		p.panelTop = c.eye - 0.22f;
		p.seats = {{c.seat, c.eye}};
		p.wall = c.wall;
		p.helmet = c.helmet;
		p.sight = c.sight && y < 0.0f;
		p.guest = y > 0.0f;
		p.aside = y;
		p.office = c.office;
		p.board = c.board;
		p.glass = 0.112f; p.posts = 0.0050f;
		pit(k, p);
	}
	middleBoard(b, c.seat, c.eye, 0.112f, c.office, c.board);
}

// ---- Su-34 ----------------------------------------------------------------------------------------
// 23.34 m long, span 14.70 m, height 6.09 m. Wings and engines are those of the Su-27; the front is new:
// a flat nose with sharp edges, foreplanes, and an armoured cabin for two next to each other.

void buildSu34(Craft& k) {
	const Color one = hexColor(0x47626F), two = hexColor(0x5F7F87), under = hexColor(0x9DB4C0), rim = hexColor(0x7F9299), white = hexColor(0xD2D5D3);
	const Tone tone = fields(one, two, under, 0.24f, 34.0f);
	constexpr float d = 1.25f; // from here back the Su-27 begins, moved by this much
	auto bill = [](float s, float z, float w, float t, float e) {
		return rib(s, {{0.0f, z + t}, {0.36f * w, z + 0.95f * t}, {0.66f * w, z + 0.76f * t}, {0.88f * w, z + 0.42f * t}, {w, z}, {0.86f * w, z - 0.40f * e}, {0.62f * w, z - 0.76f * e}, {0.33f * w, z - 0.95f * e}, {0.0f, z - e}}, 0.9f);
	};
	Skin hull;
	hull.ribs = {bill(0.0f, -0.46f, 0.05f, 0.02f, 0.02f), bill(0.12f, -0.455f, 0.25f, 0.07f, 0.07f), bill(0.45f, -0.44f, 0.47f, 0.15f, 0.16f), bill(1.1f, -0.40f, 0.77f, 0.28f, 0.30f), bill(2.0f, -0.32f, 1.02f, 0.46f, 0.46f), bill(2.75f, -0.24f, 1.17f, 0.60f, 0.58f),
		rib(3.4f, {{0.0f, 0.50f}, {0.42f, 0.485f}, {0.80f, 0.40f}, {1.08f, 0.18f}, {1.27f, -0.17f}, {1.10f, -0.46f}, {0.80f, -0.74f}, {0.42f, -0.88f}, {0.0f, -0.91f}}, 0.95f),
		rib(4.4f, {{0.0f, 0.62f}, {0.52f, 0.61f}, {0.97f, 0.54f}, {1.21f, 0.26f}, {1.40f, -0.10f}, {1.19f, -0.44f}, {0.86f, -0.79f}, {0.45f, -0.94f}, {0.0f, -0.97f}}, 1.0f),
		rib(5.6f, {{0.0f, 0.70f}, {0.54f, 0.69f}, {1.01f, 0.61f}, {1.27f, 0.32f}, {1.50f, -0.03f}, {1.23f, -0.42f}, {0.88f, -0.81f}, {0.46f, -0.97f}, {0.0f, -1.0f}}, 1.0f),
		rib(7.3f, {{0.0f, 1.66f}, {0.76f, 1.39f}, {1.01f, 0.70f}, {1.31f, 0.38f}, {1.74f, 0.05f}, {1.21f, -0.38f}, {0.84f, -0.77f}, {0.44f, -0.94f}, {0.0f, -0.97f}}, 1.0f),
		rib(8.9f, {{0.0f, 1.66f}, {0.68f, 1.42f}, {0.99f, 0.86f}, {1.31f, 0.48f}, {1.96f, 0.11f}, {1.08f, -0.26f}, {0.74f, -0.68f}, {0.39f, -0.82f}, {0.0f, -0.85f}}, 1.0f),
		rib(10.45f, {{0.0f, 1.54f}, {0.58f, 1.36f}, {0.90f, 0.93f}, {1.22f, 0.56f}, {2.08f, 0.15f}, {1.00f, -0.04f}, {0.60f, -0.50f}, {0.32f, -0.65f}, {0.0f, -0.67f}}, 1.0f),
		rib(12.75f, {{0.0f, 1.28f}, {0.48f, 1.17f}, {0.80f, 0.88f}, {1.30f, 0.55f}, {2.42f, 0.13f}, {1.00f, 0.0f}, {0.60f, -0.34f}, {0.32f, -0.45f}, {0.0f, -0.47f}}, 1.0f),
		rib(15.25f, {{0.0f, 1.0f}, {0.40f, 0.94f}, {0.70f, 0.76f}, {1.36f, 0.53f}, {2.46f, 0.12f}, {1.00f, 0.0f}, {0.60f, -0.18f}, {0.32f, -0.27f}, {0.0f, -0.29f}}, 1.0f),
		rib(18.25f, {{0.0f, 0.68f}, {0.32f, 0.65f}, {0.56f, 0.55f}, {1.38f, 0.46f}, {2.36f, 0.10f}, {0.95f, 0.02f}, {0.55f, -0.05f}, {0.30f, -0.10f}, {0.0f, -0.12f}}, 1.0f),
		rib(19.65f, {{0.0f, 0.58f}, {0.22f, 0.56f}, {0.39f, 0.47f}, {0.50f, 0.33f}, {0.55f, 0.18f}, {0.48f, 0.06f}, {0.35f, -0.03f}, {0.20f, -0.07f}, {0.0f, -0.08f}}, 0.6f),
		rib(21.5f, {{0.0f, 0.53f}, {0.16f, 0.51f}, {0.28f, 0.44f}, {0.36f, 0.34f}, {0.39f, 0.23f}, {0.36f, 0.12f}, {0.28f, 0.03f}, {0.16f, -0.03f}, {0.0f, -0.05f}}),
		rib(22.75f, {{0.0f, 0.46f}, {0.12f, 0.445f}, {0.21f, 0.39f}, {0.27f, 0.32f}, {0.29f, 0.24f}, {0.27f, 0.16f}, {0.21f, 0.09f}, {0.12f, 0.035f}, {0.0f, 0.02f}}),
		rib(23.22f, {{0.0f, 0.34f}, {0.05f, 0.335f}, {0.09f, 0.31f}, {0.115f, 0.28f}, {0.125f, 0.24f}, {0.115f, 0.20f}, {0.09f, 0.17f}, {0.05f, 0.145f}, {0.0f, 0.14f}}),
		oval(23.34f, 0.24f, 0.02f, 0.02f, 0.02f, 9)};
	hull.creases = 1U << 4;
	hull.cuts = {-2.35f, -3.41f, -7.29f, -22.0f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.405f && s < 7.295f && q.u < 2.0f) return hole();
		if (s < 2.35f || s > 22.0f) return skinPaint(white, 0.5f);
		return skinPaint(tone(q.p, q.n), 0.46f);
	};
	const PaintFn section = bodyPaint(tone);
	const SkinFn wingPaint = foilPaint(tone);
	Foil wing;
	wing.st = {ws(d + 9.95f, 2.25f, 0.12f, 6.0f, 0.045f), ws(d + 12.10f, 4.65f, 0.11f, 4.05f, 0.042f), ws(d + 14.32f, 7.12f, 0.10f, 2.04f, 0.04f)};
	Foil tail;
	tail.st = {ws(d + 16.75f, 2.40f, -0.02f, 3.25f, 0.04f), ws(d + 19.0f, 4.75f, -0.02f, 1.62f, 0.032f), ws(d + 19.4f, 4.95f, -0.02f, 1.10f, 0.03f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(d + 14.25f, 2.32f, 0.10f, 4.05f, 0.045f), ws(d + 17.02f, 2.32f, 3.40f, 1.86f, 0.034f), ws(d + 17.40f, 2.32f, 3.66f, 1.38f, 0.03f)};
	fin.cuts = {0.88f};
	Foil fore;
	fore.st = {ws(8.15f, 1.62f, 0.10f, 2.05f, 0.05f), ws(9.72f, 3.10f, 0.10f, 0.82f, 0.035f)};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.88f ? vermilion : tone(q.p, {0.0f, 1.0f, 0.0f})); };
	const Section mouth{-d - 8.15f, 1.36f, -0.62f, 0.50f, 0.58f, 0.58f, 8.0f, 0.60f};
	const std::vector<Section> duct = {mouth, {-d - 9.6f, 1.36f, -0.58f, 0.53f, 0.58f, 0.60f, 7.0f, 0.15f}, {-d - 12.4f, 1.34f, -0.44f, 0.60f, 0.58f, 0.62f, 3.4f}, {-d - 15.4f, 1.32f, -0.26f, 0.66f, 0.62f, 0.62f, 2.4f}, {-d - 18.2f, 1.32f, -0.12f, 0.62f, 0.61f, 0.61f, 2.0f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.20f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(40.0f), cowling(section, d + 16.2f, 1.32f, -0.12f, hexColor(0x3C5680)), false, false);
		intake(b, mouth, {-d - 11.0f, 1.36f, -0.40f, 0.46f, 0.46f, 0.46f, 2.0f}, rim);
		b.foil(wing, 0.0f, 0.08f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.08f, 1.0f, 0.11f, 0.78f, 8.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 1.0f, 1.62f, 0.14f, 0.74f, 6.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 1.62f, 2.0f, 0.15f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.08f, 1.0f, 0.78f, side, Drive::Flap, 0.0f, 0.20f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.62f, 0.74f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(9.15f, 1.6f, 0.10f), {0.0f, 1.0f, 0.0f}, side, -0.30f, 0.0f, 0.0f, [&](MeshBuilder& m) { m.foil(fore, 0.0f, 1.0f, 0.0f, 1.0f, 8.0f, 18.0f, wingPaint); });
		k.moving(Drive::Elevator, st(d + 18.6f, 2.4f, -0.02f), {0.0f, 1.0f, 0.0f}, side, 0.36f, 0.16f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint); });
		b.loft({{-d - 13.8f, 2.34f, 0.08f, 0.06f, 0.10f, 0.10f, 3.0f}, {-d - 15.6f, 2.34f, 0.04f, 0.20f, 0.20f, 0.22f, 3.0f}, {-d - 18.4f, 2.34f, -0.01f, 0.18f, 0.16f, 0.16f, 3.0f}, {-d - 19.7f, 2.34f, -0.02f, 0.05f, 0.05f, 0.05f, 3.0f}}, b.parts(4.0f), b.parts(16.0f), section);
		b.foil(fin, 0.0f, 0.22f, 0.0f, 1.0f, 6.0f, 18.0f, finPaint);
		b.foil(fin, 0.22f, 0.82f, 0.0f, 0.70f, 9.0f, 18.0f, finPaint);
		b.foil(fin, 0.82f, 2.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
		k.flap(fin, 0.22f, 0.82f, 0.70f, side, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
		petals(k, side, st(d + 18.1f, 1.32f, -0.12f), 0.61f, 0.47f, 1.65f, 30, hexColor(0x9A8C7A), Burner::Plates);
		// Jammer pods on the wing tips
		b.loft({{-d - 13.8f, 7.21f, 0.10f, 0.02f, 0.02f, 0.02f, 2.0f}, {-d - 14.15f, 7.21f, 0.10f, 0.125f, 0.13f, 0.13f, 2.4f}, {-d - 16.7f, 7.21f, 0.10f, 0.14f, 0.14f, 0.14f, 2.4f}, {-d - 17.1f, 7.21f, 0.10f, 0.06f, 0.06f, 0.06f, 2.0f}}, b.parts(4.0f), b.parts(14.0f), section);
		pylon(b, d + 13.1f, 6.20f, 0.08f, 1.6f, 0.20f, under);
		buildStore(b, Store::R73, st(d + 14.0f, 6.20f, -0.22f));
		pylon(b, d + 12.2f, 5.15f, 0.05f, 2.0f, 0.24f, under);
		buildStore(b, Store::R77, st(d + 13.4f, 5.15f, -0.30f));
		pylon(b, d + 10.9f, 3.95f, 0.05f, 2.6f, 0.34f, under);
		buildStore(b, Store::Kh31, st(d + 12.4f, 3.95f, -0.66f));
		pylon(b, d + 11.2f, 1.36f, -1.0f, 2.0f, 0.16f, under);
		buildStore(b, Store::Kab500, st(d + 12.0f, 1.36f, -1.37f));
		buildStore(b, Store::Fab500, st(d + 10.6f, 0.30f, -0.88f));
		buildStore(b, Store::Fab500, st(d + 13.4f, 0.30f, -0.70f));
		trimmings(k, b, wing, 1.7f, side);
		if (!k.distant) {
			noseNumber(b, hull, "38", 2.62f, 4.55f, side, 0.42f, vermilion, hexColor(0xE8ECEA));
			badge(b, onFoil(wing, 1.05f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.50f, false, vermilion);
			badge(b, onFoil(fin, 0.55f, 0.36f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.34f, false, hexColor(0xC9D0D2));
			hatches(b, hull, section, {{2.5f, 3.2f, 0.6f, 2.2f}, {2.5f, 3.2f, 4.9f, 6.2f}, {3.5f, 4.6f, 2.5f, 3.4f}, {3.6f, 4.7f, 5.0f, 6.3f}, {4.9f, 5.9f, 5.0f, 6.3f}, {5.9f, 7.0f, 2.6f, 3.4f}, {7.6f, 8.6f, 0.6f, 1.7f}, {7.6f, 8.5f, 2.3f, 3.2f}, {8.9f, 10.1f, 0.6f, 1.7f}, {10.5f, 11.9f, 0.5f, 1.7f}, {10.9f, 12.1f, 2.2f, 3.2f}, {12.3f, 13.6f, 0.5f, 1.7f}, {12.6f, 13.8f, 2.15f, 3.2f}, {14.0f, 15.2f, 0.5f, 1.7f}, {14.4f, 15.7f, 2.15f, 3.0f}, {15.7f, 16.9f, 0.5f, 1.7f}, {16.2f, 17.4f, 2.0f, 2.9f}, {18.7f, 19.5f, 0.5f, 1.7f}, {20.0f, 21.3f, 1.0f, 3.0f}, {21.0f, 21.8f, 4.6f, 6.6f}});
			hatches(b, duct, section, {{d + 9.9f, d + 10.9f, -38.0f, 8.0f}, {d + 12.1f, d + 13.5f, -60.0f, -18.0f}, {d + 13.6f, d + 15.0f, -115.0f, -65.0f}, {d + 14.0f, d + 15.2f, -55.0f, -15.0f}, {d + 15.4f, d + 16.7f, -115.0f, -65.0f}, {d + 15.6f, d + 16.9f, -55.0f, -12.0f}, {d + 17.0f, d + 17.8f, -110.0f, -60.0f}});
			hatches(b, wing, 1.0f, section, {{0.14f, 0.36f, 0.20f, 0.33f}, {0.42f, 0.66f, 0.44f, 0.58f}, {0.72f, 0.94f, 0.22f, 0.38f}, {1.14f, 1.44f, 0.48f, 0.68f}, {1.68f, 1.90f, 0.30f, 0.58f}});
			hatches(b, wing, -1.0f, section, {{0.14f, 0.36f, 0.46f, 0.62f}, {0.60f, 0.68f, 0.24f, 0.44f}, {1.08f, 1.2f, 0.24f, 0.50f}, {1.72f, 1.90f, 0.34f, 0.60f}});
			hatches(b, fin, 1.0f, section, {{0.02f, 0.15f, 0.20f, 0.40f}, {0.25f, 0.38f, 0.14f, 0.32f}, {0.66f, 0.78f, 0.24f, 0.56f}});
			spars(b, wing, 0.05f, 1.95f, {0.18f, 0.42f, 0.72f});
			spars(b, fin, 0.02f, 0.86f, {0.10f, 0.42f, 0.67f});
			spars(b, tail, 0.12f, 0.95f, {0.16f, 0.46f, 0.76f});
			hinges(b, wing, 0.1f, 0.98f, 0.78f, 5, dull(kDark, 0.6f));
			hinges(b, wing, 1.02f, 1.60f, 0.74f, 3, dull(kDark, 0.6f));
			hinges(b, fin, 0.24f, 0.80f, 0.70f, 4, dull(kDark, 0.6f));
			jacks(b, wing, {0.35f, 0.80f}, 0.79f, -1.0f, 0.95f, skinPaint(under), 0.055f, 0.065f);
			jacks(b, wing, {1.16f, 1.48f}, 0.75f, -1.0f, 0.70f, skinPaint(under), 0.045f, 0.055f);
			louvres(b, onLoft(duct, d + 9.75f, d + 10.55f, -1.98f, -1.17f), 14, section);
			cells(b, onSkin(hull, 19.95f, 21.1f, 3.2f, 4.0f), 3, 12, true);
			vane(b, hull.spot(-3.05f, 3.6f), hull.normal(-3.05f, 3.6f));
			for (const float u : {3.5f, 4.6f}) probe(b, hull.spot(-2.60f, u), hull.normal(-2.60f, u), 0.14f);
			if (side > 0.0f) {
				muzzle(b, hull.spot(-8.05f, 3.15f), hull.normal(-8.05f, 3.15f), 0.055f, 0.85f, 1);
				louvres(b, onSkin(hull, 8.45f, 8.95f, 2.7f, 3.4f), 9, section, 0.012f);
			}
			for (int i = 0; i < 12; ++i) stud(b, hull.spot(-2.37f, 0.33f + 0.66f * static_cast<float>(i)), hull.normal(-2.37f, 0.33f + 0.66f * static_cast<float>(i)), 0.012f, steelPaint(hexColor(0x7C8386), 0.4f));
			for (const float s : {13.78f, 17.12f}) b.ellipsoid(st(d + s, 7.21f, 0.10f), {0.05f, 0.055f, 0.055f}, 14, plain(dull(white, 0.4f)));
		}
		// Two wheels, one behind the other
		gear(k, side, {{st(13.55f, 2.0f, -0.10f), st(13.45f, 2.18f, -1.95f)}, {st(14.35f, 2.0f, -0.10f), st(14.58f, 2.18f, -1.95f)}}, 0.47f, 0.30f, false, under);
	});
	gear(k, 1.0f, st(7.2f, 0.0f, -0.85f), st(7.35f, 0.0f, -2.08f), 0.34f, 0.20f, true, under);

	Canopy c;
	c.crown = {{3.41f, 0.505f}, {3.75f, 0.80f}, {4.25f, 1.19f}, {4.8f, 1.48f}, {5.4f, 1.65f}, {6.2f, 1.715f}, {7.29f, 1.665f}};
	c.shape = 2.35f;
	c.bulge = 1.03f;
	const Skin roof = canopySkin(hull, c);
	Glasshouse g;
	g.shape = [&roof](float s, float e) { return roof.spot(-s, e); };
	g.rows = {3.41f, 3.50f, 4.98f, 5.09f, 5.92f, 6.03f, 6.55f, 6.75f, 7.29f};
	g.edges = {0.0f, 0.13f, 2.75f, 2.95f, 4.1f, 5.62f, 6.0f};
	g.glazed = [](float s, float e) {
		if (s > 3.50f && s < 4.98f) return (e > 0.13f && e < 2.75f) || (e > 2.95f && e < 5.62f);
		return (s > 5.09f && s < 5.92f && e > 2.95f && e < 5.62f) || (s > 6.03f && s < 6.55f && e > 4.1f && e < 5.62f);
	};
	g.room0 = 3.41f; g.room1 = 6.75f;
	g.middle = 0.4f;
	g.tint = hexColor(0x8E9A7C);
	g.frame = skinPaint(one);
	g.skin = section;
	glasshouse(k, g);
	Cabin in;
	in.front = 3.80f; in.back = 6.72f;
	in.seat = 5.28f; in.eye = 1.20f;
	in.half = 0.97f; in.top = 1.60f; in.shelf = 0.70f;
	in.wall = hexColor(0x5C7E7C); in.helmet = hexColor(0xE2E4E0);
	in.sight = true;
	cabin(k, in);
	if (k.distant) k.info.eye = k.at(in.seat, -0.47f, in.eye);

	MeshBuilder& b = k.body;
	b.tube(st(0.02f, 0.0f, -0.455f), st(0.20f, 0.0f, -0.45f), 0.010f, 0.022f, 10, steelPaint(hexColor(0x8E9498)));
	if (!k.distant) {
		hatch(b, onSpine(hull, 11.0f, 12.4f, 0.42f), section);
		hatch(b, onSpine(hull, 21.75f, 21.98f, 2.4f), section);
		b.ellipsoid(st(9.1f, 0.0f, 1.70f), {0.30f, 0.07f, 0.09f}, 18, plain(skinPaint(one)));
		blade(b, 10.2f, 0.0f, 1.54f, 0.34f, 0.22f, kDark);
		blade(b, 14.0f, 0.0f, 1.12f, 0.30f, 0.16f, kDark);
		blade(b, 9.4f, 0.0f, -0.81f, 0.30f, 0.20f, kDark);
		blade(b, 5.0f, 0.0f, -1.0f, 0.26f, 0.16f, hexColor(0xD0D4D2));
		beacon(b, st(8.0f, 0.0f, 1.68f), hexColor(0xFF3020));
		beacon(b, st(11.2f, 0.0f, -0.62f), hexColor(0xFF3020));
		b.tube(st(3.9f, -1.12f, 0.36f), st(3.0f, -1.10f, 0.36f), 0.05f, 0.035f, 14, skinPaint(two)); // refuelling probe, folded beside the cabin
		b.ellipsoid(st(2.98f, -1.10f, 0.36f), {0.09f, 0.05f, 0.05f}, 14, plain(steelPaint(hexColor(0xA7A9A8))));
	}
	nozzles(k, d + 19.4f, 1.32f, -0.12f, 0.42f);
	k.info.wingtips = {k.at(d + 16.4f, 7.21f, 0.10f), k.at(d + 16.4f, -7.21f, 0.10f)};
	k.info.rails = {k.at(d + 12.4f, 3.95f, -0.7f), k.at(d + 12.4f, -3.95f, -0.7f)};
	k.info.gun = k.at(7.2f, 1.6f, 0.30f);
	k.info.ground = -2.42f;
}

// ---- B-2A -----------------------------------------------------------------------------------------
// 21.03 m long, span 52.43 m, height 5.18 m. Every edge runs along one of two directions, 33 degrees from straight across.

void buildB2(Craft& k) {
	const Color top = hexColor(0x4B535A), under = hexColor(0x535B61), rim = hexColor(0x666F75);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return (n.z < -0.1f ? under : top) * (1.0f + 0.05f * noise2(p.x * 0.35f, p.y * 0.35f, 2)); };
	const SkinFn wingPaint = [=](const SkinSpot& q) { return skinPaint(q.u < 0.035f || q.u > 0.98f ? rim : tone(q.p, q.n), 0.50f, 0.12f); };
	const PaintFn section = bodyPaint(tone, 0.50f, 0.12f);
	constexpr float lean = 0.6494f; // tan 33
	Foil wing;
	wing.st = {ws(0.0f, 0.0f, 0.0f, 20.60f, 0.120f), ws(2.533f, 3.9f, 0.0f, 15.535f, 0.118f), ws(5.494f, 8.46f, 0.02f, 15.536f, 0.070f), ws(11.170f, 17.2f, 0.05f, 4.184f, 0.105f), ws(14.917f, 22.97f, 0.08f, 4.184f, 0.092f), ws(17.015f, 26.20f, 0.09f, 0.06f, 0.09f)};
	auto chordAt = [](float y) { return 20.60f - 2.0f * lean * y; };
	// The middle of the wing swells up around the crew. It is a skin of its own, so that windows and bays can be cut out of it.
	constexpr float reach = 2.45f, bay0 = 7.4f, bay1 = 13.2f, bayHalf = 1.56f, glass0 = 3.2f, glass1 = 7.0f;
	auto swell = [](float s) {
		static const Vec2 line[] = {{1.6f, 0.0f}, {2.6f, 0.05f}, {3.4f, 0.24f}, {4.2f, 0.62f}, {5.0f, 0.93f}, {6.0f, 1.08f}, {7.4f, 1.08f}, {9.0f, 0.93f}, {11.0f, 0.62f}, {13.5f, 0.27f}, {16.5f, 0.04f}, {18.0f, 0.0f}};
		if (s <= line[0].x || s >= line[11].x) return 0.0f;
		size_t i = 0;
		while (i + 2 < std::size(line) && line[i + 1].x < s) ++i;
		return lerpf(line[i].y, line[i + 1].y, smooth01((s - line[i].x) / (line[i + 1].x - line[i].x)) * 0.5f + 0.5f * (s - line[i].x) / (line[i + 1].x - line[i].x));
	};
	auto height = [&](float s, float y, float e) {
		const float u = clampf((s - lean * y) / chordAt(y), 0.0f, 1.0f), r = y / 2.4f;
		// The nose is a sharp beak; further out the leading edge gets its round shape back.
		const float beak = lerpf(std::sqrt(saturate(u / 0.16f)), 1.0f, smoothstep(0.8f, reach, y));
		return wing.spot(y / 3.9f, u, e).z * beak + (e > 0.0f ? swell(s) * std::pow(std::max(0.0f, 1.0f - r * r), 1.3f) : 0.0f);
	};
	Skin centre;
	for (const float s : {0.02f, 0.06f, 0.14f, 0.28f, 0.45f, 0.7f, 1.0f, 1.3f, 1.592f, 1.65f, 1.75f, 1.95f, 2.3f, 2.8f, glass0, 3.6f, 4.0f, 4.4f, 4.8f, 5.2f, 5.7f, 6.3f, glass1, bay0, 8.4f, 9.6f, 11.0f, 12.2f, bay1, 14.4f, 15.8f, 17.2f, 18.2f, 19.0f, 19.4f, 19.8f, 20.2f, 20.45f, 20.58f}) {
		const float w = std::min(reach, std::min(s, 20.60f - s) / lean), edge = w < reach ? 0.985f * w : w, bay = std::min(bayHalf, 0.637f * w);
		centre.ribs.push_back(rib(s, {{0.0f, height(s, 0.0f, 1.0f)}, {0.33f * w, height(s, 0.33f * w, 1.0f)}, {0.66f * w, height(s, 0.66f * w, 1.0f)}, {edge, height(s, edge, 1.0f)}, {w < reach ? w : reach - 0.03f, 0.0f}, {edge, height(s, edge, -1.0f)}, {0.5f * (edge + bay), height(s, 0.5f * (edge + bay), -1.0f)}, {bay, height(s, bay, -1.0f)}, {0.0f, height(s, 0.0f, -1.0f)}}, 1.0f));
	}
	centre.creases = (1U << 3) | (1U << 5);
	centre.cuts = {-glass0, -glass1, -bay0, -bay1};
	const SkinFn centrePaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > bay0 && s < bay1 && q.u > 7.0f) return hole();
		if (s > glass0 && s < glass1 && q.u < 2.0f) return hole();
		return skinPaint(s - lean * q.p.y < 0.45f || 20.60f - s - lean * q.p.y < 0.35f ? rim : tone(q.p, q.n), 0.50f, 0.12f);
	};
	const Paint pale = dull(hexColor(0xC4C9C9), 0.5f), burnt = hot(hexColor(0x5E554C), 0.5f);
	// The engines lie on top of the wing, two on each side, behind toothed intakes.
	const Section mouth{-6.55f, 4.35f, 0.93f, 1.34f, 0.47f, 0.34f, 3.6f, -0.35f, 0.0f, 0.0f, -0.75f};
	const std::vector<Section> duct = {mouth, {-7.6f, 4.35f, 0.90f, 1.50f, 0.60f, 0.5f, 3.2f, -0.1f, 0.0f, 0.0f, -0.2f}, {-9.6f, 4.35f, 0.80f, 1.56f, 0.64f, 0.5f, 3.0f}, {-12.0f, 4.35f, 0.62f, 1.52f, 0.54f, 0.5f, 3.0f}, {-14.4f, 4.35f, 0.38f, 1.45f, 0.42f, 0.4f, 3.2f}, {-16.1f, 4.35f, 0.25f, 1.38f, 0.30f, 0.25f, 4.0f}};
	auto deck = [&](float s, float y, float lift) { // a point on top of the wing
		const float chord = y < 3.9f ? chordAt(y) : 15.535f;
		Vec3 p = wing.spot(y < 3.9f ? y / 3.9f : 1.0f + (y - 3.9f) / 4.56f, clampf((s - lean * y) / chord, 0.0f, 1.0f), 1.0f);
		p.z += lift;
		return p;
	};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(centre, 0.24f, 6.0f, centrePaint);
		b.foil(wing, 0.62f, 2.0f, 0.0f, 1.0f, 12.0f, 28.0f, wingPaint);
		b.foil(wing, 2.0f, 2.10f, 0.0f, 1.0f, 3.0f, 28.0f, wingPaint);
		b.foil(wing, 2.10f, 2.94f, 0.0f, 0.86f, 16.0f, 26.0f, wingPaint);
		b.foil(wing, 2.94f, 3.04f, 0.0f, 1.0f, 3.0f, 26.0f, wingPaint);
		b.foil(wing, 3.04f, 3.94f, 0.0f, 0.74f, 14.0f, 24.0f, wingPaint);
		b.foil(wing, 3.94f, 5.0f, 0.0f, 1.0f, 12.0f, 24.0f, wingPaint);
		k.flap(wing, 2.10f, 2.94f, 0.86f, side, Drive::Elevator, 0.32f, 0.10f, 0.0f, wingPaint);
		k.flap(wing, 3.04f, 3.34f, 0.74f, side, Drive::Elevator, 0.26f, 0.22f, 0.0f, wingPaint);
		k.flap(wing, 3.34f, 3.64f, 0.74f, side, Drive::Flap, 0.14f, 0.34f, 0.0f, wingPaint);
		k.flap(wing, 3.64f, 3.94f, 0.74f, side, Drive::Flap, 0.0f, 0.22f, 0.40f, wingPaint); // the wing has no fins: drag at the tips turns it
		b.loft(duct, b.parts(8.0f), b.parts(64.0f), section, false, false);
		intake(b, mouth, {-9.2f, 4.35f, 0.62f, 0.95f, 0.42f, 0.42f, 2.6f}, rim, 0.05f);
		// The exhaust leaves through a wide slot and runs along a deck of heat-proof tiles, where it cools.
		{
			const Section& end = duct.back();
			const int n = std::max(16, b.parts(64.0f));
			for (int i = 0; i < n; ++i) {
				const float a0 = kTau * static_cast<float>(i) / static_cast<float>(n), a1 = kTau * static_cast<float>(i + 1) / static_cast<float>(n);
				auto in = [&](float a, float depth) { const Vec3 p = end.at(a), c(end.x, end.y, end.z + 0.05f); return c + (p - c) * 0.93f + Vec3(depth, 0.0f, 0.0f); };
				b.quad(end.at(a0), end.at(a1), in(a1, 0.0f), in(a0, 0.0f), {-1.0f, 0.0f, 0.0f}, burnt);
				b.quad(in(a0, 0.0f), in(a1, 0.0f), in(a1, 1.1f), in(a0, 1.1f), Vec3(end.x, end.y, end.z + 0.05f) - in(0.5f * (a0 + a1), 0.0f), hot(hexColor(0x2A2422), 0.6f));
				b.tri(Vec3(end.x + 1.1f, end.y, end.z + 0.05f), in(a0, 1.1f), in(a1, 1.1f), {-1.0f, 0.0f, 0.0f}, lamp_(hexColor(0xE0581E), 0.06f));
			}
			const int ny = k.distant ? 4 : 12, ns = k.distant ? 2 : 6;
			for (int i = 0; i < ny; ++i)
				for (int j = 0; j < ns; ++j) {
					auto at = [&](int p, int q) { // the tiles end along the trailing edge
						const float y = lerpf(3.02f, 5.68f, static_cast<float>(p) / static_cast<float>(ny)), back = (y < 3.9f ? 20.60f - lean * y : 18.068f + lean * (y - 3.9f)) - 0.42f;
						return deck(lerpf(15.9f, back, static_cast<float>(q) / static_cast<float>(ns)), y, 0.012f);
					};
					b.quad(at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), {-0.1f, 0.0f, 1.0f}, hot(lerp(hexColor(0x6E5F50), hexColor(0x77736C), static_cast<float>(j) / static_cast<float>(ns)) * (0.86f + 0.22f * latticeHash(i, j, 52)), 0.5f));
				}
		}
		trimmings(k, b, wing, 3.1f, side);
		if (!k.distant) {
			for (int i = 0; i < 4; ++i) b.box(st(6.72f + 0.05f * static_cast<float>(i), 3.35f + 0.66f * static_cast<float>(i), 0.60f), {0.20f, 0.012f, 0.10f}, dull(hexColor(0x15181A), 0.9f)); // where slow air is led away below the intake
			badge(b, onFoil(wing, 2.62f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 1.10f, true, hexColor(0x2C3236));
			stencil(b, "LF", onFoil(wing, 3.25f, 0.30f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.80f, hexColor(0x2C3236));
			hatches(b, centre, section, {{2.0f, 2.7f, 0.5f, 1.7f}, {2.2f, 3.0f, 5.4f, 6.4f}, {5.2f, 6.2f, 5.4f, 6.6f}, {7.6f, 8.8f, 0.4f, 1.6f}, {9.3f, 10.6f, 0.4f, 1.6f}, {11.2f, 12.6f, 0.4f, 1.6f}, {13.4f, 14.8f, 0.4f, 1.6f}, {15.4f, 16.8f, 0.4f, 1.6f}, {13.7f, 15.0f, 7.1f, 7.9f}, {15.6f, 16.9f, 7.1f, 7.9f}, {8.0f, 9.4f, 5.3f, 6.6f}, {10.2f, 11.8f, 5.3f, 6.6f}, {14.0f, 15.6f, 5.3f, 6.6f}});
			hatches(b, duct, section, {{8.0f, 9.2f, 50.0f, 84.0f}, {8.0f, 9.2f, 96.0f, 130.0f}, {9.8f, 11.3f, 48.0f, 84.0f}, {9.8f, 11.3f, 96.0f, 132.0f}, {11.9f, 13.4f, 48.0f, 84.0f}, {11.9f, 13.4f, 96.0f, 132.0f}, {14.0f, 15.4f, 50.0f, 84.0f}, {14.0f, 15.4f, 96.0f, 130.0f}});
			hatches(b, wing, 1.0f, section, {{1.55f, 1.80f, 0.12f, 0.20f}, {1.62f, 1.88f, 0.30f, 0.40f}, {1.62f, 1.90f, 0.54f, 0.64f}, {1.66f, 1.92f, 0.76f, 0.86f}, {2.14f, 2.30f, 0.14f, 0.24f}, {2.20f, 2.40f, 0.44f, 0.56f}, {2.24f, 2.44f, 0.68f, 0.80f}, {2.52f, 2.72f, 0.12f, 0.24f}, {2.60f, 2.80f, 0.62f, 0.78f}, {3.10f, 3.26f, 0.42f, 0.64f}, {3.40f, 3.58f, 0.18f, 0.40f}, {3.66f, 3.86f, 0.40f, 0.64f}, {4.10f, 4.34f, 0.30f, 0.60f}});
			hatches(b, wing, -1.0f, section, {{0.80f, 1.10f, 0.10f, 0.18f}, {0.84f, 1.20f, 0.66f, 0.76f}, {1.20f, 1.46f, 0.14f, 0.22f}, {1.78f, 1.96f, 0.16f, 0.26f}, {1.30f, 1.62f, 0.72f, 0.82f}, {1.76f, 1.95f, 0.66f, 0.80f}, {2.16f, 2.36f, 0.16f, 0.30f}, {2.20f, 2.42f, 0.50f, 0.66f}, {2.55f, 2.78f, 0.24f, 0.44f}, {3.10f, 3.32f, 0.20f, 0.46f}, {3.44f, 3.70f, 0.24f, 0.50f}});
			hinges(b, wing, 2.13f, 2.92f, 0.86f, 9, dull(kDark, 0.6f));
			hinges(b, wing, 3.06f, 3.92f, 0.74f, 10, dull(kDark, 0.6f));
			jacks(b, wing, {2.30f, 2.52f, 2.74f}, 0.87f, -1.0f, 1.3f, skinPaint(under, 0.50f, 0.12f), 0.085f, 0.10f);
			jacks(b, wing, {3.12f, 3.26f, 3.42f, 3.56f, 3.72f, 3.86f}, 0.75f, -1.0f, 0.80f, skinPaint(under, 0.50f, 0.12f), 0.055f, 0.07f);
			spars(b, wing, 1.36f, 1.98f, {0.24f, 0.70f}, 0.24f, 0.008f);
			spars(b, wing, 2.12f, 3.92f, {0.12f, 0.38f, 0.72f}, 0.24f, 0.008f);
			louvres(b, onLoft(duct, 15.55f, 15.95f, 1.0f, 1.5f), 6, section, 0.012f);
			for (const float u : {5.4f, 6.2f}) probe(b, centre.spot(-1.45f, u), centre.normal(-1.45f, u), 0.10f);
			for (const float v : {0.75f, 1.6f}) b.ellipsoid(wing.spot(v, 0.03f, -1.0f), {0.09f, 0.08f, 0.05f}, 16, plain({hexColor(0x15191D), 0.3f, 0.06f}));
		}
		// Bays: a drum in each turns the bombs to the open door.
		weaponBay(k, b, side, centre, bay0, bay1, 0.55f, 0, Store::Jdam, under, pale);
		if (!k.distant) {
			const float mid = 0.5f * (bay0 + bay1), y = 0.80f, z = -0.30f;
			b.tube(st(mid - 2.4f, y, z), st(mid + 2.4f, y, z), 0.15f, 0.15f, 28, dull(hexColor(0x8E9598), 0.5f));
			for (const float s : {-1.9f, -0.62f, 0.62f, 1.9f}) b.tube(st(mid + s - 0.05f, y, z), st(mid + s + 0.05f, y, z), 0.215f, 0.215f, 28, steelPaint(hexColor(0x6E7276), 0.45f));
			for (const float s : {-2.5f, 2.5f}) b.box(st(mid + s, y, 0.14f), {0.05f, 0.12f, 0.46f}, pale);
			for (int i = 0; i < 4; ++i) {
				const float a = kPi * (0.25f + 0.5f * static_cast<float>(i));
				buildStore(b, Store::Jdam, st(mid, y + std::cos(a) * 0.46f, z + std::sin(a) * 0.46f));
			}
		}
		gear(k, side, {{st(12.05f, 6.1f, -0.30f), st(11.72f, 6.1f, -2.34f)}, {st(12.85f, 6.1f, -0.30f), st(13.06f, 6.1f, -2.34f)}}, 0.54f, 0.36f, true, under);
	});
	gear(k, 1.0f, st(4.9f, 0.0f, -0.75f), st(4.7f, 0.0f, -2.42f), 0.46f, 0.28f, true, under);

	Glasshouse g;
	g.shape = [&centre](float s, float e) { return centre.spot(-s, e); };
	g.rows = {glass0, 3.62f, 4.62f, 4.74f, 5.72f, 5.84f, 6.4f, glass1};
	g.edges = {0.0f, 0.045f, 0.98f, 1.08f, 1.80f, 2.0f};
	g.glazed = [](float s, float e) { return (s > 3.62f && s < 4.62f && e > 0.045f && e < 0.98f) || (s > 3.62f && s < 4.62f && e > 1.08f && e < 1.80f) || (s > 4.74f && s < 5.72f && e > 1.08f && e < 1.80f); };
	g.room0 = 3.5f; g.room1 = 6.45f;
	g.middle = 0.8f;
	g.tint = hexColor(0x7F8C78);
	g.frame = skinPaint(rim, 0.55f);
	g.skin = section;
	glasshouse(k, g);
	Cabin in;
	in.front = 3.95f; in.back = 6.42f;
	in.seat = 5.15f; in.eye = 1.70f;
	in.half = 1.12f; in.top = 2.04f; in.shelf = 1.17f;
	in.wall = hexColor(0x4A5154); in.helmet = hexColor(0xC9CCC8);
	in.engines = 4;
	in.office = Office::B2; in.board = hexColor(0x454C50);
	cabin(k, in);
	if (k.distant) k.info.eye = k.at(in.seat, -0.47f, in.eye);
	if (!k.distant) {
		MeshBuilder& b = k.body;
		receptacle(b, onSpine(centre, 7.6f, 8.5f, 0.28f), top);
		beacon(b, centre.spot(-9.2f, 0.0f), hexColor(0xFF3020));
		beacon(b, st(6.6f, 0.0f, height(6.6f, 0.0f, -1.0f)), hexColor(0xFF3020));
		hatch(b, onSpine(centre, 18.3f, 20.1f, 0.62f), section, 0.14f); // the tail tip, which damps gusts
		for (int i = 0; i < 3; ++i) hatch(b, onSpine(centre, 9.6f + 1.6f * static_cast<float>(i), 10.9f + 1.6f * static_cast<float>(i), 0.32f), section, 0.14f);
	}
	k.info.nozzles = {k.at(16.6f, 4.35f, 0.42f), k.at(16.6f, -4.35f, 0.42f)};
	k.info.nozzleRadius = 0.34f;
	k.info.reheat = false;
	k.info.wingtips = {k.at(17.1f, 26.1f, 0.09f), k.at(17.1f, -26.1f, 0.09f)};
	k.info.rails = {k.at(8.0f, 0.8f, -1.4f), k.at(8.0f, -0.8f, -1.4f)};
	k.info.racks = {k.at(10.3f, 0.8f, -1.15f), k.at(10.3f, -0.8f, -1.15f)};
	k.info.gun = k.at(0.8f, 0.0f, -0.35f);
	k.info.ground = -2.88f;
}

#include "SgAircraftEast.h"
#include "SgAircraftWest.h"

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
	case ModelId::B2: return {21.03f, 52.43f, 5.18f};
	case ModelId::F14: return {19.10f, 19.54f, 4.88f};
	case ModelId::Su34: return {23.34f, 14.70f, 6.09f};
	case ModelId::MiG25: return {23.82f, 14.02f, 6.10f};
	case ModelId::MiG23: return {16.70f, 13.97f, 4.82f}; // wings spread
	case ModelId::MirageF1: return {15.30f, 9.32f, 4.50f}; // over the missiles at its tips
	case ModelId::MiG21: return {15.76f, 7.15f, 4.10f};
	case ModelId::Su24: return {24.53f, 17.64f, 6.19f}; // wings spread
	case ModelId::Mirage2000: return {14.36f, 9.13f, 5.20f};
	case ModelId::Rafale: return {15.27f, 10.90f, 5.34f}; // the same
	case ModelId::F18: return {17.07f, 12.31f, 4.66f}; // the same
	case ModelId::F35: return {15.70f, 10.67f, 4.38f};
	case ModelId::A10: return {16.26f, 17.53f, 4.47f};
	case ModelId::F4: return {19.20f, 11.70f, 5.02f};
	case ModelId::Gripen: return {14.10f, 8.40f, 4.50f};
	default: return {};
	}
}

bool buildAircraft(ModelId id, AircraftMeshes& out) {
	struct Type { ModelId id; void (*build)(Craft&); float cg; };
	static const Type types[] = {
		{ModelId::F16C, buildF16, 8.75f}, {ModelId::Typhoon, buildTyphoon, 9.1f}, {ModelId::F15E, buildF15, 11.2f}, {ModelId::F22A, buildF22, 10.6f}, {ModelId::Su57, buildSu57, 11.4f},
		{ModelId::MiG29, buildMig29, 10.1f}, {ModelId::Su35, buildSu35, 12.6f}, {ModelId::MiG31, buildMig31, 13.2f}, {ModelId::Tu95, buildTu95, 23.6f}, {ModelId::S70, buildS70, 7.6f}, {ModelId::Su25, buildSu25, 7.6f},
		{ModelId::B2, buildB2, 11.2f}, {ModelId::F14, buildF14, 11.3f}, {ModelId::Su34, buildSu34, 13.4f},
		{ModelId::MiG25, buildMig25, 13.6f}, {ModelId::MiG23, buildMig23, 9.3f}, {ModelId::MirageF1, buildMirageF1, 8.4f}, {ModelId::MiG21, buildMig21, 8.2f}, {ModelId::Su24, buildSu24, 13.2f}, {ModelId::Mirage2000, buildMirage2000, 8.3f}, {ModelId::Rafale, buildRafale, 8.9f}, {ModelId::F18, buildF18, 9.9f}, {ModelId::F35, buildF35, 8.8f}, {ModelId::A10, buildA10, 7.3f}, {ModelId::F4, buildF4, 10.6f}, {ModelId::Gripen, buildGripen, 8.1f},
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
