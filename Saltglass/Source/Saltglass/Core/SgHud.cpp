#include "SgHud.h"

#include <cstdio>

#include "SgNoise.h"

namespace sg {

namespace ink {
const Color ivory = hexColor(0xF3E9D6), saffron = hexColor(0xFFB84D), teal = hexColor(0x86DCD0), vermilion = hexColor(0xFF6A4D), night = hexColor(0x0B161C), dim = hexColor(0x8FA3A6);
}
using namespace ink;

namespace {

constexpr float kDeg = kDegToRad;

std::string num(float v) {
	char b[24];
	std::snprintf(b, sizeof b, "%d", static_cast<int>(std::round(static_cast<double>(v))));
	return b;
}
std::string km(float metres) {
	char b[24];
	if (metres < 1000.0f) std::snprintf(b, sizeof b, "%d m", static_cast<int>(metres / 10.0f) * 10);
	else std::snprintf(b, sizeof b, "%.1f km", static_cast<double>(metres) / 1000.0);
	return b;
}
std::string upper(std::string s) {
	for (char& ch : s)
		if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
	return s;
}

struct Hud {
	DrawList& d;
	const World& w;
	const Mission* m;
	const CameraView& cam;
	const HudState& st;
	Vec2 c;
	const Unit& p;

	Vec2 toCanvas(const Vec2& at) const { return Vec2(c.x + at.x * c.x, c.y + at.y * c.y); }
	bool place(const Vec3& world, Vec2& at) const {
		Vec2 ndc;
		if (!cam.project(world, ndc)) return false;
		at = toCanvas(ndc);
		return std::fabs(ndc.x) < 1.06f && std::fabs(ndc.y) < 1.06f;
	}
	// Direction on screen towards something that may be behind us.
	Vec2 bearing(const Vec3& world) const {
		const Vec3 v = cam.rot.unrotate(world - cam.pos);
		return normalize(Vec2(v.y, -v.z));
	}

	void scale(float radius, float mid, float dirSign, float value, float step, float labelEvery, float perStep, float mark, const char* unit) const {
		// A tick scale that slides past a fixed window.
		const float half = 38.0f * kDeg;
		d.arc(c, radius, mid - half, mid + half, night.alpha(0.35f), 5.0f);
		d.arc(c, radius, mid - half, mid + half, ivory.alpha(0.55f), 1.6f);
		const float first = std::ceil((value - half / perStep * step) / step) * step;
		for (float v = first; v <= value + half / perStep * step; v += step) {
			if (v < -0.5f) continue;
			const float a = mid + dirSign * (v - value) / step * perStep, edge = 1.0f - smoothstep(0.72f, 1.0f, std::fabs(a - mid) / half);
			const bool major = std::fabs(std::fmod(v + 0.5f, labelEvery)) < 1.0f;
			const Vec2 dir = dirFromAngle(a);
			d.line(c + dir * radius, c + dir * (radius + (major ? 13.0f : 7.0f)), ivory.alpha(0.75f * edge), 1.5f);
			if (major && std::fabs(a - mid) > 0.27f) label(d, c.x + dir.x * (radius + 34.0f), c.y + dir.y * (radius + 26.0f), num(v), Font::Data, 16.0f, ivory.alpha(0.85f * edge), Align::Center);
		}
		if (mark > 0.0f) { // a limit on the scale, such as a radar ceiling
			const float a = clampf(mid + dirSign * (mark - value) / step * perStep, mid - half, mid + half);
			d.band(c, radius - 9.0f, radius + 15.0f, a - 0.012f, a + 0.012f, vermilion);
		}
		const float x = c.x + (dirSign > 0.0f ? -1.0f : 1.0f) * (radius + 62.0f);
		d.rect(x - 52.0f, c.y - 19.0f, 104.0f, 38.0f, night.alpha(0.55f));
		d.line({x - 52.0f, c.y + 19.0f}, {x + 52.0f, c.y + 19.0f}, saffron.alpha(0.9f), 2.0f);
		label(d, x, c.y, num(value), Font::DataBold, 27.0f, ivory, Align::Center);
		label(d, x, c.y + 34.0f, unit, Font::Data, 15.0f, ivory.alpha(0.9f), Align::Center);
	}

	// The head-up display: every line has its place in the world or on the glass, measured in radians from the line of flight.
	bool onGlass() const { return st.seated && modelInfo(airframe(w.kit.frame).model).sight.x > 0.0f; }
	void combiner() const {
		const Vec2 glass = modelInfo(airframe(w.kit.frame).model).sight;
		const Color g = hexColor(0x7DFF9A), soft = g.alpha(0.80f);
		Vec2 b, r, u;
		if (!cam.project(p.pos + p.forward() * 3000.0f, b) || !cam.project(p.pos + p.rot.rotate(Vec3(3000.0f, 300.0f, 0.0f)), r) || !cam.project(p.pos + p.rot.rotate(Vec3(3000.0f, 0.0f, -300.0f)), u)) return;
		b = toCanvas(b);
		const Vec2 ex = (toCanvas(r) - b) * 10.0f, ey = (toCanvas(u) - b) * 10.0f; // canvas units for one radian to the right, and down
		auto at = [&](float x, float y) { return b + ex * x + ey * y; };
		const float half = glass.x * 0.90f, top = -glass.y + 0.012f, low = 0.195f;
		auto stroke = [&](const Vec2& p0, const Vec2& p1, const Color& col, float wide) { d.line(at(p0.x, p0.y), at(p1.x, p1.y), night.alpha(0.35f * col.a), wide + 2.2f); d.line(at(p0.x, p0.y), at(p1.x, p1.y), col, wide); };
		auto seen = [&](const Vec2& q) { return std::fabs(q.x) < half && q.y > top + 0.026f && q.y < low; };
		// Heading: a tape along the top of the glass
		const float yaw = std::atan2(p.forward().y, p.forward().x), perDeg = half / 24.0f;
		const float course = std::fmod(yaw / kDeg + 90.0f + 720.0f, 360.0f); // north is up on the chart
		for (int i = -5; i <= 5; ++i) {
			const float mark = (std::floor(course / 5.0f) + static_cast<float>(i)) * 5.0f, x = (mark - course) * perDeg;
			if (std::fabs(x) > half * 0.96f) continue;
			const int deg = (static_cast<int>(std::round(mark)) + 360) % 360;
			stroke({x, top + 0.020f}, {x, top + (deg % 10 == 0 ? 0.013f : 0.016f)}, soft, 1.6f);
			static const char* names[4] = {"N", "E", "S", "W"};
			if (deg % 10 == 0 && std::fabs(x) < half * 0.88f) { const Vec2 q = at(x, top + 0.004f); label(d, q.x, q.y, deg % 90 == 0 ? names[deg / 90] : num(static_cast<float>(deg / 10)), Font::DataBold, 15.0f, g, Align::Center); }
		}
		stroke({-0.004f, top + 0.029f}, {0.0f, top + 0.022f}, g, 1.8f);
		stroke({0.004f, top + 0.029f}, {0.0f, top + 0.022f}, g, 1.8f);
		// The horizon and the ladder lie on the real sky
		const Vec3 f = p.forward(), flat = normalize(Vec3(f.x, f.y, 0.0f), Vec3(1.0f, 0.0f, 0.0f)), side(-flat.y, flat.x, 0.0f);
		for (int i = -17; i <= 17; ++i) {
			const float e = static_cast<float>(i) * 5.0f * kDeg;
			auto spot = [&](float x, Vec2& q) {
				const Vec3 v = p.rot.unrotate(flat * std::cos(e) + Vec3(0.0f, 0.0f, std::sin(e)) + side * x);
				if (v.x < 0.3f) return false;
				q = {v.y / v.x, -v.z / v.x};
				return true;
			};
			for (const float s : {-1.0f, 1.0f}) {
				Vec2 in, out;
				const float a0 = half * 0.26f, a1 = half * (i == 0 ? 0.92f : 0.56f);
				if (!spot(s * a0, in) || !spot(s * a1, out) || !seen(in) || !seen(out)) continue;
				if (i < 0) for (int k = 0; k < 3; ++k) stroke(lerp(in, out, static_cast<float>(k) / 3.0f), lerp(in, out, (static_cast<float>(k) + 0.6f) / 3.0f), soft, 1.6f);
				else stroke(in, out, i == 0 ? g : soft, i == 0 ? 2.0f : 1.6f);
				if (i == 0) continue;
				const Vec2 across = normalize(out - in), down(-across.y * s, across.x * s);
				stroke(in, in + down * (i > 0 ? 0.006f : -0.006f), soft, 1.6f);
				const Vec2 n = out + across * 0.012f;
				if (seen(n)) { const Vec2 q = at(n.x, n.y); label(d, q.x, q.y, num(std::fabs(static_cast<float>(i) * 5.0f)), Font::Data, 13.0f, soft, Align::Center); }
			}
		}
		// Speed and height stand beside the glass, each with its scale
		const float mid = 0.045f;
		auto tape = [&](float s, float value, float step, const char* name, const char* unit) {
			const float x = s * (glass.x + 0.016f), tall = 0.095f, per = 0.0155f;
			stroke({x, mid - tall}, {x, mid + tall}, soft, 1.6f);
			for (float v = std::ceil(value / step - tall / per) * step; v <= value + tall / per * step; v += step) {
				if (v < -0.5f) continue;
				const float y = mid - (v - value) / step * per;
				const bool major = std::fabs(std::fmod(v + 0.5f, step * 5.0f)) < 1.0f;
				if (std::fabs(y - mid) < 0.024f) continue; // the box with the number is there
				stroke({x, y}, {x + s * (major ? 0.012f : 0.007f), y}, soft, 1.6f);
				if (major && std::fabs(y - mid) > 0.060f) { const Vec2 q = at(x + s * 0.017f, y); label(d, q.x, q.y, num(v), Font::Data, 14.0f, soft, s > 0.0f ? Align::Left : Align::Right); }
			}
			const Vec2 q = at(x + s * 0.016f, mid);
			const float wide = 88.0f, x0 = s > 0.0f ? q.x : q.x - wide;
			d.rect(x0, q.y - 17.0f, wide, 34.0f, night.alpha(0.55f));
			d.polyline({{x0, q.y - 17.0f}, {x0 + wide, q.y - 17.0f}, {x0 + wide, q.y + 17.0f}, {x0, q.y + 17.0f}}, g, 1.8f, true);
			label(d, x0 + wide - 9.0f, q.y, num(value), Font::DataBold, 25.0f, g, Align::Right);
			label(d, x0 + wide * 0.5f, q.y - 29.0f, name, Font::DataBold, 14.0f, g, Align::Center);
			label(d, x0 + wide * 0.5f, q.y + 29.0f, unit, Font::Data, 13.0f, soft, Align::Center);
		};
		const float ground = p.pos.z - w.scenery.terrain.surface(p.pos.x, p.pos.y);
		tape(-1.0f, p.speed * 3.6f, 20.0f, "SPEED", "KM/H");
		tape(1.0f, p.pos.z, 20.0f, "ALT", ground < 1200.0f && ground < p.pos.z - 15.0f ? ("GND " + num(ground)).c_str() : "M");
		if (m && m->ceiling > 0.0f && p.pos.z > m->ceiling - 150.0f) { const Vec2 q = at(glass.x + 0.016f, mid + 0.112f); label(d, q.x, q.y, "CEILING " + num(m->ceiling), Font::DataBold, 14.0f, vermilion); }
		// The lower corners: load and missiles on the left, the target on the right
		char load[16];
		std::snprintf(load, sizeof load, "%.1f G", static_cast<double>(p.load));
		const Vec2 l0 = at(-half * 0.94f, 0.225f), r0 = at(half * 0.94f, 0.225f);
		label(d, l0.x, l0.y, load, Font::DataBold, 15.0f, g);
		label(d, l0.x, l0.y + 19.0f, "MSL " + num(static_cast<float>(w.kit.darts)), Font::DataBold, 15.0f, g);
		if (const Unit* t = w.live(w.kit.target)) {
			label(d, r0.x, r0.y, km(distance(t->aim(), p.pos)), Font::DataBold, 15.0f, g, Align::Right);
			label(d, r0.x, r0.y + 19.0f, w.kit.dart.locked() ? "LOCK" : "TGT", Font::DataBold, 15.0f, w.kit.dart.locked() ? saffron : g, Align::Right);
		}
	}

	void dial() const {
		if (st.instruments) return;
		if (onGlass()) return combiner();
		const float r = 236.0f;
		const float ground = p.pos.z - w.scenery.terrain.surface(p.pos.x, p.pos.y);
		scale(r, kPi, 1.0f, p.speed * 3.6f, 50.0f, 200.0f, 5.2f * kDeg, 0.0f, "KM/H");
		scale(r, 0.0f, -1.0f, p.pos.z, 50.0f, 200.0f, 5.2f * kDeg, m ? m->ceiling : 0.0f, ground < 1200.0f && ground < p.pos.z - 15.0f ? ("GROUND " + num(ground)).c_str() : "METRES");
		// Heading rose above the gunsight.
		const float yaw = std::atan2(p.forward().y, p.forward().x);
		const float half = 24.0f * kDeg, mid = -kPi * 0.5f, rr = 300.0f;
		d.arc(c, rr, mid - half, mid + half, ivory.alpha(0.40f), 1.4f);
		static const char* names[8] = {"E", "SE", "S", "SW", "W", "NW", "N", "NE"}; // +X is east on the chart, +Y south
		for (int i = 0; i < 48; ++i) {
			const float a = wrapPi(kTau * static_cast<float>(i) / 48.0f - yaw) * 0.62f;
			if (std::fabs(a) > half) continue;
			const float edge = 1.0f - smoothstep(0.7f, 1.0f, std::fabs(a) / half);
			const Vec2 dir = dirFromAngle(mid + a);
			d.line(c + dir * rr, c + dir * (rr - (i % 6 == 0 ? 11.0f : 5.0f)), ivory.alpha(0.6f * edge), 1.4f);
			if (i % 6 == 0) label(d, c.x + dir.x * (rr + 17.0f), c.y + dir.y * (rr + 17.0f), names[i / 6], Font::DataBold, 16.0f, (i == 36 ? saffron : ivory).alpha(0.85f * edge), Align::Center);
		}
		d.poly({{c.x - 6.0f, c.y - rr + 16.0f}, {c.x + 6.0f, c.y - rr + 16.0f}, {c.x, c.y - rr + 4.0f}}, saffron);
	}

	void horizon() const {
		const Vec3 f = cam.rot.forward();
		const Vec3 flat = normalize(Vec3(f.x, f.y, 0.0f));
		const Vec3 side(-flat.y, flat.x, 0.0f);
		for (float s : {-1.0f, 1.0f}) {
			Vec2 a, b;
			const Vec3 base = cam.pos + flat * 9000.0f;
			if (!cam.project(base + side * (s * 1500.0f), a) || !cam.project(base + side * (s * 2500.0f), b)) continue;
			a = toCanvas(a);
			b = toCanvas(b);
			if (std::fabs(a.y - c.y) > 330.0f) continue;
			d.line(a, b, ivory.alpha(0.38f), 1.5f);
			d.line(a, a + normalize(Vec2(-(b - a).y, (b - a).x)) * (s * 9.0f), ivory.alpha(0.38f), 1.5f);
		}
	}

	void gunsight() const {
		Vec2 at;
		if (!place(p.pos + p.forward() * 1500.0f, at)) return;
		const bool hitting = st.hitTime > 0.0f;
		const Color col = hitting ? saffron : (onGlass() ? hexColor(0x7DFF9A) : ivory);
		d.circle(at, 13.0f, night.alpha(0.4f), 4.0f);
		d.circle(at, 13.0f, col.alpha(0.95f), 1.8f);
		for (int i = 0; i < 3; ++i) {
			const Vec2 dir = dirFromAngle(-kPi * 0.5f + kTau * static_cast<float>(i) / 3.0f);
			d.line(at + dir * 13.0f, at + dir * (hitting ? 29.0f : 24.0f), col.alpha(0.95f), 2.0f);
		}
		d.disc(at, 1.8f, col, 8);

		const Unit* t = w.live(w.kit.target);
		if (t && t->targetable) {
			const float dist = distance(t->aim(), p.pos);
			if (dist < 1500.0f) { // where to aim the guns
				Vec2 lead;
				const float eta = dist / (1150.0f + p.speed);
				if (place(t->aim() + t->vel * eta, lead)) {
					const bool good = length(lead - at) < 30.0f;
					d.circle(lead, 9.0f, (good ? saffron : teal).alpha(0.95f), good ? 3.0f : 1.8f);
					d.disc(lead, 2.2f, good ? saffron : teal, 8);
				}
			}
		}
		const Special sp = w.spec().special;
		if (sp == Special::Hammer && w.kit.special > 0) {
			Vec2 g;
			if (place(w.kit.bombImpact, g)) {
				bool over = false;
				for (const Unit& u : w.units)
					if (u.alive && u.targetable && u.team == Team::Authority && !u.flying() && length((u.pos - w.kit.bombImpact).xy()) < 90.0f) over = true;
				const Color bc = over ? saffron : teal;
				std::vector<Vec2> ring;
				for (int i = 0; i < 20; ++i) {
					Vec2 q;
					const Vec2 dir = dirFromAngle(kTau * static_cast<float>(i) / 20.0f);
					if (cam.project(w.kit.bombImpact + Vec3(dir.x, dir.y, 0.0f) * 90.0f, q)) ring.push_back(toCanvas(q));
				}
				d.polyline(ring, bc.alpha(0.9f), over ? 3.0f : 1.8f, true);
				d.dashedLine(at + normalize(g - at) * 26.0f, g, bc.alpha(0.45f), 1.4f, 7.0f, 7.0f);
			}
		}
	}

	void glyph(const Vec2& at, const Unit& u, float s, const Color& col) const {
		if (u.flying()) d.polyline({{at.x, at.y - s * 1.25f}, {at.x + s, at.y}, {at.x, at.y + s * 0.8f}, {at.x - s, at.y}}, col, 1.8f, true);
		else {
			d.arc(at, s, -kPi, 0.0f, col, 1.8f);
			d.line({at.x - s * 1.3f, at.y}, {at.x + s * 1.3f, at.y}, col, 1.8f);
		}
		if (u.objective) d.disc({at.x, at.y - (u.flying() ? s * 0.15f : s * 0.45f)}, s * 0.34f, saffron.alpha(col.a), 8);
	}

	void targets() const {
		const bool jam = m && m->radarJam;
		for (const Unit& u : w.units) {
			if (!u.alive || !u.targetable || u.id == p.id) continue;
			const float dist = distance(u.aim(), p.pos);
			Vec2 at;
			if (u.team == Team::Lantern) {
				if (dist < 6000.0f && u.type != TypeId::Perennial && place(u.pos + Vec3(0.0f, 0.0f, 12.0f), at)) {
					d.poly({{at.x - 5.0f, at.y - 14.0f}, {at.x + 5.0f, at.y - 14.0f}, {at.x, at.y - 6.0f}}, teal.alpha(0.85f));
					label(d, at.x, at.y - 24.0f, u.name, Font::Data, 14.0f, teal.alpha(0.8f), Align::Center);
				}
				continue;
			}
			if (u.team != Team::Authority || u.id == w.kit.target) continue;
			if (dist > (jam ? 3800.0f : 13000.0f) || !place(u.aim(), at)) continue;
			const float fade = 1.0f - 0.55f * saturate(dist / 12000.0f);
			glyph(at, u, 8.5f, (u.manualOnly ? dim : vermilion).alpha(0.85f * fade));
			if (dist < 5000.0f || u.objective) label(d, at.x, at.y + 22.0f, km(dist), Font::Data, 13.0f, ivory.alpha(0.55f * fade), Align::Center);
		}
		for (size_t i = 0; i < w.kit.volley.size(); ++i) { // locks held by the special weapon
			const LockSlot& s = w.kit.volley[i];
			const Unit* u = w.live(s.target);
			Vec2 at;
			if (!u || !place(u->aim(), at)) continue;
			const float r = lerpf(46.0f, 19.0f, s.progress);
			const Color col = s.locked() ? saffron : teal;
			for (int k = 0; k < 3; ++k) {
				const float a = -kPi * 0.5f + kTau * static_cast<float>(k) / 3.0f + (1.0f - s.progress) * 2.0f;
				const Vec2 dir = dirFromAngle(a), side(-dir.y, dir.x);
				d.poly({at + dir * r + side * 5.0f, at + dir * r - side * 5.0f, at + dir * (r - 9.0f)}, col.alpha(s.locked() ? 1.0f : 0.7f));
			}
		}
		const Unit* t = w.live(w.kit.target);
		if (!t || !t->targetable) return;
		const float dist = distance(t->aim(), p.pos);
		Vec2 at;
		if (place(t->aim(), at)) {
			const float apparent = (t->def().radius + t->def().halfLen) / std::max(dist * std::tan(cam.fov * 0.5f), 1.0f) * c.y;
			const float r = clampf(apparent * 1.15f, 24.0f, 120.0f);
			const float lock = w.kit.dart.target == t->id ? w.kit.dart.progress : 0.0f;
			const bool locked = lock >= 1.0f;
			for (int i = 0; i < 4; ++i) {
				const float a = kPi * 0.25f + kPi * 0.5f * static_cast<float>(i);
				d.arc(at, r, a - 0.42f, a + 0.42f, night.alpha(0.45f), 5.0f);
				d.arc(at, r, a - 0.42f, a + 0.42f, locked ? saffron : ivory, locked ? 3.4f : 2.0f);
			}
			if (lock > 0.01f && !locked) d.arc(at, r + 9.0f, -kPi * 0.5f, -kPi * 0.5f + kTau * lock, saffron.alpha(0.9f), 2.4f);
			if (locked) {
				d.circle(at, r + 9.0f, saffron.alpha(0.55f + 0.45f * std::sin(st.time * 16.0f)), 2.6f);
				label(d, at.x, at.y - r - 24.0f, "LOCK", Font::DataBold, 17.0f, saffron, Align::Center);
			}
			label(d, at.x + r + 16.0f, at.y - 11.0f, upper(t->name), Font::DataBold, 17.0f, t->objective ? saffron : ivory);
			label(d, at.x + r + 16.0f, at.y + 9.0f, km(dist), Font::Data, 16.0f, ivory.alpha(0.8f));
			if (t->health() < 0.995f) {
				d.rect(at.x + r + 16.0f, at.y + 22.0f, 74.0f, 4.0f, night.alpha(0.6f));
				d.rect(at.x + r + 16.0f, at.y + 22.0f, 74.0f * t->health(), 4.0f, vermilion);
			}
		} else {
			const Vec2 dir = bearing(t->aim()), side(-dir.y, dir.x), tip = c + dir * 214.0f;
			d.poly({tip, tip - dir * 22.0f + side * 9.0f, tip - dir * 15.0f}, t->objective ? saffron : ivory);
			d.poly({tip, tip - dir * 15.0f, tip - dir * 22.0f - side * 9.0f}, (t->objective ? saffron : ivory).alpha(0.75f));
			label(d, tip.x - dir.x * 46.0f, tip.y - dir.y * 40.0f, km(dist), Font::Data, 15.0f, ivory.alpha(0.85f), Align::Center);
		}
	}

	void markers() const {
		if (!m) return;
		for (const Marker& k : m->markers) {
			Vec2 at;
			const float dist = distance(k.pos, p.pos);
			const Color col = k.choice ? saffron : teal;
			if (place(k.pos, at)) {
				d.polyline({{at.x, at.y - 13.0f}, {at.x + 13.0f, at.y}, {at.x, at.y + 13.0f}, {at.x - 13.0f, at.y}}, col.alpha(0.9f), 2.0f, true);
				d.disc(at, 2.5f, col, 8);
				label(d, at.x, at.y - 27.0f, k.label, Font::DataBold, 15.0f, col, Align::Center);
				label(d, at.x, at.y + 26.0f, km(dist), Font::Data, 14.0f, ivory.alpha(0.7f), Align::Center);
			} else {
				const Vec2 dir = bearing(k.pos), q = c + dir * 330.0f;
				d.polyline({{q.x, q.y - 7.0f}, {q.x + 7.0f, q.y}, {q.x, q.y + 7.0f}, {q.x - 7.0f, q.y}}, col.alpha(0.8f), 1.8f, true);
			}
		}
	}

	// Where the runway wants the aircraft to be: the bars cross in the middle when it is right.
	void glide() const {
		const Vec2 at = w.onStrip(p.pos);
		if (at.x < 60.0f) return;
		const float path = w.strip.aim.z + w.stance() + at.x * w.strip.slope;
		const float side = clampf(-at.y / (30.0f + at.x * 0.06f), -1.0f, 1.0f), high = clampf((p.pos.z - path) / (10.0f + at.x * 0.02f), -1.0f, 1.0f);
		const Vec2 q(c.x, c.y + 215.0f);
		const float r = 52.0f;
		const Color frame = ivory.alpha(0.45f), bar = std::fabs(side) < 0.35f && std::fabs(high) < 0.35f ? teal : saffron;
		d.rect(q.x - r - 8.0f, q.y - r - 8.0f, r * 2.0f + 16.0f, r * 2.0f + 16.0f, night.alpha(0.35f));
		for (int k = -2; k <= 2; ++k) {
			d.disc({q.x + 0.5f * r * static_cast<float>(k), q.y}, 2.0f, frame, 8);
			d.disc({q.x, q.y + 0.5f * r * static_cast<float>(k)}, 2.0f, frame, 8);
		}
		d.line({q.x + side * r, q.y - r}, {q.x + side * r, q.y + r}, bar, 2.4f);
		d.line({q.x - r, q.y + high * r}, {q.x + r, q.y + high * r}, bar, 2.4f);
		label(d, q.x, q.y - r - 22.0f, std::string("WHEELS ") + (w.kit.gear > 0.9f ? "DOWN" : (w.kit.gearWant > 0.5f ? "MOVING" : "UP")), Font::DataBold, 15.0f, w.kit.gear > 0.9f ? teal : saffron, Align::Center);
	}

	void warnings() const {
		int n = 0;
		for (const Missile& x : w.missiles) {
			if (x.target != p.id || !x.tracking || x.team == Team::Lantern) continue;
			++n;
			const float dist = distance(x.pos, p.pos), k = 1.0f - saturate(dist / 3000.0f);
			const Vec2 dir = bearing(x.pos);
			const float a = std::atan2(dir.y, dir.x), half = 0.07f + 0.12f * k;
			d.band(c, 262.0f - 14.0f * k, 274.0f + 8.0f * k, a - half, a + half, vermilion.alpha(0.55f + 0.45f * std::sin(st.time * (10.0f + 24.0f * k))));
		}
		float y = c.y + 128.0f;
		const bool blink = std::fmod(st.time, 0.36f) < 0.22f;
		auto alert = [&](const std::string& s) {
			const float half = DrawList::textWidth(s, Font::DataBold, 22.0f) * 0.5f + 18.0f;
			d.rect(c.x - half, y - 17.0f, half * 2.0f, 34.0f, vermilion.alpha(blink ? 0.85f : 0.35f));
			d.text(c.x, y, s, Font::DataBold, 22.0f, blink ? night : ivory, Align::Center);
			y += 42.0f;
		};
		if (w.kit.pullUp) alert("PULL UP");
		if (n > 0) alert(n > 1 ? "MISSILES  " + km(w.kit.incomingDist) : "MISSILE  " + km(w.kit.incomingDist));
		if (p.stalled) alert("STALL");
		if (m && m->outside > 0.2f) alert("TURN BACK  " + num(std::max(0.0f, 16.0f - m->outside)));
		if (m && m->exposure > 0.05f) {
			label(d, c.x, y - 4.0f, "SEEN BY RADAR", Font::DataBold, 18.0f, vermilion, Align::Center);
			d.rect(c.x - 90.0f, y + 12.0f, 180.0f, 6.0f, night.alpha(0.6f));
			d.rect(c.x - 90.0f, y + 12.0f, 180.0f * saturate(m->exposure), 6.0f, vermilion);
			y += 42.0f;
		}
		if (st.feedTime > 0.0f) label(d, c.x, c.y + 96.0f, st.feed, Font::DataBold, 19.0f, st.feedColor.fade(saturate(st.feedTime * 2.5f)), Align::Center);
		if (p.highG) label(d, c.x, c.y + 186.0f, "HARD TURN", Font::Data, 15.0f, saffron.alpha(0.8f), Align::Center);
		if (w.kit.inWind) label(d, c.x, c.y - 262.0f, "ON THE WIND", Font::DataBold, 17.0f, teal.alpha(0.9f), Align::Center);
	}

	void radar(bool touch) const {
		const Vec2 o(touch ? 124.0f : 168.0f, d.height - (touch ? 124.0f : 168.0f));
		const float r = touch ? 92.0f : 122.0f, range = 7000.0f;
		d.disc(o, r, night.alpha(0.52f), 48);
		d.circle(o, r, ivory.alpha(0.75f), 2.0f);
		d.circle(o, r + 7.0f, ivory.alpha(0.25f), 1.2f);
		d.circle(o, r * 0.5f, ivory.alpha(0.20f), 1.2f);
		const float yaw = std::atan2(p.forward().y, p.forward().x);
		for (int i = 0; i < 16; ++i) { // compass star behind the contacts
			const float a = kTau * static_cast<float>(i) / 16.0f - yaw - kPi * 0.5f;
			const Vec2 dir = dirFromAngle(a), side(-dir.y, dir.x);
			if (i % 4 == 0) d.poly({o + dir * (r - 3.0f), o + side * 6.0f, o - side * 6.0f}, (i == 12 ? saffron : ivory).alpha(i == 12 ? 0.22f : 0.10f));
			d.line(o + dir * r, o + dir * (r + (i % 4 == 0 ? 11.0f : 6.0f)), (i == 12 ? saffron : ivory).alpha(0.7f), 1.6f);
		}
		auto spot = [&](const Vec3& world, bool& edge) {
			const Vec3 v = world - p.pos;
			const float cs = std::cos(yaw), sn = std::sin(yaw);
			Vec2 q(( -v.x * sn + v.y * cs) / range, -(v.x * cs + v.y * sn) / range);
			const float l = length(q);
			edge = l > 0.94f;
			if (edge) q = q * (0.94f / l);
			return o + q * r;
		};
		const bool jam = m && m->radarJam;
		if (jam) {
			for (int i = 0; i < 26; ++i) {
				const int t = static_cast<int>(st.time * 14.0f);
				const Vec2 q(latticeHash(i, t, 1) * 2.0f - 1.0f, latticeHash(i, t, 2) * 2.0f - 1.0f);
				if (length(q) < 0.95f) d.line(o + q * r, o + q * r + Vec2(6.0f + 22.0f * latticeHash(i, t, 3), 0.0f), hexColor(0xB48CFF).alpha(0.5f), 2.0f);
			}
			label(d, o.x, o.y + r * 0.45f, "JAMMED", Font::DataBold, 15.0f, hexColor(0xC9ADFF), Align::Center);
		}
		for (const Unit& u : w.units) {
			if (!u.alive || u.id == p.id || (!u.targetable && u.type != TypeId::Ledger && u.type != TypeId::Perennial && u.type != TypeId::Ace)) continue;
			if (jam && u.team == Team::Authority && distance(u.pos, p.pos) > 3800.0f) continue;
			bool edge = false;
			const Vec2 at = spot(u.pos, edge);
			const float rel = std::atan2(u.forward().y, u.forward().x) - yaw - kPi * 0.5f;
			const Vec2 f = dirFromAngle(rel), s(-f.y, f.x);
			if (u.type == TypeId::Perennial) { d.poly({at + f * 10.0f, at + s * 4.0f, at - f * 10.0f, at - s * 4.0f}, ivory.alpha(edge ? 0.5f : 0.95f)); continue; }
			if (u.team != Team::Authority) { d.poly({at + f * 6.0f, at - f * 5.0f + s * 4.5f, at - f * 5.0f - s * 4.5f}, teal.alpha(edge ? 0.4f : 0.95f)); continue; }
			if (edge && !u.objective && u.id != w.kit.target) continue;
			const Color col = u.objective ? saffron : vermilion;
			const float a = edge ? 0.55f : 1.0f;
			if (u.flying()) d.poly({at + f * 6.0f, at - f * 5.0f + s * 4.5f, at - f * 5.0f - s * 4.5f}, col.alpha(a));
			else d.rect(at.x - 3.5f, at.y - 3.5f, 7.0f, 7.0f, col.alpha(a));
			if (u.id == w.kit.target) d.circle(at, 9.0f, ivory, 1.6f);
		}
		for (const Missile& x : w.missiles) {
			if (x.target != p.id || !x.tracking || x.team == Team::Lantern) continue;
			bool edge = false;
			d.disc(spot(x.pos, edge), std::fmod(st.time, 0.2f) < 0.1f ? 4.5f : 2.5f, vermilion, 8);
		}
		if (m)
			for (const Marker& k : m->markers) {
				bool edge = false;
				const Vec2 at = spot(k.pos, edge);
				d.polyline({{at.x, at.y - 5.0f}, {at.x + 5.0f, at.y}, {at.x, at.y + 5.0f}, {at.x - 5.0f, at.y}}, (k.choice ? saffron : teal).alpha(0.9f), 1.6f, true);
			}
		d.poly({{o.x, o.y - 9.0f}, {o.x + 6.0f, o.y + 7.0f}, {o.x, o.y + 3.0f}, {o.x - 6.0f, o.y + 7.0f}}, ivory);
	}

	struct Arms { bool dart, special; float dartReady, specialReady; };
	Arms arms() const { // what would fire now, and how far along the reloads are
		const PlayerKit& k = w.kit;
		const Special s = w.spec().special;
		bool special = k.specialReload <= 0.0f && k.special > 0;
		if (s == Special::Volley || s == Special::Lance) {
			bool any = false;
			for (const LockSlot& l : k.volley) any = any || l.locked();
			special = special && any;
		}
		const float reload = s == Special::Lance ? 4.6f : (s == Special::Hammer ? 0.9f : 5.2f);
		return {k.dart.locked(), special, saturate(1.0f - std::min(k.rail[0], k.rail[1]) / 2.7f), saturate(1.0f - k.specialReload / reload)};
	}

	// On a touch screen the counters sit on the buttons themselves.
	void touchPads(const Controls& controls) const {
		if (controls.touchSteering) {
			d.circle(controls.touchOrigin, 120.0f, ivory.alpha(0.35f), 2.0f);
			d.disc(controls.touchOrigin + controls.touchStick * 120.0f, 44.0f, ivory.alpha(0.35f), 28);
		} else {
			d.circle({340.0f, d.height - 280.0f}, 110.0f, ivory.alpha(0.22f), 2.0f);
			label(d, 340.0f, d.height - 280.0f, "STEER", Font::Data, 20.0f, ivory.alpha(0.55f), Align::Center);
		}
		const Arms now = arms();
		const int left[4] = {1, w.kit.darts, w.kit.special, w.kit.flares};
		for (size_t i = 0; i < controls.buttons.size(); ++i) {
			const TouchButton& b = controls.buttons[i];
			const bool counted = i >= 1 && i <= 3, armed = (i == 1 && now.dart) || (i == 2 && now.special);
			d.disc(b.at, b.radius, (b.held ? saffron : night).alpha(b.held ? 0.55f : 0.36f), 32);
			d.circle(b.at, b.radius, (armed ? saffron : ivory).alpha(armed ? 1.0f : 0.5f), armed ? 4.0f : 2.0f);
			if (i == 1 || i == 2) d.band(b.at, b.radius - 9.0f, b.radius - 4.0f, -kPi * 0.5f, -kPi * 0.5f + kTau * std::max(i == 1 ? now.dartReady : now.specialReady, 0.01f), (armed ? saffron : ivory).alpha(0.8f));
			label(d, b.at.x, b.at.y - (counted ? 13.0f : 0.0f), b.label, Font::DataBold, b.radius > 60.0f ? 22.0f : (b.radius > 40.0f ? 17.0f : 14.0f), ivory.alpha(0.95f), Align::Center);
			if (counted) label(d, b.at.x, b.at.y + 15.0f, num(static_cast<float>(left[i])), Font::DataBold, 24.0f, left[i] > 0 ? ivory : vermilion, Align::Center);
		}
	}

	void weapons(bool touch) const {
		const AirframeSpec& a = w.spec();
		const PlayerKit& k = w.kit;
		const float right = d.width - 60.0f, base = d.height - 66.0f;
		// Hull: a brass quadrant that empties as the aircraft is hit.
		const Vec2 o = touch ? Vec2(292.0f, d.height - 82.0f) : Vec2(right - 58.0f, base - 58.0f);
		const float hull = p.health();
		const Color hc = hull > 0.5f ? ivory : (hull > 0.25f ? saffron : vermilion);
		d.disc(o, 62.0f, night.alpha(0.5f), 36);
		d.band(o, 50.0f, 58.0f, -kPi * 0.5f, kPi * 1.5f, night.alpha(0.6f));
		d.band(o, 50.0f, 58.0f, -kPi * 0.5f, -kPi * 0.5f + kTau * hull, hc.alpha(hull < 0.25f ? 0.6f + 0.4f * std::sin(st.time * 9.0f) : 0.95f));
		label(d, o.x, o.y - 5.0f, num(hull * 100.0f), Font::DataBold, 30.0f, hc, Align::Center);
		label(d, o.x, o.y + 21.0f, "HULL", Font::Data, 14.0f, ivory.alpha(0.8f), Align::Center);
		if (touch) return;
		const float x = right - 140.0f;
		auto row = [&](float y, const char* name, int count, float ready, bool armed) {
			d.rect(x - 226.0f, y - 19.0f, 226.0f, 38.0f, night.alpha(0.5f));
			d.rect(x - 226.0f, y + 16.0f, 226.0f * saturate(ready), 3.0f, (armed ? saffron : ivory).alpha(0.85f));
			label(d, x - 214.0f, y - 1.0f, name, Font::Data, 18.0f, (count > 0 ? ivory : dim).alpha(0.9f));
			label(d, x - 12.0f, y - 1.0f, num(static_cast<float>(count)), Font::DataBold, 25.0f, count > 0 ? (armed ? saffron : ivory) : vermilion, Align::Right);
		};
		const Arms now = arms();
		row(base - 98.0f, a.shortName, k.darts, now.dartReady, now.dart);
		row(base - 54.0f, a.heavyName, k.special, now.specialReady, now.special);
		for (int i = 0; i < 2; ++i) { // the two rails
			const Vec2 q(x - 250.0f - 16.0f * static_cast<float>(i), base - 98.0f);
			const bool ready = k.rail[i] <= 0.0f && k.darts > 0;
			d.poly({{q.x, q.y - 17.0f}, {q.x + 5.0f, q.y - 6.0f}, {q.x + 5.0f, q.y + 16.0f}, {q.x - 5.0f, q.y + 16.0f}, {q.x - 5.0f, q.y - 6.0f}}, ready ? ivory.alpha(0.9f) : ivory.alpha(0.18f));
		}
		label(d, x - 214.0f, base - 14.0f, "FLARES", Font::Data, 15.0f, ivory.alpha(0.7f));
		for (int i = 0; i < a.flares; ++i) d.disc({x - 128.0f + 19.0f * static_cast<float>(i), base - 14.0f}, 5.5f, i < k.flares ? ivory.alpha(0.9f) : ivory.alpha(0.15f), 12);
	}

	void tasks() const {
		if (!m) return;
		const float x = d.width - 60.0f;
		float y = 66.0f;
		for (const Objective& g : m->goals) {
			const Color col = g.done ? teal.alpha(0.55f) : ivory;
			label(d, x - 26.0f, y, g.text, Font::Data, 20.0f, col, Align::Right);
			if (g.done) d.polyline({{x - 12.0f, y}, {x - 7.0f, y + 6.0f}, {x + 3.0f, y - 7.0f}}, teal, 2.4f);
			else d.circle({x - 5.0f, y}, 6.0f, saffron, 2.0f);
			y += 31.0f;
		}
		y += 6.0f;
		for (const Gauge& g : m->gauges) {
			label(d, x - 196.0f, y, g.label, Font::Data, 16.0f, g.warn ? vermilion : ivory.alpha(0.8f), Align::Right);
			d.rect(x - 182.0f, y - 4.0f, 182.0f, 8.0f, night.alpha(0.6f));
			d.rect(x - 182.0f, y - 4.0f, 182.0f * saturate(g.value), 8.0f, g.warn ? vermilion : teal);
			y += 27.0f;
		}
		const int t = static_cast<int>(m->missionTime);
		char b[48];
		std::snprintf(b, sizeof b, "%d:%02d   %d", t / 60, t % 60, w.kit.score);
		label(d, x, y + 5.0f, b, Font::Mono, 16.0f, ivory.alpha(0.8f), Align::Right);
	}

	void hurt() const {
		const float k = w.kit.hurtFlash;
		if (k > 0.01f)
			for (int i = 0; i < 24; ++i) { // fine steps: a smooth edge
				const float t = 5.0f * static_cast<float>(i + 1);
				const Color col = vermilion.alpha(0.022f * k);
				d.rect(0.0f, 0.0f, d.width, t, col);
				d.rect(0.0f, d.height - t, d.width, t, col);
				d.rect(0.0f, 0.0f, t, d.height, col);
				d.rect(d.width - t, 0.0f, t, d.height, col);
			}
		if (st.hurtTime > 0.0f) {
			const Vec2 dir = bearing(st.hurtFrom);
			const float a = std::atan2(dir.y, dir.x);
			d.band(c, 176.0f, 186.0f, a - 0.32f, a + 0.32f, vermilion.alpha(0.9f * saturate(st.hurtTime * 1.6f)));
		}
	}
};

} // namespace

void label(DrawList& d, float x, float y, const std::string& s, Font font, float size, const Color& c, Align align) {
	if (size > 60.0f) d.text(x + size * 0.05f, y + size * 0.05f, s, font, size, night.alpha(0.5f * c.a), align);
	d.text(x, y, s, font, size, c, align, size > 60.0f ? Halo::None : Halo::Dark);
}

void emblem(DrawList& d, const Vec2& at, float r, Speaker who, const Color& c, float now) {
	d.disc(at, r, night.alpha(0.85f), 32);
	d.circle(at, r, c, 2.4f);
	d.circle(at, r + 5.0f, c.alpha(0.3f), 1.2f);
	const float k = r / 40.0f;
	auto pt = [&](float x, float y) { return Vec2(at.x + x * k, at.y + y * k); };
	switch (who) {
	case Speaker::Almanac: { // a turning spiral of wind
		std::vector<Vec2> s;
		for (int i = 0; i <= 40; ++i) {
			const float t = static_cast<float>(i) / 40.0f, a = t * 11.0f + now * 0.6f;
			s.push_back(pt(std::cos(a) * 26.0f * t, std::sin(a) * 26.0f * t));
		}
		d.polyline(s, c, 2.6f);
		break;
	}
	case Speaker::Samar: // a lantern
		d.polyline({pt(-11, -10), pt(11, -10), pt(15, 16), pt(-15, 16)}, c, 2.4f, true);
		d.arc(pt(0, -12), 9.0f * k, -kPi, 0.0f, c, 2.4f);
		d.poly({pt(0, -5), pt(5, 5), pt(0, 12), pt(-5, 5)}, c);
		d.line(pt(-18, 21), pt(18, 21), c, 2.4f);
		break;
	case Speaker::Tinder: // a flame
		d.polyline({pt(0, -24), pt(9, -8), pt(15, 6), pt(9, 19), pt(-9, 19), pt(-15, 6), pt(-7, -4), pt(-5, -14)}, c, 2.4f, true);
		d.poly({pt(0, 0), pt(6, 10), pt(0, 17), pt(-6, 10)}, c);
		break;
	case Speaker::Captain: // a wheel
		d.circle(at, 15.0f * k, c, 2.6f);
		d.circle(at, 5.0f * k, c, 2.0f);
		for (int i = 0; i < 6; ++i) {
			const Vec2 dir = dirFromAngle(kTau * static_cast<float>(i) / 6.0f + 0.26f);
			d.line(at + dir * (5.0f * k), at + dir * (25.0f * k), c, 2.4f);
		}
		break;
	case Speaker::Roake: // a ledger pen crossed with a feather
		d.line(pt(-18, 20), pt(14, -20), c, 2.4f);
		for (int i = 0; i < 5; ++i) {
			const float t = static_cast<float>(i) * 6.0f;
			d.line(pt(-6.0f + t * 0.8f, 5.0f - t), pt(4.0f + t * 0.8f, 9.0f - t), c, 2.0f);
			d.line(pt(-6.0f + t * 0.8f, 5.0f - t), pt(-9.0f + t * 0.8f, -5.0f - t), c, 2.0f);
		}
		break;
	case Speaker::Comptroller: // scales that never balance
		d.line(pt(0, -22), pt(0, 20), c, 2.4f);
		d.line(pt(-20, -8), pt(20, -18), c, 2.4f);
		d.arc(pt(-20, 2), 9.0f * k, 0.0f, kPi, c, 2.4f);
		d.arc(pt(20, -8), 9.0f * k, 0.0f, kPi, c, 2.4f);
		d.line(pt(-10, 21), pt(10, 21), c, 2.4f);
		break;
	case Speaker::Authority: // a closed gate
		for (int i = -2; i <= 2; ++i) d.line(pt(static_cast<float>(i) * 9.0f, -16), pt(static_cast<float>(i) * 9.0f, 20), c, 2.4f);
		d.line(pt(-23, -6), pt(23, -6), c, 2.6f);
		d.line(pt(-23, 10), pt(23, 10), c, 2.6f);
		break;
	case Speaker::Hada: // sun over the salt
		d.arc(pt(0, 6), 14.0f * k, -kPi, 0.0f, c, 2.4f);
		for (int i = 0; i < 5; ++i) {
			const Vec2 dir = dirFromAngle(-kPi + kPi * (static_cast<float>(i) + 0.5f) / 5.0f);
			d.line(pt(0, 6) + dir * (19.0f * k), pt(0, 6) + dir * (26.0f * k), c, 2.2f);
		}
		d.line(pt(-25, 7), pt(25, 7), c, 2.4f);
		d.line(pt(-16, 15), pt(16, 15), c, 2.0f);
		break;
	default: break;
	}
}

void drawRadio(DrawList& d, const Radio& radio, float x, float y, float now) {
	if (!radio.speaking()) return;
	const RadioLine& ln = radio.line();
	const SpeakerInfo& who = speaker(ln.who);
	const float in = smooth01(radio.age() * 5.0f), out = smooth01(radio.remaining() * 4.0f), a = std::min(in, out);
	const float before = d.globalAlpha;
	d.globalAlpha *= a;
	const Color col = hexColor(who.color);
	const float wide = clampf(d.width * 0.5f - 250.0f, 470.0f, 730.0f); // stays clear of the heading rose
	const std::vector<std::string> lines = DrawList::wrap(ln.text, Font::Body, 25.0f, wide - 92.0f);
	const float h = 52.0f + 31.0f * static_cast<float>(lines.size());
	x -= (1.0f - in) * 24.0f;
	d.rect(x + 40.0f, y, wide, h, night.alpha(0.58f));
	d.rect(x + 40.0f, y, wide, 2.0f, col.alpha(0.8f));
	emblem(d, {x + 40.0f, y + 46.0f}, 40.0f, ln.who, col, now);
	d.text(x + 102.0f, y + 24.0f, who.name, Font::DataBold, 18.0f, col);
	d.text(x + 114.0f + DrawList::textWidth(who.name, Font::DataBold, 18.0f), y + 25.0f, who.role, Font::Data, 15.0f, ivory.alpha(0.65f));
	int left = static_cast<int>(radio.age() * 62.0f);
	for (size_t i = 0; i < lines.size(); ++i) {
		if (left <= 0) break;
		d.text(x + 102.0f, y + 55.0f + 31.0f * static_cast<float>(i), static_cast<int>(lines[i].size()) <= left ? lines[i] : lines[i].substr(0, static_cast<size_t>(left)), Font::Body, 25.0f, ivory);
		left -= static_cast<int>(lines[i].size());
	}
	d.globalAlpha = before;
}

void HudState::step(float dt) {
	time += dt;
	feedTime = std::max(0.0f, feedTime - dt);
	hitTime = std::max(0.0f, hitTime - dt);
	hurtTime = std::max(0.0f, hurtTime - dt);
	titleTime = std::max(0.0f, titleTime - dt);
}

void drawHud(DrawList& d, const World& w, const Mission* m, const Radio& radio, const CameraView& cam, const Controls& controls, const Campaign& options, const HudState& state) {
	if (!w.hasPlayer()) return;
	const Unit& p = w.player();
	const Hud h{d, w, m, cam, state, d.center(), p};
	h.hurt();
	if (p.alive) {
		if (!options.assisted) h.horizon();
		h.markers();
		h.targets();
		h.dial();
		h.gunsight();
		h.warnings();
		h.radar(controls.device == Device::Touch);
		h.weapons(controls.device == Device::Touch);
	}
	h.tasks();
	drawRadio(d, radio, 60.0f, 54.0f, state.time);

	const Vec2 c = d.center();
	if (controls.stickVisible && options.mouseFlight && p.alive) { // where the mouse is holding the stick
		const Vec2 q = c + controls.stick * 150.0f;
		if (length(controls.stick) > 0.05f) {
			d.line(c + normalize(controls.stick) * 16.0f, q, ivory.alpha(0.18f), 1.4f);
			d.circle(q, 6.0f, ivory.alpha(0.65f), 1.8f);
		}
	}
	if (m && m->bannerTime > 0.0f) {
		const float a = saturate(m->bannerTime * 1.6f);
		label(d, c.x, std::max(c.y - 344.0f, 34.0f), m->banner, Font::Title, 36.0f, saffron.alpha(a), Align::Center);
	}
	const HintId tip = m ? m->showing() : HintId::None;
	if (tip != HintId::None && p.alive && state.titleTime <= 0.0f) { // after the title card
		static const char* what[] = {"", "Steer", "Go faster / slower", "Next target", "Fire a missile when the lock closes", "Fire the guns", "Fire the special weapon", "Drop flares when a missile closes in", "Turn hard",
			"Roll forward", "Steer along the yellow line", "Full power down the runway", "Pull the nose up", "Lower the wheels", "Hands off flies the glide path, or fly it yourself", "Brake", "Full power to take off again", "Slow down and let it sink; hands off lands it softly"};
		const std::string key = Controls::name(tip, controls.device), text = what[static_cast<size_t>(tip)];
		const float kw = DrawList::textWidth(key, Font::DataBold, 20.0f) + 28.0f, tw = DrawList::textWidth(text, Font::Body, 22.0f) + 34.0f;
		const float x = c.x - (kw + tw) * 0.5f, y = d.height - 210.0f;
		d.rect(x, y - 22.0f, kw + tw, 44.0f, night.alpha(0.62f));
		d.rect(x, y - 22.0f, kw, 44.0f, saffron.alpha(0.95f));
		d.text(x + kw * 0.5f, y, key, Font::DataBold, 20.0f, night, Align::Center);
		d.text(x + kw + 17.0f, y, text, Font::Body, 22.0f, ivory);
	}
	if (m && p.alive && w.settling(p)) { // is there room below?
		static const char* n[] = {"", "GOOD GROUND AHEAD", "TOO STEEP TO LAND", "WATER AHEAD", "OBSTACLE AHEAD"};
		const bool fine = w.kit.footing <= 1;
		label(d, c.x, c.y + 141.0f, std::string("WHEELS ") + (w.kit.gear > 0.9f ? "DOWN" : "MOVING"), Font::DataBold, 15.0f, w.kit.gear > 0.9f ? teal : saffron, Align::Center);
		label(d, c.x, c.y + 165.0f, n[static_cast<size_t>(w.kit.footing)], Font::DataBold, 18.0f, fine ? teal : vermilion, Align::Center);
	}
	if (m && m->phase != Mission::Phase::Sortie && p.alive && state.titleTime <= 0.0f) {
		if (m->phase == Mission::Phase::Return && m->onFinal && !w.kit.grounded) h.glide();
		static const char* n[] = {"HOLD ENTER", "HOLD D-PAD RIGHT", "HOLD SKIP"};
		const std::string s = std::string(n[static_cast<size_t>(controls.device)]) + (m->phase == Mission::Phase::Departure ? "  TO SKIP TO THE MISSION AREA" : "  TO SKIP THE LANDING");
		label(d, c.x, d.height - 58.0f, s, Font::Data, 16.0f, ivory.alpha(0.75f), Align::Center);
		if (state.skip > 0.0f) d.rect(c.x - 120.0f, d.height - 42.0f, 240.0f * state.skip, 4.0f, saffron);
	}
	if (m && state.titleTime > 0.0f) {
		const float t = state.titleTime, a = std::min(saturate(t * 0.9f), saturate((4.6f - t) * 1.6f));
		const MissionInfo& info = missionInfo(m->id);
		label(d, c.x, d.height * 0.72f, info.title, Font::Title, 74.0f, ivory.alpha(a), Align::Center);
		label(d, c.x, d.height * 0.72f + 58.0f, std::string(info.place) + "   " + info.when, Font::Data, 24.0f, saffron.alpha(a), Align::Center);
	}
	if (controls.device == Device::Touch && p.alive) h.touchPads(controls);
}

} // namespace sg
