#include "SgMission.h"

#include <cstdio>
#include <cstdlib>

namespace sg {

// ---- Campaign ----------------------------------------------------------------------------------

void Campaign::newGame() {
	next = 0;
	route = Route::None;
	roake = RoakeFate::Unknown;
}

void Campaign::complete(MissionId id, int force) {
	int& b = best[static_cast<size_t>(id)];
	b = std::max(b, force);
	// Meeting Roake again can end differently, and that decides where the story goes next.
	const bool afterRoake = next == static_cast<int>(MissionId::NightAudit) || next == static_cast<int>(MissionId::HardCurrency);
	if (next != static_cast<int>(id) && !(id == MissionId::CollectorNine && afterRoake)) return; // replaying an old sortie does not move the story
	switch (id) {
	case MissionId::CastOff: next = static_cast<int>(MissionId::ExactChange); break;
	case MissionId::ExactChange: next = static_cast<int>(route == Route::Ribs ? MissionId::LowCeiling : MissionId::MirrorRoad); break;
	case MissionId::MirrorRoad:
	case MissionId::LowCeiling: next = static_cast<int>(MissionId::CollectorNine); break;
	case MissionId::CollectorNine: next = static_cast<int>(roake == RoakeFate::Killed ? MissionId::HardCurrency : MissionId::NightAudit); break;
	case MissionId::NightAudit:
	case MissionId::HardCurrency: next = static_cast<int>(MissionId::Shamal); break;
	case MissionId::Shamal: next = static_cast<int>(MissionId::TheEye); break;
	case MissionId::TheEye: next = kStoryCount; break;
	default: break; // open jobs leave the story where it is
	}
}

std::string Campaign::save() const {
	std::string s = "SALTGLASS1";
	auto put = [&](long v) { s += ' '; s += std::to_string(v); };
	put(next); put(static_cast<int>(route)); put(static_cast<int>(roake));
	for (int i = 0; i < kStoryCount; ++i) put(best[i]);
	put(1); put(static_cast<long>(endings)); put(frame); put(difficulty);
	put(assisted); put(invertPitch); put(mouseFlight); put(shake); put(music); put(effects); put(softFlashes); put(graphics); put(motionBlur);
	for (int i = kStoryCount; i < kMissionCount; ++i) put(best[i]);
	return s;
}

bool Campaign::load(const std::string& text) {
	if (text.compare(0, 10, "SALTGLASS1") != 0) return false;
	std::vector<long> v;
	const char* p = text.c_str() + 10;
	while (*p) {
		char* end = nullptr;
		const long n = std::strtol(p, &end, 10);
		if (end == p) break;
		v.push_back(n);
		p = end;
	}
	const size_t old = static_cast<size_t>(3 + kStoryCount + 11); // before there were options for the picture
	if (v.size() != old && v.size() != old + 2 && v.size() != old + 2 + static_cast<size_t>(kMissionCount - kStoryCount)) return false; // the last ones: open jobs
	auto in = [](long n, long lo, long hi) { return static_cast<int>(n < lo ? lo : (n > hi ? hi : n)); };
	size_t i = 0;
	next = in(v[i++], 0, kStoryCount);
	route = static_cast<Route>(in(v[i++], 0, 2));
	roake = static_cast<RoakeFate>(in(v[i++], 0, 2));
	for (int k = 0; k < kStoryCount; ++k) best[k] = in(v[i++], 0, 12);
	++i; // once: which aircraft were unlocked. Now all of them are.
	endings = static_cast<uint32_t>(in(v[i++], 0, 15));
	frame = in(v[i++], 0, kAirframeCount - 1);
	difficulty = in(v[i++], 0, 2);
	assisted = v[i++] != 0;
	invertPitch = v[i++] != 0;
	mouseFlight = v[i++] != 0;
	shake = v[i++] != 0;
	music = in(v[i++], 0, 10);
	effects = in(v[i++], 0, 10);
	softFlashes = v[i++] != 0;
	if (i < v.size()) {
		graphics = in(v[i++], 0, 3);
		motionBlur = v[i++] != 0;
	}
	for (int k = kStoryCount; k < kMissionCount; ++k) best[k] = i < v.size() ? in(v[i++], 0, 12) : 0;
	return true;
}

// ---- Rating ------------------------------------------------------------------------------------

int rateSortie(const Mission& m, const World& w) {
	const MissionInfo& info = missionInfo(m.id);
	const float pace = clampf(info.parTime / std::max(m.missionTime, 1.0f), 0.0f, 1.0f);
	const float hull = 1.0f - saturate(w.kit.damageTaken / (w.player().maxHp * 1.8f));
	const float score = saturate(static_cast<float>(w.kit.score) / static_cast<float>(info.parScore));
	const float q = 0.30f * pace + 0.32f * hull + 0.38f * score + (w.level == 2 ? 0.08f : 0.0f) - 0.06f * static_cast<float>(m.retries);
	return static_cast<int>(clampf(1.0f + std::round(11.0f * q), 1.0f, 12.0f));
}

const char* forceName(int force) {
	static const char* names[] = {"Calm", "Light air", "Light breeze", "Gentle breeze", "Moderate breeze", "Fresh breeze", "Strong breeze", "Near gale", "Gale", "Strong gale", "Storm", "Violent storm", "Hurricane"};
	return names[std::max(0, std::min(force, 12))];
}

// ---- Mission base ------------------------------------------------------------------------------

void Mission::begin(MissionId mid, World& world, Radio& r, Campaign& c, int frame, int stageIndex, bool rebuildScene, bool fromBase) {
	id = mid;
	w = &world;
	radio = &r;
	camp = &c;
	frameIndex = frame;
	w->reset(9001U + static_cast<uint32_t>(mid) * 131U + static_cast<uint32_t>(stageIndex) * 7U + static_cast<uint32_t>(retries) * 3U);
	w->level = c.difficulty;
	radio->clear();
	goals.clear();
	markers.clear();
	gauges.clear();
	banner.clear();
	bannerTime = 0.0f;
	hint = HintId::None;
	radarJam = false;
	ceiling = 0.0f;
	exposure = 0.0f;
	flagChoice = false;
	liner = samar = tinder = -1;
	endTime = failTime = -1.0f;
	outside = 0.0f;
	result = Result::Running;
	music = missionInfo(mid).music;
	if (rebuildScene) scene();
	w->env = Environment();
	setting();
	if (stageIndex == 0) { missionTime = 0.0f; carryScore = carryKills = 0; }
	stage = checkpoint = stageIndex;
	stageTime = 0.0f;
	arrive(stageIndex);
	w->kit.assisted = c.assisted;
	w->kit.score = carryScore;
	w->kit.kills = carryKills;
	if (!w->scenery.fields.empty()) w->traffic.begin(*w, outwards(w->player().pos), false); // life goes on at the base
	if (fromBase) homeward = true;
	if (fromBase && stageIndex == 0 && leaveFrom()) return;
	enter(stageIndex);
}

std::unique_ptr<Mission> Mission::retry(bool fromStart) const {
	std::unique_ptr<Mission> m = create(id);
	const bool ground = phase == Phase::Departure || (fromStart && homeward);
	m->homeward = homeward;
	m->retries = fromStart || phase == Phase::Departure ? 0 : retries + 1;
	m->missionTime = missionTime;
	m->carryScore = carryScore;
	m->carryKills = carryKills;
	m->memo = fromStart ? 0 : memo;
	m->begin(id, *w, *radio, *camp, frameIndex, fromStart ? 0 : checkpoint, false, ground);
	return m;
}

void Mission::go(int s, bool saveHere) {
	stage = s;
	stageTime = 0.0f;
	if (saveHere) {
		checkpoint = s;
		carryScore = w->kit.score;
		carryKills = w->kit.kills;
		w->resupply(0.5f);
	}
	markers.clear();
	enter(s);
}

void Mission::lose(const std::string& why) {
	if (failTime >= 0.0f || endTime >= 0.0f) return;
	lostReason = why;
	failTime = 3.0f;
}

void Mission::update(float dt) {
	if (result != Result::Running) return;
	lastDt = dt;
	if (phase == Phase::Sortie) missionTime += dt;
	stageTime += dt;
	bannerTime = std::max(0.0f, bannerTime - dt);
	radio->update(dt);
	if (phase != Phase::Sortie) {
		groundWork(dt);
		if (!w->player().alive) {
			if (failTime < 0.0f) { failTime = 3.0f; if (phase == Phase::Return) notice("THE AIRCRAFT IS LOST - THE SORTIE COUNTS", 3.0f); }
			else if ((failTime -= dt) <= 0.0f) {
				lostReason = "You crashed on the way out.";
				result = phase == Phase::Return ? Result::Won : Result::Lost;
			}
		} else if (endTime >= 0.0f && (endTime -= dt) <= 0.0f) result = Result::Won;
		return;
	}
	for (size_t i = 0; i < w->events.size(); ++i) {
		const SimEvent e = w->events[i]; // copied: handlers may add events
		if (e.type == Ev::PlayerDown) lose(w->crashed ? "You flew into the ground." : "You were shot down.");
		if (e.type == Ev::Kill && e.a == liner && liner >= 0) lose("The Perennial was lost.");
		on(e);
	}
	if (failTime < 0.0f) {
		tick(dt);
		const Unit& p = w->player();
		if (p.alive && length(p.pos.xy()) > w->areaRadius) {
			outside += dt;
			if (outside > 16.0f) lose("You flew out of the area.");
		} else outside = std::max(0.0f, outside - dt * 2.0f);
		// Talk about how the pilot is doing, but only into silence.
		if (p.alive && p.health() < 0.35f) radio->chatter(Speaker::Samar, "Wick, you're trailing smoke. Break off, breathe, then go back in.");
		else if (w->kit.pullUp) radio->chatter(Speaker::Almanac, "Ground, Wick. Ground!");
	} else {
		failTime -= dt;
		if (failTime <= 0.0f) result = Result::Lost;
	}
	if (endTime >= 0.0f) {
		endTime -= dt;
		if (endTime <= 0.0f) {
			endTime = 0.0f;
			if ((radio->quiet() || stageTime > 60.0f) && !(homeward && ending == Ending::None && turnHome())) result = Result::Won;
		}
	}
}

void Mission::startPlayer(const Vec3& pos, float yaw) { w->spawnPlayer(frameIndex, pos, yaw); }

void Mission::lanterns() {
	const Unit p = w->player();
	const float yaw = std::atan2(p.forward().y, p.forward().x);
	for (int i = 0; i < 2; ++i) {
		const Vec3 slot(-60.0f - 40.0f * static_cast<float>(i), i == 0 ? 55.0f : -60.0f, 6.0f);
		Unit& u = w->spawn(TypeId::Wingman, p.pos + p.rot.rotate(slot), yaw, Team::Lantern);
		u.name = i == 0 ? "SAMAR" : "TINDER";
		u.mode = AiMode::Guard;
		u.leader = p.id;
		u.slot = slot;
		(i == 0 ? samar : tinder) = u.id;
	}
}

int Mission::spawnLiner(const Vec3& pos, float yaw) {
	Unit& u = w->spawn(TypeId::Perennial, pos, yaw, Team::Lantern);
	u.mode = AiMode::Hold;
	u.name = "PERENNIAL";
	liner = u.id;
	return liner;
}

std::vector<int> Mission::flight(TypeId type, int count, const Vec3& c, float yaw, float spacing, bool objective) {
	std::vector<int> ids;
	const Quat q = yawRotation(yaw);
	for (int i = 0; i < count; ++i) {
		const float side = static_cast<float>((i + 1) / 2) * (i % 2 ? 1.0f : -1.0f);
		Vec3 pos = c + q.rotate(Vec3(-std::fabs(side) * spacing * 0.8f, side * spacing, static_cast<float>(i % 3) * 25.0f));
		pos.z = std::max(pos.z, w->scenery.terrain.surface(pos.x, pos.y) + 150.0f);
		Unit& u = w->spawn(type, pos, yaw);
		u.objective = objective;
		u.point = c;
		ids.push_back(u.id);
	}
	return ids;
}

int Mission::alive(const std::vector<int>& ids) const {
	int n = 0;
	for (const int i : ids)
		if (w->live(i)) ++n;
	return n;
}

void Mission::linerGauge(const char* label) {
	const Unit* u = w->get(liner);
	if (!u) return;
	if (gauges.empty()) gauges.push_back({});
	gauges[0].label = label;
	gauges[0].value = u->alive ? u->health() : 0.0f;
	gauges[0].warn = u->health() < 0.35f;
}

} // namespace sg
