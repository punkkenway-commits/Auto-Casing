#include "SgAutopilot.h"

namespace sg {

PilotInput Autopilot::fly(const World& w, float dt) {
	PilotInput in;
	if (!w.hasPlayer() || !w.player().alive) return in;
	const Unit& p = w.player();
	const Vec3 f = p.forward();
	dartWait -= dt;
	specialWait -= dt;
	breakTime -= dt;
	flip = !flip; // weapon buttons act on press, so release them every other frame

	const Unit* t = w.live(w.kit.target);
	Vec3 want = f;
	float wantDist = 5000.0f;
	bool strafing = false;
	if (t && !holdFire && !hasGoal) {
		const Vec3 to = t->aim() - p.pos;
		const float dist = length(to);
		wantDist = dist;
		const bool surface = !t->flying() && t->def().cls != UnitClass::Fortress && t->parent < 0;
		strafing = surface;
		if (t->id != lastTarget) { lastTarget = t->id; stuckTime = 0.0f; }
		stuckTime += dt;
		want = normalize(t->aim() + t->vel * clampf(dist / 900.0f, 0.0f, 2.0f) - p.pos);
		if (surface && dist > 2600.0f) want = normalize(t->aim() + Vec3(0.0f, 0.0f, 420.0f) - p.pos);
		const float keepOut = t->flying() ? 170.0f : (t->parent >= 0 ? 420.0f : 620.0f) + t->def().halfLen;
		if (dist < keepOut && breakTime <= 0.0f) {
			breakTime = t->flying() ? 1.2f : 5.0f;
			breakDir = normalize(Vec3(f.x, f.y, 0.0f) + Vec3(-f.y, f.x, 0.0f) * (flip ? 0.6f : -0.6f) + Vec3(0.0f, 0.0f, 0.32f));
		}
		// Circling the same target without result: open the distance and start again.
		if (t->flying() && stuckTime > 14.0f && breakTime <= 0.0f) { stuckTime = 0.0f; breakTime = 3.5f; breakDir = normalize(Vec3(f.x, f.y, 0.15f)); }
		if (breakTime > 0.0f) want = breakDir;

		const float off = angleBetween(f, to);
		int inFlight = 0;
		for (const Missile& m : w.missiles)
			if (m.owner == p.id && m.target == t->id && m.tracking) ++inFlight;
		const float need = t->hp - 60.0f * static_cast<float>(inFlight);
		if (w.kit.dart.locked() && w.kit.dart.target == t->id && need > 0.0f && dartWait <= 0.0f && dist < 2400.0f && flip) { in.dart = true; dartWait = 0.45f; }
		if (dist < 1250.0f && off < 0.08f) in.gun = true;
		if (specialWait <= 0.0f && flip) {
			bool ready = false;
			switch (w.spec().special) {
			case Special::Volley:
			case Special::Lance:
				for (const LockSlot& s : w.kit.volley) ready = ready || s.locked();
				break;
			case Special::Hammer: ready = surface && length((w.kit.bombImpact - t->pos).xy()) < 85.0f; break;
			}
			if (ready) { in.special = true; specialWait = 1.2f; }
		}
	}
	if (hasGoal) {
		want = normalize(goal - p.pos);
		wantDist = distance(goal, p.pos);
	}
	// Stay inside the arena and under any ceiling.
	const float r = length(p.pos.xy());
	if (r > w.areaRadius * 0.86f) want = normalize(Vec3(-p.pos.x, -p.pos.y, 0.0f) + Vec3(0.0f, 0.0f, 900.0f - p.pos.z));
	if (p.pos.z > maxAltitude && want.z > -0.1f) want = normalize(Vec3(want.x, want.y, -0.15f));

	const float yaw = std::atan2(f.y, f.x), climb = std::asin(clampf(f.z, -1.0f, 1.0f));
	const float yawErr = wrapPi(std::atan2(want.y, want.x) - yaw);
	float climbErr = std::asin(clampf(want.z, -1.0f, 1.0f)) - climb;
	if (w.kit.incomingDist < 1500.0f && w.kit.incoming > 0) { // turn hard across the missile
		in.roll = yawErr >= 0.0f ? 1.0f : -1.0f;
		climbErr += 0.35f;
		if (w.kit.incomingDist < 620.0f && w.kit.flares > 0 && flip) in.flare = true;
	} else in.roll = clampf(yawErr * 2.2f, -1.0f, 1.0f);

	// Stay above the ground ahead: how steeply must the aircraft climb to clear it, here and to either side?
	const float margin = lowLevel ? 60.0f : (strafing ? 70.0f : 110.0f), horizon = lowLevel ? 1.7f : 6.5f, speed = std::max(length(p.vel), 1.0f);
	const float sink = climb < 0.0f ? speed * ((1.0f - std::cos(climb)) / 0.62f - std::sin(climb) * 0.4f) : 0.0f; // height lost while levelling out
	auto climbNeeded = [&](float heading) {
		float steepest = -1.5f;
		for (float s = 0.4f; s < horizon; s += s < 2.0f ? 0.4f : 0.8f) {
			const float d = speed * s;
			const float ground = w.scenery.obstacle(p.pos.x + std::cos(heading) * d, p.pos.y + std::sin(heading) * d);
			steepest = std::max(steepest, std::atan2(ground + margin - (p.pos.z - sink), std::max(d, 60.0f)));
		}
		return steepest;
	};
	const float ahead = climbNeeded(yaw);
	if (climb < ahead + 0.04f) {
		climbErr = std::max(climbErr, ahead + 0.12f - climb);
		if (ahead > 0.55f) { // a wall: go round on the lower side
			in.roll = climbNeeded(yaw - 0.7f) < climbNeeded(yaw + 0.7f) ? -1.0f : 1.0f;
		}
	}
	in.pitch = clampf(climbErr * 2.4f, -1.0f, 1.0f);
	if (w.kit.pullUp) { in.pitch = 1.0f; in.roll *= 0.4f; }

	const float turning = std::fabs(yawErr);
	if (wantDist > 2600.0f && turning < 0.8f) in.accelerate = 1.0f;
	else if (turning > 1.0f || (t && t->flying() && wantDist < 500.0f)) in.brake = 0.8f;
	if (ahead > 0.35f && p.speed > w.spec().cruise) { in.accelerate = 0.0f; in.brake = 0.7f; }
	if (lowLevel) {
		const float wantSpeed = turning > 0.35f ? 150.0f : 205.0f;
		in.accelerate = p.speed < wantSpeed - 15.0f ? 0.4f : 0.0f;
		in.brake = p.speed > wantSpeed + 15.0f ? 1.0f : 0.0f;
	}
	if (p.stalled) { in.accelerate = 1.0f; in.brake = 0.0f; }
	return in;
}

PilotInput Autopilot::base(const World& w, const Vec3& point, float pace) const {
	PilotInput in;
	if (!w.hasPlayer() || !w.player().alive) return in;
	const Unit& p = w.player();
	const Vec3 f = p.forward(), to = point - p.pos;
	const float off = wrapPi(std::atan2(to.y, to.x) - std::atan2(f.y, f.x));
	if (w.kit.grounded) {
		if (pace < 1.0f) { in.brake = 1.0f; return in; }
		if (pace > 100.0f) { in.accelerate = 1.0f; in.roll = p.speed < 12.0f ? clampf(off * 2.0f, -1.0f, 1.0f) : 0.0f; in.pitch = p.speed > w.liftSpeed() ? 0.6f : 0.0f; return in; }
		const float slow = std::fabs(off) > 0.3f ? std::min(pace, 5.0f) : pace;
		in.accelerate = p.speed < slow ? 0.8f : 0.0f;
		in.brake = p.speed > slow + 1.5f ? 0.5f : 0.0f;
		in.roll = clampf(off * 2.5f, -1.0f, 1.0f);
		return in;
	}
	if (w.kit.climbOut > 0.0f || w.approaching(p)) return in; // the aircraft does this by itself
	in.roll = clampf(off * 2.0f, -1.0f, 1.0f);
	const float want = std::atan2(to.z, std::max(length(to.xy()), 200.0f)), climb = std::asin(clampf(f.z, -1.0f, 1.0f));
	in.pitch = clampf((clampf(want, -0.4f, 0.5f) - climb) * 2.0f, -1.0f, 1.0f);
	for (float t = 0.5f; t < 5.0f; t += 0.5f) { // over whatever stands in the way
		const Vec2 at = p.pos.xy() + f.xy() * (p.speed * t);
		if (std::atan2(w.scenery.obstacle(at.x, at.y) + 90.0f - p.pos.z, p.speed * t) > climb - 0.05f) in.pitch = 1.0f;
	}
	if (w.kit.pullUp) in.pitch = 1.0f;
	in.accelerate = pace > 100.0f && length(to) > 2500.0f ? 1.0f : 0.0f;
	return in;
}

} // namespace sg
