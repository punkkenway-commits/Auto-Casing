// Life on the ground: an aircraft on its wheels, the way from the taxiway into the air, and the way back.
#include "SgMission.h"

namespace sg {

// ---- The base ----------------------------------------------------------------------------------

float AirField::deck(float x, float y) const {
	if (std::fabs(x) < half && std::fabs(y) < 31.0f) return std::fabs(y) < 24.0f ? 0.60f : 0.45f;
	if (std::fabs(x) < half + 50.0f && std::fabs(y) < 24.0f) return 0.45f; // the hard ground beyond the ends
	if (std::fabs(x) < half - 6.0f && std::fabs(y - kTaxi) < 10.0f) return 0.45f;
	if (std::fabs(x) < reach && y >= kTaxi + 10.0f && y < back) return 0.65f;
	if (y > 0.0f && y < kTaxi)
		for (int k = 0; k < links; ++k)
			if (std::fabs(x - link(k)) < 12.0f) return 0.50f;
	return -1.0f;
}

const AirField* Scenery::fieldAt(float x, float y) const {
	for (const AirField& f : fields) {
		const Vec3 l = f.local({x, y, 0.0f});
		if (std::fabs(l.x) < f.half + 72.0f && l.y > -122.0f && l.y < f.back + 90.0f) return &f;
	}
	return nullptr;
}

float World::wheelsAt(const Vec3& p, bool* paved) const {
	const float g = scenery.terrain.surface(p.x, p.y);
	if (paved) *paved = false;
	const AirField* f = scenery.fieldAt(p.x, p.y);
	if (!f) return g;
	const Vec3 l = f->local(p);
	const float d = f->deck(l.x, l.y);
	if (d < 0.0f) return g;
	if (paved) *paved = true;
	return std::max(g, f->level + d);
}

float World::stance() const { return -modelInfo(spec().model).ground; }
float World::liftSpeed() const { return spec().minSpeed * 0.95f; }

Vec2 World::onStrip(const Vec3& p) const { // how far still to the place of touch-down, and how far right of the middle line
	const Vec2 dir = dirFromAngle(strip.yaw), to = strip.aim.xy() - p.xy();
	return {dot(to, dir), -(to.x * -dir.y + to.y * dir.x)};
}

bool World::approaching(const Unit& u) const {
	if (!strip.on) return false;
	const Vec2 at = onStrip(u.pos);
	const Vec3 f = u.forward();
	return at.x > -strip.run && at.x < 7000.0f && std::fabs(at.y) < 200.0f + 0.35f * std::max(at.x, 0.0f) && dot(normalize(f.xy()), dirFromAngle(strip.yaw)) > 0.5f && u.pos.z - strip.aim.z < 250.0f + 0.2f * std::max(at.x, 0.0f);
}

// ---- Down wherever there is room --------------------------------------------------------------

constexpr float kTooSteep = 0.19f; // rise per metre

Vec2 World::slopeAt(const Vec3& p, float yaw) const {
	const float c = std::cos(yaw), s = std::sin(yaw), d = 5.0f;
	return {(wheelsAt({p.x + c * d, p.y + s * d, p.z}) - wheelsAt({p.x - c * d, p.y - s * d, p.z})) / (2.0f * d), (wheelsAt({p.x - s * d, p.y + c * d, p.z}) - wheelsAt({p.x + s * d, p.y - c * d, p.z})) / (2.0f * d)};
}

int World::footingAt(const Vec3& p, float yaw) const {
	if (wetAt(p)) return 3;
	if (groundAt(p) > wheelsAt(p) + 1.0f) return 4;
	return length(slopeAt(p, yaw)) > kTooSteep ? 2 : 1;
}

bool World::settling(const Unit& u) const {
	return kit.gearWant > 0.5f && !kit.grounded && kit.climbOut <= 0.0f && !approaching(u) && u.speed < spec().cruise * 1.3f && u.pos.z - groundAt(u.pos) < 500.0f;
}

// Help on the last metres: level wings, and a soft touch on whatever slope there is.
void World::settle(const Unit& u, const PilotInput& in, float climb, float& climbWant, float& bankWant) const {
	const float above = u.pos.z - wheelsAt(u.pos) - stance();
	if (above > 220.0f || kit.gear < 0.5f) return;
	const Vec2 way = u.vel.xy();
	const Vec3 soon(u.pos.x + way.x * 1.2f, u.pos.y + way.y * 1.2f, 0.0f);
	const float v = std::max(u.speed, 1.0f), rise = clampf((wheelsAt(soon) - wheelsAt(u.pos)) / (1.2f * v), -0.10f, 0.22f);
	const float least = rise - (1.6f + 0.26f * std::max(above, 0.0f)) / v;
	if (in.pitch < 0.04f && in.pitch > -0.04f && (above < 45.0f || in.brake > 0.1f)) climbWant = clampf((rise - (1.2f + 0.10f * std::max(above, 0.0f)) / v - climb) * 2.0f, -0.35f, 0.35f); // hands off: it sinks by itself
	if (above < 90.0f && climb < least) climbWant = std::max(climbWant, clampf((least - climb) * 4.5f, 0.0f, 0.9f));
	if (above > 90.0f) return;
	const float lean = 0.10f + std::max(above, 0.0f) * 0.013f;
	bankWant = clampf(bankWant, -lean, lean);
}

// ---- Rolling -----------------------------------------------------------------------------------

bool World::touchDown(Unit& u) {
	const float yaw = std::atan2(u.forward().y, u.forward().x);
	const Vec2 slope = slopeAt(u.pos, yaw);
	const float sink = slope.x * length(u.vel.xy()) - u.vel.z, bank = std::fabs(std::asin(clampf(u.rot.right().z, -1.0f, 1.0f)));
	if (sink < -0.5f && kit.climbOut > 0.0f) return true; // just off the ground and climbing
	if (!playerImmortal && (footingAt(u.pos, yaw) != 1 || sink > 12.0f || bank > 0.45f || u.rot.up().z < 0.0f || u.forward().z < -0.22f)) return false;
	kit.grounded = true;
	kit.rolledOut = kit.climbOut <= 0.0f;
	kit.climbOut = 0.0f;
	kit.tilt = slope;
	kit.footing = 0;
	kit.touchSink = std::max(sink, 0.0f);
	kit.noseUp = clampf(std::asin(clampf(u.forward().z, -1.0f, 1.0f)), 0.0f, 0.2f);
	u.stalled = u.highG = false;
	emit(Ev::Touchdown, u.pos - Vec3(0.0f, 0.0f, stance()), u.id, -1, kit.touchSink);
	return true;
}

void World::rollPlayer(Unit& u, const PilotInput& in, float dt) {
	const AirframeSpec& a = spec();
	const ModelInfo& info = modelInfo(a.model);
	const float lift = liftSpeed();
	Vec3 f = normalize(Vec3(u.forward().x, u.forward().y, 0.0f), Vec3(1.0f, 0.0f, 0.0f));
	float yaw = std::atan2(f.y, f.x);
	bool paved = false;
	wheelsAt(u.pos, &paved);

	// On the runway and pointing along it the throttle opens all the way; elsewhere it is held to a rolling pace.
	const AirField* field = scenery.fieldAt(u.pos.x, u.pos.y);
	bool cleared = !field; // out in the open nobody has to give leave
	float middle = 0.0f, along = 0.0f, left = 0.0f; // left: runway still ahead
	if (field) {
		const Vec3 l = field->local(u.pos), d = field->turned(f, true);
		along = d.x > 0.0f ? 0.0f : kPi;
		middle = d.x > 0.0f ? l.y : -l.y;
		cleared = std::fabs(l.y) < 30.0f && std::fabs(d.x) > 0.90f;
		left = cleared ? field->half - (d.x > 0.0f ? l.x : -l.x) : 0.0f;
		if (field->north) along += kPi * 0.5f;
	}
	const float steer = clampf(in.roll + in.yaw, -1.0f, 1.0f);
	float top = cleared ? a.cruise : 21.0f * (1.0f - 0.55f * std::fabs(steer));
	if (!paved && field) top = std::min(top, 9.0f);
	const float push = lift * lift / (2.0f * 420.0f), hold = lift * lift / (2.0f * 380.0f); // off the ground, or at a halt, within some four hundred metres
	const float want = top * in.accelerate;
	float rate = 0.0f;
	const float stop = left > 0.0f ? u.speed * u.speed / (2.0f * std::max(left - 90.0f, 1.0f)) : 0.0f; // what it takes to stay on the runway
	if (in.brake > 0.05f) rate = -std::max(hold, kit.rolledOut ? std::min(stop, hold * 1.3f) : 0.0f) * in.brake;
	else if (kit.rolledOut && in.accelerate < 0.05f) rate = -clampf(stop, hold * 0.55f, hold * 1.3f); // after a landing the brakes come on by themselves, harder when the runway is short
	else if (u.speed < want) rate = std::min(cleared ? push * in.accelerate : 5.0f, (want - u.speed) / std::max(dt, 1e-4f));
	else rate = -(u.speed > top + 1.0f ? (paved ? 7.0f : 11.0f) : 1.6f);
	const float before = u.speed;
	if (u.speed > 0.5f || in.accelerate > 0.05f) rate -= kGravity * kit.tilt.x; // uphill, downhill
	u.speed = std::max(0.0f, u.speed + rate * dt);
	if (kit.rolledOut && u.speed < 1.0f) kit.rolledOut = false;

	float turn = steer * std::min({u.speed / 9.0f, 0.75f, 8.0f / std::max(u.speed, 1.0f)});
	if (field && cleared && u.speed > 12.0f && std::fabs(steer) < 0.08f && kit.assisted) turn = clampf(wrapPi(along - clampf(middle * 0.02f, -0.3f, 0.3f) - yaw) * 1.4f, -0.2f, 0.2f); // keeps to the middle
	u.yawRate = damp(u.yawRate, turn, 6.0f, dt);

	// Something solid in front of the nose?
	const Vec3 nose = u.pos + f * (info.radius * 0.9f);
	const float wheels = u.pos.z - stance();
	const bool wall = groundAt(nose) > std::max(wheelsAt(nose) + 2.0f, wheels + 3.0f), bank = wheelsAt(nose) - wheels > info.radius * 0.9f * 0.42f;
	const bool shore = !field && u.speed < 24.0f && wetAt(nose); // slow enough to stop at the edge of the water
	if (wall || bank || shore) {
		if (!shore && u.speed > 24.0f && !playerImmortal) {
			crashed = true;
			destroy(u, -1, false);
			return;
		}
		u.speed = 0.0f;
		u.yawRate = damp(u.yawRate, steer * 0.5f, 6.0f, dt); // the crew pushes it round
	}
	yaw += u.yawRate * dt;

	const bool pull = in.pitch > 0.12f;
	kit.noseUp = approach(kit.noseUp, u.speed > lift * 0.82f && pull ? 0.17f : 0.0f, (pull ? 0.16f : 0.10f) * dt);
	const float dip = clampf((u.speed - before) / std::max(dt, 1e-4f) * 0.0012f, -0.018f, 0.010f); // the nose leg gives way under the brakes
	u.pitchRate = 0.0f;
	u.rollRate = 0.0f;
	u.load = 1.0f;
	u.stalled = u.highG = false;
	kit.pullUp = false;
	u.throttle = damp(u.throttle, u.speed > 1.0f || in.accelerate > 0.0f ? (cleared ? in.accelerate : in.accelerate * 0.05f - 0.4f) - in.brake : -0.8f, 4.0f, dt);

	f = Vec3(std::cos(yaw), std::sin(yaw), 0.0f);
	u.vel = f * u.speed;
	u.pos += u.vel * dt;
	const float ground = wheelsAt(u.pos);
	if (wetAt(u.pos) && !playerImmortal) {
		emit(Ev::Splash, u.pos, u.id, -1, 4.0f);
		crashed = true;
		destroy(u, -1, false);
		return;
	}
	const float drop = u.pos.z + kit.tilt.x * u.speed * dt - ground - stance();
	const bool edge = !field && drop > 0.6f && u.speed > lift * 0.75f; // the ground falls away
	if (field) u.pos.z = damp(u.pos.z, ground + stance(), 14.0f, dt);
	if (!field || std::fabs(u.pos.z - ground - stance()) > 2.0f) u.pos.z = edge ? u.pos.z : ground + stance();
	const Vec2 slope = slopeAt(u.pos, yaw);
	kit.tilt = kit.tilt + (slope - kit.tilt) * (1.0f - std::exp(-9.0f * dt));
	const float pitch = std::atan(kit.tilt.x), roll = std::atan(-kit.tilt.y);
	kit.bump = !paved && u.speed > 2.0f;
	u.rot = normalize(yawRotation(yaw) * bodyRotation(pitch + kit.noseUp + dip, 0.0f, 0.0f) * bodyRotation(0.0f, roll, 0.0f));
	const float willing = kit.assisted ? 1.12f : 1.35f; // it flies by itself in the end
	if ((u.speed > lift && kit.noseUp > 0.09f) || (u.speed > lift * willing && in.brake < 0.05f && !kit.rolledOut) || edge) {
		kit.grounded = false;
		kit.rolledOut = false;
		kit.climbOut = 9.0f;
		u.rot = normalize(yawRotation(yaw) * bodyRotation(std::max(pitch, 0.0f) + std::max(kit.noseUp, 0.10f), 0.0f, 0.0f));
		u.vel = u.rot.forward() * u.speed;
		u.pos.z += 0.3f;
	}
}

void World::moveWheels(const Unit& u, float dt) {
	if (kit.grounded) kit.gearWant = 1.0f;
	else if (kit.climbOut > 0.0f && u.pos.z - groundAt(u.pos) > 55.0f) kit.gearWant = 0.0f; // safely away
	else if (kit.gearWant > 0.5f && u.speed > spec().cruise * 1.25f) kit.gearWant = 0.0f; // the air would tear them off
	kit.gear = approach(kit.gear, kit.gearWant, dt / 2.4f);
	kit.footing = 0;
	if (settling(u)) { // what lies where the wheels would come down
		const float yaw = std::atan2(u.vel.y, u.vel.x);
		for (float t = 1.0f; t < 4.1f; t += 1.0f) kit.footing = std::max(kit.footing, footingAt(u.pos + Vec3(u.vel.x, u.vel.y, 0.0f) * t, yaw));
	}
}

// ---- The way out and the way home --------------------------------------------------------------

namespace {
// Is there room under a path that rises from `from` along `dir`?
bool freePath(const Scenery& s, const Vec3& from, const Vec2& dir, float slope, float start, float end) {
	for (float d = start; d < end; d += 80.0f)
		if (from.z + d * slope - s.obstacle(from.x + dir.x * d, from.y + dir.y * d) < std::min(30.0f, d * slope * 0.5f)) return false;
	return true;
}
} // namespace

// The end of the runway to take off towards.
float Mission::outwards(const Vec3& to) const {
	const AirField& f = w->scenery.fields.front();
	auto freeWay = [&](float e) { return freePath(w->scenery, f.world({e * f.half, 0.0f, 0.0f}), f.turned({e, 0.0f, 0.0f}).xy(), 0.12f, 150.0f, 5000.0f); };
	const float e = f.local(to).x > 0.0f ? 1.0f : -1.0f; // rather towards the mission
	return !freeWay(e) && freeWay(-e) ? -e : e;
}

bool Mission::leaveFrom() {
	if (w->scenery.fields.empty()) return false;
	const AirField& f = w->scenery.fields.front();
	const Vec3 to = w->player().pos, base = f.world({});
	const float e = outwards(to);

	// From beside the runway to its end, round the corner and on to the middle line.
	const float corner = -e * (f.half - 18.0f), start = corner + e * (f.large ? 330.0f : 190.0f);
	const float taxi = AirField::kTaxi;
	way = {f.world({corner, taxi, 0.45f}), f.world({corner, 58.0f, 0.5f}), f.world({corner + e * 8.0f, 2.0f, 0.6f}), f.world({corner + e * 90.0f, 0.0f, 0.6f})};
	wayAt = 0;
	run = f.turned({e, 0.0f, 0.0f});
	farEnd = f.world({e * f.half, 0.0f, 0.6f});

	const Vec3 back = f.turned({-e, 0.0f, 0.0f});
	Unit& p = w->player();
	p.pos = f.world({start, taxi, 0.45f + w->stance()});
	p.rot = yawRotation(std::atan2(back.y, back.x));
	p.speed = 0.0f;
	p.vel = Vec3();
	p.throttle = -0.8f;
	w->kit.grounded = w->kit.safe = true;
	w->kit.gear = w->kit.gearWant = 1.0f;

	trail.clear();
	followers.clear();
	const float gap = 34.0f + 1.4f * modelInfo(w->spec().model).radius;
	trail.push_back({p.pos - Vec3(0.0f, 0.0f, w->stance()) - back * (4.0f * gap), p.rot, -4.0f * gap});
	trail.push_back({p.pos - Vec3(0.0f, 0.0f, w->stance()), p.rot, 0.0f});
	for (Unit& u : w->units) {
		if (u.id == p.id) continue;
		u.gunSafe = u.invulnerable = true;
		if (u.leader == p.id && u.flying()) { // the wing rolls out behind
			const float n = static_cast<float>(followers.size() + 1);
			followers.push_back({u.id, -gap * n, gap * n, followers.size() % 2 ? -1.0f : 1.0f, 1});
			u.mode = AiMode::Scripted;
			u.gear = 1.0f;
			u.vel = Vec3();
		} else { // the rest of the world waits
			u.targetable = false;
			u.speed = 0.0f;
			u.cruiseScale = 0.0f;
			u.vel = Vec3();
		}
	}
	follow(0.0f);
	w->traffic.begin(*w, e, true);

	const Vec2 out = normalize(to.xy() - base.xy());
	const float far = std::min(length(to.xy() - base.xy()), 7000.0f);
	area = Vec3(base.x + out.x * far, base.y + out.y * far, 0.0f);
	area.z = std::max(std::max(to.z, base.z + 700.0f), w->scenery.obstacle(area.x, area.y) + 350.0f);
	phase = Phase::Departure;
	goal("Taxi to the runway");
	markers = {{way[0] + Vec3(0.0f, 0.0f, 4.0f), "TAXI"}};
	radio->say(Speaker::Almanac, std::string("Good to go, Wick. Follow the yellow line to the end, then turn on to the runway.") + (followers.empty() ? "" : " Your wing rolls behind you."), 1.4f);
	return true;
}

// The others follow the track the leader has left, on the ground and through the first climb.
void Mission::follow(float dt) {
	const Unit p = w->player();
	const Vec3 at = p.pos - Vec3(0.0f, 0.0f, w->stance());
	const float moved = distance(at, trail.back().pos);
	if (p.alive && moved > std::max(0.8f, p.speed * 0.08f)) trail.push_back({at, p.rot, trail.back().s + moved});
	int n = 0;
	for (Follower& k : followers) {
		++n;
		Unit* u = w->live(k.id);
		if (!u) continue;
		const float want = trail.back().s - k.gap - p.speed * 0.9f * static_cast<float>(n), was = k.s;
		if (dt > 0.0f) k.s += clampf((want - k.s) * 1.4f, 0.0f, p.speed + 30.0f) * dt;
		while (k.at + 1 < trail.size() && trail[k.at].s < k.s) ++k.at;
		const Crumb &c0 = trail[k.at - 1], &c1 = trail[k.at];
		const float t = saturate((k.s - c0.s) / std::max(c1.s - c0.s, 0.01f));
		Vec3 pos = lerp(c0.pos, c1.pos, t);
		const float up = pos.z - w->wheelsAt(pos);
		u->rot = slerp(c0.rot, c1.rot, t);
		pos += u->rot.right() * (k.side * 42.0f * smoothstep(15.0f, 160.0f, up)) + Vec3(0.0f, 0.0f, -modelInfo(u->def().model).ground);
		u->pos = pos;
		u->speed = dt > 0.0f ? (k.s - was) / dt : 0.0f;
		u->vel = u->rot.forward() * u->speed;
		u->throttle = damp(u->throttle, u->speed > 30.0f && up < 300.0f ? 0.8f : -0.4f, 2.0f, std::max(dt, 1e-3f));
		u->gear = approach(u->gear, up > 45.0f ? 0.0f : 1.0f, dt / 2.6f);
	}
}

bool Mission::turnHome() {
	if (w->scenery.fields.empty() || !w->player().alive) return false;
	const AirField& f = w->scenery.fields.front();
	// Land from the side with room below the glide path, and rather straight on.
	const Vec3 from = f.local(w->player().pos);
	const float first = from.x > 0.0f ? -1.0f : 1.0f, in = f.large ? 330.0f : 130.0f;
	float e = first, slope = 0.12f;
	bool found = false;
	for (const float s : {0.055f, 0.075f, 0.095f})
		for (const float d : {first, -first})
			if (!found && freePath(w->scenery, f.world({-d * (f.half - in), 0.0f, 0.6f}), f.turned({-d, 0.0f, 0.0f}).xy(), s, in + 60.0f, 6500.0f)) { found = true; e = d; slope = s; }
	run = f.turned({e, 0.0f, 0.0f});
	w->strip.on = true;
	w->strip.aim = f.world({-e * (f.half - in), 0.0f, 0.6f});
	w->strip.yaw = std::atan2(run.y, run.x);
	w->strip.slope = slope;
	w->strip.run = 2.0f * f.half - in - (f.large ? 700.0f : 420.0f);
	farEnd = f.world({e * f.half, 0.0f, 0.6f});
	area = w->strip.aim - run * 5000.0f + Vec3(0.0f, 0.0f, 5000.0f * slope);

	phase = Phase::Return;
	w->kit.safe = true;
	w->missiles.clear();
	w->bullets.clear();
	w->kit.incoming = 0;
	w->kit.volley.clear();
	for (Unit& u : w->units) {
		if (u.leader == w->playerId && u.flying()) u.slot.z += 90.0f; // they stay above while the first one lands
		if (u.team != Team::Authority || u.gone) continue;
		if (u.alive && u.flying()) w->remove(u);
		u.gunSafe = true;
		u.targetable = false;
	}
	w->selectTarget(-1);
	markers.clear();
	gauges.clear();
	hint = HintId::None;
	radarJam = false;
	ceiling = exposure = outside = 0.0f;
	endTime = -1.0f;
	stageTime = 0.0f;
	goal("Return to base and land");
	radio->say(Speaker::Almanac, "The field is lit and the runway is yours, Wick. Bring it home.");
	return true;
}

void Mission::groundWork(float dt) {
	const Unit& p = w->player();
	const AirField& f = w->scenery.fields.front();
	hint = HintId::None;
	guide = Guide();
	if (!p.alive) { markers.clear(); return; }
	const float high = p.pos.z - f.level;
	const Vec3 l = f.local(p.pos);

	if (phase == Phase::Departure) {
		follow(dt);
		if (wayAt < way.size()) { // rolling to the runway
			const float d = length(way[wayAt].xy() - p.pos.xy());
			const bool lined = std::fabs(l.y) < 14.0f && dot(p.forward(), run) > 0.93f;
			if (d < (wayAt == 0 ? 12.0f : 9.0f) || (wayAt + 1 < way.size() && length(way[wayAt + 1].xy() - p.pos.xy()) < length(way[wayAt + 1].xy() - way[wayAt].xy()) - 6.0f)) {
				if (++wayAt == 2) radio->say(Speaker::Almanac, "Runway is clear, Wick. Take off when you like.");
			}
			if (lined || !w->kit.grounded) wayAt = way.size();
			if (wayAt >= way.size()) { finishGoal(); goal("Take off"); stageTime = 0.0f; markers.clear(); }
			else {
				markers = {{way[wayAt] + Vec3(0.0f, 0.0f, 4.0f), wayAt < 2 ? "TAXI" : "RUNWAY"}};
				hint = p.speed < 3.0f ? HintId::Taxi : HintId::Turn;
				guide.point = way[wayAt];
				guide.speed = d < 45.0f ? 7.0f : 17.0f;
			}
		}
		if (wayAt >= way.size() && !airborne) {
			hint = p.speed < w->liftSpeed() * 0.85f ? HintId::TakeOff : HintId::PullUp;
			guide.point = farEnd;
			guide.speed = 1000.0f;
			if (!w->kit.grounded && high > 50.0f) {
				airborne = true;
				finishGoal();
				goal("Fly to the mission area");
				if (samar >= 0) radio->say(Speaker::Samar, "Off the ground, Wick, right behind you.");
			}
		}
		if (airborne) {
			hint = HintId::None;
			markers = {{area, "MISSION AREA"}};
			guide.point = area;
			guide.speed = 1000.0f;
			const Vec2 centre = f.world({}).xy();
			if (length(area.xy() - p.pos.xy()) < 900.0f || length(p.pos.xy() - centre) > 8500.0f) arrived = true;
		}
		return;
	}

	// ---- Home
	const Vec2 at = w->onStrip(p.pos);
	if (!onFinal && (length(area.xy() - p.pos.xy()) < 1300.0f || (w->approaching(p) && at.x > 1200.0f))) onFinal = true;
	if (onFinal && !w->kit.grounded && (at.x < -w->strip.run || at.x > 9500.0f || (at.x < 3000.0f && !w->approaching(p)))) onFinal = false; // round again
	const bool home = w->scenery.fieldAt(p.pos.x, p.pos.y) || (std::fabs(l.x) < f.half + 420.0f && std::fabs(l.y) < 90.0f); // a little past the end of the runway counts too
	if (w->kit.grounded && !home) { // down, but somewhere else
		markers = {{area, "APPROACH"}};
		return;
	}
	if (w->kit.grounded) {
		guide.point = farEnd;
		guide.speed = 0.0f;
		hint = p.speed > 12.0f ? HintId::Brake : HintId::None;
		markers.clear();
		if (p.speed < 12.0f && endTime < 0.0f) {
			finishGoal();
			const float soft = 1.0f - saturate((w->kit.touchSink - 1.5f) / 7.0f);
			const int bonus = 300 + 100 * static_cast<int>(7.0f * soft + 0.5f);
			w->kit.score += bonus;
			landed = true;
			notice(std::string(soft > 0.75f ? "SMOOTH LANDING" : (soft > 0.35f ? "GOOD LANDING" : "HARD LANDING")) + "   +" + std::to_string(bonus), 4.0f);
			radio->say(Speaker::Almanac, "Down and stopped. Welcome home, Wick.");
			endTime = 4.0f;
		}
		return;
	}
	if (onFinal) {
		markers = {{w->strip.aim + Vec3(0.0f, 0.0f, 3.0f), "RUNWAY"}};
		const float ahead = std::max(at.x - 700.0f, 0.0f); // a point on the glide path, a little in front
		guide.point = w->strip.aim - run * ahead + Vec3(0.0f, 0.0f, ahead * w->strip.slope);
		if (at.x < 3200.0f && at.x > 0.0f && w->approaching(p) && !wheelsDown && p.speed < w->spec().cruise * 1.2f) { wheelsDown = true; w->kit.gearWant = 1.0f; }
		if (w->kit.gearWant < 0.5f) hint = at.x < 3200.0f ? HintId::Wheels : HintId::None;
		else hint = HintId::Land;
	} else {
		wheelsDown = false;
		markers = {{area, "APPROACH"}};
		guide.point = area;
		guide.speed = 1000.0f;
	}
}

std::unique_ptr<Mission> Mission::sortie() const {
	std::unique_ptr<Mission> m = create(id);
	m->homeward = homeward;
	m->begin(id, *w, *radio, *camp, frameIndex, 0, false);
	return m;
}

// Down somewhere, or about to be: what the pilot can do there.
HintId Mission::showing() const {
	if (!w->hasPlayer() || !w->player().alive) return HintId::None;
	const Unit& p = w->player();
	const bool away = !w->scenery.fieldAt(p.pos.x, p.pos.y);
	if (w->kit.grounded && (phase == Phase::Sortie || away)) {
		if (w->kit.rolledOut && p.speed > 3.0f) return HintId::Brake;
		return p.speed > w->liftSpeed() * 0.85f ? HintId::PullUp : HintId::Again;
	}
	if (w->settling(p) && (phase == Phase::Sortie || !onFinal)) return HintId::Settle;
	return hint;
}

void Mission::skip() {
	if (phase == Phase::Departure) arrived = true;
	else if (phase == Phase::Return && result == Result::Running && failTime < 0.0f) result = Result::Won;
}

} // namespace sg
