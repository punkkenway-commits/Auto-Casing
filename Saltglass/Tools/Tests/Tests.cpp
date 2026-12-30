// Checks the whole game without an engine or a window. run.py builds this file and runs every job.
//
//   saltglass_tests list            names of all jobs, one per line
//   saltglass_tests <job> ...       runs them; the exit code is 0 when everything held
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>

#include "../../Source/Saltglass/Core/SgAircraft.h"
#include "../../Source/Saltglass/Core/SgClipmap.h"
#include "../../Source/Saltglass/Core/SgGame.h"
#include "../../Source/Saltglass/Core/SgWave.h"
#include "Bot.h"

using namespace sg;

namespace {

int failures = 0;
std::string context; // what was going on, for failure messages

void fail(int line, const std::string& what) {
	if (++failures <= 12) std::printf("  FAILED line %d%s%s: %s\n", line, context.empty() ? "" : ", ", context.c_str(), what.c_str());
}
#define CHECK(ok) do { if (!(ok)) fail(__LINE__, #ok); } while (false)
#define CHECK_NEAR(a, b, tolerance) do { const double va = static_cast<double>(a), vb = static_cast<double>(b); if (!(std::fabs(va - vb) <= static_cast<double>(tolerance))) fail(__LINE__, std::string(#a " is ") + std::to_string(va) + ", expected " + std::to_string(vb)); } while (false)

constexpr float kStep = 1.0f / 60.0f;

bool finite(const Vec3& v) { return std::isfinite(v.x + v.y + v.z); }

bool sound(const World& w) {
	for (const Unit& u : w.units)
		if (!finite(u.pos) || !finite(u.vel) || !std::isfinite(u.rot.x + u.rot.y + u.rot.z + u.rot.w + u.hp)) return false;
	for (const Missile& m : w.missiles)
		if (!finite(m.pos) || !finite(m.dir)) return false;
	return true;
}

// ---- Foundations ---------------------------------------------------------------------------------

void maths() {
	// The axes are Unreal's: x forward, y right, z up.
	const Vec3 up = bodyRotation(0.1f, 0.0f, 0.0f).forward(), right = bodyRotation(0.0f, 0.1f, 0.0f).right(), nose = bodyRotation(0.0f, 0.0f, 0.1f).forward();
	CHECK(up.z > 0.0f);     // nose up
	CHECK(right.z < 0.0f);  // right wing down
	CHECK(nose.y > 0.0f);   // nose right
	Rng rng(7);
	for (int i = 0; i < 2000; ++i) {
		const Vec3 a = normalize(rng.inSphere()), b = normalize(rng.inSphere()), v = rng.inSphere() * 50.0f;
		const Quat q = normalize(axisAngle(a, rng.range(-kPi, kPi)) * axisAngle(b, rng.range(-kPi, kPi)));
		CHECK_NEAR(distance(q.unrotate(q.rotate(v)), v), 0.0f, 1e-3f);
		CHECK_NEAR(length(q.rotate(v)), length(v), 1e-3f);
		CHECK_NEAR(distance(fromBasis(q.forward(), q.right(), q.up()).rotate(v), q.rotate(v)), 0.0f, 2e-3f);
		CHECK_NEAR(distance(lookRotation(a).forward(), a), 0.0f, 1e-4f);
		CHECK(angleBetween(rotateTowards(a, b, 0.2f), b) <= std::max(angleBetween(a, b) - 0.19f, 0.01f));
		CHECK_NEAR(angleBetween(slerp(Quat(), q, 0.5f).rotate(a), q.rotate(a)), angleBetween(a, slerp(Quat(), q, 0.5f).rotate(a)), 2e-3f);
		const float w = wrapPi(rng.range(-60.0f, 60.0f));
		CHECK(w >= -kPi - 1e-4f && w <= kPi + 1e-4f);
	}
	Rng r1(99), r2(99);
	for (int i = 0; i < 100; ++i) CHECK(r1.next() == r2.next());
	CHECK_NEAR(segmentDistance({0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f}, {5.0f, 3.0f, -4.0f}, {5.0f, 3.0f, 4.0f}), 3.0f, 1e-4f);
}

void saves() {
	Campaign c;
	c.next = 5; c.route = Route::Ribs; c.roake = RoakeFate::Killed; c.best[0] = 7; c.best[8] = 12; c.endings = 6; c.frame = 3;
	c.difficulty = 2; c.assisted = false; c.invertPitch = true; c.mouseFlight = false; c.shake = false; c.softFlashes = true; c.music = 0; c.effects = 10;
	Campaign d;
	CHECK(d.load(c.save()));
	CHECK(d.save() == c.save());
	c.graphics = 3; c.motionBlur = false;
	CHECK(d.load(c.save()) && d.graphics == 3 && !d.motionBlur);
	std::string before = c.save(); // progress kept by an older version has no open jobs, and before that no picture options
	for (int i = kStoryCount; i < kMissionCount; ++i) before.erase(before.rfind(' '));
	Campaign old;
	CHECK(old.load(before) && old.next == c.next && old.best[8] == 12 && old.graphics == 3 && !old.motionBlur && old.best[kStoryCount] == 0);
	for (int i = 0; i < 2; ++i) before.erase(before.rfind(' '));
	old = Campaign();
	CHECK(old.load(before) && old.next == c.next && old.frame == c.frame && old.graphics == 0 && old.motionBlur);
	CHECK(!Campaign().load(""));
	CHECK(!Campaign().load("SALTGLASS1"));
	CHECK(!Campaign().load("something else"));
	// Damaged or hostile text must never leave a value out of range.
	Rng rng(5);
	const std::string good = c.save();
	for (int i = 0; i < 20000; ++i) {
		std::string s = good;
		for (int k = rng.irange(1, 6); k > 0; --k) {
			const size_t at = static_cast<size_t>(rng.irange(0, static_cast<int>(s.size()) - 1));
			switch (rng.irange(0, 3)) {
			case 0: s[at] = static_cast<char>(rng.irange(1, 255)); break;
			case 1: s.insert(at, "99999999999999999999"); break;
			case 2: s.insert(at, "-"); break;
			default: s.resize(at + 1); break;
			}
		}
		Campaign e;
		e.load(s);
		CHECK(e.next >= 0 && e.next <= kStoryCount && e.frame >= 0 && e.frame < kAirframeCount && e.difficulty >= 0 && e.difficulty <= 2);
		CHECK(static_cast<int>(e.route) <= 2 && static_cast<int>(e.roake) <= 2 && e.music >= 0 && e.music <= 10 && e.effects >= 0 && e.effects <= 10);
		for (const int b : e.best) CHECK(b >= 0 && b <= 12);
	}
}

void story() {
	// Every road through the campaign ends.
	for (int route = 0; route < 2; ++route)
		for (int fate = 1; fate <= 2; ++fate) {
			Campaign c;
			c.route = route ? Route::Ribs : Route::Glass;
			std::vector<int> flown;
			while (c.next < kStoryCount && flown.size() < 20) {
				const MissionId id = static_cast<MissionId>(c.next);
				if (id == MissionId::CollectorNine) c.roake = static_cast<RoakeFate>(fate);
				flown.push_back(c.next);
				c.complete(id, 6);
			}
			CHECK(flown.size() == 7);
			CHECK(flown[2] == static_cast<int>(route ? MissionId::LowCeiling : MissionId::MirrorRoad));
			CHECK(flown[4] == static_cast<int>(fate == 1 ? MissionId::NightAudit : MissionId::HardCurrency));
		}
	for (int i = kStoryCount; i < kMissionCount; ++i) // nor do the open jobs, wherever the story stands
		for (int at = 0; at <= kStoryCount; ++at) {
			Campaign j;
			j.next = at;
			j.complete(static_cast<MissionId>(i), 7);
			CHECK(j.next == at && j.best[i] == 7);
			Campaign back;
			CHECK(back.load(j.save()) && back.best[i] == 7 && back.next == at);
		}
	Campaign c; // replays do not move the story
	c.next = static_cast<int>(MissionId::Shamal);
	c.complete(MissionId::CastOff, 9);
	CHECK(c.next == static_cast<int>(MissionId::Shamal) && c.best[0] == 9);
	c.complete(MissionId::CastOff, 3);
	CHECK(c.best[0] == 9);
	auto plain = [](const char* s) { for (; *s; ++s) if ((*s < 32 || *s > 126) && *s != '\n') return false; return true; };
	for (int i = 0; i < kMissionCount; ++i) {
		const MissionInfo& m = missionInfo(static_cast<MissionId>(i));
		context = m.title;
		CHECK(m.title[0] && m.place[0] && m.briefing[0] && m.goals[0] && plain(m.briefing) && plain(m.goals) && plain(m.reward));
		CHECK(m.suggested >= 0 && m.suggested < kAirframeCount && m.chart.x > 0.0f && m.chart.x < 1.0f && m.chart.y > 0.0f && m.chart.y < 1.0f);
	}
	context.clear();
	for (int i = 1; i <= 3; ++i) CHECK(endingInfo(static_cast<Ending>(i)).title[0] && plain(endingInfo(static_cast<Ending>(i)).text));
	CHECK(plain(prologueText()));
}

void drawing() {
	Rng rng(3);
	for (int i = 0; i < 500; ++i) {
		std::string s;
		for (int k = rng.irange(1, 40); k > 0; --k) { for (int n = rng.irange(1, 11); n > 0; --n) s += static_cast<char>(rng.irange('a', 'z')); if (k > 1) s += ' '; }
		const float width = rng.range(150.0f, 900.0f), size = rng.range(14.0f, 40.0f);
		std::string joined;
		for (const std::string& ln : DrawList::wrap(s, Font::Body, size, width)) {
			CHECK(ln.find(' ') == std::string::npos || DrawList::textWidth(ln, Font::Body, size) <= width + 0.5f);
			joined += (joined.empty() ? "" : " ") + ln;
		}
		CHECK(joined == s);
	}
}

// ---- World ---------------------------------------------------------------------------------------

int against(const MeshData& m, int* total) { // triangles that face away from their own normals
	int bad = 0;
	for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
		const MeshVertex &a = m.verts[m.indices[i]], &b = m.verts[m.indices[i + 1]], &c = m.verts[m.indices[i + 2]];
		const Vec3 g = cross(c.p - a.p, b.p - a.p);
		if (length(g) < 1e-6f) continue;
		++*total;
		bad += dot(g, a.n + b.n + c.n) <= 0.0f;
	}
	return bad;
}

void checkMesh(const MeshData& m, bool ground = false) {
	CHECK(m.indices.size() % 3 == 0);
	for (const uint32_t i : m.indices) CHECK(i < m.verts.size());
	for (const MeshVertex& v : m.verts) {
		CHECK(finite(v.p));
		CHECK_NEAR(length(v.n), 1.0f, 0.01f);
		CHECK(v.c.r >= 0.0f && v.c.g >= 0.0f && v.c.b >= 0.0f && v.c.r + v.c.g + v.c.b < 30.0f && v.rough > 0.0f && v.rough <= 1.0f && v.metal >= 0.0f && v.metal <= 1.0f);
	}
	if (ground) { // every triangle faces up, apart from the upright skirts around a tile
		for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
			const Vec3 a = m.verts[m.indices[i]].p, g = cross(m.verts[m.indices[i + 2]].p - a, m.verts[m.indices[i + 1]].p - a);
			CHECK(g.z > -0.01f * length(g));
		}
		return;
	}
	int total = 0;
	const int bad = against(m, &total);
	CHECK(bad * 50 <= total);
}

void models() {
	for (int i = 1; i < kModelTotal; ++i) {
		const ModelId id = static_cast<ModelId>(i);
		context = std::string(modelName(id)) + " " + std::to_string(i);
		if (id == ModelId::Count) continue;
		if (id > ModelId::Count && modelMesh(id).empty()) continue; // not every aircraft uses all the places for parts
		CHECK(!modelMesh(id).empty());
		checkMesh(modelMesh(id));
		CHECK(modelInfo(id).radius > 0.0f);
	}
	for (int i = 0; i < kAirframeCount; ++i) {
		context = airframe(i).name;
		const ModelInfo& m = modelInfo(airframe(i).model);
		CHECK(!m.nozzles.empty() && !m.wingtips.empty() && !m.rails.empty());
	}
	// The aircraft measure what the real ones do, and all their pieces are there.
	for (int i = static_cast<int>(ModelId::F16C); i <= static_cast<int>(ModelId::Gripen); ++i) {
		const ModelId id = static_cast<ModelId>(i);
		context = modelName(id);
		const AircraftFacts real = aircraftFacts(id);
		const ModelInfo& m = modelInfo(id);
		CHECK(!m.parts.empty() && m.parts.size() <= static_cast<size_t>(kPartsEach));
		CHECK(!modelMesh(m.distant).empty() && modelMesh(m.distant).indices.size() * 4 < modelMesh(id).indices.size());
		Vec3 low(1e9f, 1e9f, 1e9f), high(-1e9f, -1e9f, -1e9f), farLow = low, farHigh = high;
		auto grow = [](Vec3& lo, Vec3& hi, const MeshData& mesh, const Vec3& at) {
			for (const MeshVertex& v : mesh.verts) {
				const Vec3 p = v.p + at;
				lo = Vec3(std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z));
				hi = Vec3(std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z));
			}
		};
		grow(low, high, modelMesh(id), Vec3());
		grow(farLow, farHigh, modelMesh(m.distant), Vec3());
		int wheels = 0, doors = 0, bays = 0;
		for (const ModelPart& p : m.parts) {
			CHECK(!modelMesh(p.model).empty());
			CHECK(std::fabs(length(p.axis) - 1.0f) < 1e-3f);
			if (p.drive == Drive::Leg) ++wheels;
			if (p.drive == Drive::LegDoor) ++doors;
			if (p.drive == Drive::BayDoor) ++bays;
			grow(low, high, modelMesh(p.model), p.hinge);
			// Folded away and closed, nothing hangs below the aircraft; down, the wheels are the lowest thing.
			Vec3 at, size;
			Quat turned;
			CHECK(Pose().place(p, at, turned, size) == (p.drive != Drive::Leg && p.drive != Drive::LegWell && p.drive != Drive::SideWell));
			Pose down;
			down.gear = down.bay = down.side = 1.0f;
			CHECK(down.place(p, at, turned, size));
			if (p.drive == Drive::Leg) CHECK(std::fabs(turned.w) > 0.9999f);
			if (p.drive == Drive::LegDoor || p.drive == Drive::BayDoor) CHECK(std::fabs(turned.w) < 0.9f);
		}
		CHECK(wheels >= 3 && doors == (id == ModelId::MiG23 ? 7 : 6)); // the fin under its tail folds up with the wheels
		CHECK(bays == (id == ModelId::F22A || id == ModelId::Su57 || id == ModelId::S70 || id == ModelId::B2 || id == ModelId::F35 ? 2 : 0) && (bays == 0) == m.racks.empty());
		CHECK(std::fabs(low.z - m.ground) < 0.12f); // the wheels touch the ground
		CHECK(std::fabs((high.x - low.x) / real.length - 1.0f) < 0.025f);
		CHECK(std::fabs((high.y - low.y) / real.span - 1.0f) < (id == ModelId::F16C ? 0.09f : 0.025f)); // published without its wing-tip missiles
		CHECK(std::fabs((high.z - m.ground) / real.height - 1.0f) < 0.025f);
		CHECK(distance(low, farLow) < 2.8f + m.radius * 0.2f && distance(high, farHigh) < 1.5f);
		CHECK(std::fabs(low.y + high.y) < 0.05f); // both sides alike
	}
	context.clear();
}

// ---- Landscapes, skies and cities -----------------------------------------------------------------

void wave() {
	std::vector<WaveTile> tiles;
	auto add = [&tiles](int a, int b, int c, int d, int kind) {
		WaveTile t;
		t.side[0] = static_cast<uint8_t>(a); t.side[1] = static_cast<uint8_t>(b); t.side[2] = static_cast<uint8_t>(c); t.side[3] = static_cast<uint8_t>(d);
		t.kind = kind;
		WaveField::addTurns(tiles, t);
	};
	add(0, 0, 0, 0, 0); add(1, 0, 1, 0, 1); add(1, 1, 0, 0, 2); add(1, 1, 1, 0, 3); add(2, 0, 2, 0, 4); add(2, 0, 0, 0, 5); add(1, 2, 1, 2, 6);
	CHECK(tiles.size() == 1 + 2 + 4 + 4 + 2 + 4 + 2);
	int solved = 0;
	for (uint32_t seed = 1; seed <= 30; ++seed) {
		const int n = 34;
		WaveField f(tiles, n, n, seed);
		for (int k = 0; k < 60; ++k) f.leaveOut(static_cast<int>(hash32(seed * 97U + static_cast<uint32_t>(k)) % 34U), static_cast<int>(hash32(seed * 89U + static_cast<uint32_t>(k) + 7U) % 34U));
		if (!f.solve()) continue;
		++solved;
		bool match = true;
		for (int y = 0; y < n; ++y)
			for (int x = 0; x < n; ++x) {
				if (!f.used(x, y)) continue;
				if (f.used(x + 1, y)) match = match && f.tile(x, y).side[0] == f.tile(x + 1, y).side[2];
				if (f.used(x, y + 1)) match = match && f.tile(x, y).side[1] == f.tile(x, y + 1).side[3];
			}
		CHECK(match);
	}
	CHECK(solved == 30);
	// Two roads asked to meet a field without corners cannot be solved, and it says so.
	WaveField no({tiles[0]}, 2, 1, 1);
	no.allow(0, 0, 0);
	CHECK(!no.solve());
}

void air() {
	auto blueness = [](const Color& c) { return c.b / std::max(c.r, 1e-6f); };
	Color low, high;
	for (const float height : {0.06f, 0.75f}) {
		Environment e;
		e.sunDir = normalize(Vec3(std::sqrt(1.0f - height * height), 0.0f, height));
		e.air = 1.0f;
		Atmosphere a;
		a.settle(e, Color(0.3f, 0.3f, 0.3f));
		CHECK(a.table().size() == static_cast<size_t>(Atmosphere::kWide * Atmosphere::kTall * Atmosphere::kSlices));
		bool good = true;
		for (const Color& c : a.table()) good = good && std::isfinite(c.r + c.g + c.b) && c.r >= 0.0f && c.g >= 0.0f && c.b >= 0.0f && c.g < 60.0f;
		CHECK(good);
		// Air scatters blue most: overhead it is blue, along the horizon the blue is lost again.
		const Color top = a.look({0.0f, 0.0f, 1.0f}), side = a.look(normalize(Vec3(0.0f, 1.0f, 0.03f))), toSun = a.look(normalize(Vec3(1.0f, 0.0f, 0.05f)));
		CHECK(blueness(top) > 2.5f && blueness(top) > blueness(side) * 1.5f);
		(height < 0.5f ? low : high) = toSun;
		// The harmonics agree with adding up the light by hand, and rougher mirrors see a more even sky.
		for (const Vec3& n : {Vec3(0.0f, 0.0f, 1.0f), Vec3(1.0f, 0.0f, 0.0f), normalize(Vec3(-0.5f, 0.5f, 0.6f)), Vec3(0.0f, 0.0f, -1.0f)}) {
			float sum = 0.0f;
			const int dirs = 6000;
			for (int k = 0; k < dirs; ++k) {
				const float z = 1.0f - 2.0f * (static_cast<float>(k) + 0.5f) / static_cast<float>(dirs), t = 2.399963f * static_cast<float>(k), flat = std::sqrt(1.0f - z * z);
				const Vec3 d(std::cos(t) * flat, std::sin(t) * flat, z);
				sum += std::max(dot(n, d), 0.0f) * a.look(d).g * 4.0f / static_cast<float>(dirs);
			}
			CHECK_NEAR(a.ambient(n).g, sum, 0.12f * sum + 0.01f);
			CHECK_NEAR(a.look(n, 1.0f).g, sum, 0.40f * sum + 0.02f);
		}
	}
	CHECK(blueness(low) < 0.75f * blueness(high)); // a low sun is seen through more air, and reddens
}

void landscape(MissionId id) {
	Game* g = new Game();
	g->start("");
	g->launch(id, 0);
	const Scenery& s = g->world.scenery;
	const Terrain& t = s.terrain;
	const float n = static_cast<float>(Clipmap::kHalf);
	MeshData m;
	Clipmap* land = new Clipmap();
	land->follow(t, 1, {100.0f, -50.0f, 500.0f});
	Vec3 eye(100.0f, -50.0f, 500.0f);
	for (int step = 0; step < 40; ++step) { // a flight, with one long jump
		eye = eye + (step == 20 ? Vec3(9000.0f, -7000.0f, 0.0f) : Vec3(61.0f, 37.0f, 0.0f));
		land->follow(t, 1, eye);
	}
	Clipmap* fresh = new Clipmap();
	fresh->follow(t, 1, eye);
	for (int l = 0; l < Clipmap::kLevels; ++l) {
		const Clipmap::Level &a = land->level(l), &b = fresh->level(l);
		CHECK(a.cx == b.cx && a.cy == b.cy);
		CHECK(std::fabs(a.centre().x - eye.x) <= a.cell * 1.01f && std::fabs(a.centre().y - eye.y) <= a.cell * 1.01f);
		bool same = true, whole = true;
		for (size_t k = 0; k < a.verts.size(); ++k) {
			const LandVertex &p = a.verts[k], &q = b.verts[k];
			same = same && p.p.x == q.p.x && p.p.y == q.p.y && p.p.z == q.p.z && p.n.z == q.n.z && p.mix.w[2] == q.mix.w[2];
			float sum = 0.0f;
			for (const float w : p.mix.w) { sum += w; whole = whole && w >= -1e-4f; }
			whole = whole && std::fabs(sum - 1.0f) < 1e-3f && std::fabs(length(p.n) - 1.0f) < 1e-3f && p.n.z > 0.0f;
			// Away from the rim, the drawn ground is the ground that aircraft hit.
			if (k % 41 == 0 && std::max(std::fabs(p.p.x), std::fabs(p.p.y)) < 0.6f * n * a.cell) CHECK_NEAR(p.p.z, t.height(p.p.x + a.centre().x, p.p.y + a.centre().y), 0.05f);
		}
		CHECK(same);  // sliding the grids gives what working them out afresh gives
		CHECK(whole); // weights add up, slopes are sound
		if (l == 0) continue;
		// No cracks: the rim of the finer level lies on the triangles of this one, and covers its hole.
		const Clipmap::Level& in = land->level(l - 1);
		const int ox = in.cx / 2 - a.cx, oy = in.cy / 2 - a.cy, half = Clipmap::kHalf;
		CHECK(std::abs(ox) <= 1 && std::abs(oy) <= 1);
		auto at = [&](const Clipmap::Level& v, int i, int j) { return v.verts[static_cast<size_t>((j + half) * Clipmap::kSide + i + half)].p.z; };
		float gap = 0.0f;
		for (int k = -half; k <= half; ++k)
			for (int side = 0; side < 4; ++side) {
				const int i = side == 0 ? -half : (side == 1 ? half : k), j = side == 2 ? -half : (side == 3 ? half : k);
				const int i0 = (i - (i & 1)) / 2 + ox, j0 = (j - (j & 1)) / 2 + oy;
				gap = std::max(gap, std::fabs(at(in, i, j) - 0.5f * (at(a, i0, j0) + at(a, i0 + (i & 1), j0 + (j & 1)))));
			}
		CHECK_NEAR(gap, 0.0f, 0.02f);
	}
	for (const bool finest : {true, false}) {
		size_t total = 0;
		for (const Clipmap::Block& b : Clipmap::blocks(finest)) total += static_cast<size_t>(b.count);
		const size_t hole = finest ? 0 : static_cast<size_t>(4 * (Clipmap::kHalf / 2 - 1) * (Clipmap::kHalf / 2 - 1));
		CHECK(total == Clipmap::indices(finest).size() && total == 6 * (static_cast<size_t>(4 * Clipmap::kHalf * Clipmap::kHalf) - hole));
	}
	delete land;
	delete fresh;
	if (const Relief* r = t.relief()) { // water has carved, and laid down what it took
		float lowest = 0.0f, highest = 0.0f;
		for (const float v : r->change) { lowest = std::min(lowest, v); highest = std::max(highest, v); }
		CHECK(lowest < -8.0f && lowest > -320.0f && highest > 2.0f && highest < 320.0f);
		CHECK(r->map.size() == r->change.size() * 4);
		if (t.desc().biome == Biome::Canyon) // the river stays open
			for (float x = -20000.0f; x < 20000.0f; x += 40.0f)
				for (float y = -3000.0f; y < 3000.0f; y += 40.0f)
					if (t.canyonDistance(x, y) < -150.0f && t.height(x, y) > 75.0f) { CHECK(t.height(x, y) <= 75.0f); x = 1e9f; break; }
	}
	const bool town = id == MissionId::CastOff || id == MissionId::MirrorRoad || id == MissionId::CollectorNine || id == MissionId::NightAudit || id == MissionId::LastFerry || id == MissionId::LongDike;
	CHECK(s.streets.empty() != town);
	if (town) CHECK(s.boxes.size() > 150);
	for (size_t k = 0; k < s.boxes.size(); k += 13) CHECK(s.obstacle(s.boxes[k].x, s.boxes[k].y) >= s.boxes[k].top - 0.01f);
	if (t.hasWater()) { t.buildWater(m); checkMesh(m); }
	for (const StaticChunk& c : s.chunks) checkMesh(c.mesh);
	delete g;
}

// ---- Flight and weapons --------------------------------------------------------------------------

World* sky(int frame, int level, Biome biome = Biome::OpenSea) {
	World* w = new World();
	w->reset(77);
	TerrainDesc d;
	d.biome = biome;
	d.seed = 5;
	w->scenery.reset(d);
	w->level = level;
	w->spawnPlayer(frame, {0.0f, 0.0f, 2000.0f}, 0.0f);
	return w;
}

void flight() {
	for (int f = 0; f < kAirframeCount; ++f)
		for (int assisted = 0; assisted < 2; ++assisted) {
			context = std::string(airframe(f).name) + (assisted ? " assisted" : " direct");
			const AirframeSpec& spec = airframe(f);
			auto fly = [&](const PilotInput& in, float seconds, const std::function<void(const World&)>& each) {
				World* w = sky(f, 1);
				w->kit.assisted = assisted != 0;
				for (float t = 0.0f; t < seconds; t += kStep) { w->step(kStep, in); each(*w); }
				return w;
			};
			PilotInput in;
			World* w = fly(in, 10.0f, [](const World&) {}); // hands off: stays level
			CHECK_NEAR(w->player().pos.z, 2000.0f, 60.0f);
			CHECK_NEAR(w->player().speed, spec.cruise, spec.cruise * 0.12f);
			delete w;
			in.accelerate = 1.0f;
			w = fly(in, 25.0f, [&](const World& x) { CHECK(x.player().speed <= spec.top * 1.25f); });
			CHECK(w->player().speed > spec.top * 0.93f);
			delete w;
			in = PilotInput();
			in.pitch = 1.0f;
			w = fly(in, 1.5f, [](const World&) {});
			CHECK(w->player().pos.z > 2020.0f && w->player().forward().z > 0.25f);
			delete w;
			in = PilotInput();
			in.roll = 1.0f;
			w = fly(in, 0.35f, [](const World&) {});
			CHECK(w->player().rot.right().z < -0.1f);
			delete w;
			// Any mixture of controls keeps the numbers sane.
			Rng rng(static_cast<uint32_t>(f * 2 + assisted));
			w = sky(f, 1);
			w->kit.assisted = assisted != 0;
			w->playerImmortal = true;
			for (int i = 0; i < 60 * 60 && w->player().alive; ++i) {
				if (i % 20 == 0) { in.pitch = rng.bipolar(); in.roll = rng.bipolar(); in.yaw = rng.bipolar(); in.accelerate = rng.unit(); in.brake = rng.unit(); in.gun = rng.chance(0.3f); in.dart = rng.chance(0.3f); in.special = rng.chance(0.3f); in.flare = rng.chance(0.1f); in.nextTarget = rng.chance(0.2f); }
				w->step(rng.range(0.001f, 0.1f), in);
				if (!sound(*w)) { CHECK(sound(*w)); break; }
				CHECK_NEAR(length(w->player().forward()), 1.0f, 1e-3f);
			}
			delete w;
		}
	// The gentlest level pulls out of dives by itself when flight is assisted.
	context = "dive";
	for (int f = 0; f < kAirframeCount; ++f) {
		World* w = sky(f, 0, Biome::Archipelago);
		w->kit.assisted = true;
		w->player().rot = bodyRotation(-1.0f, 0.0f, 0.0f);
		for (int i = 0; i < 60 * 25; ++i) w->step(kStep, PilotInput());
		CHECK(w->player().alive);
		delete w;
	}
	context.clear();
}

void weapons() {
	for (int f = 0; f < kAirframeCount; ++f) {
		context = airframe(f).name;
		{ // the gun
			World* w = sky(f, 1);
			Unit& u = w->spawn(TypeId::S70, {600.0f, 0.0f, 2000.0f}, 0.0f);
			u.mode = AiMode::Drift;
			const int id = u.id;
			PilotInput in;
			in.gun = true;
			for (int i = 0; i < 60 * 12 && w->live(id); ++i) {
				Unit& p = w->player();
				if (const Unit* t = w->live(id)) p.rot = lookRotation(t->aim() - p.pos); // a perfect aim
				w->step(kStep, in);
			}
			CHECK(!w->live(id) && w->kit.shots > 0 && w->kit.hits > 0 && w->kit.kills == 1);
			delete w;
		}
		{ // darts: locks on, homes in, reloads, runs out
			World* w = sky(f, 1);
			Unit& u = w->spawn(TypeId::S70, {1500.0f, 200.0f, 2100.0f}, 0.0f);
			const int id = u.id, before = w->kit.darts;
			PilotInput in;
			for (int i = 0; i < 60 * 25 && w->live(id); ++i) {
				in.dart = w->kit.dart.locked() && (i % 40) < 5;
				Unit& p = w->player();
				if (const Unit* t = w->live(id)) p.rot = lookRotation(t->aim() - p.pos);
				w->step(kStep, in);
			}
			CHECK(!w->live(id) && w->kit.darts < before);
			delete w;
		}
		{ // the special weapon does harm to what it is meant for
			World* w = sky(f, 1);
			const bool ground = airframe(f).special == Special::Hammer;
			std::vector<int> ids;
			for (int k = 0; k < 4; ++k) ids.push_back((ground ? w->place(TypeId::Corvette, 1500.0f + 500.0f * static_cast<float>(k), 0.0f, 0.0f) : w->spawn(TypeId::MiG29, {1100.0f, -180.0f + 120.0f * static_cast<float>(k), 2000.0f}, 0.0f)).id);
			if (ground) w->player().pos.z = 700.0f;
			for (const int id : ids) w->get(id)->gunSafe = true;
			const int before = w->kit.special;
			float hurt = 0.0f;
			PilotInput in;
			for (int i = 0; i < 60 * 14; ++i) {
				in.special = i > 90 && (i % 80) < 70;
				w->step(kStep, in);
				w->playerImmortal = true;
			}
			for (const int id : ids) hurt += 1.0f - (w->live(id) ? w->get(id)->health() : 0.0f);
			CHECK(w->kit.special < before && w->kit.special >= 0);
			CHECK(hurt > 0.5f);
			delete w;
		}
	}
	context = "flares";
	int hitsWith = 0, hitsWithout = 0;
	for (int k = 0; k < 40; ++k)
		for (int use = 0; use < 2; ++use) {
			World* w = sky(0, 1);
			w->rng = Rng(static_cast<uint32_t>(k + 1));
			Unit& u = w->spawn(TypeId::MiG29, {-1300.0f, static_cast<float>(k * 20 - 400), 2000.0f}, 0.0f);
			u.gunSafe = true;
			w->launch(Ordnance::Writ, u, u.pos + Vec3(30.0f, 0.0f, 0.0f), {1.0f, 0.0f, 0.0f}, w->playerId);
			PilotInput in;
			for (int i = 0; i < 60 * 8; ++i) {
				in.flare = use && w->kit.incomingDist < 700.0f;
				w->step(kStep, in);
			}
			(use ? hitsWith : hitsWithout) += w->kit.damageTaken > 0.0f;
			delete w;
		}
	CHECK(hitsWithout > 10 && hitsWith * 3 < hitsWithout);
	context.clear();
}

void repeats() { // the same inputs give the same flight, so a reported problem can be replayed
	std::string first;
	for (int run = 0; run < 2; ++run) {
		Campaign c;
		bot::Plan plan;
		plan.maxRetries = 1;
		const bot::Report r = bot::play(MissionId::Shamal, c, 1, plan);
		char s[160];
		std::snprintf(s, sizeof s, "%d %d %.6f %.6f %.6f", r.won, r.kills, static_cast<double>(r.time), static_cast<double>(r.damage), static_cast<double>(r.linerHealth));
		if (run == 0) first = s;
		else CHECK(first == s);
	}
}

// ---- Sound ---------------------------------------------------------------------------------------

struct Heard { double power = 0.0, peak = 0.0; bool finite = true; };
Heard listen(Audio& a, const SoundState& s, float seconds, int rate) {
	Heard h;
	std::vector<float> buffer(1024);
	size_t n = 0;
	for (int i = 0; i < static_cast<int>(seconds * static_cast<float>(rate) / 512.0f); ++i) {
		a.setState(s);
		a.render(buffer.data(), 512);
		for (const float v : buffer) {
			h.finite = h.finite && std::isfinite(v);
			h.power += static_cast<double>(v) * static_cast<double>(v);
			h.peak = std::max(h.peak, std::fabs(static_cast<double>(v)));
			++n;
		}
	}
	h.power = std::sqrt(h.power / static_cast<double>(std::max<size_t>(n, 1)));
	return h;
}

void audio(int rate) {
	Audio* a = new Audio();
	float early[64] = {1.0f};
	a->render(early, 32); // before the bank is ready: silence, not noise
	CHECK(early[0] == 0.0f);
	a->prepare(rate);
	SoundState quiet;
	quiet.music = 0.0f;
	quiet.effects = 1.0f;
	for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
		context = "effect " + std::to_string(i);
		listen(*a, quiet, 2.5f, rate); // let the last one ring out
		a->play(static_cast<Sfx>(i));
		const Heard h = listen(*a, quiet, 1.0f, rate);
		CHECK(h.finite && h.peak <= 1.0 && h.power > 0.0005);
	}
	SoundState s;
	s.music = 1.0f;
	s.effects = 0.0f;
	for (int track = 0; track < 5; ++track) {
		context = "track " + std::to_string(track);
		s.track = track;
		s.tension = 0.2f;
		const Heard calm = listen(*a, s, 9.0f, rate);
		s.tension = 1.0f;
		const Heard tense = listen(*a, s, 9.0f, rate);
		CHECK(calm.finite && tense.finite && calm.peak <= 1.0 && tense.peak <= 1.0 && calm.power > 0.002 && tense.power > 0.004);
	}
	context = "everything at once";
	s.effects = 1.0f;
	s.engine = s.boost = s.speed = s.strain = s.rain = s.storm = s.missile = s.lock = 1.0f;
	s.gun = s.stall = s.pullUp = true;
	s.voice = 3;
	for (int k = 0; k < 40; ++k) {
		for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) a->play(static_cast<Sfx>(i), 1.0f, (i % 3) - 1.0f);
		const Heard h = listen(*a, s, 0.1f, rate);
		CHECK(h.finite && h.peak <= 1.0);
	}
	context = "volume at zero";
	SoundState off;
	off.music = off.effects = 0.0f;
	listen(*a, off, 4.0f, rate);
	CHECK(listen(*a, off, 1.0f, rate).peak < 0.002);
	context.clear();
	delete a;
}

// ---- Sorties -------------------------------------------------------------------------------------

struct Branch {
	const char* name;
	MissionId id;
	RoakeFate fate;
	bool spare, governors;
	Ending ending;
	Route road = Route::Glass; // decides which aircraft the player owns by then
};
const Branch branches[] = {
	{"cast-off", MissionId::CastOff, RoakeFate::Unknown, true, false, Ending::None},
	{"exact-change", MissionId::ExactChange, RoakeFate::Unknown, true, false, Ending::None},
	{"mirror-road", MissionId::MirrorRoad, RoakeFate::Unknown, true, false, Ending::None},
	{"low-ceiling", MissionId::LowCeiling, RoakeFate::Unknown, true, false, Ending::None, Route::Ribs},
	{"collector-nine-spare", MissionId::CollectorNine, RoakeFate::Unknown, true, false, Ending::None},
	{"collector-nine-shoot", MissionId::CollectorNine, RoakeFate::Unknown, false, false, Ending::None},
	{"night-audit-glass", MissionId::NightAudit, RoakeFate::Spared, true, false, Ending::None},
	{"night-audit-ribs", MissionId::NightAudit, RoakeFate::Spared, true, false, Ending::None, Route::Ribs},
	{"hard-currency-glass", MissionId::HardCurrency, RoakeFate::Killed, true, false, Ending::None},
	{"hard-currency-ribs", MissionId::HardCurrency, RoakeFate::Killed, true, false, Ending::None, Route::Ribs},
	{"shamal-spared", MissionId::Shamal, RoakeFate::Spared, true, false, Ending::None},
	{"shamal-killed", MissionId::Shamal, RoakeFate::Killed, true, false, Ending::None},
	{"the-eye-far-shore", MissionId::TheEye, RoakeFate::Killed, true, false, Ending::FarShore},
	{"the-eye-open-sky", MissionId::TheEye, RoakeFate::Killed, true, true, Ending::OpenSky},
	{"the-eye-first-rain", MissionId::TheEye, RoakeFate::Spared, true, true, Ending::FirstRain},
	{"old-iron", MissionId::OldIron, RoakeFate::Unknown, true, false, Ending::None},
	{"speed-limit", MissionId::SpeedLimit, RoakeFate::Unknown, true, false, Ending::None},
	{"last-ferry", MissionId::LastFerry, RoakeFate::Unknown, true, false, Ending::None},
	{"long-dike", MissionId::LongDike, RoakeFate::Unknown, true, false, Ending::None},
	{"the-eye-together", MissionId::TheEye, RoakeFate::Spared, true, false, Ending::FarShore},
};

void sortie(const Branch& b, int level) {
	Campaign c;
	c.difficulty = level;
	c.route = b.road;
	const bool job = static_cast<int>(b.id) >= kStoryCount;
	while (!job && c.next != static_cast<int>(b.id) && c.next < kStoryCount) { c.roake = b.fate; c.complete(static_cast<MissionId>(c.next), 6); }
	CHECK(job ? c.next == 0 : c.next == static_cast<int>(b.id));
	c.roake = b.fate;
	bot::Plan plan;
	plan.spareRoake = b.spare;
	plan.breakGovernors = b.governors;
	plan.maxRetries = 14; // the bot is a mediocre pilot; checkpoints are part of what this checks
	const bot::Report r = bot::play(b.id, c, missionInfo(b.id).suggested, plan);
	CHECK(r.won);
	CHECK(r.finite);
	CHECK(r.ending == b.ending || (b.fate == RoakeFate::Spared && b.id == MissionId::TheEye && r.ending == Ending::FirstRain)); // Roake may finish the job alone
	CHECK(r.force >= 1 && r.force <= 12);
	CHECK(r.maxUnits < 200 && r.maxMissiles < 200 && r.maxBullets < 600);
	if (b.id == MissionId::CollectorNine) CHECK(c.roake == (b.spare ? RoakeFate::Spared : RoakeFate::Killed));
	std::printf("  %-20s %-6s %-8s %2d attempts %4.0f s force %2d %s\n", b.name, difficulty(level).name, airframe(missionInfo(b.id).suggested).name, r.retries + 1, static_cast<double>(r.time), r.force, r.won ? "" : r.lastLoss.c_str());
}

// Every sortie starts from every checkpoint, and once more from there after a failure.
void restarts(MissionId id) {
	Campaign played;
	played.roake = RoakeFate::Spared;
	const std::vector<int> stages = bot::play(id, played, missionInfo(id).suggested, bot::Plan()).checkpoints;
	for (int fate = 1; fate <= 2; ++fate)
		for (const int stage : stages) {
			context = std::string(missionInfo(id).title) + " stage " + std::to_string(stage);
			World* w = new World();
			Radio radio;
			Campaign c;
			c.roake = static_cast<RoakeFate>(fate);
			std::unique_ptr<Mission> m = Mission::create(id);
			m->begin(id, *w, radio, c, missionInfo(id).suggested, stage, true);
			for (int attempt = 0; attempt < 3; ++attempt) {
				CHECK(!m->goals.empty());
				CHECK(w->hasPlayer() && w->player().alive);
				Autopilot pilot;
				pilot.holdFire = true;
				for (int i = 0; i < 60 * 12; ++i) {
					w->step(kStep, pilot.fly(*w, kStep));
					m->update(kStep);
					if (i == 60 * 3) CHECK(w->player().alive); // nobody starts inside a mountain or a missile
				}
				CHECK(sound(*w));
				CHECK(m->stage >= (attempt < 2 ? stage : 0)); // the last attempt starts from the beginning
				w->events.clear();
				w->destroy(w->player(), -1);
				for (int i = 0; i < 60 * 5; ++i) { m->update(kStep); w->step(kStep, PilotInput()); }
				CHECK(m->result == Mission::Result::Lost && !m->lostReason.empty());
				m = m->retry(attempt == 1);
			}
			delete w;
		}
	context.clear();
}

// ---- The whole game, through its controls ----------------------------------------------------------

const char* screenName(Screen s) {
	static const char* names[] = {"title", "prologue", "chart", "briefing", "hangar", "flying", "debrief", "ending", "credits"};
	return names[static_cast<size_t>(s)];
}

struct Shape { const char* name; float aspect, height; };
const Shape shapes[] = {{"wide", 16.0f / 9.0f, 1080.0f}, {"square", 4.0f / 3.0f, 768.0f}, {"ultrawide", 21.0f / 9.0f, 1440.0f}, {"phone", 19.5f / 9.0f, 390.0f}};

// Someone in front of the game who can only press things and read the screen.
class Person {
public:
	Game* g = new Game();
	Device how;
	Shape shape;

	Person(Device d, const Shape& s) : how(d), shape(s) { g->displayHeight = s.height; g->start(""); }
	~Person() { delete g; }
	Person(const Person&) = delete;
	Person& operator=(const Person&) = delete;

	void tick(const RawInput& r, float dt = kStep) {
		g->update(dt, r, shape.aspect);
		where();
		for (const Vec2& p : g->ui.points)
			if (!std::isfinite(p.x + p.y)) { CHECK(!"a shape without a place on screen"); return; }
		for (const FxVertex& v : g->fx.verts)
			if (!std::isfinite(v.p.x + v.p.y + v.p.z + v.c.r + v.c.g + v.c.b + v.c.a)) { CHECK(!"an effect without a place"); return; }
		for (const Instance& i : g->instances)
			if (!finite(i.pos) || !std::isfinite(i.rot.w)) { CHECK(!"a model without a place"); return; }
		CHECK(g->ui.cmds.size() < 6000);
		CHECK(finite(g->view.pos) && g->view.fov > 0.1f && g->view.fov < 2.6f);
	}
	void wait(float seconds) { for (float t = 0.0f; t < seconds; t += kStep) tick(idle()); }
	void press(Key k) {
		RawInput r = idle();
		r.down[static_cast<size_t>(k)] = true;
		tick(r); tick(r); tick(idle());
	}
	void point(const Vec2& at) { // click or tap, in canvas units
		const Vec2 p(at.x / g->ui.width, at.y / g->ui.height);
		RawInput r = idle();
		if (how == Device::Touch) {
			r.touches.push_back({1, p});
			tick(r); tick(r);
			tick(idle());
		} else {
			hand = p;
			r.pointer = p;
			r.mouseDX = 9.0f;
			tick(r);
			r.mouseDX = 0.0f;
			r.down[static_cast<size_t>(Key::MouseLeft)] = true;
			tick(r); tick(r);
			tick(idle());
		}
	}
	const DrawCmd* find(const std::string& text) const {
		for (const DrawCmd& c : g->ui.cmds)
			if (c.type == static_cast<uint32_t>(DrawType::Text) && g->ui.textPool.compare(c.first, c.count, text) == 0 && c.count == text.size()) return &c;
		return nullptr;
	}
	bool sees(const std::string& text) const { return find(text) != nullptr; }
	bool marked(const std::string& text) const { const DrawCmd* c = find(text); return c && c->r > 0.8f && c->g < 0.7f && c->b < 0.3f; } // saffron
	// Picks a menu entry or a button by the words on it.
	void choose(const std::string& text, Key shortcut = Key::Count) {
		const DrawCmd* c = find(text);
		if (!c) { CHECK(!"the words are on the screen"); std::printf("    looked for \"%s\"\n", text.c_str()); return; }
		if (pointing()) { const float left = (c->style >> 8 & 255U) == 0U ? 12.0f : 0.0f; point({c->x + left, c->y}); return; }
		if (shortcut != Key::Count) { press(pad() ? (shortcut == Key::Enter ? Key::PadA : Key::PadB) : shortcut); return; }
		for (int i = 0; i < 12 && !marked(text); ++i) press(pad() ? Key::PadDown : Key::Down);
		CHECK(marked(text));
		press(pad() ? Key::PadA : Key::Enter);
	}
	void arrive(Screen s, float patience = 3.0f) {
		for (float t = 0.0f; t < patience && g->screen != s; t += kStep) tick(idle());
		if (g->screen != s) { CHECK(!"the next screen opened"); std::printf("    wanted %s, still on %s\n", screenName(s), screenName(g->screen)); }
		wait(0.6f);
	}
	// Words stay on the canvas and do not run into each other.
	void readable() {
		struct Box { float x0, y0, x1, y1; std::string s; };
		std::vector<Box> boxes;
		where();
		for (const DrawCmd& c : g->ui.cmds) {
			if (c.type != static_cast<uint32_t>(DrawType::Text) || c.a < 0.12f || c.count == 0) continue;
			const std::string s = g->ui.textPool.substr(c.first, c.count);
			const float w = DrawList::textWidth(s, static_cast<Font>(c.style & 255U), c.size), align = static_cast<float>(c.style >> 8 & 255U) * 0.5f;
			const Box b = {c.x - w * align, c.y - c.size * 0.36f, c.x + w * (1.0f - align), c.y + c.size * 0.36f, s};
			if (b.x0 < 2.0f || b.y0 < 2.0f || b.x1 > g->ui.width - 2.0f || b.y1 > g->ui.height - 2.0f) { CHECK(!"text inside the screen"); std::printf("    \"%s\" at %.0f..%.0f, %.0f..%.0f of %.0f x %.0f\n", s.c_str(), static_cast<double>(b.x0), static_cast<double>(b.x1), static_cast<double>(b.y0), static_cast<double>(b.y1), static_cast<double>(g->ui.width), static_cast<double>(g->ui.height)); }
			for (const Box& o : boxes)
				if (o.s != s && b.x0 < o.x1 - 2.0f && b.x1 > o.x0 + 2.0f && b.y0 < o.y1 - 2.0f && b.y1 > o.y0 + 2.0f) { CHECK(!"texts keep apart"); std::printf("    \"%s\" and \"%s\"\n", o.s.c_str(), s.c_str()); }
			boxes.push_back(b);
		}
		CHECK(!boxes.empty());
	}
	bool pad() const { return how == Device::Gamepad; }
	bool pointing() const { return how == Device::Touch || mouse; }
	bool mouse = false; // menus with the mouse instead of the keys

	RawInput idle() const {
		RawInput r;
		r.pointer = hand;
		return r;
	}

private:
	Vec2 hand{0.98f, 0.98f};
	void where() { context = std::string(shape.name) + " " + screenName(g->screen) + " panel " + std::to_string(static_cast<int>(g->panel)); }
};

void walk(Device how, bool mouse, const Shape& shape) {
	Person p(how, shape);
	p.mouse = mouse;
	Game& g = *p.g;
	const Key go = Key::Enter, back = Key::Escape;
	p.wait(6.0f);
	CHECK(g.screen == Screen::Title);
	p.readable();
	if (p.pointing()) p.point({g.ui.width * 0.5f, g.ui.height * 0.5f});
	else p.press(p.pad() ? Key::PadMenu : Key::Space);
	p.wait(0.4f);
	CHECK(g.panel == Panel::Main);
	p.readable();
	p.choose("CONTROLS");
	p.wait(0.4f);
	CHECK(g.panel == Panel::Keys);
	p.readable();
	if (p.pointing()) p.point({g.ui.width * 0.5f, g.ui.height * 0.5f});
	else p.press(p.pad() ? Key::PadB : back);
	p.wait(0.4f);
	p.choose("BEGIN");
	p.wait(0.4f);
	CHECK(g.panel == Panel::Level);
	p.readable();
	p.choose("GALE");
	p.arrive(Screen::Prologue);
	CHECK(g.camp.difficulty == 1);
	p.wait(1.0f);
	if (!p.pointing()) p.press(p.pad() ? Key::PadA : go); // shows the rest of the page at once
	else p.wait(45.0f);
	p.readable();
	p.choose("TO THE CHART", go);
	p.arrive(Screen::Chart);
	p.readable();
	p.choose("BRIEFING", go);
	p.arrive(Screen::Briefing);
	p.wait(14.0f); // the text writes itself
	p.readable();
	p.choose("HANGAR", go);
	p.arrive(Screen::Hangar);
	p.wait(1.0f);
	p.readable();
	// The next aircraft is ready to fly as well.
	if (p.pointing()) p.choose(">");
	else p.press(p.pad() ? Key::PadRight : Key::Right);
	p.wait(1.0f);
	CHECK(p.sees(airframe(missionInfo(MissionId::CastOff).suggested + 1).name) && p.sees("LAUNCH"));
	p.readable();
	if (p.pointing()) p.choose("<");
	else p.press(p.pad() ? Key::PadLeft : Key::Left);
	p.wait(1.0f);
	p.choose("LAUNCH", go);
	p.arrive(Screen::Flying);
	CHECK(g.mission && g.mission->id == MissionId::CastOff);

	// The sortie begins on the taxiway. Hold the button that skips the way to the fight.
	CHECK(g.mission->phase == Mission::Phase::Departure && g.world.kit.grounded);
	p.wait(0.5f);
	p.readable();
	for (int i = 0; i < 90 && g.mission->phase == Mission::Phase::Departure; ++i) {
		RawInput r = p.idle();
		if (how == Device::Touch) r.touches.push_back({3, {g.controls.buttons.size() > 3 ? g.controls.buttons[3].at.x / g.ui.width : 0.9f, g.controls.buttons.size() > 3 ? g.controls.buttons[3].at.y / g.ui.height : 0.5f}});
		else r.down[static_cast<size_t>(p.pad() ? Key::PadRight : Key::Enter)] = true;
		p.tick(r);
	}
	CHECK(g.mission->phase == Mission::Phase::Sortie && !g.world.kit.grounded);
	p.wait(1.0f);

	// Steer to the right with whatever is at hand.
	auto steer = [&](float seconds) {
		for (float t = 0.0f; t < seconds; t += kStep) {
			RawInput r = p.idle();
			if (how == Device::Touch) { r.touches.push_back({7, {0.2f, 0.7f}}); if (t > 0.05f) r.touches[0].at.x = 0.26f; }
			else if (p.pad()) r.padLX = 0.9f;
			else if (mouse) r.mouseDX = t < 0.4f ? 12.0f : 0.0f;
			else r.down[static_cast<size_t>(Key::Right)] = true;
			p.tick(r);
		}
	};
	const Vec3 before = g.world.player().forward();
	steer(1.6f);
	const Vec3 after = g.world.player().forward();
	CHECK(cross(before, after).z > 0.05f);
	CHECK(g.controls.device == how);

	// Pause, options, controls, and back into the air.
	auto pause = [&] {
		if (how == Device::Touch) { p.tick(p.idle()); CHECK(!g.controls.buttons.empty()); p.point(g.controls.buttons[8].at); }
		else p.press(p.pad() ? Key::PadMenu : back);
		p.wait(0.4f);
		CHECK(g.panel == Panel::Pause);
	};
	pause();
	p.readable();
	const Vec3 still = g.world.player().pos;
	p.wait(1.0f);
	CHECK_NEAR(distance(still, g.world.player().pos), 0.0f, 1e-6f);
	p.choose("OPTIONS");
	p.wait(0.4f);
	CHECK(g.panel == Panel::Options);
	const std::string options = g.camp.save();
	static const char* names[] = {"WIND", "FLIGHT", "MOUSE STEERS", "INVERT PITCH", "CAMERA SHAKE", "SOFT FLASHES", "MUSIC", "EFFECTS"};
	for (const char* n : names) {
		const std::string was = g.camp.save();
		if (p.pointing()) { const DrawCmd* c = p.find(n); if (c) p.point({c->x + 600.0f, c->y}); }
		else {
			for (int i = 0; i < 10 && !p.marked(n); ++i) p.press(p.pad() ? Key::PadDown : Key::Down);
			p.press(p.pad() ? Key::PadRight : Key::Right);
		}
		p.readable();
		CHECK(g.camp.save() != was);
		if (p.pointing()) { const DrawCmd* c = p.find(n); if (c) p.point({c->x + 350.0f, c->y}); }
		else p.press(p.pad() ? Key::PadLeft : Key::Left);
		CHECK(g.camp.save() == was);
	}
	CHECK(g.camp.save() == options);
	p.choose("DONE");
	p.wait(0.4f);
	CHECK(g.panel == Panel::Pause);
	p.choose("CONTROLS");
	p.wait(0.4f);
	p.readable();
	if (p.pointing()) p.point({g.ui.width * 0.5f, g.ui.height * 0.5f});
	else p.press(p.pad() ? Key::PadB : back);
	p.wait(0.3f);
	p.choose("RESUME");
	p.wait(0.5f);
	CHECK(g.panel == Panel::None && g.screen == Screen::Flying);

	// Hit the open sea, try again.
	g.world.player().pos = {-5700.0f, -4300.0f, 900.0f};
	g.world.player().rot = bodyRotation(-1.3f, 0.0f, 0.0f);
	g.world.kit.assisted = false;
	for (int i = 0; i < 60 * 40 && g.panel != Panel::Failed; ++i) p.tick(p.idle());
	p.wait(0.5f);
	CHECK(g.panel == Panel::Failed);
	p.readable();
	p.choose("TRY AGAIN");
	p.wait(0.5f);
	CHECK(g.panel == Panel::None && g.world.player().alive && g.mission->retries == 1);

	// The rest of the sortie flies itself; every view, and all that a sortie puts on screen.
	g.autoFly = true;
	for (int i = 0; i < 60 * 500 && g.screen == Screen::Flying; ++i) {
		g.world.playerImmortal = true;
		if (i % 600 == 300) { if (how == Device::Touch) { p.tick(p.idle()); p.point(g.controls.buttons[9].at); } else p.press(p.pad() ? Key::PadView : Key::C); }
		p.tick(p.idle());
		if (g.panel == Panel::Failed) p.choose("TRY AGAIN");
	}
	CHECK(g.screen == Screen::Debrief && g.mission->landed);
	CHECK(g.saveWanted && g.camp.flown(MissionId::CastOff) && g.camp.next == 1);
	p.wait(4.0f);
	p.readable();
	p.choose("CONTINUE", go);
	p.arrive(Screen::Chart);
	p.readable();
	p.choose("BRIEFING", go);
	p.arrive(Screen::Briefing);
	if (p.pointing()) p.choose("CHART");
	else p.press(p.pad() ? Key::PadB : back);
	p.arrive(Screen::Chart);
	if (how == Device::Touch) p.choose("TITLE");
	else p.press(p.pad() ? Key::PadB : back); // with a mouse the key still works
	p.arrive(Screen::Title, 6.0f);
	if (p.pointing()) p.point({g.ui.width * 0.5f, g.ui.height * 0.5f});
	else p.press(p.pad() ? Key::PadMenu : Key::Space);
	p.wait(0.4f);
	p.readable();
	p.choose("NEW VOYAGE");
	p.wait(0.4f);
	p.readable();
	p.choose("KEEP FLYING");
	p.wait(0.4f);
	p.choose("CREDITS");
	p.arrive(Screen::Credits);
	p.wait(20.0f);
	p.readable();
	context.clear();
}

// Every briefing, aircraft, chart and ending fits every screen shape.
void pages(const Shape& shape) {
	Person p(Device::Keyboard, shape);
	Game& g = *p.g;
	auto open = [&](Screen s) { g.go(s); p.arrive(s, 6.0f); };
	for (int i = 0; i < kMissionCount; ++i) {
		g.camp.next = std::min(i, kStoryCount);
		g.picked = static_cast<MissionId>(i);
		open(Screen::Chart);
		p.readable();
		open(Screen::Briefing);
		p.press(Key::Enter);
		p.wait(0.2f);
		p.readable();
		g.camp.best[i] = i + 3;
	}
	open(Screen::Hangar);
	for (int i = 0; i < kAirframeCount; ++i) { p.wait(1.2f); p.readable(); p.press(Key::Right); }
	for (int i = 0; i < kAirframeCount; ++i) { // every aircraft of both sides flies from the first day
		g.camp = Campaign();
		g.picked = MissionId::CastOff;
		open(Screen::Hangar);
		const int start = missionInfo(g.picked).suggested, want = (start + i) % kAirframeCount;
		for (int k = 0; k < i; ++k) { p.press(Key::Right); p.wait(0.2f); }
		p.wait(0.5f);
		CHECK(p.sees(airframe(want).name) && p.sees("LAUNCH"));
		p.press(Key::Enter);
		p.arrive(Screen::Flying);
		CHECK(g.world.kit.frame == want && g.world.spec().model == airframe(want).model);
	}
	for (int e = 1; e <= 3; ++e) {
		g.launch(MissionId::TheEye, 1, 1);
		p.wait(0.5f);
		g.mission->ending = static_cast<Ending>(e);
		g.mission->result = Mission::Result::Won;
		p.arrive(Screen::Debrief);
		p.wait(4.0f);
		p.readable();
		p.press(Key::Enter);
		p.arrive(Screen::Ending);
		p.wait(1.0f); // an ending cannot be skipped by accident
		p.press(Key::Enter);
		p.wait(0.3f);
		p.readable();
		p.wait(1.0f);
		p.press(Key::Enter);
		p.arrive(Screen::Credits);
		CHECK((g.camp.endings >> e & 1U) == 1U);
		p.wait(20.0f);
		p.readable();
	}
	CHECK(p.sees("Endings found: 3 of 3"));
	context.clear();
}

// Instruments, radio and effects over a whole sortie on a small screen; and the title left alone.
void display(MissionId id) {
	Person p(Device::Keyboard, shapes[static_cast<size_t>(id) % 4]);
	Game& g = *p.g;
	g.camp.roake = static_cast<int>(id) % 2 ? RoakeFate::Spared : RoakeFate::Killed;
	size_t longest = 0;
	Campaign played = g.camp;
	for (const int stage : bot::play(id, played, missionInfo(id).suggested, bot::Plan()).checkpoints) {
		g.launch(id, missionInfo(id).suggested, stage);
		g.autoFly = true;
		for (int i = 0; i < 60 * 45 && g.screen == Screen::Flying; ++i) {
			g.world.playerImmortal = true;
			p.tick(p.idle());
			if (g.radio.speaking()) longest = std::max(longest, DrawList::wrap(g.radio.line().text, Font::Body, 25.0f, clampf(g.ui.width * 0.5f - 250.0f, 470.0f, 730.0f) - 92.0f).size());
			if (g.panel == Panel::Failed) p.press(Key::Enter);
		}
		CHECK(g.fx.verts.size() / 4 < 7000); // Unreal shows at most seven thousand
	}
	CHECK(longest >= 1 && longest <= 7);
	context.clear();
}
void titleAlone() {
	Person p(Device::Keyboard, shapes[0]);
	p.wait(60.0f * 6.0f);
	CHECK(p.g->screen == Screen::Title && p.g->world.units.size() < 200);
	context.clear();
}

// ---- Jobs ----------------------------------------------------------------------------------------

// Every view shows the aircraft, or the inside of it, and changing views never makes the picture jump.
void cameras() {
	Person someone(Device::Keyboard, shapes[0]);
	Game& g = *someone.g;
	g.launch(MissionId::CastOff, 3);
	g.autoFly = true;
	g.world.playerImmortal = true;
	someone.wait(6.0f);
	auto place = [&] { const Unit& p = g.world.player(); return p.rot.unrotate(g.view.pos - p.pos); };
	std::array<int, static_cast<size_t>(ViewMode::Count)> seen{};
	for (int turn = 0; turn < 2 * static_cast<int>(ViewMode::Count); ++turn) {
		const ViewMode from = g.rig.mode;
		const Vec3 start = place();
		someone.press(Key::C);
		CHECK(g.rig.mode != from);
		const bool cut = g.rig.mode == ViewMode::Flyby || from == ViewMode::Flyby; // a camera that stands still is a cut
		if (!cut) CHECK(distance(place(), start) < 12.0f);
		++seen[static_cast<size_t>(g.rig.mode)];
		someone.wait(1.5f);
		const Unit& p = g.world.player();
		context = "view " + std::to_string(static_cast<int>(g.rig.mode));
		CHECK(g.rig.seated() == (g.rig.mode == ViewMode::Nose));
		if (g.rig.mode == ViewMode::Nose) { CHECK(distance(g.view.pos, p.pos) < 12.0f); continue; }
		Vec2 at;
		g.view.aspect = shapes[0].aspect;
		CHECK(g.view.project(p.pos, at) && std::fabs(at.x) < 1.0f && std::fabs(at.y) < 1.1f);
	}
	for (const int n : seen) CHECK(n == 2);
	context.clear();
	const ViewMode outside = g.rig.mode;
	someone.press(Key::B); // straight into the cockpit, and back to the same place outside
	someone.wait(1.0f);
	CHECK(outside == ViewMode::Nose || g.rig.seated());
	someone.press(Key::B);
	someone.wait(1.0f);
	CHECK(outside == ViewMode::Nose || g.rig.mode == outside);
	const Unit& p = g.world.player(); // the displays tell the truth
	CHECK_NEAR(g.gauges.speed, p.speed * 3.6f, 1.0f);
	CHECK_NEAR(g.gauges.altitude, std::max(p.pos.z, 0.0f), 1.0f);
	CHECK_NEAR(g.gauges.hull, p.health(), 0.01f);
	CHECK_NEAR(g.gauges.pitch, std::asin(clampf(p.forward().z, -1.0f, 1.0f)), 0.01f);
}

// From the taxiway into the air, on to the fight, and after it back on to the runway.
void base(MissionId id, int half) { // in two halves, the aircraft with even and with odd numbers
	Person someone(Device::Keyboard, shapes[0]);
	Game& g = *someone.g;
	for (int frame = half; frame < kAirframeCount; frame += 2) {
		context = std::string("sortie ") + std::to_string(static_cast<int>(id) + 1) + ", " + airframe(frame).name;
		g.launch(id, frame, 0, true);
		g.autoFly = true;
		CHECK(g.mission->phase == Mission::Phase::Departure && g.world.kit.grounded);
		float t = 0.0f, rolled = 0.0f, left = 0.0f;
		Vec3 last = g.world.player().pos;
		while (g.mission->phase == Mission::Phase::Departure && g.mission->result == Mission::Result::Running && t < 240.0f) {
			someone.tick(someone.idle());
			t += 1.0f / 60.0f;
			const Unit& p = g.world.player();
			if (g.world.kit.grounded) {
				rolled += distance(p.pos, last);
				CHECK(std::fabs(p.pos.z - g.world.wheelsAt(p.pos) - g.world.stance()) < 0.4f);
				left = t;
			}
			last = p.pos;
			for (const Unit& u : g.world.units) // nobody drives through anybody
				if (u.mode == AiMode::Scripted) CHECK(distance(u.pos, p.pos) > 20.0f);
		}
		CHECK(g.mission->result == Mission::Result::Running && g.world.player().alive);
		CHECK(g.mission->phase == Mission::Phase::Sortie && g.mission->stage == 0 && g.mission->missionTime < 1.0f);
		CHECK(!g.world.kit.safe && !g.world.kit.grounded);
		const float out = t;
		someone.wait(2.0f);
		g.world.playerImmortal = false;
		g.world.player().invulnerable = true;
		if (id == MissionId::LowCeiling) g.world.player().pos.z = 1400.0f; // that fight ends above the canyon
		const int score = g.world.kit.score;
		g.mission->finish();
		t = 0.0f;
		float sink = 0.0f;
		while (g.screen == Screen::Flying && g.mission->result == Mission::Result::Running && t < 300.0f) {
			someone.tick(someone.idle());
			t += 1.0f / 60.0f;
			sink = std::max(sink, g.world.kit.touchSink);
		}
		CHECK(g.mission->result == Mission::Result::Won && g.mission->landed && g.world.player().alive);
		CHECK(g.world.kit.score >= score + 300);
		if (std::getenv("SG_TALK")) std::printf("%s: rolled %.0f m in %.0f s, there after %.0f s, home in %.0f s, sink %.1f\n", context.c_str(), rolled, left, out, t, sink);
	}
	if (half) { context.clear(); return; }
	// In direct flight the glide path is flown just the same when the stick is left alone.
	for (const int frame : {0, 5, 8, 10}) {
		context = std::string("direct landing, sortie ") + std::to_string(static_cast<int>(id) + 1) + ", " + airframe(frame).name;
		g.launch(id, frame, 0, true);
		g.autoFly = false;
		g.mission->skip();
		someone.wait(1.0f);
		g.mission->finish();
		someone.wait(0.2f);
		CHECK(g.mission->phase == Mission::Phase::Return);
		World& w = g.world;
		w.kit.assisted = false;
		w.playerImmortal = false;
		Unit& p = w.player();
		p.invulnerable = true;
		const Vec2 d = dirFromAngle(w.strip.yaw);
		p.pos = w.strip.aim - Vec3(d.x, d.y, 0.0f) * 2800.0f + Vec3(-d.y * 60.0f, d.x * 60.0f, 2800.0f * w.strip.slope + 20.0f);
		p.rot = yawRotation(w.strip.yaw);
		p.speed = w.spec().minSpeed * 1.3f;
		p.vel = p.forward() * p.speed;
		w.kit.grounded = false;
		w.kit.climbOut = 0.0f;
		for (float t = 0.0f; t < 120.0f && g.mission->result == Mission::Result::Running; t += kStep) someone.tick(someone.idle());
		CHECK(g.mission->result == Mission::Result::Won && g.mission->landed && p.alive);
	}
	// Skipping both ways, and a crash on the ground.
	g.launch(id, 0, 0, true);
	g.autoFly = false;
	g.mission->skip();
	someone.wait(1.0f);
	CHECK(g.mission->phase == Mission::Phase::Sortie && g.mission->homeward);
	g.world.playerImmortal = true;
	g.mission->finish();
	someone.wait(0.2f);
	CHECK(g.mission->phase == Mission::Phase::Return);
	g.mission->skip();
	someone.wait(0.2f);
	CHECK(g.mission->result == Mission::Result::Won && !g.mission->landed);
	g.launch(id, 0, 0, true);
	g.world.destroy(g.world.player(), -1, false);
	someone.wait(6.0f);
	CHECK(g.panel == Panel::Failed);
	someone.press(Key::Enter);
	CHECK(g.mission->phase == Mission::Phase::Departure && g.world.kit.grounded && g.mission->retries == 0);
	context.clear();
}

// Down on open ground with the keyboard, to a halt, and away again. Water and steep slopes do not carry.
void anywhere(MissionId id) {
	Person someone(Device::Keyboard, shapes[0]);
	Game& g = *someone.g;
	int tried = 0, wet = 0, steep = 0;
	for (const int turn : {0, 5, 8, 10, 100, 105, 108, 110}) { // assisted, then direct flight
		const int frame = turn % 100;
		context = std::string("open ground, sortie ") + std::to_string(static_cast<int>(id) + 1) + ", " + airframe(frame).name + (turn < 100 ? "" : " direct");
		g.launch(id, frame);
		g.world.kit.assisted = turn < 100;
		someone.wait(0.2f);
		World& w = g.world;
		Vec3 spot;
		float yaw = 0.0f;
		bool found = false;
		for (int k = 0; k < 6000 && !found; ++k) { // a gentle strip with a free way in and out
			const float a = 2.4f * static_cast<float>(k), r = 90.0f * std::sqrt(static_cast<float>(k));
			spot = Vec3(std::cos(a) * r, std::sin(a) * r, 0.0f);
			yaw = 0.7f * static_cast<float>(k % 9);
			found = !w.scenery.fieldAt(spot.x, spot.y);
			const Vec3 d(std::cos(yaw), std::sin(yaw), 0.0f);
			const float level = w.wheelsAt(spot);
			for (float x = -1500.0f; x < 3000.0f && found; x += 6.0f) {
				const Vec3 q = spot + d * x;
				if (x > -100.0f && x < 2200.0f) found = w.footingAt(q, yaw) == 1 && !w.wetAt(q + Vec3(d.y, -d.x, 0.0f) * 12.0f) && !w.wetAt(q - Vec3(d.y, -d.x, 0.0f) * 12.0f) && length(w.slopeAt(q, yaw)) < 0.09f && !w.scenery.fieldAt(q.x, q.y);
				else found = w.groundAt(q) < level + 0.03f * std::fabs(x);
			}
		}
		if (!found) continue; // cities and canyons have no such place
		++tried;
		Unit& p = w.player();
		w.playerImmortal = false;
		p.invulnerable = true;
		p.pos = spot - Vec3(std::cos(yaw), std::sin(yaw), 0.0f) * 900.0f;
		p.pos.z = std::max(w.groundAt(p.pos), w.wheelsAt(spot)) + 75.0f + w.stance();
		p.rot = yawRotation(yaw);
		p.speed = w.spec().minSpeed * 1.25f;
		p.vel = p.forward() * p.speed;
		someone.press(Key::G);
		CHECK(w.kit.gearWant > 0.5f);
		RawInput slow = someone.idle();
		slow.down[static_cast<size_t>(Key::S)] = true;
		float t = 0.0f;
		const float whole = p.hp; // the enemy may well shoot at an aircraft that stands about; this is about the ground
		for (; t < 60.0f && p.alive && !(w.kit.grounded && p.speed < 0.5f); t += kStep) { p.hp = whole; someone.tick(slow); }
		CHECK(p.alive && w.kit.grounded && p.speed < 0.5f);
		CHECK(std::fabs(p.pos.z - w.wheelsAt(p.pos) - w.stance()) < 0.5f);
		if (std::getenv("SG_TALK")) std::printf("%s: down and still after %.0f s, sink %.1f\n", context.c_str(), t, w.kit.touchSink);
		if (!p.alive || !w.kit.grounded) continue;
		p.hp = whole;
		someone.wait(1.0f);
		RawInput go = someone.idle();
		go.down[static_cast<size_t>(Key::W)] = true;
		for (t = 0.0f; t < 40.0f && p.alive && w.kit.grounded; t += kStep) {
			p.hp = whole;
			go.down[static_cast<size_t>(Key::Up)] = p.speed > w.liftSpeed() * 0.9f;
			someone.tick(go);
		}
		if (!w.kit.assisted) go.down[static_cast<size_t>(Key::Up)] = false; // held on, it would fly a loop
		for (t = 0.0f; t < 9.0f && p.alive; t += kStep) { p.hp = whole; someone.tick(go); }
		if (std::getenv("SG_TALK")) std::printf("%s: away, alive %d, grounded %d, gear %.2f, speed %.0f, above %.0f, slope %.2f\n", airframe(frame).name, p.alive, w.kit.grounded, w.kit.gear, p.speed, p.pos.z - w.groundAt(p.pos), w.kit.tilt.x);
		CHECK(p.alive && !w.kit.grounded && w.kit.gear < 0.1f);
	}
	const World& w = g.world;
	for (int k = 0; k < 4000; ++k) {
		const float a = 2.4f * static_cast<float>(k), r = 160.0f * std::sqrt(static_cast<float>(k));
		const Vec3 q(std::cos(a) * r, std::sin(a) * r, 0.0f);
		const int f = w.footingAt(q, 0.0f);
		if (w.wetAt(q)) { ++wet; CHECK(f == 3); }
		if (f == 2) ++steep;
	}
	if (std::getenv("SG_TALK")) std::printf("sortie %d: %d landings, %d wet places, %d steep ones\n", static_cast<int>(id) + 1, tried, wet, steep);
	if (id != MissionId::LowCeiling && w.scenery.terrain.hasWater()) CHECK(wet > 0);
	context.clear();
}

// The other aircraft of the base leave one by one and keep clear of each other and of the player.
void traffic(MissionId id) {
	Person someone(Device::Keyboard, shapes[0]);
	Game& g = *someone.g;
	context = "traffic, sortie " + std::to_string(static_cast<int>(id) + 1);
	g.launch(id, 5, 0, true);
	World& w = g.world;
	auto apart = [&] {
		for (size_t a = 0; a < w.traffic.movers.size(); ++a) {
			const Mover& m = w.traffic.movers[a];
			CHECK(finite(m.pos) && std::isfinite(m.rot.w));
			if (m.age < 0.1f) continue;
			for (size_t b = a + 1; b < w.traffic.movers.size(); ++b) CHECK(w.traffic.movers[b].age < 0.1f || distance(m.pos, w.traffic.movers[b].pos) > modelInfo(m.model).radius * 1.6f);
			if (w.kit.grounded) CHECK(distance(m.pos, w.player().pos) > modelInfo(m.model).radius + modelInfo(w.spec().model).radius);
			for (const Unit& u : w.units)
				if (u.mode == AiMode::Scripted && u.gear > 0.5f && u.id != w.playerId) CHECK(distance(m.pos, u.pos) > modelInfo(m.model).radius * 1.6f);
		}
	};
	g.autoFly = true;
	int before = 0;
	for (float t = 0.0f; t < 240.0f && g.mission->phase == Mission::Phase::Departure; t += kStep) { someone.tick(someone.idle()); apart(); before = std::max(before, w.traffic.departed); }
	CHECK(before >= 2);
	CHECK(w.player().alive);
	for (float t = 0.0f; t < 260.0f; t += 1.0f / 30.0f) { w.traffic.step(w, 1.0f / 30.0f); apart(); } // and they go on during the fight
	if (std::getenv("SG_TALK")) std::printf("%s: %d left before, %d during\n", context.c_str(), before, w.traffic.departed);
	CHECK(w.traffic.departed >= 2);
	context.clear();
}

// Wherever the story stands, the arrow keys lead from the marked sortie to every other one that is open.
void chart() {
	Person p(Device::Keyboard, shapes[0]);
	Game& g = *p.g;
	for (int next = 0; next <= kStoryCount; ++next) {
		context = "story at " + std::to_string(next);
		g.camp.next = next;
		g.go(Screen::Chart);
		p.arrive(Screen::Chart, 3.0f);
		std::vector<int> seen = {g.chartAt};
		for (size_t i = 0; i < seen.size(); ++i)
			for (const Key k : {Key::Left, Key::Right, Key::Up, Key::Down}) {
				g.chartAt = seen[i];
				p.press(k);
				if (std::find(seen.begin(), seen.end(), g.chartAt) == seen.end()) seen.push_back(g.chartAt);
			}
		for (int i = 0; i < kMissionCount; ++i) CHECK(!g.canPick(static_cast<MissionId>(i)) || std::find(seen.begin(), seen.end(), i) != seen.end());
	}
	context.clear();
}

struct Job { std::string name; std::function<void()> run; };

std::vector<Job> jobs() {
	std::vector<Job> j = {{"maths", maths}, {"wave", wave}, {"air", air}, {"saves", saves}, {"story", story}, {"chart", chart}, {"drawing", drawing}, {"models", models}, {"flight", flight}, {"weapons", weapons}, {"repeats", repeats}, {"cameras", cameras}, {"title", titleAlone}};
	for (const int rate : {44100, 48000}) j.push_back({"audio-" + std::to_string(rate), [rate] { audio(rate); }});
	for (int i = 0; i < kMissionCount; ++i) {
		const MissionId id = static_cast<MissionId>(i);
		j.push_back({"landscape-" + std::to_string(i + 1), [id] { landscape(id); }});
		j.push_back({"restarts-" + std::to_string(i + 1), [id] { restarts(id); }});
		for (int half = 0; half < 2; ++half) j.push_back({"base-" + std::to_string(i + 1) + (half ? "-odd" : "-even"), [id, half] { base(id, half); }});
		j.push_back({"anywhere-" + std::to_string(i + 1), [id] { anywhere(id); }});
		j.push_back({"traffic-" + std::to_string(i + 1), [id] { traffic(id); }});
		j.push_back({"display-" + std::to_string(i + 1), [id] { display(id); }});
	}
	for (const Branch& b : branches)
		for (int level = 0; level < 3; ++level) j.push_back({std::string("sortie-") + b.name + "-" + std::to_string(level), [&b, level] { sortie(b, level); }});
	for (const Shape& s : shapes) {
		j.push_back({std::string("pages-") + s.name, [&s] { pages(s); }});
		j.push_back({std::string("keys-") + s.name, [&s] { walk(Device::Keyboard, false, s); }});
		j.push_back({std::string("mouse-") + s.name, [&s] { walk(Device::Keyboard, true, s); }});
		j.push_back({std::string("gamepad-") + s.name, [&s] { walk(Device::Gamepad, false, s); }});
		j.push_back({std::string("touch-") + s.name, [&s] { walk(Device::Touch, false, s); }});
	}
	return j;
}

} // namespace

int main(int argc, char** argv) {
	const std::vector<Job> all = jobs();
	if (argc < 2 || std::strcmp(argv[1], "list") == 0) {
		for (const Job& j : all) std::printf("%s\n", j.name.c_str());
		return 0;
	}
	for (int i = 1; i < argc; ++i) {
		bool known = false;
		for (const Job& j : all)
			if (j.name == argv[i]) { known = true; context.clear(); j.run(); }
		if (!known) { std::printf("  no job is called %s\n", argv[i]); ++failures; }
	}
	return failures ? 1 : 0;
}
