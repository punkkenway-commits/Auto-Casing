// The nine sorties of the campaign, and the open jobs beside it.
#include "SgMission.h"

namespace sg {

namespace {

using S = Speaker;

std::string counted(const char* text, int done, int total) { return std::string(text) + "  " + std::to_string(done) + "/" + std::to_string(total); }

// ---- 1. Cast Off -------------------------------------------------------------------------------
class CastOff final : public Mission {
	std::vector<int> drones, clamps, guns, bombers, escorts;
	bool relief = false;
	int freed = 0;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::Coast;
		d.seed = 11;
		d.flats = {{{0.0f, 1500.0f}, 2300.0f, 900.0f, 9.0f}, {{5400.0f, 2900.0f}, 1450.0f, 900.0f, 24.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.city({0.0f, 1650.0f}, 2200.0f, 120.0f, 5, CityStyle::Harbour);
		for (float x : {-300.0f, 300.0f}) s.pier({x, 330.0f}, {x, -1290.0f}, 72.0f, 9.0f);
		s.pier({-900.0f, 300.0f}, {-900.0f, -520.0f}, 50.0f, 8.0f);
		s.pier({980.0f, 300.0f}, {980.0f, -700.0f}, 50.0f, 8.0f);
		for (int i = 0; i < 5; ++i) {
			s.model(ModelId::Crane, {-900.0f, -60.0f - 90.0f * static_cast<float>(i), 8.0f}, i % 2 ? 0.2f : kPi);
			s.model(ModelId::Crane, {980.0f, -90.0f - 120.0f * static_cast<float>(i), 8.0f}, i % 2 ? 0.1f : kPi + 0.3f);
		}
		s.model(ModelId::Tanker, {1130.0f, -420.0f, 0.0f}, kPi * 0.5f);
		s.model(ModelId::Corvette, {-1010.0f, -260.0f, 0.0f}, -kPi * 0.5f);
		s.model(ModelId::Lighthouse, {-1900.0f, 260.0f, s.terrain.surface(-1900.0f, 260.0f)}, 0.0f, 1.2f);
		s.airbase({5400.0f, 2700.0f}, false, 2400.0f, {ModelId::F16C, ModelId::F15E}, 101);
		s.trees({5200.0f, 3800.0f}, 2600.0f, 2600, 9);
		s.trees({-4800.0f, 3600.0f}, 2400.0f, 2200, 10);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(0.55f, 0.80f, 0.13f));
		e.sun = hexColor(0xFFB070);
		e.sunPower = 0.85f;
		e.zenith = hexColor(0x3C5C86);
		e.horizon = hexColor(0xF2A878);
		e.fog = hexColor(0xD9977A);
		e.haze = 21000.0f;
		e.night = 0.55f;
		e.cloudCover = 0.45f;
		e.hour = 5.7f;
		e.air = 0.6f;
	}
	void arrive(int s) override {
		startPlayer(s == 0 ? Vec3(-6200.0f, -4600.0f, 950.0f) : (s == 1 ? Vec3(-3600.0f, -3600.0f, 800.0f) : Vec3(-1500.0f, -4200.0f, 900.0f)), s == 0 ? 0.62f : (s == 1 ? 0.7f : 0.9f));
		lanterns();
		spawnLiner({0.0f, s == 2 ? -1700.0f : -1000.0f, 268.0f}, -kPi * 0.5f);
		w->live(liner)->cruiseScale = 0.0f;
		w->live(liner)->speed = 0.0f;
		if (s < 2) {
			for (float x : {-300.0f, 300.0f})
				for (float y : {-760.0f, -1180.0f}) {
					Unit& u = w->spawn(TypeId::ClampTower, {x, y, 9.0f}, x < 0.0f ? 0.0f : kPi);
					u.targetable = false;
					clamps.push_back(u.id);
				}
			for (float x : {-300.0f, 300.0f}) guns.push_back(w->spawn(TypeId::Flak, {x, -970.0f, 9.0f}, -kPi * 0.5f).id);
			for (float x : {-900.0f, 980.0f}) guns.push_back(w->spawn(TypeId::Flak, {x, -470.0f, 8.0f}, -kPi * 0.5f).id);
			for (const int g : guns) w->get(g)->gunSafe = true;
		}
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Shoot down the S-70 drones");
			drones = flight(TypeId::S70, 3, {-900.0f, -1500.0f, 720.0f}, kPi, 170.0f, true);
			const std::vector<int> more = flight(TypeId::S70, 3, {1600.0f, -2300.0f, 900.0f}, kPi, 170.0f, true);
			drones.insert(drones.end(), more.begin(), more.end());
			radio->say(S::Captain, "Perennial to all moorings. We are leaving tonight. Anyone who wants to stay should step off now.", 1.0f);
			radio->say(S::Tinder, "Nobody's stepping off, Captain.");
			radio->say(S::Samar, "Lantern Flight, lamps up. Wick, stay on my left. Breathe out, then fly.");
			radio->say(S::Almanac, "Morning, Wick. Almanac here. I read weather for a living, and today's forecast is six drones over the harbour.");
		} else if (s == 1) {
			goal("Destroy the clamp towers");
			for (const int c : clamps)
				if (Unit* u = w->live(c)) { u->targetable = true; u->objective = true; }
			for (const int g : guns)
				if (Unit* u = w->live(g)) u->gunSafe = false;
			radio->say(S::Almanac, "Sky's clear for a breath. Four clamp towers still have us by the cables. Drop them.");
			radio->say(S::Samar, "There's flak at their feet. Come in shallow, leave fast, never the same way twice.");
		} else {
			goal("Shoot down the Tu-95 bombers");
			Unit* u = w->live(liner);
			u->mode = AiMode::Path;
			u->cruiseScale = 1.1f;
			u->path = {{0.0f, -9000.0f, 620.0f}, {-3000.0f, -20000.0f, 800.0f}};
			u->pathAt = 0;
			bombers = flight(TypeId::Tu95, 2, {900.0f, 9500.0f, 1300.0f}, -kPi * 0.5f, 420.0f, true);
			for (const int b : bombers) { w->get(b)->mode = AiMode::Bomb; w->get(b)->focus = liner; }
			escorts = flight(TypeId::MiG29, 4, {600.0f, 8300.0f, 1600.0f}, -kPi * 0.5f, 260.0f);
			radio->say(S::Captain, "All cables free. Engines ahead. Goodbye, Port Cinder. You were expensive.");
			radio->say(S::Almanac, "Two Bears, Tu-95 bombers, coming over the city, with company. They'd rather sink us than write us off.");
			radio->say(S::Samar, "Bombers first, Wick. The fighters only look important.");
		}
	}
	void tick(float) override {
		if (stage == 0) {
			const int n = alive(drones);
			setGoal(counted("Shoot down the S-70 drones", 6 - n, 6));
			if (!camp->flown(MissionId::CastOff) && checkpoint == 0) {
				hint = stageTime < 13.0f ? HintId::Steer : (stageTime < 21.0f ? HintId::Throttle : (stageTime < 29.0f ? HintId::Target : (stageTime < 38.0f ? HintId::Dart : (stageTime < 47.0f ? HintId::Gun : HintId::None))));
			}
			if (n == 0) { finishGoal(); go(1, true); }
		} else if (stage == 1) {
			hint = HintId::None;
			if (!camp->flown(MissionId::CastOff)) hint = stageTime > 4.0f && stageTime < 13.0f ? HintId::Special : (stageTime > 18.0f && stageTime < 26.0f ? HintId::Flare : HintId::None);
			setGoal(counted("Destroy the clamp towers", 4 - alive(clamps), 4));
			linerGauge();
			if (alive(clamps) == 0 && stageTime > 1.0f) { finishGoal(); go(2, true); }
		} else {
			hint = HintId::None;
			linerGauge();
			setGoal(counted("Shoot down the Tu-95 bombers", 2 - alive(bombers), 2));
			if (alive(bombers) == 0 && endTime < 0.0f) {
				finishGoal();
				for (const int e : escorts)
					if (Unit* u = w->live(e)) { u->mode = AiMode::Leave; u->point = {4000.0f, 16000.0f, 2500.0f}; }
				radio->say(S::Almanac, "They're turning back. Radar's quiet, and the wind's coming round to the north-west... Captain, it's early. It's the Shamal.");
				radio->say(S::Captain, "Then so are we. All ahead.");
				win();
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill) return;
		if (stage == 0 && alive(drones) == 5) radio->chatter(S::Tinder, "One down! That was somebody's annual bonus.");
		if (stage == 0 && alive(drones) == 3) radio->say(S::Almanac, "Halved. They're machines, they won't get discouraged. You'll have to do all of them.");
		if (stage == 1 && std::find(clamps.begin(), clamps.end(), e.a) != clamps.end()) {
			++freed;
			if (freed == 1) radio->say(S::Captain, "First cable's away! I felt that in my teeth.");
			if (freed == 2 && !relief) {
				relief = true;
				escorts = flight(TypeId::MiG29, 3, {2600.0f, 7600.0f, 1500.0f}, -kPi * 0.6f, 240.0f);
				radio->say(S::Authority, "Vessel Perennial, you are nine years in arrears. Power down and be assessed.");
				radio->say(S::Samar, "Interceptors from inland. That will be the assessment.");
			}
			if (freed == 3) radio->say(S::Captain, "Third one gone. The old girl wants to fly.");
		}
	}
};

// ---- 2. Exact Change ---------------------------------------------------------------------------
class ExactChange final : public Mission {
	std::vector<int> masts, patrol, hunters;
	int roakeId = -1;
	bool talked = false;
	static constexpr float kSpireX = 9000.0f;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::CloudPeaks;
		d.seed = 23;
		d.flats = {{{kSpireX, 0.0f}, 240.0f, 800.0f, 1750.0f}, {{6100.0f, -3300.0f}, 130.0f, 520.0f, 1560.0f}, {{8300.0f, 3700.0f}, 130.0f, 520.0f, 1640.0f}, {{12600.0f, -1700.0f}, 130.0f, 520.0f, 1600.0f}, {{-9600.0f, 2700.0f}, 900.0f, 1500.0f, 1850.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.airbase({-9600.0f, 2600.0f}, false, 1400.0f, {ModelId::F16C}, 111);
		s.model(ModelId::TollSpire, {kSpireX, 0.0f, 1745.0f}, 0.3f);
		s.boxes.push_back({kSpireX, 0.0f, 32.0f, 32.0f, 2560.0f});
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(-0.35f, 0.62f, 0.55f));
		e.sun = hexColor(0xFFF0DC);
		e.zenith = hexColor(0x24508F);
		e.horizon = hexColor(0xC4DBEE);
		e.fog = hexColor(0xBFD3E6);
		e.haze = 30000.0f;
		e.cloudCover = 0.97f;
		e.cloudBase = 900.0f;
		e.cloudTop = 1300.0f;
		e.hour = 9.2f;
		w->windRoads.push_back({{{-6000.0f, 1800.0f, 2700.0f}, {-1500.0f, 2600.0f, 2800.0f}, {3000.0f, 1900.0f, 2700.0f}, {6200.0f, 1200.0f, 2600.0f}}, 170.0f});
	}
	void arrive(int s) override {
		startPlayer(s == 0 ? Vec3(-6800.0f, -900.0f, 2600.0f) : Vec3(3000.0f, -1500.0f, 2700.0f), s == 0 ? 0.05f : 0.2f);
		lanterns();
		spawnLiner({s == 0 ? -5200.0f : -1500.0f, -4200.0f, 2650.0f}, 0.0f);
		Unit* u = w->live(liner);
		u->mode = AiMode::Path;
		u->cruiseScale = 0.8f;
		u->path = {{16000.0f, -4600.0f, 2700.0f}};
		if (s == 0)
			for (size_t i = 1; i < 4; ++i) {
				const FlatZone& f = w->scenery.terrain.desc().flats[i];
				Unit& m = w->spawn(TypeId::JammerMast, {f.c.x, f.c.y, f.height}, 0.0f);
				m.objective = true;
				masts.push_back(m.id);
				w->place(TypeId::Flak, f.c.x - 85.0f, f.c.y + 40.0f, kPi);
				w->place(TypeId::Flak, f.c.x + 30.0f, f.c.y - 90.0f, kPi);
				if (i != 1) w->place(TypeId::Sam, f.c.x + 70.0f, f.c.y + 70.0f, kPi);
			}
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Destroy the jammer masts");
			patrol = flight(TypeId::MiG29, 3, {4800.0f, -900.0f, 2500.0f}, kPi, 220.0f);
			flight(TypeId::S70, 3, {7000.0f, 1500.0f, 2300.0f}, kPi, 200.0f);
			radio->say(S::Almanac, "This is Toll Spire Eleven. Every cloud that crosses the ridge pays it. So does every ship.", 1.0f);
			radio->say(S::Captain, "We can't go round it and we can't pay it. Suggestions?");
			radio->say(S::Tinder, "I have one. It's loud.");
			radio->say(S::Almanac, "Three jammer masts on the peaks. While they're up, I'm reading the weather through a wool sock.");
		} else if (s == 1) {
			goal("Defeat the interceptors");
			radarJam = false;
			hunters = flight(TypeId::MiG31, 4, {16500.0f, 1200.0f, 3000.0f}, kPi, 300.0f, true);
			radio->say(S::Almanac, "There's my sky back! Oh. Oh no, there's a lot in it.");
			radio->say(S::Authority, "Spire Eleven to interceptors. Unpaid transit in progress. Collect.");
			radio->say(S::Samar, "MiG-31s. Fast in a line and helpless in a circle. Make them turn.");
		} else {
			const Unit& p = w->player();
			Unit& r = w->spawn(TypeId::Ace, p.pos + p.rot.rotate(Vec3(-900.0f, 420.0f, 160.0f)), std::atan2(p.forward().y, p.forward().x));
			r.targetable = false;
			r.invulnerable = true;
			r.gunSafe = true;
			r.mode = AiMode::Formation;
			r.leader = w->playerId;
			r.slot = {14.0f, 34.0f, 3.0f};
			r.speed = p.speed + 90.0f;
			roakeId = r.id;
			for (Unit& u : w->units)
				if (u.team == Team::Authority && u.alive && u.id != roakeId) u.gunSafe = true;
			radio->say(S::Almanac, "One more contact. Single aircraft, right behind you. It isn't attacking. Wick, it's come to look at you.");
			radio->say(S::Roake, "Lantern Three. Your account opened at five-forty this morning. It already runs to a page.");
			radio->say(S::Roake, "I am Collector Nine. I don't haggle, and I don't shoot people on the first visit.");
			radio->say(S::Tinder, "Did he just read you a bill?");
		}
	}
	void tick(float) override {
		linerGauge();
		if (stage == 0) {
			radarJam = alive(masts) > 0;
			setGoal(counted("Destroy the jammer masts", 3 - alive(masts), 3));
			if (alive(masts) == 0) { finishGoal(); go(1, true); }
		} else if (stage == 1) {
			if (after(24.0f)) flight(TypeId::MiG29, 2, {13000.0f, -5200.0f, 2800.0f}, kPi * 0.8f, 240.0f);
			setGoal(counted("Defeat the interceptors", 4 - alive(hunters), 4));
			if (alive(hunters) == 0) { finishGoal(); go(2, false); }
		} else if (!talked && stageTime > 6.0f && radio->quiet()) {
			talked = true;
			if (Unit* r = w->live(roakeId)) {
				const Unit& p = w->player();
				r->mode = AiMode::Leave;
				r->point = p.pos + p.forward() * 9000.0f + Vec3(0.0f, 0.0f, 3500.0f);
			}
			radio->say(S::Samar, "That's Ansel Roake. When he comes back, don't be polite.", 1.2f);
			radio->say(S::Captain, "There are two ways to the storm wall from here. Come up to the chart room, Wick. You've seen more sky today than I have.");
			win(6.0f);
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill || stage != 0) return;
		if (std::find(masts.begin(), masts.end(), e.a) == masts.end()) return;
		const int left = alive(masts);
		if (left == 2) radio->say(S::Almanac, "One mast down. I can see shapes now. Angry shapes.");
		if (left == 1) radio->say(S::Samar, "Good. The last one always has the most friends.");
	}
};

// ---- 3a. Mirror Road ---------------------------------------------------------------------------
class MirrorRoad final : public Mission {
	std::vector<int> crawlers, sieges, train, bombers;
	int engine = -1, hits = 0;
	static constexpr float kLinerY = -4300.0f;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::SaltFlat;
		d.seed = 31;
		d.flats = {{{4600.0f, 5300.0f}, 1450.0f, 500.0f, 1.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.rail({-36000.0f, 0.0f}, {36000.0f, 0.0f});
		const float wx[9] = {-5200.0f, -2300.0f, 700.0f, 3500.0f, 6400.0f, 9900.0f, -7800.0f, 12500.0f, 1500.0f};
		const float wy[9] = {1900.0f, -2500.0f, -3000.0f, -1700.0f, -6300.0f, -2400.0f, -3100.0f, 2600.0f, 3300.0f};
		for (int i = 0; i < 9; ++i)
			s.wreck({wx[i], wy[i]}, 0.7f * static_cast<float>(i) + 0.4f, i % 2 ? 0.32f : -0.42f, 5.0f, i % 2 ? 1.3f : 1.05f, static_cast<uint32_t>(i) + 3U);
		s.airbase({4600.0f, 5100.0f}, false, 2400.0f, {ModelId::Su25, ModelId::MiG29}, 103);
		s.rocks({0.0f, -2000.0f}, 9000.0f, 260, 8, 5.0f, hexColor(0xD8CDBF));
		s.city({4300.0f, -7600.0f}, 620.0f, 14.0f, 21, CityStyle::Village);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(0.25f, -0.38f, 0.88f));
		e.sun = hexColor(0xFFF6E8);
		e.sunPower = 1.15f;
		e.zenith = hexColor(0x2B64A8);
		e.horizon = hexColor(0xDDE7EA);
		e.fog = hexColor(0xDAE1E2);
		e.haze = 26000.0f;
		e.cloudCover = 0.16f;
		e.heat = 1.0f;
		e.hour = 12.3f;
	}
	void arrive(int s) override {
		const float lx = s == 0 ? -8200.0f : (s == 1 ? -4000.0f : 2500.0f);
		startPlayer({lx - 1500.0f, kLinerY - 900.0f, 900.0f}, 0.1f);
		lanterns();
		spawnLiner({lx, kLinerY, 640.0f}, 0.0f);
		Unit* u = w->live(liner);
		u->mode = AiMode::Path;
		u->path = {{19000.0f, kLinerY, 640.0f}};
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Destroy the crawlers");
			const Vec2 nests[3] = {{-2300.0f, -2350.0f}, {700.0f, -2850.0f}, {3500.0f, -1850.0f}};
			for (const Vec2& n : nests)
				for (float k : {-1.0f, 1.0f}) {
					Unit& u = w->place(TypeId::Crawler, n.x + 170.0f * k, n.y + 90.0f, -kPi * 0.5f);
					u.objective = true;
					crawlers.push_back(u.id);
				}
			flight(TypeId::S70, 4, {-1500.0f, -1200.0f, 900.0f}, kPi, 200.0f);
			radio->say(S::Almanac, "Welcome to the Glass. Forty years ago this was the bottom of a sea. Watch your height, the ground looks just like the sky.", 1.0f);
			radio->say(S::Tinder, "There's a ship down there. On its side. With laundry on it.");
			radio->say(S::Hada, "Flying garden, this is Hada of the salt camps. There are crawlers waiting in the shade of the old hulls. We don't like them either.");
			radio->say(S::Samar, "Much obliged, Hada. Wick, sweep those wrecks.");
		} else if (s == 1) {
			goal("Silence the siege guns");
			const float lx = w->live(liner)->pos.x;
			const TypeId order[6] = {TypeId::TrainEngine, TypeId::TrainCar, TypeId::SiegeCar, TypeId::TrainCar, TypeId::SiegeCar, TypeId::TrainCar};
			float x = lx - 3600.0f;
			for (int i = 0; i < 6; ++i) {
				Unit& u = w->place(order[i], x, 0.0f, 0.0f);
				u.mode = AiMode::Path;
				u.path = {{34000.0f, 0.0f, 0.0f}};
				u.cruiseScale = 1.75f;
				u.speed = 58.0f;
				const int uid = u.id;
				train.push_back(uid);
				if (order[i] == TypeId::SiegeCar) { u.objective = true; u.focus = liner; u.missileTime = 9.0f + 6.0f * static_cast<float>(i > 2); sieges.push_back(uid); }
				if (order[i] == TypeId::TrainEngine) engine = uid;
				if (order[i] == TypeId::TrainCar) w->attach(uid, TypeId::LedgerTurret, {0.0f, 0.0f, 15.5f}, Quat());
				x -= 66.0f;
			}
			flight(TypeId::MiG29, 3, {lx - 2500.0f, 1500.0f, 1100.0f}, 0.0f, 240.0f);
			radio->say(S::Almanac, "Ground contact, very large, very quick. It's on rails. They've sent a land-train.");
			radio->say(S::Captain, "Carrying what?");
			radio->say(S::Almanac, "Two siege guns, and they're turning our way.");
			radio->say(S::Samar, "The guns, Wick. Without the guns it's only a train.");
		} else {
			goal("Shoot down the Tu-95 bombers");
			const float lx = w->live(liner)->pos.x;
			bombers = flight(TypeId::Tu95, 4, {lx + 10500.0f, kLinerY + 2500.0f, 1500.0f}, kPi, 460.0f, true);
			for (const int b : bombers) { w->get(b)->mode = AiMode::Bomb; w->get(b)->focus = liner; }
			flight(TypeId::MiG29, 4, {lx + 8800.0f, kLinerY + 1200.0f, 1800.0f}, kPi, 280.0f);
			radio->say(S::Almanac, "Tu-95 bombers, four of them, coming straight down the road.");
			radio->say(S::Samar, "Go and meet them. The further out they fall, the fewer orchids we lose.");
		}
	}
	void tick(float) override {
		linerGauge();
		if (stage == 0) {
			setGoal(counted("Destroy the crawlers", 6 - alive(crawlers), 6));
			if (alive(crawlers) == 0) { finishGoal(); radio->say(S::Hada, "Good. My goats can breathe."); go(1, true); }
		} else if (stage == 1) {
			setGoal(counted("Silence the siege guns", 2 - alive(sieges), 2));
			if (alive(sieges) == 0) { finishGoal(); radio->say(S::Captain, "Both guns silent. Somebody water what's left of the orchids."); go(2, true); }
		} else {
			setGoal(counted("Shoot down the Tu-95 bombers", 4 - alive(bombers), 4));
			if (alive(bombers) == 0 && endTime < 0.0f) {
				finishGoal();
				for (Unit& u : w->units)
					if (u.alive && u.team == Team::Authority && u.flying()) { u.mode = AiMode::Leave; u.point = {26000.0f, 9000.0f, 3000.0f}; }
				radio->say(S::Hada, "Flying garden, we have fuel for you, and a machine we dug out of the salt. It carries bombs. Please take it, it frightens the goats.");
				radio->say(S::Tinder, "Everybody we meet out here has better taste than the Authority.");
				win();
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type == Ev::Hit && e.a == liner && stage == 1 && e.value > 100.0f && ++hits == 1) radio->say(S::Captain, "Brace! That one went through the orchid house!");
		if (e.type != Ev::Kill) return;
		if (stage == 1 && e.a == engine) {
			for (const int t : train)
				if (Unit* u = w->live(t)) u->cruiseScale = 0.0f;
			radio->say(S::Hada, "You stopped the train! My grandmother spent her life trying to stop that train.");
		}
		if (stage == 1 && !sieges.empty() && alive(sieges) == 1 && (e.a == sieges[0] || e.a == sieges[1])) radio->say(S::Tinder, "One gun off the rails. Literally.");
	}
};

// ---- 3b. Low Ceiling ---------------------------------------------------------------------------
class LowCeiling final : public Mission {
	std::vector<int> relays, hunters;
	size_t node = 1;
	int seen = 0;
	bool ambush[2] = {false, false}, turnBack = false;
	static constexpr int kRim = 3; // stages 0..2: one relay each; stage 3: the fight above the canyon

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::Canyon;
		d.seed = 41;
		d.canyon = {{-22000.0f, -3000.0f, 340.0f}, {-14500.0f, -1300.0f, 300.0f}, {-10800.0f, 900.0f, 300.0f}, {-7400.0f, -700.0f, 320.0f}, {-4200.0f, 700.0f, 290.0f}, {-1000.0f, -900.0f, 300.0f},
			{2300.0f, 500.0f, 330.0f}, {5300.0f, -1200.0f, 290.0f}, {8700.0f, 300.0f, 300.0f}, {12000.0f, -800.0f, 350.0f}, {22000.0f, 200.0f, 380.0f}};
		d.flats = {{{-7400.0f, -700.0f}, 90.0f, 140.0f, 62.0f}, {{2300.0f, 500.0f}, 90.0f, 140.0f, 62.0f}, {{12000.0f, -800.0f}, 90.0f, 140.0f, 62.0f}, {{2300.0f, -4700.0f}, 1450.0f, 700.0f, 640.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.airbase({2300.0f, -4900.0f}, false, 2400.0f, {ModelId::Su35, ModelId::MiG31}, 105);
		s.bridge({-2600.0f, -900.0f, 470.0f}, {-2600.0f, 750.0f, 470.0f}, 16.0f);
		s.bridge({7000.0f, -1250.0f, 480.0f}, {7000.0f, 450.0f, 480.0f}, 16.0f);
		for (size_t i = 1; i + 1 < d.canyon.size(); ++i) s.trees({d.canyon[i].x, d.canyon[i].y}, 520.0f, 320, 30U + static_cast<uint32_t>(i), 0.8f);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(0.62f, -0.66f, 0.30f));
		e.sun = hexColor(0xFFB27A);
		e.sunPower = 1.1f;
		e.zenith = hexColor(0x47608F);
		e.horizon = hexColor(0xF0A982);
		e.fog = hexColor(0xD9947A);
		e.haze = 20000.0f;
		e.cloudCover = 0.35f;
		e.hour = 18.8f;
		e.air = 0.6f;
	}
	Vec3 canyonPoint(size_t i, float z) const { const Vec3& c = w->scenery.terrain.desc().canyon[i]; return {c.x, c.y, z}; }
	void arrive(int s) override {
		if (s < kRim) {
			size_t first = 1; // begin a bend or two before the nearest relay still standing
			for (int k = 2; k >= 0; --k)
				if (!(memo & (1 << k))) first = static_cast<size_t>(k) * 3 + 1;
			const Vec3 to = canyonPoint(first, 290.0f), start = s == 0 ? Vec3(-18800.0f, -2300.0f, 290.0f) : lerp(canyonPoint(first - 1, 290.0f), to, 0.45f);
			startPlayer(start, std::atan2(to.y - start.y, to.x - start.x));
			for (int k = 0; k < 3; ++k) {
				relays.push_back(-1);
				if (memo & (1 << k)) continue;
				const Vec3 c = canyonPoint(static_cast<size_t>(k) * 3 + 3, 62.0f);
				Unit& u = w->spawn(TypeId::RelayTower, c, 0.4f);
				u.objective = true;
				relays.back() = u.id;
				w->place(TypeId::Flak, c.x - 120.0f, c.y + 60.0f, kPi);
				w->place(TypeId::Flak, c.x + 110.0f, c.y - 50.0f, kPi);
			}
		} else {
			startPlayer({9500.0f, -300.0f, 700.0f}, -0.2f);
			lanterns();
		}
	}
	void enter(int s) override {
		if (s < kRim) {
			ceiling = 520.0f;
			if (goals.empty()) {
				goal("Destroy the relay towers");
				goal("Stay below the radar ceiling");
				notice("STAY BELOW 520 m", 6.0f);
			}
			if (s > 0) return;
			radio->say(S::Almanac, "The Ribs. The plateau is wired for radar end to end, but it can't see into the river canyon. Stay under the ceiling line.", 1.0f);
			radio->say(S::Samar, "You're alone down there, Wick. We'd only be in your way.");
			radio->say(S::Tinder, "If you see a bridge, go under it. That's not tactics. I just want to hear about it.");
		} else {
			goals.clear();
			goal("Defeat the interceptors");
			ceiling = 0.0f;
			exposure = 0.0f;
			if (samar < 0) lanterns();
			hunters = flight(TypeId::MiG29, 5, {15500.0f, 2600.0f, 1900.0f}, kPi, 260.0f, true);
			const std::vector<int> x = flight(TypeId::MiG31, 2, {17000.0f, -3000.0f, 2300.0f}, kPi, 300.0f, true);
			hunters.insert(hunters.end(), x.begin(), x.end());
			radio->say(S::Almanac, "Three relays gone. The whole plateau just closed its eyes.");
			radio->say(S::Samar, "You can come up now, Wick. They're blind, but they're not deaf. Fighters overhead.");
		}
	}
	void tick(float dt) override {
		const Unit& p = w->player();
		if (stage < kRim) {
			const std::vector<Vec3>& c = w->scenery.terrain.desc().canyon;
			while (node + 1 < c.size() && p.pos.x > c[node].x - 350.0f) ++node;
			markers.clear();
			markers.push_back({canyonPoint(node, 260.0f), "RIVER"});
			setGoal(goals.back().text);
			goals[0].text = counted("Destroy the relay towers", 3 - alive(relays), 3);
			if (p.pos.z > ceiling) exposure += dt / 3.2f;
			else exposure = std::max(0.0f, exposure - dt / 3.0f);
			if (exposure > 0.25f) radio->chatter(S::Almanac, "You're above the ceiling! Down, down!");
			if (exposure >= 1.0f) {
				exposure = 0.35f;
				++seen;
				if (seen == 1) radio->say(S::Almanac, "They've seen you. Missiles from the rim!");
				Unit rim;
				rim.team = Team::Authority;
				rim.speed = 200.0f;
				for (float s : {-1.0f, 1.0f}) {
					const Vec3 from = p.pos + p.rot.right() * (1500.0f * s) - p.forward() * 1400.0f + Vec3(0.0f, 0.0f, 500.0f);
					w->launch(Ordnance::Writ, rim, from, p.pos - from, p.id);
				}
			}
			for (int i = 0; i < 2; ++i)
				if (!ambush[i] && p.pos.x > (i == 0 ? -13000.0f : -4600.0f)) {
					ambush[i] = true;
					for (const int d : flight(TypeId::S70, 2, canyonPoint(node, 320.0f) + Vec3(900.0f, 0.0f, 0.0f), kPi, 90.0f)) w->get(d)->focus = w->playerId;
				}
			if (alive(relays) == 0) { finishGoal(); go(kRim, true); }
			else if (3 - alive(relays) > stage) go(3 - alive(relays), true);
			else if (p.pos.x > 13500.0f || turnBack) { // flew past one: point back up the river
				if (!turnBack) radio->say(S::Almanac, "You've left one standing, Wick. The canyon is wide enough to turn round in if you slow right down.");
				turnBack = true;
				for (const int r : relays)
					if (const Unit* u = w->live(r)) markers[0] = {u->aim(), "RELAY"};
			}
		} else {
			setGoal(counted("Defeat the interceptors", 7 - alive(hunters), 7));
			if (alive(hunters) == 0 && endTime < 0.0f) {
				finishGoal();
				radio->say(S::Captain, "We're through the Ribs without a scratch on the paint. Well flown, all of you.");
				radio->say(S::Almanac, "There's a hangar cut into the cliff back there, and it's empty. The coffee on the bench is still warm. Somebody saw you coming.");
				win();
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill || stage >= kRim) return;
		const auto hit = std::find(relays.begin(), relays.end(), e.a);
		if (hit == relays.end()) return;
		memo |= 1 << static_cast<int>(hit - relays.begin());
		const int left = alive(relays);
		if (left == 2) radio->say(S::Almanac, "First relay's dark. Follow the river.");
		if (left == 1) radio->say(S::Almanac, "That's two. They've started calling it a power cut.");
	}
};

// ---- 4. Collector Nine -------------------------------------------------------------------------
class CollectorNine final : public Mission {
	std::vector<int> raid, wing;
	int roakeId = -1;
	bool duel = false, half = false, decided = false;
	static constexpr float kDecision = 24.0f;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::Archipelago;
		d.seed = 53;
		d.flats = {{{0.0f, 1900.0f}, 900.0f, 1300.0f, 9.0f}, {{4200.0f, -1200.0f}, 500.0f, 900.0f, 5.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.city({0.0f, 1900.0f}, 860.0f, 26.0f, 33, CityStyle::Village);
		s.pier({0.0f, 1120.0f}, {0.0f, 180.0f}, 34.0f, 7.0f);
		for (int i = 0; i < 3; ++i) s.model(ModelId::FuelTank, {-90.0f - 60.0f * static_cast<float>(i), 1180.0f, 7.0f}, 0.0f, 0.8f);
		s.model(ModelId::Lighthouse, {-1050.0f, 1300.0f, s.terrain.surface(-1050.0f, 1300.0f)}, 0.0f, 1.3f);
		s.airbase({4200.0f, -1300.0f}, false, 900.0f, {ModelId::Su25}, 107);
		s.trees({0.0f, 2100.0f}, 1700.0f, 1800, 12);
		s.trees({4300.0f, -1200.0f}, 1200.0f, 900, 13);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(-0.72f, -0.60f, 0.24f));
		e.sun = hexColor(0xFFC07C);
		e.sunPower = 1.1f;
		e.zenith = hexColor(0x3A6AA0);
		e.horizon = hexColor(0xF4C08A);
		e.fog = hexColor(0xE3B189);
		e.water = hexColor(0x0C4A55);
		e.haze = 26000.0f;
		e.cloudCover = 0.42f;
		e.hour = 17.5f;
		w->windRoads.push_back({{{-7500.0f, -3500.0f, 1300.0f}, {-3500.0f, -4300.0f, 1500.0f}, {800.0f, -3900.0f, 1500.0f}, {4500.0f, -4600.0f, 1300.0f}}, 170.0f});
	}
	void arrive(int s) override {
		startPlayer(s == 0 ? Vec3(-6500.0f, -2600.0f, 1100.0f) : Vec3(-2500.0f, -2500.0f, 1300.0f), s == 0 ? 0.32f : 2.6f);
		lanterns();
		spawnLiner({0.0f, -150.0f, 262.0f}, 0.0f);
		w->live(liner)->cruiseScale = 0.0f;
		w->live(liner)->speed = 0.0f;
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Defeat the raiders");
			raid = flight(TypeId::MiG31, 3, {7800.0f, -2600.0f, 1300.0f}, kPi, 300.0f, true);
			const std::vector<int> b = flight(TypeId::Tu95, 2, {9500.0f, 1200.0f, 1100.0f}, kPi, 420.0f, true);
			for (const int k : b) { w->get(k)->mode = AiMode::Bomb; w->get(k)->focus = liner; }
			raid.insert(raid.end(), b.begin(), b.end());
			const std::vector<int> l = flight(TypeId::MiG29, 3, {8500.0f, 3500.0f, 1500.0f}, kPi, 260.0f, true);
			raid.insert(raid.end(), l.begin(), l.end());
			radio->say(S::Captain, "Lantern Keys. Sweet water, soft wind. We take on both and leave by dark.", 1.0f);
			radio->say(S::Tinder, camp->route == Route::Ribs ? "I still want to hear about the bridge." : "I've still got salt in my teeth.");
			radio->say(S::Almanac, "Raiders, low over the reef. They're going for the pumps and for us.");
		} else if (s == 1) {
			goal("Take Collector Nine's wing apart");
			wing = flight(TypeId::AceWing, 3, {-8200.0f, -5200.0f, 2100.0f}, 0.55f, 200.0f, true);
			Unit& r = w->spawn(TypeId::Ace, {-8600.0f, -5600.0f, 2300.0f}, 0.55f);
			r.targetable = false;
			r.gunSafe = true;
			r.floorHp = r.maxHp * 0.16f;
			r.mode = AiMode::Path;
			r.path = {{-2500.0f, -3500.0f, 2600.0f}, {2500.0f, -3800.0f, 2600.0f}, {2600.0f, 1500.0f, 2600.0f}, {-2600.0f, 1500.0f, 2600.0f}};
			r.pathLoop = true;
			roakeId = r.id;
			music = 3;
			radio->say(S::Roake, "Lantern Three. This is the second visit.");
			radio->say(S::Samar, "Collector Nine, and three with him. He'll watch how you fight before he joins in. Take the wing apart.");
			radio->say(S::Roake, "Your liner carries four hundred and twelve kinds of seed. Do you know what the Authority charges for a seed?");
		} else {
			goals.clear();
			goal("Hold your fire, or finish it");
			flagChoice = true;
			Unit* r = w->live(roakeId);
			r->gunSafe = true;
			r->targetable = true;
			r->floorHp = -1.0f;
			r->hp = 60.0f;
			r->invulnerable = true; // shots already in the air do not decide this
			for (Missile& s2 : w->missiles) s2.life = 0.0f;
			r->mode = AiMode::Path;
			r->path = {{4200.0f, -1200.0f, 160.0f}};
			r->pathAt = 0;
			r->pathLoop = false;
			r->cruiseScale = 0.5f;
			r->evadeTime = 0.0f;
			w->selectTarget(roakeId);
			for (Unit& u : w->units)
				if (u.alive && (u.type == TypeId::Wingman)) u.gunSafe = true;
			notice("YOUR DECISION", 5.0f);
			radio->clear();
			radio->say(S::Roake, "Engine's gone. Seat won't fire. How tidy.");
			radio->say(S::Almanac, "He's gliding, Wick. He can't fight and he can't jump. There's an island ahead of him.");
			radio->say(S::Tinder, "He'd have done it to us. ...Wouldn't he?");
			radio->say(S::Samar, "Your finger, Wick. Your decision. I won't tell you it's an easy one.");
		}
	}
	void tick(float) override {
		linerGauge();
		if (stage == 0) {
			setGoal(counted("Defeat the raiders", 8 - alive(raid), 8));
			if (alive(raid) == 0) { finishGoal(); go(1, true); }
		} else if (stage == 1) {
			Unit* r = w->live(roakeId);
			if (!r) return;
			if (!duel) {
				setGoal(counted("Take Collector Nine's wing apart", 3 - alive(wing), 3));
				if (alive(wing) == 0) {
					duel = true;
					finishGoal();
					goal("Defeat Collector Nine");
					r->targetable = true;
					r->objective = true;
					r->gunSafe = false;
					r->mode = AiMode::Fight;
					r->focus = w->playerId;
					w->selectTarget(roakeId);
					radio->say(S::Roake, "My wing is paid out, then. Just the two of us.");
				}
			} else {
				r->focus = w->playerId;
				r->thinkTime = 5.0f;
				if (!half && r->health() < 0.58f) {
					half = true;
					radio->say(S::Roake, "You turn well. Who taught you?");
					radio->say(S::Samar, "I did. I taught him, too.");
				}
				if (r->hp <= r->floorHp + 0.5f) { finishGoal(); go(2, false); }
			}
		} else if (!decided) {
			if (gauges.size() < 2) gauges.push_back({});
			gauges[1] = {"HOLD FIRE", saturate(stageTime / kDecision), false};
			if (Unit* r = w->live(roakeId)) r->invulnerable = stageTime < 3.0f;
			if (stageTime > kDecision) {
				decided = true;
				flagChoice = false;
				gauges.resize(1);
				finishGoal();
				camp->roake = RoakeFate::Spared;
				if (Unit* r = w->live(roakeId)) { r->invulnerable = true; r->targetable = false; }
				radio->say(S::Roake, "You're letting me land. That isn't in any of the tables.");
				radio->say(S::Samar, "There's a beach, Ansel. Keep the nose up. Like I showed you.");
				win(6.0f);
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill) return;
		if (stage == 1 && std::find(wing.begin(), wing.end(), e.a) != wing.end() && alive(wing) == 1) radio->chatter(S::Tinder, "Two of his down! He hasn't even straightened his tie.");
		if (stage == 2 && e.a == roakeId && !decided) {
			decided = true;
			flagChoice = false;
			gauges.resize(1);
			finishGoal();
			camp->roake = RoakeFate::Killed;
			radio->clear();
			radio->say(S::Almanac, "...He's down. No parachute.", 1.5f);
			radio->say(S::Samar, "It's done. Come home, Wick.", 1.0f);
			win(6.0f);
		}
	}
};

// ---- 5a. Night Audit ---------------------------------------------------------------------------
class NightAudit final : public Mission {
	std::vector<int> lights, vaults, defences, hunters;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::Coast;
		d.seed = 61;
		d.flats = {{{0.0f, 2600.0f}, 2200.0f, 900.0f, 10.0f}, {{5300.0f, 2900.0f}, 1450.0f, 900.0f, 30.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.city({0.0f, 2700.0f}, 2100.0f, 190.0f, 71, CityStyle::Authority);
		s.airbase({5300.0f, 2700.0f}, false, 2400.0f, {ModelId::Su57, ModelId::Su34}, 109);
		s.platform({0.0f, -3200.0f}, 330.0f, 42.0f);
		s.platform({1500.0f, -4400.0f}, 290.0f, 42.0f);
		s.platform({-1450.0f, -4600.0f}, 290.0f, 42.0f);
		s.platform({100.0f, -5700.0f}, 260.0f, 42.0f);
		s.bridge({220.0f, -3400.0f, 40.0f}, {1300.0f, -4240.0f, 40.0f}, 18.0f);
		s.bridge({-220.0f, -3400.0f, 40.0f}, {-1260.0f, -4430.0f, 40.0f}, 18.0f);
		s.bridge({0.0f, -5470.0f, 40.0f}, {1330.0f, -4560.0f, 40.0f}, 18.0f);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(-0.45f, -0.35f, 0.62f)); // moon
		e.sun = hexColor(0xA8BCE0);
		e.sunPower = 0.20f;
		e.zenith = hexColor(0x0A1226);
		e.horizon = hexColor(0x24304A);
		e.fog = hexColor(0x1A2338);
		e.water = hexColor(0x06131E);
		e.haze = 21000.0f;
		e.night = 1.0f;
		e.cloudCover = 0.3f;
		e.exposure = 1.5f;
		e.hour = 1.2f;
		e.air = 0.5f;
	}
	void arrive(int s) override {
		startPlayer(s == 0 ? Vec3(-8600.0f, -8200.0f, 620.0f) : Vec3(-4500.0f, -6500.0f, 700.0f), s == 0 ? 0.45f : 0.5f);
		Unit p = w->player();
		Unit& r = w->spawn(TypeId::Roake, p.pos + p.rot.rotate(Vec3(-70.0f, 60.0f, 5.0f)), 0.45f, Team::Lantern);
		r.name = "ROAKE";
		r.mode = AiMode::Guard;
		r.leader = p.id;
		r.slot = {-70.0f, 60.0f, 5.0f};
		r.gunSafe = s == 0;
		const float z = 42.0f;
		if (s < 2) {
			const Vec2 v[3] = {{0.0f, -3120.0f}, {1540.0f, -4380.0f}, {-1480.0f, -4580.0f}};
			for (const Vec2& q : v) vaults.push_back(w->spawn(TypeId::VaultTower, {q.x, q.y, z}, 0.3f).id);
			for (const Vec2& q : {Vec2(40.0f, -5620.0f), Vec2(170.0f, -5760.0f), Vec2(20.0f, -5810.0f), Vec2(-170.0f, -3330.0f)}) w->spawn(TypeId::FuelTank, {q.x, q.y, z}, 0.0f);
			for (const Vec2& q : {Vec2(200.0f, -3040.0f), Vec2(-190.0f, -3060.0f), Vec2(1690.0f, -4520.0f), Vec2(1330.0f, -4300.0f), Vec2(-1640.0f, -4700.0f), Vec2(-90.0f, -5560.0f)}) defences.push_back(w->spawn(TypeId::Flak, {q.x, q.y, z}, -kPi * 0.5f).id);
			defences.push_back(w->spawn(TypeId::Sam, {150.0f, -3380.0f, z}, -kPi * 0.5f).id);
			w->get(defences.back())->missileTime = 11.0f; // the crew was asleep
			for (const int k : defences) { w->get(k)->gunSafe = s == 0; w->get(k)->targetable = s != 0; }
			for (const int k : vaults) w->get(k)->targetable = s != 0;
		}
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Put out the searchlights");
			for (const Vec3& q : {Vec3(90.0f, -2960.0f, 42.0f), Vec3(1330.0f, -4540.0f, 42.0f), Vec3(-1290.0f, -4440.0f, 42.0f), Vec3(240.0f, -5560.0f, 42.0f), Vec3(-60.0f, -5880.0f, 42.0f)}) {
				Unit& u = w->spawn(TypeId::Searchlight, q, -kPi * 0.6f);
				u.objective = true;
				lights.push_back(u.id);
			}
			music = 0;
			radio->say(S::Roake, "The Countinghouse. Every debt in four hundred ports is kept in three towers. I know the night codes.", 1.0f);
			radio->say(S::Tinder, "Watching from the deck, and I'd just like to ask: are we trusting him now?");
			radio->say(S::Samar, "I am. That will have to do you.");
			radio->say(S::Roake, "They think you are an audit. You have about a minute until someone looks up. The searchlights, if you please.");
		} else if (s == 1) {
			goal("Destroy the vault towers");
			music = 2;
			for (const int k : defences)
				if (Unit* u = w->live(k)) { u->gunSafe = false; u->targetable = true; }
			for (const int k : vaults)
				if (Unit* u = w->live(k)) { u->targetable = true; u->objective = true; }
			for (Unit& u : w->units)
				if (u.type == TypeId::Roake) u.gunSafe = false;
			flight(TypeId::MiG29, 3, {2500.0f, 3500.0f, 1200.0f}, -kPi * 0.5f, 240.0f);
			radio->say(S::Authority, "That is not an audit. All stations, that is NOT an audit.");
			radio->say(S::Roake, "Three vault towers. The fuel beside them burns very well. I signed for it myself.");
		} else {
			goal("Get clear of the pursuit");
			hunters = flight(TypeId::AceWing, 2, {-2000.0f, 5500.0f, 1700.0f}, -kPi * 0.5f, 240.0f, true);
			const std::vector<int> l = flight(TypeId::MiG29, 4, {1800.0f, 5200.0f, 1400.0f}, -kPi * 0.5f, 240.0f, true);
			hunters.insert(hunters.end(), l.begin(), l.end());
			for (Unit& u : w->units)
				if (u.type == TypeId::Roake) u.gunSafe = false;
			music = 2;
			radio->say(S::Roake, "That was the last copy. Nine million accounts. I spent eleven years filling them.");
			radio->say(S::Comptroller, "Mr. Roake. I see that you have resigned.");
			radio->say(S::Roake, "I would have written, ma'am, but you'd have charged me for the paper.");
		}
	}
	void tick(float) override {
		if (stage == 0) {
			const int left = alive(lights);
			setGoal(counted("Put out the searchlights", 5 - left, 5));
			if (gauges.empty()) gauges.push_back({});
			gauges[0] = {"UNNOTICED", 1.0f - saturate(stageTime / 85.0f), stageTime > 65.0f};
			if (left == 0) {
				finishGoal();
				w->kit.score += 1500;
				notice("STILL DARK  +1500", 4.0f);
				gauges.clear();
				go(1, true);
			} else if (stageTime > 85.0f) { gauges.clear(); go(1, true); }
		} else if (stage == 1) {
			setGoal(counted("Destroy the vault towers", 3 - alive(vaults), 3));
			if (alive(vaults) == 0) { finishGoal(); go(2, true); }
		} else {
			setGoal(counted("Get clear of the pursuit", 6 - alive(hunters), 6));
			if (alive(hunters) == 0 && endTime < 0.0f) {
				finishGoal();
				radio->say(S::Almanac, "The sky's clear. Behind you it's clear and also on fire.");
				radio->say(S::Captain, "Four hundred ports woke up solvent this morning. Bring them both home, Lantern. There's soup.");
				win();
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill) return;
		if (stage == 1 && std::find(vaults.begin(), vaults.end(), e.a) != vaults.end()) {
			const int left = alive(vaults);
			if (left == 2) radio->say(S::Captain, "First vault. Somewhere a fishing village just became solvent.");
			if (left == 1) radio->say(S::Tinder, "That's my mum's boat! I mean, that's her loan!");
		}
	}
};

// ---- 5b. Hard Currency -------------------------------------------------------------------------
class HardCurrency final : public Mission {
	std::vector<int> corvettes, cruisers;
	int tanker = -1;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::OpenSea;
		d.seed = 67;
		d.flats = {{{-14200.0f, 2400.0f}, 900.0f, 700.0f, 9.0f}}; // an island of its own
		w->scenery.reset(d);
		w->scenery.airbase({-14200.0f, 2300.0f}, false, 1400.0f, {ModelId::F14}, 113);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(0.5f, 0.75f, 0.22f));
		e.sun = hexColor(0xD9DDE0);
		e.sunPower = 0.55f;
		e.zenith = hexColor(0x6C7C88);
		e.horizon = hexColor(0xA9B4B8);
		e.fog = hexColor(0x9AA6AB);
		e.water = hexColor(0x1C3338);
		e.haze = 11000.0f;
		e.cloudCover = 0.85f;
		e.cloudBase = 1300.0f;
		e.cloudTop = 2300.0f;
		e.rain = 0.6f;
		e.hour = 6.1f;
		e.air = 0.35f;
		w->windRoads.push_back({{{-8000.0f, 2500.0f, 900.0f}, {-3500.0f, 3400.0f, 1000.0f}, {1500.0f, 3300.0f, 1000.0f}, {5500.0f, 2600.0f, 900.0f}}, 170.0f});
	}
	void sail(Unit& u, float dx) {
		u.mode = AiMode::Path;
		u.path = {{u.pos.x + dx, u.pos.y, 0.0f}};
	}
	void arrive(int s) override {
		startPlayer(s == 0 ? Vec3(-9500.0f, -900.0f, 800.0f) : Vec3(-3500.0f, -2500.0f, 900.0f), 0.08f);
		lanterns();
		Unit& t = w->spawn(TypeId::Tanker, {0.0f, 0.0f, 0.0f}, kPi, Team::Neutral);
		t.targetable = true;
		tanker = t.id;
		sail(w->units[static_cast<size_t>(tanker)], -5000.0f);
		if (s == 0)
			for (const Vec2& q : {Vec2(-1700.0f, -1250.0f), Vec2(-1500.0f, 1300.0f), Vec2(1200.0f, -1500.0f), Vec2(1500.0f, 1450.0f)}) {
				Unit& u = w->spawn(TypeId::Corvette, {q.x, q.y, 0.0f}, kPi);
				u.objective = true;
				sail(u, -5000.0f);
				corvettes.push_back(u.id);
			}
		for (float y : {-900.0f, 1000.0f}) {
			Unit& u = w->spawn(TypeId::Cruiser, {6200.0f, y, 0.0f}, kPi);
			u.gunSafe = s == 0;
			u.targetable = s != 0;
			cruisers.push_back(u.id);
		}
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Sink the Bailiff corvettes");
			flight(TypeId::MiG29, 4, {800.0f, 200.0f, 1300.0f}, kPi, 280.0f);
			radio->say(S::Almanac, "Grey Water. Visibility poor, mood worse. The fuel we need is on a tanker in the middle of their fleet.", 1.0f);
			radio->say(S::Captain, "The tanker is not to be scratched. We intend to drink from it.");
			radio->say(S::Samar, "Nine would have been leading their air cover. They've sent beginners instead. Don't enjoy it.");
		} else {
			goal("Sink the Writ cruisers");
			for (const int c : cruisers)
				if (Unit* u = w->live(c)) { u->gunSafe = false; u->targetable = true; u->objective = true; sail(*u, -9000.0f); }
			flight(TypeId::MiG31, 4, {8200.0f, 200.0f, 1500.0f}, kPi, 300.0f);
			radio->say(S::Authority, "Writ to all units. Weapons free. Serve them.");
			radio->say(S::Samar, "Two cruisers from the east. Stay low on the way in and they'll argue with the waves.");
		}
	}
	void tick(float) override {
		const Unit* t = w->get(tanker);
		if (gauges.empty()) gauges.push_back({});
		gauges[0] = {"TANKER", t->alive ? t->health() : 0.0f, t->health() < 0.5f};
		markers.clear();
		if (t->alive) markers.push_back({t->aim() + Vec3(0.0f, 0.0f, 30.0f), "TANKER - HOLD FIRE"});
		if (stage == 0) {
			setGoal(counted("Sink the Bailiff corvettes", 4 - alive(corvettes), 4));
			if (alive(corvettes) == 0) { finishGoal(); go(1, true); }
		} else {
			setGoal(counted("Sink the Writ cruisers", 2 - alive(cruisers), 2));
			if (alive(cruisers) == 0 && endTime < 0.0f) {
				finishGoal();
				for (Unit& u : w->units)
					if (u.alive && u.team == Team::Authority && u.flying()) { u.mode = AiMode::Leave; u.point = {18000.0f, 0.0f, 3000.0f}; }
				radio->say(S::Captain, "Boarding party away. The tanker's crew are waving. Some of them with both hands.");
				radio->say(S::Almanac, "Enough fuel for the crossing, and the glass is falling. We should be going, Captain.");
				win();
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill) return;
		if (e.a == tanker) { radio->clear(); radio->say(S::Captain, "The tanker... Lantern, that was our crossing."); lose("The tanker was destroyed."); }
		if (stage == 0 && !corvettes.empty() && std::find(corvettes.begin(), corvettes.end(), e.a) != corvettes.end() && alive(corvettes) == 2) radio->say(S::Tinder, "Two Bailiffs evicted!");
		if (stage == 1 && std::find(cruisers.begin(), cruisers.end(), e.a) != cruisers.end() && alive(cruisers) == 1) radio->say(S::Tinder, "One cruiser, folded in half!");
	}
};

// ---- 6. The Shamal -----------------------------------------------------------------------------
class ShamalNight final : public Mission {
	std::vector<int> pursuit, engines, guard;
	int ledger = -1, core = -1;
	float drones = 14.0f;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::StormGlass;
		d.seed = 71;
		d.flats = {{{-14000.0f, 2600.0f}, 900.0f, 700.0f, 8.0f}};
		w->scenery.reset(d);
		w->scenery.airbase({-14000.0f, 2500.0f}, false, 1400.0f, {ModelId::Su25}, 115);
		for (int i = 0; i < 7; ++i) w->scenery.wreck({-9000.0f + 3300.0f * static_cast<float>(i), 2200.0f * (i % 2 ? 1.0f : -1.3f)}, 0.9f * static_cast<float>(i), 0.35f, 7.0f, 1.1f, static_cast<uint32_t>(i) + 40U);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(0.3f, -0.5f, 0.55f));
		e.sun = hexColor(0x8FA3C4);
		e.sunPower = 0.22f;
		e.zenith = hexColor(0x141B2A);
		e.horizon = hexColor(0x36414F);
		e.fog = hexColor(0x27303D);
		e.water = hexColor(0x0A161D);
		e.haze = 9500.0f;
		e.cloudCover = 1.0f;
		e.cloudBase = 2300.0f;
		e.cloudTop = 5200.0f;
		e.night = 0.9f;
		e.rain = 1.0f;
		e.storm = 1.0f;
		e.exposure = 1.45f;
		e.hour = 23.7f;
		e.air = 0.1f;
	}
	void spawnLedger(int s) {
		Unit& l = w->spawn(TypeId::Ledger, {5200.0f, 3600.0f, 1450.0f}, kPi * 1.1f);
		l.targetable = false;
		l.invulnerable = true;
		l.mode = AiMode::Path;
		l.path = {{-5200.0f, 3800.0f, 1400.0f}, {-6200.0f, -3600.0f, 1350.0f}, {5200.0f, -3900.0f, 1400.0f}, {6200.0f, 3300.0f, 1450.0f}};
		l.pathLoop = true;
		ledger = l.id;
		if (s == 1)
			for (const Vec3& m : {Vec3(-12.0f, 100.0f, -19.0f), Vec3(-12.0f, -100.0f, -19.0f), Vec3(-46.0f, 178.0f, -10.0f), Vec3(-46.0f, -178.0f, -10.0f)}) {
				Unit& e = w->attach(ledger, TypeId::LedgerEngine, m, Quat());
				e.objective = true;
				engines.push_back(e.id);
			}
		else l.cruiseScale = 0.7f;
		const Quat belly = axisAngle({1.0f, 0.0f, 0.0f}, kPi);
		for (const Vec3& m : {Vec3(26.0f, 46.0f, 15.0f), Vec3(26.0f, -46.0f, 15.0f), Vec3(4.0f, 136.0f, 14.0f), Vec3(4.0f, -136.0f, 14.0f), Vec3(-62.0f, 0.0f, 22.0f)}) w->attach(ledger, TypeId::LedgerTurret, m, Quat());
		for (const Vec3& m : {Vec3(70.0f, 0.0f, -18.0f), Vec3(20.0f, 60.0f, -13.0f), Vec3(20.0f, -60.0f, -13.0f)}) w->attach(ledger, TypeId::LedgerTurret, m, belly);
	}
	void arrive(int s) override {
		startPlayer(s == 0 ? Vec3(-7600.0f, -1200.0f, 1300.0f) : Vec3(-3500.0f, -500.0f, 1500.0f), 0.1f);
		lanterns();
		spawnLiner({s == 0 ? -5600.0f : -2500.0f, 0.0f, 850.0f}, 0.0f);
		Unit* u = w->live(liner);
		u->mode = AiMode::Path;
		u->cruiseScale = 0.45f;
		u->path = {{20000.0f, 0.0f, 900.0f}};
		if (camp->roake == RoakeFate::Spared) {
			const Unit p = w->player();
			Unit& r = w->spawn(TypeId::Roake, p.pos + Vec3(-120.0f, 120.0f, 10.0f), 0.1f, Team::Lantern);
			r.name = "ROAKE";
			r.mode = AiMode::Guard;
			r.leader = p.id;
			r.slot = {-110.0f, 110.0f, 10.0f};
		}
		if (s > 0) spawnLedger(s);
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Hold off the pursuit");
			pursuit = flight(TypeId::MiG31, 3, {3500.0f, 3800.0f, 1700.0f}, kPi, 300.0f, true);
			const std::vector<int> l = flight(TypeId::MiG29, 3, {2500.0f, -3600.0f, 1500.0f}, kPi, 260.0f, true);
			const std::vector<int> b = flight(TypeId::Tu95, 2, {7500.0f, -700.0f, 1400.0f}, kPi, 420.0f, true);
			for (const int k : b) { w->get(k)->mode = AiMode::Bomb; w->get(k)->focus = liner; }
			pursuit.insert(pursuit.end(), l.begin(), l.end());
			pursuit.insert(pursuit.end(), b.begin(), b.end());
			radio->say(S::Almanac, "That isn't a cloud bank. That's the edge of it. The Shamal goes up past anything I own that measures up.", 1.0f);
			radio->say(S::Captain, "Everything loose is tied down. Everyone loose is tied down. Take us in.");
			radio->say(S::Samar, "The lightning won't aim for you. The Authority will. Learn the difference quickly.");
		} else if (s == 1) {
			goal("Break the Ledger's engines");
			if (ledger < 0) spawnLedger(1);
			radio->say(S::Almanac, "There's something in here with us. It's... Captain, it's bigger than we are.");
			radio->say(S::Comptroller, "This is the Comptroller, aboard the Ledger. You have interrupted a very old and very careful sum.");
			radio->say(S::Samar, "Four engines hold it up. Take them away from it.");
			if (camp->roake == RoakeFate::Spared) radio->say(S::Roake, "The housings are tin on the upper side. I complained about it at the time.");
		} else {
			goal("Destroy the vault core");
			Unit& c = w->attach(ledger, TypeId::LedgerCore, {-18.0f, 0.0f, -34.0f}, Quat());
			c.objective = true;
			core = c.id;
			w->live(ledger)->cruiseScale = 0.7f;
			guard = flight(TypeId::AceWing, 3, w->live(ledger)->pos + Vec3(-900.0f, 0.0f, 500.0f), 0.0f, 200.0f);
			w->selectTarget(core);
			radio->say(S::Almanac, "It's losing height! There's a vault ring open underneath, to vent the heat.");
			radio->say(S::Samar, "Underneath, Wick. Straight up into it.");
			radio->say(S::Comptroller, "Do you imagine the rain will be free? Someone will always be standing at the gate.");
		}
	}
	void tick(float dt) override {
		linerGauge();
		if (stage == 0) {
			setGoal(counted("Hold off the pursuit", 8 - alive(pursuit), 8));
			if (alive(pursuit) == 0) { finishGoal(); go(1, true); }
		} else if (stage == 1) {
			setGoal(counted("Break the Ledger's engines", 4 - alive(engines), 4));
			drones -= dt;
			if (drones <= 0.0f && w->countAlive(TypeId::S70) < 4) {
				drones = 26.0f;
				if (const Unit* l = w->live(ledger)) flight(TypeId::S70, 2, l->pos + Vec3(0.0f, 0.0f, -160.0f), std::atan2(l->forward().y, l->forward().x), 120.0f);
			}
			if (alive(engines) == 0) { finishGoal(); go(2, true); }
		} else if (Unit* l = w->live(ledger)) {
			if (!w->live(core) && endTime < 0.0f) {
				finishGoal();
				w->destroy(*l, w->playerId, false);
				for (Unit& u : w->units)
					if (u.alive && u.team == Team::Authority && u.flying()) { u.mode = AiMode::Leave; u.point = {-20000.0f, 6000.0f, 3000.0f}; }
				radio->clear();
				radio->say(S::Comptroller, "...Carry the remainder.", 0.8f);
				radio->say(S::Tinder, "It's going down. It's taking forever to go down.", 1.0f);
				radio->say(S::Almanac, "Light ahead. Wick, there's light ahead. That's the eye.", 1.0f);
				win(9.0f);
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill || stage != 1 || std::find(engines.begin(), engines.end(), e.a) == engines.end()) return;
		const int left = alive(engines);
		if (Unit* l = w->live(ledger)) l->cruiseScale = 0.7f + 0.075f * static_cast<float>(left);
		if (left == 3) radio->say(S::Tinder, "One engine! It didn't even look round.");
		if (left == 2) radio->say(S::Almanac, "Two gone. It's leaning. It is definitely leaning.");
		if (left == 1) radio->say(S::Samar, "One left. Finish it.");
	}
};

// ---- 7. The Eye --------------------------------------------------------------------------------
class TheEye final : public Mission {
	std::vector<int> governors, patrol;
	int roakeId = -1, broken = 0;
	bool spared = false, roakeDone[2] = {false, false}, waves[3] = {false, false, false}, closed = false;
	static constexpr float kGapX = 12500.0f;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::StormGlass;
		d.seed = 79;
		for (float x : {-4300.0f, 4300.0f})
			for (float y : {-4300.0f, 4300.0f}) d.flats.push_back({{x, y}, 130.0f, 320.0f, 5.0f});
		d.flats.push_back({{-15000.0f, 2600.0f}, 900.0f, 700.0f, 8.0f});
		w->scenery.reset(d);
		w->scenery.airbase({-15000.0f, 2500.0f}, false, 1400.0f, {ModelId::MiG29}, 117);
		for (int i = 0; i < 6; ++i) w->scenery.wreck({-7000.0f + 2700.0f * static_cast<float>(i), 1500.0f * (i % 2 ? 1.2f : -1.0f)}, 1.1f * static_cast<float>(i), 0.3f, 7.0f, 1.0f, static_cast<uint32_t>(i) + 60U);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(0.93f, 0.20f, 0.17f));
		e.sun = hexColor(0xFFC58A);
		e.sunPower = 1.05f;
		e.zenith = hexColor(0x4C7FB5);
		e.horizon = hexColor(0xF6C9A0);
		e.fog = hexColor(0xD8B7A6);
		e.water = hexColor(0x1A4A58);
		e.haze = 17000.0f;
		e.cloudCover = 0.55f;
		e.cloudBase = 3000.0f;
		e.cloudTop = 6500.0f;
		e.storm = 0.12f;
		e.hour = 5.9f;
		e.air = 0.6f;
		w->windRoads.push_back({{{-6000.0f, 2600.0f, 1100.0f}, {-1500.0f, 5600.0f, 1300.0f}, {3500.0f, 5900.0f, 1300.0f}, {7000.0f, 2500.0f, 1100.0f}}, 180.0f});
		w->windRoads.push_back({{{7000.0f, -2500.0f, 1100.0f}, {3500.0f, -5900.0f, 1300.0f}, {-1500.0f, -5600.0f, 1300.0f}, {-6000.0f, -2600.0f, 1100.0f}}, 180.0f});
	}
	void arrive(int s) override {
		spared = camp->roake == RoakeFate::Spared;
		startPlayer(s == 0 ? Vec3(-9200.0f, -900.0f, 1100.0f) : Vec3(-6800.0f, -700.0f, 1100.0f), 0.05f);
		lanterns();
		spawnLiner({s == 0 ? -8200.0f : -6000.0f, 0.0f, 820.0f}, 0.0f);
		Unit* u = w->live(liner);
		u->mode = AiMode::Path;
		u->cruiseScale = s == 0 ? 0.7f : 1.75f;
		u->path = {{kGapX + 4000.0f, 0.0f, 900.0f}};
		for (const FlatZone& f : w->scenery.terrain.desc().flats) {
			if (f.radius > 500.0f) continue; // the air base
			Unit& g = w->spawn(TypeId::Governor, {f.c.x, f.c.y, f.height}, 0.0f);
			g.targetable = false;
			governors.push_back(g.id);
			w->spawn(TypeId::Flak, {f.c.x - 105.0f, f.c.y + 50.0f, f.height}, 0.0f).gunSafe = s == 0;
			w->spawn(TypeId::Sam, {f.c.x + 95.0f, f.c.y - 60.0f, f.height}, 0.0f).gunSafe = s == 0;
		}
		if (spared) {
			const Unit p = w->player();
			Unit& r = w->spawn(TypeId::Roake, p.pos + Vec3(-120.0f, 120.0f, 10.0f), 0.05f, Team::Lantern);
			r.name = "ROAKE";
			r.mode = AiMode::Guard;
			r.leader = p.id;
			r.slot = {-110.0f, 110.0f, 10.0f};
			roakeId = r.id;
		}
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Clear the eye");
			patrol = flight(TypeId::MiG29, 4, {-1500.0f, -2600.0f, 1500.0f}, kPi, 260.0f, true);
			const std::vector<int> x = flight(TypeId::MiG31, 2, {1200.0f, 3000.0f, 1800.0f}, kPi, 300.0f, true);
			patrol.insert(patrol.end(), x.begin(), x.end());
			radio->say(S::Almanac, "The eye of the Shamal. Ten miles of morning with a wall around it.", 1.0f);
			radio->say(S::Tinder, "Nobody told me it would be pretty.");
			radio->say(S::Authority, "All remaining units. The governors are to be held at any price. Repeat, any price.");
		} else {
			goals.clear();
			goal("Escort the Perennial to the gap");
			goal(spared ? "Break the governors" : "Or break the governors");
			w->live(liner)->cruiseScale = 1.75f;
			for (Unit& u : w->units) {
				if (u.type == TypeId::Governor) {
					u.targetable = true;
					u.objective = spared && u.pos.y > 0.0f;
					u.manualOnly = !u.objective;
				}
				if (u.type == TypeId::Flak || u.type == TypeId::Sam) u.gunSafe = false;
			}
			flagChoice = !spared;
			notice(spared ? "THE GAP IS CLOSING" : "YOUR DECISION", 5.0f);
			radio->say(S::Captain, "There's the gap, due east. One ship wide, and closing. All ahead.");
			radio->say(S::Almanac, "Four governors ring the eye. The Authority built them to brake the wind. That's how they sell it, a cupful at a time.");
			if (spared) {
				radio->say(S::Samar, "Break them all and the wind's free for everyone. Break them too slowly and it dies under the liner.");
				radio->say(S::Roake, "Then we divide the sum. The two in the south are mine. The two in the north are yours.");
			} else {
				radio->say(S::Samar, "Break them and the wind's free for everyone, but it will drop, and we don't cross. Leave them, and we cross, and nobody else ever does.");
				radio->say(S::Captain, "I won't order this one. We'll fly for the gap. You fly your conscience.");
			}
		}
	}
	// Governors may fall to the player, to a bomb or to Roake, so count what still stands.
	void countGovernors() {
		const int down = 4 - alive(governors);
		if (down == broken) return;
		const bool first = broken == 0;
		broken = down;
		if (!spared && first) {
			flagChoice = false;
			for (const int g : governors)
				if (Unit* u = w->live(g)) { u->objective = true; u->manualOnly = false; }
			if (Unit* u = w->live(liner)) u->cruiseScale = 0.25f;
			radio->clear();
			radio->say(S::Almanac, "Governor down. I can feel the wind let go. Captain... we're losing way.");
			radio->say(S::Captain, "Then we're losing it for a good reason. Keep going, Wick.");
		}
		if (broken == 3) radio->say(S::Samar, "One more.");
	}
	void tick(float) override {
		linerGauge();
		Unit* ship = w->live(liner);
		if (stage == 0) {
			setGoal(counted("Clear the eye", 6 - alive(patrol), 6));
			if (alive(patrol) == 0 || stageTime > 150.0f) { finishGoal(); go(1, true); }
			return;
		}
		if (!ship) return;
		markers.clear();
		if (!closed && (spared || broken == 0)) markers.push_back({{kGapX, 0.0f, 950.0f}, "THE GAP", !spared});
		for (const int g : governors)
			if (const Unit* u = w->live(g)) markers.push_back({u->pos + Vec3(0.0f, 0.0f, 420.0f), spared && u->pos.y < 0.0f ? "ROAKE'S" : "GOVERNOR", !spared});
		goals[1].text = counted(spared ? "Break the governors" : (broken > 0 ? "Break the governors" : "Or break the governors"), broken, 4);
		const float times[3] = {30.0f, 85.0f, 140.0f};
		for (int i = 0; i < 3; ++i)
			if (!waves[i] && stageTime > times[i] && endTime < 0.0f) {
				waves[i] = true;
				const float side = i % 2 ? 1.0f : -1.0f;
				for (const int b : flight(TypeId::Tu95, i == 2 ? 2 : 1, ship->pos + Vec3(6500.0f, 3800.0f * side, 700.0f), kPi, 420.0f)) { w->get(b)->mode = AiMode::Bomb; w->get(b)->focus = liner; }
				flight(i == 1 ? TypeId::MiG31 : TypeId::MiG29, 3, ship->pos + Vec3(5800.0f, 3000.0f * side, 1000.0f), kPi, 280.0f);
				radio->chatter(S::Almanac, "Bomber on the liner's bow, with friends.");
			}
		if (spared) // Roake deals with his half of the ring
			for (int i = 0; i < 2; ++i) {
				const int gid = governors[i == 0 ? 0 : 2]; // both at y < 0
				if (roakeDone[i]) continue;
				if (Unit* r = w->live(roakeId)) {
					const float start = i == 0 ? 25.0f : 95.0f;
					if (stageTime > start && stageTime < start + 60.0f && w->live(gid)) {
						const Vec3 at = w->live(gid)->pos + Vec3(-500.0f, 0.0f, 480.0f);
						r->mode = AiMode::Path;
						r->path = {at};
						r->pathAt = 0;
					}
				}
				if (stageTime > (i == 0 ? 72.0f : 142.0f) || !w->live(gid)) {
					roakeDone[i] = true;
					if (Unit* g = w->live(gid)) w->destroy(*g, roakeId, false);
					if (Unit* r = w->live(roakeId)) r->mode = AiMode::Guard;
					radio->say(S::Roake, i == 0 ? "One. I signed the order that built it." : "Two. That closes my account.");
				}
			}
		if (endTime >= 0.0f) return;
		countGovernors();
		if (broken >= 4) {
			goals[1].done = true;
			closed = true;
			flagChoice = false;
			ending = spared ? Ending::FirstRain : Ending::OpenSky;
			radio->clear();
			if (spared) {
				goals[0].done = true;
				ship->cruiseScale = 2.6f;
				radio->say(S::Almanac, "All four! The wind's everybody's now, and there's just enough of it left for us.");
				radio->say(S::Captain, "Then we take what's left and say thank you. Lantern Flight, come aboard. All of you. Yes, him too.");
			} else {
				ship->cruiseScale = 0.0f;
				radio->say(S::Almanac, "That's the last one. Listen to that. That's what it sounds like when nobody's holding it.");
				radio->say(S::Captain, "Find me somewhere soft to land, Almanac. I hear the salt's nice this time of year.");
			}
			for (Unit& u : w->units)
				if (u.alive && u.team == Team::Authority) { if (u.flying()) { u.mode = AiMode::Leave; u.point = {-20000.0f, 0.0f, 3000.0f}; } u.gunSafe = true; }
			win(9.0f);
			return;
		}
		if (ship->pos.x > kGapX && !closed) {
			goals[0].done = true;
			closed = true;
			flagChoice = false;
			ending = Ending::FarShore;
			radio->clear();
			radio->say(S::Captain, "We're in the gap. Lantern Flight, come aboard. Don't look back, it's bad for the neck.");
			radio->say(S::Almanac, "I can see water. Captain, there's a coast. There's nothing on it. There's nothing on it at all!");
			win(9.0f);
		}
	}
};

// ---- Open jobs: sorties outside the story ------------------------------------------------------

void lastOnesLeave(World& w, const Vec3& to) {
	for (Unit& u : w.units)
		if (u.alive && u.team == Team::Authority && u.flying()) { u.mode = AiMode::Leave; u.point = to; }
}

// ---- 10. Old Iron ------------------------------------------------------------------------------
class OldIron final : public Mission {
	std::vector<int> dump, defences, old;
	static constexpr float kYardX = 7600.0f, kYardY = 1500.0f;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::SaltFlat;
		d.seed = 83;
		d.flats = {{{-9800.0f, -1900.0f}, 1450.0f, 600.0f, 1.0f}, {{kYardX, kYardY}, 1900.0f, 700.0f, 1.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.airbase({-9800.0f, -2100.0f}, false, 2400.0f, {ModelId::Mirage2000, ModelId::F18}, 131);
		// The yard: rows of retired aircraft on the salt, and hulls nobody came back for
		const ModelId rows[4] = {ModelId::MiG21, ModelId::MirageF1, ModelId::MiG23, ModelId::F4};
		for (int r = 0; r < 4; ++r)
			for (int i = 0; i < 7; ++i) {
				if ((r * 5 + i * 3) % 7 == 0) continue; // some are missing already
				const float x = kYardX - 520.0f + 34.0f * static_cast<float>(i), y = kYardY - 330.0f + 40.0f * static_cast<float>(r);
				const ModelId kind = rows[r];
				s.model(modelInfo(kind).distant, {x, y, s.terrain.surface(x, y) - modelInfo(kind).ground - 0.9f}, 1.35f + 0.09f * static_cast<float>((i * 5 + r) % 4));
			}
		s.wreck({3300.0f, -2600.0f}, 0.9f, 0.36f, 5.0f, 1.2f, 41);
		s.wreck({-2600.0f, 2900.0f}, 2.1f, -0.40f, 5.0f, 1.0f, 42);
		s.rocks({2000.0f, 0.0f}, 9000.0f, 220, 18, 5.0f, hexColor(0xD8CDBF));
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(0.80f, 0.42f, 0.24f));
		e.sun = hexColor(0xFFD2A0);
		e.sunPower = 1.05f;
		e.zenith = hexColor(0x3A6298);
		e.horizon = hexColor(0xF1C9A4);
		e.fog = hexColor(0xE4C0A2);
		e.haze = 24000.0f;
		e.cloudCover = 0.30f;
		e.heat = 0.3f;
		e.hour = 6.6f;
	}
	void arrive(int s) override {
		startPlayer(s == 0 ? Vec3(-1200.0f, 300.0f, 900.0f) : Vec3(1800.0f, 0.0f, 1000.0f), 0.16f);
		lanterns();
		if (s > 1) return;
		if (s == 0)
			for (int i = 0; i < 6; ++i) {
				Unit& u = w->place(TypeId::FuelTank, kYardX + 60.0f + 62.0f * static_cast<float>(i % 3), kYardY + 240.0f + 66.0f * static_cast<float>(i / 3), 0.0f);
				u.objective = true;
				dump.push_back(u.id);
			}
		const Vec2 at[5] = {{-560.0f, 420.0f}, {-420.0f, -760.0f}, {620.0f, -240.0f}, {-880.0f, -120.0f}, {380.0f, 720.0f}};
		const TypeId kind[5] = {TypeId::Sam, TypeId::Sam, TypeId::Radar, TypeId::Flak, TypeId::Flak};
		for (int i = 0; i < 5; ++i) {
			const int uid = w->place(kind[i], kYardX + at[i].x, kYardY + at[i].y, kPi).id;
			if (kind[i] != TypeId::Flak) defences.push_back(uid);
		}
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Destroy the fuel dump");
			old = flight(TypeId::MiG21, 2, {4600.0f, 1200.0f, 1300.0f}, kPi, 220.0f);
			radio->say(S::Hada, "Good morning, flying garden. My cousins counted forty wings under the sheets. Somebody has been polishing them.", 1.0f);
			radio->say(S::Almanac, "They're buying back scrap by weight. It's cheaper than answering letters.");
			radio->say(S::Tinder, "Half of those are older than Samar.");
			radio->say(S::Samar, "And still flying. Think about that, Tinder. Wick, start with the fuel.");
		} else if (s == 1) {
			goal("Break the launchers and the radar");
			for (const int q : defences)
				if (Unit* u = w->live(q)) u->objective = true;
			flight(TypeId::MiG21, 3, {9200.0f, 2600.0f, 1500.0f}, kPi, 240.0f);
			radio->say(S::Almanac, "That was the breakfast they were saving. Two launchers and a radar left on the ground.");
			radio->say(S::Tinder, "Three more in the air! One of them still has the sheet on.");
		} else {
			goal("Beat the old fighters");
			old = flight(TypeId::MiG23, 3, {9000.0f, 1800.0f, 1700.0f}, kPi, 260.0f, true);
			const std::vector<int> more = flight(TypeId::F4, 2, {10800.0f, 600.0f, 2100.0f}, kPi, 300.0f, true);
			old.insert(old.end(), more.begin(), more.end());
			radio->say(S::Authority, "Salvage crew to all pilots. Anyone who brings one back may keep it.");
			radio->say(S::Samar, "That lot can fly. Swing wings first, then the two heavy ones behind them. They come in fast and they turn wide.");
		}
	}
	void tick(float) override {
		if (stage == 0) {
			setGoal(counted("Destroy the fuel dump", 6 - alive(dump), 6));
			if (alive(dump) == 0) { finishGoal(); go(1, true); }
		} else if (stage == 1) {
			setGoal(counted("Break the launchers and the radar", 3 - alive(defences), 3));
			if (alive(defences) == 0) { finishGoal(); go(2, true); }
		} else {
			setGoal(counted("Beat the old fighters", 5 - alive(old), 5));
			if (alive(old) == 0 && endTime < 0.0f) {
				finishGoal();
				lastOnesLeave(*w, {24000.0f, 9000.0f, 3000.0f});
				radio->say(S::Hada, "It is quiet again. The children want to know if they can have the ones without engines.");
				radio->say(S::Captain, "Tell them yes. That is what they should have been for.");
				win();
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill) return;
		if (stage == 0 && alive(dump) == 3 && std::find(dump.begin(), dump.end(), e.a) != dump.end()) radio->chatter(S::Tinder, "Look at that go up! I can feel it from here.");
		if (stage == 2 && alive(old) == 2) radio->chatter(S::Samar, "Two left. Don't admire them.");
	}
};

// ---- 11. Speed Limit ---------------------------------------------------------------------------
class SpeedLimit final : public Mission {
	std::vector<int> couriers, escort;
	bool warned = false;
	static constexpr float kLimit = 230.0f; // seconds until they are over the ridge

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::CloudPeaks;
		d.seed = 97;
		d.flats = {{{-9400.0f, 1700.0f}, 900.0f, 1500.0f, 1850.0f}, {{9500.0f, -600.0f}, 260.0f, 800.0f, 1720.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.airbase({-9400.0f, 1600.0f}, false, 1400.0f, {ModelId::Rafale}, 137);
		s.model(ModelId::TollSpire, {9500.0f, -600.0f, 1715.0f}, 1.1f);
		s.boxes.push_back({9500.0f, -600.0f, 32.0f, 32.0f, 2530.0f});
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(0.22f, 0.45f, 0.86f));
		e.sun = hexColor(0xFFF8EC);
		e.sunPower = 1.12f;
		e.zenith = hexColor(0x1B4688);
		e.horizon = hexColor(0xBCD6EE);
		e.fog = hexColor(0xBDD2E8);
		e.haze = 34000.0f;
		e.cloudCover = 0.90f;
		e.cloudBase = 900.0f;
		e.cloudTop = 1400.0f;
		e.hour = 11.7f;
		w->windRoads.push_back({{{-5200.0f, -1800.0f, 3000.0f}, {-1000.0f, -2600.0f, 3300.0f}, {3400.0f, -2000.0f, 3400.0f}, {6800.0f, -900.0f, 3300.0f}}, 190.0f});
	}
	void arrive(int s) override {
		startPlayer(s == 0 ? Vec3(-5200.0f, 0.0f, 3000.0f) : Vec3(-1500.0f, 800.0f, 3000.0f), 0.0f);
		lanterns();
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Shoot down the MiG-25 couriers");
			couriers = flight(TypeId::MiG25, 3, {9800.0f, 900.0f, 3500.0f}, kPi, 420.0f, true);
			for (size_t i = 0; i < couriers.size(); ++i) { // long legs up and down the ridge, never a turn they can avoid
				Unit& u = *w->live(couriers[i]);
				const float lane = 620.0f * static_cast<float>(i);
				u.mode = AiMode::Path;
				u.pathLoop = true;
				u.path = {{-7800.0f, 700.0f + lane, 3300.0f}, {-9800.0f, -3400.0f - lane, 3600.0f}, {8200.0f, -4300.0f - lane, 3500.0f}, {11000.0f, 200.0f + lane, 3400.0f}};
			}
			flight(TypeId::MiG21, 3, {4200.0f, -700.0f, 2800.0f}, kPi, 240.0f);
			radio->say(S::Almanac, "Three contacts, very high, and I'd like to complain to somebody about the speed.", 1.0f);
			radio->say(S::Samar, "MiG-25s. You can't catch one, so don't try. Turn towards them and let them come to you.");
			radio->say(S::Tinder, "What are they carrying?");
			radio->say(S::Almanac, "Paper. The new prices. A shower is up eleven percent.");
		} else {
			goal("Defeat the escort");
			escort = flight(TypeId::MiG23, 4, {8200.0f, 1400.0f, 3000.0f}, kPi, 280.0f, true);
			const std::vector<int> more = flight(TypeId::MiG25, 1, {11500.0f, 0.0f, 3500.0f}, kPi, 300.0f, true);
			escort.insert(escort.end(), more.begin(), more.end());
			radio->say(S::Authority, "Tariff office to escort. The couriers are late. Find out why.");
			radio->say(S::Samar, "Here's the why. Four with swinging wings, and one more of the big ones high up behind.");
		}
	}
	void tick(float) override {
		if (stage == 0) {
			const int n = alive(couriers);
			setGoal(counted("Shoot down the MiG-25 couriers", 3 - n, 3));
			if (gauges.empty()) gauges.push_back({});
			const float left = saturate(1.0f - stageTime / kLimit);
			gauges[0] = {"TIME TO THE RIDGE", left, left < 0.25f};
			if (!warned && left < 0.3f && n > 0) { warned = true; radio->say(S::Almanac, "They're nearly done with their rounds, Wick. After this they go home, and the prices with them."); }
			if (n == 0) { finishGoal(); gauges.clear(); radio->say(S::Tinder, "It's snowing invoices!"); go(1, true); }
			else if (stageTime > kLimit && endTime < 0.0f && failTime < 0.0f) lose("The couriers crossed the ridge.");
		} else {
			setGoal(counted("Defeat the escort", 5 - alive(escort), 5));
			if (alive(escort) == 0 && endTime < 0.0f) {
				finishGoal();
				radio->say(S::Almanac, "Sky's empty. For the record, the price of rain is now unknown. I like it that way.");
				radio->say(S::Captain, "Come down when you're ready, Lantern. Mind the peaks.");
				win();
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill) return;
		if (stage == 0 && alive(couriers) == 2 && std::find(couriers.begin(), couriers.end(), e.a) != couriers.end()) radio->say(S::Samar, "One courier down. The others won't slow for him.");
	}
};

// ---- 12. Last Ferry ----------------------------------------------------------------------------
class LastFerry final : public Mission {
	std::vector<int> ferries, ships, raid;
	int lost = 0;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::Archipelago;
		d.seed = 113;
		d.flats = {{{-3800.0f, 3300.0f}, 700.0f, 1100.0f, 8.0f}, {{-8800.0f, -3800.0f}, 900.0f, 900.0f, 6.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.city({-3800.0f, 3300.0f}, 660.0f, 22.0f, 45, CityStyle::Village);
		s.pier({-3800.0f, 2700.0f}, {-3800.0f, 1700.0f}, 30.0f, 7.0f);
		s.model(ModelId::Lighthouse, {-2900.0f, 2900.0f, s.terrain.surface(-2900.0f, 2900.0f)}, 0.0f, 1.2f);
		s.airbase({-8800.0f, -3900.0f}, false, 1400.0f, {ModelId::Gripen}, 139);
		s.trees({-3800.0f, 3500.0f}, 1500.0f, 1500, 14);
		s.trees({-8800.0f, -3400.0f}, 1500.0f, 900, 15);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(-0.86f, -0.30f, 0.09f));
		e.sun = hexColor(0xFF9A5C);
		e.sunPower = 0.80f;
		e.zenith = hexColor(0x2E4A7E);
		e.horizon = hexColor(0xF09A72);
		e.fog = hexColor(0xC98A7C);
		e.water = hexColor(0x12384A);
		e.haze = 22000.0f;
		e.night = 0.55f;
		e.cloudCover = 0.50f;
		e.hour = 19.4f;
		e.air = 0.5f;
	}
	void arrive(int s) override {
		startPlayer(s == 2 ? Vec3(-1500.0f, -1800.0f, 800.0f) : Vec3(-4200.0f, -1600.0f, 800.0f), 0.25f);
		lanterns();
		for (int i = 0; i < 3; ++i) { // the same broad ship that carries oil elsewhere, with benches on deck
			Unit& u = w->spawn(TypeId::Tanker, {-900.0f + 1300.0f * static_cast<float>(s) - 330.0f * static_cast<float>(i), -260.0f + 260.0f * static_cast<float>(i % 2), 0.0f}, 0.0f, Team::Lantern);
			u.name = "Ferry";
			u.targetable = false;
			u.hp = u.maxHp = 800.0f;
			u.mode = AiMode::Path;
			u.path = {{u.pos.x + 9000.0f, u.pos.y, 0.0f}};
			ferries.push_back(u.id);
		}
	}
	void raiders(int count, const Vec3& from, float yaw) {
		raid = flight(TypeId::Su24, count, from, yaw, 320.0f, true);
		for (size_t i = 0; i < raid.size(); ++i) {
			Unit& u = *w->live(raid[i]);
			u.mode = AiMode::Bomb;
			u.focus = ferries[i % ferries.size()];
		}
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Shoot down the Su-24 raid");
			raiders(3, {8600.0f, -3600.0f, 700.0f}, 2.7f);
			flight(TypeId::MirageF1, 2, {7200.0f, -2600.0f, 1200.0f}, 2.8f, 260.0f);
			radio->say(S::Captain, "Three ferries, eleven hundred people, one piano. Please be careful with the piano.", 1.0f);
			radio->say(S::Almanac, "Low contacts from the east, wings swept. Su-24s. They'd like everyone to stay and be locked out properly.");
			radio->say(S::Samar, "Bombers come for the ships. Meet them early, Wick.");
		} else if (s == 1) {
			goal("Sink the Bailiff corvettes");
			for (const float y : {-1100.0f, 900.0f}) {
				Unit& u = w->spawn(TypeId::Corvette, {5600.0f, y, 0.0f}, kPi);
				u.objective = true;
				u.mode = AiMode::Path;
				u.path = {{1200.0f, y * 0.7f, 0.0f}};
				ships.push_back(u.id);
			}
			flight(TypeId::MirageF1, 3, {7600.0f, 600.0f, 1300.0f}, kPi, 280.0f);
			radio->say(S::Tinder, "Two Bailiffs across the channel. They're stringing a chain!");
			radio->say(S::Samar, "Then there'll be nobody to hold the ends of it.");
		} else {
			goal("Stop the last raid");
			raiders(4, {11500.0f, 3200.0f, 800.0f}, -2.8f);
			flight(TypeId::MirageF1, 3, {10200.0f, 2400.0f, 1500.0f}, -2.9f, 280.0f);
			radio->say(S::Almanac, "One more wave, bigger. After that it's too dark for them and just right for us.");
		}
	}
	void tick(float) override {
		const int left = alive(ferries);
		if (gauges.empty()) gauges.push_back({});
		float health = 0.0f;
		for (const int f : ferries)
			if (const Unit* u = w->live(f)) health += u->health() / 3.0f;
		gauges[0] = {"FERRIES  " + std::to_string(left) + "/3", health, health < 0.45f};
		markers.clear();
		for (const int f : ferries)
			if (const Unit* u = w->live(f)) markers.push_back({u->aim() + Vec3(0.0f, 0.0f, 30.0f), "FERRY"});
		for (const int r : raid) // whoever has lost his ship looks for the next
			if (Unit* u = w->live(r))
				if (!w->live(u->focus))
					for (const int f : ferries)
						if (w->live(f)) { u->focus = f; break; }
		if (stage == 0) {
			setGoal(counted("Shoot down the Su-24 raid", 3 - alive(raid), 3));
			if (alive(raid) == 0) { finishGoal(); radio->say(S::Captain, "The piano is unharmed. Somebody is playing it, badly."); go(1, true); }
		} else if (stage == 1) {
			setGoal(counted("Sink the Bailiff corvettes", 2 - alive(ships), 2));
			if (alive(ships) == 0) { finishGoal(); go(2, true); }
		} else {
			setGoal(counted("Stop the last raid", 4 - alive(raid), 4));
			if (alive(raid) == 0 && endTime < 0.0f) {
				finishGoal();
				lastOnesLeave(*w, {22000.0f, 6000.0f, 3000.0f});
				radio->say(S::Captain, left == 3 ? "All three through the channel. They're waving lamps. Wave yours back, Lantern." : "They're through the channel. Not all of them. Wave your lamps, Lantern. They need to see it.");
				radio->say(S::Almanac, "The bailiffs get here tomorrow. They'll find four hundred front doors, all unlocked.");
				win();
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill || std::find(ferries.begin(), ferries.end(), e.a) == ferries.end()) return;
		++lost;
		if (alive(ferries) == 0) { radio->clear(); radio->say(S::Captain, "That was the last of them. Lantern... come home."); lose("Every ferry was sunk."); }
		else radio->say(S::Captain, lost == 1 ? "We've lost a ferry! Boats are in the water. Keep them off the others!" : "Another one gone. One left, Wick. One.");
	}
};

// ---- 13. The Long Dike -------------------------------------------------------------------------
class LongDike final : public Mission {
	std::vector<int> column, raid, fighters;
	int village = -1;
	static constexpr float kDikeX = 2600.0f, kRoadY = 2300.0f;

	void scene() override {
		TerrainDesc d;
		d.biome = Biome::Coast;
		d.seed = 127;
		d.flats = {{{kDikeX - 2300.0f, kRoadY}, 1500.0f, 1100.0f, 10.0f}, {{kDikeX + 1900.0f, kRoadY}, 2100.0f, 900.0f, 10.0f}, {{kDikeX + 5200.0f, kRoadY}, 2100.0f, 1000.0f, 10.0f}, {{-6400.0f, 3900.0f}, 1450.0f, 900.0f, 22.0f}};
		Scenery& s = w->scenery;
		s.reset(d);
		s.city({kDikeX - 2300.0f, kRoadY}, 900.0f, 20.0f, 57, CityStyle::Village);
		s.pier({kDikeX, kRoadY - 1500.0f}, {kDikeX, kRoadY + 1500.0f}, 26.0f, 19.0f); // the dike itself, with a road along the top
		s.airbase({-6400.0f, 3700.0f}, false, 2400.0f, {ModelId::A10, ModelId::F4}, 149);
		s.trees({kDikeX - 2300.0f, kRoadY + 300.0f}, 2200.0f, 2200, 16);
		s.trees({kDikeX + 4200.0f, kRoadY + 1700.0f}, 2600.0f, 1800, 17);
	}
	void setting() override {
		Environment& e = w->env;
		e.sunDir = normalize(Vec3(-0.45f, 0.35f, 0.50f));
		e.sun = hexColor(0xE6E2D4);
		e.sunPower = 0.62f;
		e.zenith = hexColor(0x5C7086);
		e.horizon = hexColor(0xB4BFC2);
		e.fog = hexColor(0xA4B0B2);
		e.haze = 13000.0f;
		e.cloudCover = 0.88f;
		e.cloudBase = 1500.0f;
		e.cloudTop = 2600.0f;
		e.rain = 0.45f;
		e.hour = 15.2f;
		e.air = 0.4f;
	}
	void arrive(int s) override {
		startPlayer(s == 0 ? Vec3(-1800.0f, 1500.0f, 700.0f) : Vec3(-600.0f, 1200.0f, 900.0f), 0.10f);
		lanterns();
	}
	void enter(int s) override {
		if (s == 0) {
			goal("Stop the crawlers");
			for (int i = 0; i < 9; ++i) { // three groups on the road, one behind the other
				const float x = kDikeX + 3300.0f + 900.0f * static_cast<float>(i / 3) + 60.0f * static_cast<float>(i % 3), y = kRoadY + 55.0f * static_cast<float>(i % 3 - 1);
				Unit& u = w->place(TypeId::Crawler, x, y, kPi);
				u.objective = true;
				u.mode = AiMode::Path;
				u.path = {{kDikeX + 40.0f, y, 0.0f}};
				u.cruiseScale = 0.75f;
				column.push_back(u.id);
			}
			w->place(TypeId::Sam, kDikeX + 5900.0f, kRoadY + 380.0f, kPi);
			flight(TypeId::S70, 3, {kDikeX + 3000.0f, kRoadY - 700.0f, 700.0f}, kPi, 220.0f);
			radio->say(S::Almanac, "Low Country. Nine crawlers on the dike road, and it's raining on all of them for nothing. Lovely.", 1.0f);
			radio->say(S::Hada, "The bakery says it will stay open until you are finished.");
			radio->say(S::Samar, "They shoot back. Come across the road, not along it.");
		} else if (s == 1) {
			goal("Shoot down the Su-24 raid");
			Unit& v = w->place(TypeId::RelayTower, kDikeX - 40.0f, kRoadY, 0.0f, Team::Lantern); // the sluice tower the bombers are after
			v.name = "Sluice";
			v.targetable = false;
			v.hp = v.maxHp = 900.0f;
			village = v.id;
			raid = flight(TypeId::Su24, 3, {kDikeX + 9300.0f, kRoadY - 2600.0f, 900.0f}, 2.85f, 360.0f, true);
			for (const int r : raid) { w->live(r)->mode = AiMode::Bomb; w->live(r)->focus = village; }
			flight(TypeId::MiG21, 3, {kDikeX + 7600.0f, kRoadY - 1500.0f, 1300.0f}, 2.9f, 240.0f);
			radio->say(S::Authority, "Ground party has stopped responding. Open the sluice from the air.");
			radio->say(S::Almanac, "Su-24s, three, in the cloud base. If that tower goes, so does the bakery.");
		} else {
			goal("Defeat the fighters");
			fighters = flight(TypeId::MirageF1, 3, {kDikeX + 6800.0f, kRoadY + 900.0f, 1500.0f}, kPi, 260.0f, true);
			const std::vector<int> more = flight(TypeId::F4, 2, {kDikeX + 8300.0f, kRoadY - 300.0f, 1700.0f}, kPi, 320.0f, true);
			fighters.insert(fighters.end(), more.begin(), more.end());
			radio->say(S::Samar, "They sent fighters to look after bombers that aren't there. Say hello.");
		}
	}
	void tick(float) override {
		if (stage == 0) {
			float nearest = 1e9f;
			for (const int c : column)
				if (const Unit* u = w->live(c)) nearest = std::min(nearest, u->pos.x - kDikeX);
			if (gauges.empty()) gauges.push_back({});
			gauges[0] = {"ROAD TO THE DIKE", saturate(nearest / 3300.0f), nearest < 900.0f};
			setGoal(counted("Stop the crawlers", 9 - alive(column), 9));
			if (alive(column) == 0) { finishGoal(); gauges.clear(); go(1, true); }
			else if (nearest < 130.0f && failTime < 0.0f && endTime < 0.0f) { radio->clear(); radio->say(S::Hada, "They are on the dike. Everybody is running upstairs."); lose("The crawlers reached the dike."); }
		} else if (stage == 1) {
			const Unit* v = w->live(village);
			if (gauges.empty()) gauges.push_back({});
			gauges[0] = {"SLUICE TOWER", v ? v->health() : 0.0f, !v || v->health() < 0.4f};
			markers.clear();
			if (v) markers.push_back({v->aim() + Vec3(0.0f, 0.0f, 60.0f), "SLUICE"});
			setGoal(counted("Shoot down the Su-24 raid", 3 - alive(raid), 3));
			if (alive(raid) == 0) { finishGoal(); gauges.clear(); markers.clear(); go(2, true); }
			else if (!v && failTime < 0.0f && endTime < 0.0f) { radio->clear(); radio->say(S::Hada, "The sluice is open. The road is a river now."); lose("The sluice tower was destroyed."); }
		} else {
			setGoal(counted("Defeat the fighters", 5 - alive(fighters), 5));
			if (alive(fighters) == 0 && endTime < 0.0f) {
				finishGoal();
				lastOnesLeave(*w, {24000.0f, 0.0f, 3000.0f});
				radio->say(S::Hada, "Four hundred people say thank you. The bakery says come back at six, the good ones are gone by seven.");
				radio->say(S::Tinder, "I am never late for anything ever again.");
				win();
			}
		}
	}
	void on(const SimEvent& e) override {
		if (e.type != Ev::Kill) return;
		if (stage == 0 && alive(column) == 6) radio->chatter(S::Tinder, "First group's off the road!");
		if (stage == 0 && alive(column) == 3) radio->chatter(S::Samar, "One group left. Keep crossing the road.");
	}
};

} // namespace

std::unique_ptr<Mission> Mission::create(MissionId which) {
	switch (which) {
	case MissionId::CastOff: return std::unique_ptr<Mission>(new CastOff());
	case MissionId::ExactChange: return std::unique_ptr<Mission>(new ExactChange());
	case MissionId::MirrorRoad: return std::unique_ptr<Mission>(new MirrorRoad());
	case MissionId::LowCeiling: return std::unique_ptr<Mission>(new LowCeiling());
	case MissionId::CollectorNine: return std::unique_ptr<Mission>(new CollectorNine());
	case MissionId::NightAudit: return std::unique_ptr<Mission>(new NightAudit());
	case MissionId::HardCurrency: return std::unique_ptr<Mission>(new HardCurrency());
	case MissionId::Shamal: return std::unique_ptr<Mission>(new ShamalNight());
	case MissionId::OldIron: return std::unique_ptr<Mission>(new OldIron());
	case MissionId::SpeedLimit: return std::unique_ptr<Mission>(new SpeedLimit());
	case MissionId::LastFerry: return std::unique_ptr<Mission>(new LastFerry());
	case MissionId::LongDike: return std::unique_ptr<Mission>(new LongDike());
	case MissionId::TheEye:
	case MissionId::Count: break;
	}
	return std::unique_ptr<Mission>(new TheEye());
}

} // namespace sg
