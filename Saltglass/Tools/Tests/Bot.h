// Plays a whole sortie with the autopilot, using only the controls a person has.
#pragma once

#include <cmath>
#include <cstdio>
#include <string>

#include "../../Source/Saltglass/Core/SgAutopilot.h"
#include "../../Source/Saltglass/Core/SgMission.h"

namespace bot {

struct Plan {
	bool spareRoake = true;       // Collector Nine: hold fire at the decision
	bool breakGovernors = false;  // The Eye: attack the governors
	bool immortal = false;
	int maxRetries = 6;
	float timeLimit = 900.0f;     // simulated seconds per attempt
	bool verbose = false, trace = false;
};

struct Report {
	bool won = false;
	int retries = 0, kills = 0, force = 0, stages = 0;
	float time = 0.0f, damage = 0.0f, linerHealth = 1.0f;
	sg::Ending ending = sg::Ending::None;
	size_t maxUnits = 0, maxMissiles = 0, maxBullets = 0;
	bool finite = true;
	std::string lastLoss;
	std::vector<int> checkpoints{0};
	float hurtBy[static_cast<size_t>(sg::TypeId::Count) + 1] = {}; // damage to the player by attacker type; last = unknown
};

// The point `ahead` metres further along the river than `p` (the river's x only ever increases).
inline sg::Vec3 alongRiver(const std::vector<sg::Vec3>& bends, const sg::Vec3& p, float ahead) {
	const float x = p.x + ahead;
	size_t i = 0;
	while (i + 2 < bends.size() && bends[i + 1].x < x) ++i;
	const float t = sg::saturate((x - bends[i].x) / (bends[i + 1].x - bends[i].x));
	return sg::Vec3(sg::lerpf(bends[i].x, bends[i + 1].x, t), sg::lerpf(bends[i].y, bends[i + 1].y, t), 250.0f);
}

inline int chooseTarget(const sg::World& w, const Plan& plan) {
	using namespace sg;
	const Unit& p = w.player();
	int best = -1;
	float bestScore = 1e18f;
	for (const Unit& u : w.units) {
		if (!u.alive || !u.targetable || u.team != Team::Authority) continue;
		float score = distance(u.pos, p.pos) * (1.0f + 0.35f * angleBetween(p.forward(), u.pos - p.pos));
		if (u.objective) score *= 0.35f;
		if (u.mode == AiMode::Bomb) score *= 0.4f;
		if (u.type == TypeId::Governor) {
			if (!plan.breakGovernors) continue;
			score *= 0.05f;
		}
		if (u.type == TypeId::Flak || u.type == TypeId::Sam || u.type == TypeId::LedgerTurret) score *= 2.5f;
		if (u.id == w.kit.target) score *= 0.7f; // do not flicker between equals
		if (score < bestScore) { bestScore = score; best = u.id; }
	}
	return best;
}

inline Report play(sg::MissionId id, sg::Campaign& camp, int frame, const Plan& plan) {
	using namespace sg;
	Report rep;
	World w;
	Radio radio;
	std::unique_ptr<Mission> m = Mission::create(id);
	m->begin(id, w, radio, camp, frame, 0, true);
	const float dt = 1.0f / 60.0f;
	Autopilot pilot;
	float think = 0.0f, spent = 0.0f;
	int lastStage = 0;
	for (;;) {
		w.playerImmortal = plan.immortal;
		const Unit& p = w.player();
		think -= dt;
		if (think <= 0.0f || !w.live(w.kit.target)) {
			think = 0.6f;
			const int t = chooseTarget(w, plan);
			if (t >= 0 && t != w.kit.target) w.selectTarget(t);
		}
		pilot.holdFire = m->flagChoice && id == MissionId::CollectorNine && plan.spareRoake;
		pilot.hasGoal = false;
		pilot.maxAltitude = 9000.0f;
		if (m->ceiling > 0.0f) { // canyon run: follow the river and only turn to a relay that is close
			pilot.maxAltitude = m->ceiling - 60.0f;
			const Unit* t = w.live(w.kit.target);
			const bool closeIn = t && t->type == TypeId::RelayTower && distance(t->pos, p.pos) < 2300.0f && dot(t->pos - p.pos, p.forward()) > 0.0f;
			pilot.lowLevel = true;
			for (const Unit& u : w.units) // a drone on the tail: outrun it
				if (u.alive && u.team == Team::Authority && u.flying() && distance(u.pos, p.pos) < 1100.0f && dot(u.pos - p.pos, p.forward()) < 0.0f) pilot.lowLevel = false;
			if (!closeIn) { // aim at a point a little further along the river, towards the nearest relay left
				float relayX = 1e9f;
				for (const Unit& u : w.units)
					if (u.alive && u.type == TypeId::RelayTower && std::fabs(u.pos.x - p.pos.x) < std::fabs(relayX - p.pos.x)) relayX = u.pos.x;
				pilot.hasGoal = true;
				pilot.goal = alongRiver(w.scenery.terrain.desc().canyon, p.pos, relayX > p.pos.x ? 520.0f : -520.0f);
			}
		} else pilot.lowLevel = false;
		const PilotInput in = pilot.fly(w, dt);
		w.step(dt, in);
		m->update(dt);
		spent += dt;
		for (const SimEvent& e : w.events)
			if (e.type == Ev::PlayerHurt) rep.hurtBy[e.b >= 0 ? static_cast<size_t>(w.units[static_cast<size_t>(e.b)].type) : static_cast<size_t>(TypeId::Count)] += e.value;
		rep.maxUnits = std::max(rep.maxUnits, w.units.size());
		rep.maxMissiles = std::max(rep.maxMissiles, w.missiles.size());
		rep.maxBullets = std::max(rep.maxBullets, w.bullets.size());
		for (const Unit& u : w.units)
			if (!std::isfinite(u.pos.x + u.pos.y + u.pos.z + u.vel.x + u.vel.y + u.vel.z + u.rot.x + u.rot.w)) rep.finite = false;
		if (plan.trace && static_cast<int>(spent) != static_cast<int>(spent - dt)) {
			const Unit* t = w.live(w.kit.target);
			std::printf("      %5.0f pos %6.0f %6.0f %5.0f agl %5.0f spd %3.0f hp %3.0f exp %.2f tgt %s %5.0f goal %d in %.1f %.1f thr %.1f\n", static_cast<double>(m->missionTime), static_cast<double>(p.pos.x), static_cast<double>(p.pos.y), static_cast<double>(p.pos.z), static_cast<double>(p.pos.z - w.groundAt(p.pos)), static_cast<double>(p.speed), static_cast<double>(p.hp), static_cast<double>(m->exposure), t ? t->name.c_str() : "-", static_cast<double>(t ? distance(t->pos, p.pos) : 0.0f), pilot.hasGoal, static_cast<double>(in.roll), static_cast<double>(in.pitch), static_cast<double>(in.accelerate - in.brake));
		}
		if (m->stage != lastStage) {
			if (plan.verbose) std::printf("    %-12s stage %d at %5.1f s  hull %3.0f%%  darts %d special %d\n", missionInfo(id).title, m->stage, static_cast<double>(m->missionTime), static_cast<double>(p.health() * 100.0f), w.kit.darts, w.kit.special);
			lastStage = m->stage;
			++rep.stages;
			if (m->checkpoint == m->stage && m->stage > rep.checkpoints.back()) rep.checkpoints.push_back(m->stage);
		}
		if (m->result == Mission::Result::Won) { rep.won = true; break; }
		if (m->result == Mission::Result::Lost || spent > plan.timeLimit || !rep.finite) {
			rep.lastLoss = m->result == Mission::Result::Lost ? m->lostReason : "Out of time";
			if (plan.verbose) std::printf("    %-12s lost in stage %d at %5.1f s: %s\n", missionInfo(id).title, m->stage, static_cast<double>(m->missionTime), rep.lastLoss.c_str());
			if (rep.retries >= plan.maxRetries || !rep.finite) break;
			++rep.retries;
			m = m->retry();
			pilot = Autopilot();
			lastStage = m->stage;
			spent = 0.0f;
		}
	}
	rep.time = m->missionTime;
	rep.kills = w.kit.kills;
	rep.damage = w.kit.damageTaken;
	rep.ending = m->ending;
	rep.force = rateSortie(*m, w);
	for (const Unit& u : w.units)
		if (u.type == TypeId::Perennial) rep.linerHealth = u.alive ? u.health() : 0.0f;
	return rep;
}

} // namespace bot
