#include "SgWorld.h"

namespace sg {

namespace {
const Vec3 kUp(0.0f, 0.0f, 1.0f);
constexpr float kBulletSpeed = 1150.0f;

void hitCapsule(const Unit& u, Vec3& a, Vec3& b) {
	const UnitType& t = u.def();
	const Vec3 c = u.aim(), ax = t.vertical ? u.rot.up() : u.rot.forward();
	a = c - ax * t.halfLen;
	b = c + ax * t.halfLen;
}

// Nobody shoots their own side, and the Authority leaves bystanders alone.
bool harms(Team by, const Unit& u) { return u.team != by && !(by == Team::Authority && u.team == Team::Neutral); }
} // namespace

float segmentDistance(const Vec3& p1, const Vec3& q1, const Vec3& p2, const Vec3& q2) {
	const Vec3 d1 = q1 - p1, d2 = q2 - p2, r = p1 - p2;
	const float a = lengthSq(d1), e = lengthSq(d2), f = dot(d2, r);
	float s = 0.0f, t = 0.0f;
	if (a < 1e-6f && e < 1e-6f) return length(r);
	if (a < 1e-6f) t = saturate(f / e);
	else {
		const float c = dot(d1, r);
		if (e < 1e-6f) s = saturate(-c / a);
		else {
			const float b = dot(d1, d2), den = a * e - b * b;
			s = den > 1e-6f ? saturate((b * f - c * e) / den) : 0.0f;
			t = (b * s + f) / e;
			if (t < 0.0f) { t = 0.0f; s = saturate(-c / a); }
			else if (t > 1.0f) { t = 1.0f; s = saturate((b - c) / a); }
		}
	}
	return length((p1 + d1 * s) - (p2 + d2 * t));
}

void World::reset(uint32_t seed) {
	units.clear();
	missiles.clear();
	bullets.clear();
	events.clear();
	windRoads.clear();
	kit = PlayerKit();
	traffic.clear();
	playerId = -1;
	time = 0.0f;
	rng = Rng(seed);
	nextMissileId = 1;
	areaRadius = 21000.0f;
	crashed = false;
	strip = Strip();
	playerImmortal = false;
}

void World::emit(Ev type, const Vec3& pos, int a, int b, float value, const Vec3& to) {
	SimEvent e;
	e.type = type;
	e.pos = pos;
	e.to = to;
	e.a = a;
	e.b = b;
	e.value = value;
	events.push_back(e);
}

Unit& World::spawn(TypeId type, const Vec3& pos, float yaw, Team team) {
	Unit u;
	u.id = static_cast<int>(units.size());
	u.type = type;
	u.team = team;
	const UnitType& t = unitType(type);
	u.name = t.name;
	u.hp = u.maxHp = t.hp;
	u.pos = pos;
	u.rot = yawRotation(yaw);
	u.speed = t.cruise;
	u.vel = u.forward() * u.speed;
	u.point = pos;
	u.gunTime = rng.range(0.5f, 2.0f);
	u.missileTime = rng.range(3.0f, 7.0f);
	u.thinkTime = rng.range(0.0f, 1.0f);
	switch (t.cls) {
	case UnitClass::Fighter: u.mode = AiMode::Fight; break;
	case UnitClass::Ground:
	case UnitClass::Ship: u.mode = AiMode::Emplaced; u.speed = 0.0f; u.vel = Vec3(); break;
	case UnitClass::Structure: u.mode = AiMode::Emplaced; u.speed = 0.0f; u.vel = Vec3(); break;
	default: u.mode = AiMode::Hold; break;
	}
	if (type == TypeId::Ace) { u.flares = 6; u.skill = 1.0f; }
	if (type == TypeId::AceWing) { u.flares = 2; u.skill = 0.8f; }
	if (type == TypeId::Wingman) { u.damageScale = 0.4f; u.invulnerable = true; u.skill = 0.7f; }
	if (type == TypeId::Roake) { u.damageScale = 0.55f; u.invulnerable = true; u.skill = 0.95f; }
	units.push_back(u);
	return units.back();
}

Unit& World::spawnPlayer(int frame, const Vec3& pos, float yaw) {
	kit = PlayerKit();
	kit.frame = frame;
	const AirframeSpec& a = airframe(frame);
	kit.darts = a.darts;
	kit.special = a.specialAmmo;
	kit.flares = a.flares;
	Unit& u = spawn(TypeId::Player, pos, yaw, Team::Lantern);
	u.hp = u.maxHp = a.hp;
	u.speed = a.cruise;
	u.vel = u.forward() * u.speed;
	playerId = u.id;
	return u;
}

Unit& World::attach(int parent, TypeId type, const Vec3& mount, const Quat& mountRot, Team team) {
	const Unit& p = units[static_cast<size_t>(parent)];
	const Vec3 at = p.pos + p.rot.rotate(mount);
	const Quat r = p.rot * mountRot;
	Unit& u = spawn(type, at, 0.0f, team);
	u.parent = parent;
	u.mount = mount;
	u.mountRot = mountRot;
	u.rot = r;
	u.mode = AiMode::Emplaced;
	return u;
}

Unit& World::place(TypeId type, float x, float y, float yaw, Team team) {
	return spawn(type, Vec3(x, y, scenery.terrain.surface(x, y)), yaw, team);
}

void World::clearTeam(Team t) {
	for (Unit& u : units)
		if (u.team == t) remove(u);
	for (Missile& m : missiles)
		if (m.team == t) m.life = 0.0f;
}

int World::countAlive(Team t, bool objectivesOnly) const {
	int n = 0;
	for (const Unit& u : units)
		if (u.alive && u.team == t && (!objectivesOnly || u.objective)) ++n;
	return n;
}

int World::countAlive(TypeId t) const {
	int n = 0;
	for (const Unit& u : units)
		if (u.alive && u.type == t) ++n;
	return n;
}

void World::resupply(float repair) {
	const AirframeSpec& a = spec();
	kit.darts = std::max(kit.darts, a.darts * 3 / 4);
	kit.special = std::max(kit.special, a.specialAmmo * 3 / 4);
	kit.flares = std::max(kit.flares, a.flares);
	Unit& u = player();
	u.hp = std::min(u.maxHp, u.hp + u.maxHp * repair);
}

float World::specialRange() const {
	switch (spec().special) {
	case Special::Volley: return 3400.0f;
	case Special::Hammer: return 4000.0f;
	case Special::Lance: return 7500.0f;
	}
	return 3000.0f;
}

// ---- Damage ------------------------------------------------------------------------------------

void World::hurtPlayer(float amount, const Vec3& from, int by) {
	Unit& u = player();
	if (!u.alive || kit.grace > 0.0f) return;
	const float d = amount * difficulty(level).damageTaken;
	kit.damageTaken += d;
	kit.hurtFlash = std::min(1.0f, kit.hurtFlash + 0.25f + d * 0.03f);
	u.flash = 1.0f;
	if (amount > 12.0f) kit.grace = 0.6f;
	emit(Ev::PlayerHurt, from, u.id, by, d);
	if (playerImmortal) { u.hp = std::max(u.hp - d, 1.0f); return; }
	u.hp -= d;
	if (u.hp <= 0.0f) destroy(u, -1, false);
}

void World::damage(Unit& u, float amount, int by) {
	if (!u.alive) return;
	if (u.id == playerId) { const Unit* a = get(by); hurtPlayer(amount, a ? a->pos : u.pos, by); return; }
	emit(Ev::Hit, u.aim(), u.id, by, u.invulnerable ? 0.0f : amount);
	u.flash = 1.0f;
	if (u.invulnerable) return;
	u.hp -= amount;
	if (u.floorHp > 0.0f) u.hp = std::max(u.hp, u.floorHp);
	if (u.hp <= 0.0f) destroy(u, by);
}

void World::destroy(Unit& u, int by, bool credit) {
	if (!u.alive) return;
	u.alive = false;
	u.hp = 0.0f;
	u.dying = 0.0f;
	const UnitClass c = u.def().cls;
	emit(Ev::Kill, u.aim(), u.id, by, static_cast<float>(u.def().score));
	if (u.id == playerId) {
		emit(Ev::BigBoom, u.pos, u.id);
		emit(Ev::PlayerDown, u.pos, u.id);
		u.gone = true;
	} else if (c == UnitClass::Fighter && !rng.chance(0.4f)) {
		emit(Ev::Boom, u.pos, u.id);
		u.gone = true;
	} else {
		emit(c == UnitClass::Fighter || c == UnitClass::Ground ? Ev::Boom : Ev::BigBoom, u.aim(), u.id);
		if (c == UnitClass::Ground && u.parent < 0 && u.def().hp < 150.0f) u.gone = true;
	}
	if (credit && by == playerId && by >= 0 && u.team != Team::Lantern) {
		++kit.kills;
		kit.score += u.def().score;
	}
	for (Unit& c2 : units)
		if (c2.parent == u.id && c2.alive) destroy(c2, -1, false);
}

void World::blast(const Vec3& pos, float radius, float amount, Team by, int owner) {
	for (size_t i = 0; i < units.size(); ++i) {
		Unit& u = units[i];
		if (!u.alive || !harms(by, u)) continue;
		Vec3 a, b;
		hitCapsule(u, a, b);
		const float d = distToSegment(pos, a, b) - u.def().radius;
		if (d < radius) damage(u, amount * lerpf(1.0f, 0.35f, saturate(d / radius)), owner);
	}
}

// ---- Weapons -----------------------------------------------------------------------------------

Missile& World::launch(Ordnance kind, const Unit& from, const Vec3& pos, const Vec3& dir, int target) {
	Missile m;
	m.kind = kind;
	m.team = from.team;
	m.id = nextMissileId++;
	m.owner = from.id;
	m.target = target;
	m.pos = pos;
	m.dir = normalize(dir);
	m.speed = std::max(from.speed, 120.0f) + 60.0f;
	const float k = from.damageScale;
	switch (kind) {
	case Ordnance::Dart: m.topSpeed = 860.0f; m.turn = 1.25f; m.damage = 62.0f * k; m.fuse = 5.0f; m.life = 4.6f; break;
	case Ordnance::Volley: m.topSpeed = 780.0f; m.turn = 1.45f; m.damage = 66.0f * k; m.fuse = 5.0f; m.life = 6.0f; break;
	case Ordnance::Lance: m.topSpeed = 1350.0f; m.turn = 1.15f; m.damage = 130.0f * k; m.fuse = 6.0f; m.life = 7.5f; break;
	case Ordnance::Hammer: m.topSpeed = m.speed; m.turn = 0.0f; m.damage = 210.0f; m.fuse = 6.0f; m.life = 20.0f; m.blast = 95.0f; m.speed = std::max(from.speed, 60.0f); break;
	case Ordnance::Writ:
		m.topSpeed = 610.0f; m.turn = 0.66f * difficulty(level).missileTurn; m.damage = 30.0f; m.fuse = 7.0f; m.life = 6.8f;
		if (from.team == Team::Lantern) { m.damage = 62.0f * k; m.turn = 1.0f; }
		break;
	case Ordnance::Shell: m.topSpeed = m.speed = 900.0f; m.turn = 0.0f; m.damage = 8.0f; m.fuse = 3.0f; m.life = 3.0f; m.blast = 33.0f; break;
	}
	m.tracking = target >= 0;
	missiles.push_back(m);
	if (kind == Ordnance::Shell) emit(Ev::ShellShot, pos, from.id, target);
	else emit(Ev::MissileShot, pos, from.id, target, static_cast<float>(kind));
	return missiles.back();
}

// Throws a missile clear of the aircraft before its motor lights.
void World::eject(Missile& m, const Unit& from, const Vec3& push, float seconds) {
	m.drop = seconds;
	m.carry = from.vel + from.rot.rotate(push);
	m.life += seconds;
}

bool World::missileTokenFree() const {
	int n = 0;
	for (const Missile& m : missiles)
		if (m.team == Team::Authority && m.target == playerId && m.tracking) ++n;
	return n < difficulty(level).missileTokens;
}

void World::shoot(Unit& u, const Vec3& muzzle, const Vec3& dir, float speed, float damageAmount, float spread) {
	Bullet b;
	b.pos = muzzle;
	b.vel = normalize(dir + rng.inSphere() * spread) * speed;
	b.life = 1.35f;
	b.damage = damageAmount;
	b.team = u.team;
	b.owner = u.id;
	bullets.push_back(b);
	emit(Ev::GunShot, muzzle, u.id, -1, 0.0f, dir);
}

void World::stepBullets(float dt) {
	for (Bullet& b : bullets) {
		const Vec3 prev = b.pos;
		b.pos += b.vel * dt;
		b.life -= dt;
		for (Unit& u : units) {
			if (!u.alive || !harms(b.team, u) || !u.targetable) continue;
			const UnitType& t = u.def();
			const float reach = t.halfLen + t.radius + 60.0f;
			if (lengthSq(u.pos + t.centre - b.pos) > reach * reach) continue;
			Vec3 a, c;
			hitCapsule(u, a, c);
			if (segmentDistance(prev, b.pos, a, c) < t.radius + (b.owner == playerId ? 1.8f : 0.0f)) {
				damage(u, b.damage, b.owner);
				if (b.owner == playerId) ++kit.hits;
				b.life = 0.0f;
				break;
			}
		}
		if (b.life > 0.0f && b.pos.z < 900.0f) {
			const float g = scenery.terrain.surface(b.pos.x, b.pos.y);
			if (b.pos.z < g) {
				emit(scenery.terrain.hasWater() && g <= scenery.terrain.waterLevel() + 0.1f ? Ev::Splash : Ev::Dirt, Vec3(b.pos.x, b.pos.y, g), -1, b.owner);
				b.life = 0.0f;
			}
		}
	}
	bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b) { return b.life <= 0.0f; }), bullets.end());
}

void World::stepMissiles(float dt) {
	kit.incoming = 0;
	kit.incomingDist = 1e9f;
	for (size_t i = 0; i < missiles.size(); ++i) {
		Missile& m = missiles[i];
		m.age += dt;
		m.life -= dt;
		const Vec3 prev = m.pos;
		if (m.kind == Ordnance::Hammer) {
			Vec3 v = m.dir * m.speed;
			v.z -= kGravity * 1.7f * dt;
			m.speed = length(v);
			m.dir = normalize(v);
		} else {
			m.speed = approach(m.speed, m.topSpeed, 640.0f * dt);
			const Unit* t = live(m.target);
			if (m.tracking && t) {
				const Vec3 to = t->aim() - m.pos;
				const float dist = length(to), eta = clampf(dist / std::max(m.speed, 1.0f), 0.0f, 2.2f);
				const Vec3 lead = t->aim() + t->vel * (eta * (m.team == Team::Lantern ? 0.95f : 0.8f));
				const float limit = m.team == Team::Lantern ? 1.0f : 0.80f;
				if (angleBetween(m.dir, to) > limit && m.age > 0.35f) {
					m.tracking = false;
					if (m.target == playerId) emit(Ev::Evaded, m.pos, m.target);
				} else m.dir = normalize(rotateTowards(m.dir, normalize(lead - m.pos), m.turn * dt));
				if (m.target == playerId && m.tracking) {
					++kit.incoming;
					kit.incomingDist = std::min(kit.incomingDist, dist);
					if (!m.warned) { m.warned = true; emit(Ev::WarnMissile, m.pos, m.target, m.owner); }
				}
			} else if (m.tracking) m.tracking = false;
		}
		if (m.drop > 0.0f) { // Pushed off the launcher, not yet burning. It already turns to its target, and the motor makes up the speed.
			m.drop -= dt;
			m.carry.z -= kGravity * dt;
			m.pos += m.carry * dt;
			if (m.drop <= 0.0f) emit(Ev::Ignite, m.pos, m.owner, m.target);
			continue;
		}
		m.pos += m.dir * (m.speed * dt);

		bool burst = false;
		const float g = m.pos.z < 1200.0f ? groundAt(m.pos) : -1e9f;
		if (m.pos.z <= g) {
			m.pos.z = g + 0.5f;
			const bool wet = scenery.terrain.hasWater() && g <= scenery.terrain.waterLevel() + 0.1f;
			emit(wet ? Ev::Splash : Ev::Dirt, m.pos, -1, m.owner, 2.0f);
			burst = true;
		}
		for (size_t k = 0; k < units.size() && !burst; ++k) {
			Unit& u = units[k];
			if (!u.alive || !harms(m.team, u) || u.id == m.owner) continue;
			if (!u.targetable && u.id != m.target) continue;
			if (m.kind == Ordnance::Shell && u.def().cls != UnitClass::Airship) continue; // shells burst on their timer
			const UnitType& t = u.def();
			const float reach = t.halfLen + t.radius + m.fuse + 40.0f;
			if (lengthSq(u.pos + t.centre - m.pos) > reach * reach) continue;
			Vec3 a, b;
			hitCapsule(u, a, b);
			if (segmentDistance(prev, m.pos, a, b) < t.radius + m.fuse) {
				if (m.blast <= 0.0f) damage(u, m.damage, m.owner);
				burst = true;
			}
		}
		if (burst || m.life <= 0.0f) {
			if (m.blast > 0.0f && (burst || m.kind == Ordnance::Shell)) blast(m.pos, m.blast, m.damage, m.team, m.owner);
			if (m.kind == Ordnance::Shell) emit(Ev::FlakBurst, m.pos, -1, m.owner, m.blast);
			else if (burst) emit(m.kind == Ordnance::Hammer ? Ev::BigBoom : Ev::Boom, m.pos, -1, m.owner, 0.6f);
			if (m.target == playerId && m.tracking && !burst) emit(Ev::Evaded, m.pos, m.target);
			m.life = -1.0f;
		}
	}
	missiles.erase(std::remove_if(missiles.begin(), missiles.end(), [](const Missile& m) { return m.life <= 0.0f; }), missiles.end());
}

// ---- The player --------------------------------------------------------------------------------

// True when a pull-up started now would only just clear the ground ahead.
bool World::recoveryNeeded(const Unit& u, float margin) const {
	const float speed = std::max(length(u.vel), 1.0f), climb = std::asin(clampf(u.vel.z / speed, -1.0f, 1.0f));
	const float turn = spec().pitch * 0.62f, run = length(u.vel.xy());
	const float dip = climb < 0.0f ? speed * ((1.0f - std::cos(climb)) / turn - std::sin(climb) * 0.35f) : 0.0f; // height lost while levelling out
	const Vec2 dir = normalize(u.vel.xy());
	if (u.pos.z - dip < groundAt(u.pos) + margin) return true;
	for (float t = 0.5f; t < 3.6f; t += 0.6f) {
		const Vec2 at = u.pos.xy() + dir * (run * t);
		const float reach = u.pos.z - dip + speed * 0.42f * std::max(0.0f, t - 0.7f); // a firm climb from there
		if (scenery.obstacle(at.x, at.y) + margin > reach) return true;
	}
	return false;
}

void World::flyPlayer(Unit& u, const PilotInput& in, float dt) {
	moveWheels(u, dt);
	if (kit.grounded) { rollPlayer(u, in, dt); return; }
	const AirframeSpec& a = spec();
	const bool settling = this->settling(u), landing = approaching(u) || settling; // to the runway, or down wherever the pilot likes
	kit.climbOut = std::max(0.0f, kit.climbOut - dt);
	const Vec3 f = u.rot.forward(), r = u.rot.right(), up = u.rot.up();
	u.highG = in.accelerate > 0.5f && in.brake > 0.5f && u.speed > a.minSpeed * 1.2f;

	// Wind roads carry anyone who flies along them.
	kit.inWind = false;
	for (const WindRoad& w : windRoads)
		for (size_t i = 0; i + 1 < w.pts.size() && !kit.inWind; ++i)
			if (distToSegment(u.pos, w.pts[i], w.pts[i + 1]) < w.radius && dot(f, normalize(w.pts[i + 1] - w.pts[i])) > 0.55f) kit.inWind = true;

	// Speed settles where thrust, climb and turning drag balance.
	float want = lerpf(a.cruise, a.top, in.accelerate);
	if (in.brake > 0.01f) want = lerpf(want, a.minSpeed, in.brake);
	if (landing) want = lerpf(lerpf(a.minSpeed * 1.22f, a.cruise, in.accelerate), a.minSpeed * 1.02f, in.brake); // slow enough for the wheels
	if (u.highG) want = a.cruise * 0.72f;
	const float pull = std::fabs(u.pitchRate) / a.pitch;
	want *= (1.0f - 0.30f * f.z) * (1.0f - 0.18f * std::min(pull * pull, 1.4f));
	if (kit.inWind) want *= 1.35f;
	const float rate = want > u.speed ? a.accel * (0.45f + 0.55f * in.accelerate + (kit.inWind ? 0.8f : 0.0f)) : a.brake * (0.32f + 0.68f * std::max(in.brake, u.highG || landing ? 1.0f : 0.0f));
	u.speed = approach(u.speed, want, rate * dt);
	u.throttle = damp(u.throttle, in.accelerate - in.brake, 6.0f, dt);

	if (u.speed < a.minSpeed * 0.82f) u.stalled = true;
	if (u.speed > a.minSpeed * 1.12f) u.stalled = false;

	float auth = lerpf(1.0f, 0.62f, smoothstep(a.cruise * 1.15f, a.top, u.speed)) * lerpf(0.68f, 1.0f, smoothstep(a.minSpeed * 0.8f, a.cruise * 0.8f, u.speed));
	if (u.stalled) auth *= 0.35f;
	if (u.highG) auth *= 1.5f;

	const bool handsOff = std::fabs(in.pitch) < 0.04f && std::fabs(in.roll) + std::fabs(in.yaw) < 0.06f;
	if (kit.assisted || (handsOff && (landing || kit.climbOut > 0.0f))) { // near the ground direct flight has the same help, as long as the stick is left alone
		// Sideways asks for a turn, vertical for a climb; the aircraft works out the rest.
		const float yaw = std::atan2(f.y, f.x), climb = std::asin(clampf(f.z, -1.0f, 1.0f)), bank = std::atan2(-r.z, up.z);
		u.yawRate = damp(u.yawRate, in.roll * a.pitch * 0.86f * auth + in.yaw * a.yaw, 5.0f, dt);
		float climbWant = in.pitch * a.pitch * 0.82f * auth;
		if (std::fabs(in.pitch) < 0.04f) climbWant = clampf(-climb * 0.55f, -0.22f, 0.22f); // hands off: ease back to level
		float bankWant = in.roll * 1.22f + in.yaw * 0.25f;
		if (kit.climbOut > 0.0f && std::fabs(in.pitch) < 0.04f) climbWant = clampf((0.16f - climb) * 1.5f, -0.25f, 0.25f); // away from the ground first
		if (settling) settle(u, in, climb, climbWant, bankWant);
		else if (landing) { // hands off: down the glide path and on to the middle line
			const Vec2 at = onStrip(u.pos);
			const float path = strip.aim.z + stance() + std::max(at.x, 0.0f) * strip.slope, above = u.pos.z - strip.aim.z - stance();
			if (std::fabs(in.pitch) < 0.04f) climbWant = clampf((clampf((path - u.pos.z) * 0.006f, -0.18f, 0.12f) - (at.x > 0.0f ? strip.slope : 0.02f) - climb) * 1.6f, -0.35f, 0.35f);
			if (std::fabs(in.roll) + std::fabs(in.yaw) < 0.06f) {
				const float turn = clampf(wrapPi(strip.yaw - clampf(at.y / 450.0f, -0.55f, 0.55f) - yaw) * 0.9f, -0.4f, 0.4f);
				u.yawRate = damp(u.yawRate, turn, 5.0f, dt);
				bankWant = turn * 1.1f;
			}
			if (above < 70.0f && kit.gear > 0.5f) { // the ground pushes back
				const float least = -(1.7f + 0.28f * std::max(above, 0.0f)) / std::max(u.speed, 1.0f);
				if (climb < least) climbWant = std::max(climbWant, clampf((least - climb) * 4.0f, 0.0f, 0.8f));
				bankWant = clampf(bankWant, -0.12f - above * 0.012f, 0.12f + above * 0.012f);
			}
		}
		if ((climb > 1.25f && climbWant > 0.0f) || (climb < -1.25f && climbWant < 0.0f)) climbWant = 0.0f;
		if (difficulty(level).softFloor && (!landing || (settling && climb < -0.40f)) && kit.climbOut <= 0.0f && recoveryNeeded(u, 35.0f) && climb < 0.45f) climbWant = a.pitch * 0.95f * std::max(auth, 0.8f);
		if (kit.climbOut > 0.0f && climb < 0.03f && u.pos.z - groundAt(u.pos) < 40.0f) climbWant = std::max(climbWant, clampf((0.05f - climb) * 4.0f, 0.0f, 0.6f)); // just off the ground it does not sink back
		u.pitchRate = damp(u.pitchRate, climbWant, 5.5f, dt);
		const float wantBank = clampf(bankWant, -1.3f, 1.3f);
		const float newBank = bank + wrapPi(wantBank - bank) * (1.0f - std::exp(-4.2f * dt));
		u.rollRate = wrapPi(newBank - bank) / std::max(dt, 1e-4f);
		const float ny = yaw + u.yawRate * dt / std::max(std::cos(climb), 0.35f), nc = climb + u.pitchRate * dt;
		u.rot = normalize(yawRotation(ny) * bodyRotation(nc, 0.0f, 0.0f) * bodyRotation(0.0f, newBank, 0.0f));
	} else {
		u.pitchRate = damp(u.pitchRate, in.pitch * a.pitch * auth * (in.pitch < 0.0f ? 0.62f : 1.0f), 5.5f, dt);
		u.rollRate = damp(u.rollRate, in.roll * a.roll * (u.stalled ? 0.4f : 1.0f), 8.0f, dt);
		u.yawRate = damp(u.yawRate, in.yaw * a.yaw, 4.0f, dt);
		u.rot = normalize(u.rot * bodyRotation(u.pitchRate * dt, u.rollRate * dt, u.yawRate * dt));
	}
	if (u.stalled) { // the nose falls through
		const Vec3 cur = u.rot.forward(), down = normalize(Vec3(cur.x, cur.y, -1.2f));
		u.rot = normalize(lookRotation(rotateTowards(cur, down, 0.75f * dt), u.rot.up()));
	}
	const float turnRate = kit.assisted ? std::sqrt(u.yawRate * u.yawRate + u.pitchRate * u.pitchRate) : std::fabs(u.pitchRate);
	u.load = damp(u.load, 1.0f + turnRate * u.speed / (kGravity * 3.0f), 6.0f, dt);

	const Vec3 nf = u.rot.forward();
	const Vec3 dir = normalize(lerp(normalize(u.vel, nf), nf, 1.0f - std::exp(-(u.highG ? 2.8f : 7.0f) * dt)), nf);
	u.vel = dir * u.speed;
	const Vec3 prev = u.pos;
	u.pos += u.vel * dt;
	if (u.pos.z > 8600.0f) { u.pos.z = 8600.0f; }

	// Ground and big solid craft.
	const float ground = groundAt(u.pos);
	const Vec3 a1 = u.pos + u.vel * 1.3f, a2 = u.pos + u.vel * 2.4f;
	kit.pullUp = !landing && kit.climbOut <= 0.0f && u.vel.z < 5.0f && (a1.z < groundAt(a1) + 25.0f || a2.z < groundAt(a2) + 5.0f || recoveryNeeded(u, 12.0f));
	const float wheels = wheelsAt(u.pos) + stance();
	const bool runway = kit.gear > 0.9f && ground < wheels && !wetAt(u.pos); // or a field, a beach, a road
	if (runway && u.pos.z <= wheels && touchDown(u)) return;
	if (u.pos.z < (runway ? wheels : ground + 2.5f)) {
		if (playerImmortal) {
			u.pos.z = ground + 6.0f;
			u.rot = lookRotation(normalize(Vec3(nf.x, nf.y, 0.35f)));
			u.vel = u.rot.forward() * u.speed;
		} else {
			const bool wet = scenery.terrain.hasWater() && ground <= scenery.terrain.waterLevel() + 0.1f;
			emit(wet ? Ev::Splash : Ev::Dirt, u.pos, u.id, -1, 4.0f);
			crashed = true;
			destroy(u, -1, false);
			return;
		}
	}
	for (Unit& o : units) {
		if (!o.alive || o.id == u.id || o.flying()) continue;
		const UnitType& t = o.def();
		if (t.cls == UnitClass::Ground && t.radius < 10.0f) continue;
		const float reach = t.halfLen + t.radius + 190.0f;
		if (lengthSq(o.pos + t.centre - u.pos) > reach * reach) continue;
		float gap = 1e9f;
		if (t.cls == UnitClass::Airship) {
			for (float s : {-1.0f, 1.0f}) gap = std::min(gap, segmentDistance(prev, u.pos, o.pos + o.rot.rotate({-250.0f, s * 92.0f, 0.0f}), o.pos + o.rot.rotate({250.0f, s * 92.0f, 0.0f})) - 48.0f);
			gap = std::min(gap, segmentDistance(prev, u.pos, o.pos + o.rot.rotate({-200.0f, 0.0f, -18.0f}), o.pos + o.rot.rotate({200.0f, 0.0f, -18.0f})) - 16.0f);
		} else {
			Vec3 c0, c1;
			hitCapsule(o, c0, c1);
			gap = segmentDistance(prev, u.pos, c0, c1) - t.radius * 0.7f;
		}
		if (gap < 3.0f && kit.grace <= 0.0f) {
			hurtPlayer(42.0f, o.pos, o.id);
			const Vec3 away = normalize(u.pos - o.aim(), kUp);
			u.rot = lookRotation(normalize(u.rot.forward() + away * 0.9f + kUp * 0.25f));
			u.vel = u.rot.forward() * u.speed;
			u.pos += away * 12.0f;
			if (!u.alive) return;
		}
	}
}

void World::cycleTarget() {
	struct Pick { float score; int id; };
	std::vector<Pick> list;
	const Unit& p = player();
	for (const Unit& u : units)
		if (u.alive && u.targetable && u.team == Team::Authority) {
			const Vec3 to = u.aim() - p.pos;
			const float d = length(to);
			if (d < 16000.0f) list.push_back({angleBetween(p.forward(), to) + d / 8000.0f - (u.objective ? 0.25f : 0.0f), u.id});
		}
	if (list.empty()) { selectTarget(-1); return; }
	std::sort(list.begin(), list.end(), [](const Pick& x, const Pick& y) { return x.score < y.score; });
	size_t at = 0;
	const size_t top = std::min<size_t>(list.size(), 6);
	for (size_t i = 0; i < top; ++i)
		if (list[i].id == kit.target) at = (i + 1) % top;
	selectTarget(list[at].id);
}

void World::autoTarget() {
	const Unit& p = player();
	float best = 1e9f;
	int id = -1;
	for (const Unit& u : units)
		if (u.alive && u.targetable && !u.manualOnly && u.team == Team::Authority) {
			const Vec3 to = u.aim() - p.pos;
			const float d = length(to), s = angleBetween(p.forward(), to) * 1.2f + d / 4500.0f - (u.objective ? 0.5f : 0.0f);
			if (d < 20000.0f && s < best) { best = s; id = u.id; }
		}
	if (id != kit.target) selectTarget(id);
}

void World::updateLocks(Unit& u, float dt) {
	const Unit* t = live(kit.target);
	if (!t || !t->targetable) { kit.target = -1; autoTarget(); t = live(kit.target); }
	const Vec3 f = u.forward();
	auto visible = [&](const Unit& o, float range, float cone) {
		const Vec3 to = o.aim() - u.pos;
		return length(to) < range && angleBetween(f, to) < cone;
	};
	const float quick = level == 0 ? 1.35f : 1.0f;
	if (kit.dart.target != kit.target) { kit.dart.target = kit.target; kit.dart.progress = 0.0f; }
	if (t && visible(*t, dartRange(), 0.46f)) {
		const float before = kit.dart.progress;
		kit.dart.progress = std::min(1.0f, before + quick * dt / (0.45f + 0.55f * distance(t->aim(), u.pos) / dartRange()));
		if (before < 1.0f && kit.dart.locked()) emit(Ev::Locked, t->aim(), t->id, u.id);
	} else kit.dart.progress = std::max(0.0f, kit.dart.progress - dt * 2.5f);

	const AirframeSpec& a = spec();
	if (a.special == Special::Hammer) {
		kit.volley.clear();
		// Where a bomb released now would land.
		Vec3 p = u.pos, v = u.vel;
		for (int i = 0; i < 200; ++i) {
			v.z -= kGravity * 1.7f * 0.12f;
			p += v * 0.12f;
			if (p.z < scenery.terrain.surface(p.x, p.y)) break;
		}
		kit.bombImpact = Vec3(p.x, p.y, scenery.terrain.surface(p.x, p.y));
		return;
	}
	const float range = specialRange(), cone = a.special == Special::Lance ? 0.36f : 0.50f;
	kit.volley.erase(std::remove_if(kit.volley.begin(), kit.volley.end(), [&](const LockSlot& s) {
		const Unit* o = live(s.target);
		return !o || !o->targetable || !visible(*o, range * 1.05f, cone * 1.15f);
	}), kit.volley.end());
	if (kit.special > 0 && kit.specialReload <= 0.0f) {
		while (static_cast<int>(kit.volley.size()) < std::min(a.specialTargets, kit.special)) {
			float best = 1e9f;
			int id = -1;
			for (const Unit& o : units) {
				if (!o.alive || !o.targetable || o.team != Team::Authority || (o.manualOnly && o.id != kit.target) || !visible(o, range, cone)) continue;
				if (std::any_of(kit.volley.begin(), kit.volley.end(), [&](const LockSlot& s) { return s.target == o.id; })) continue;
				const float s = angleBetween(f, o.aim() - u.pos) - (o.id == kit.target ? 1.0f : 0.0f);
				if (s < best) { best = s; id = o.id; }
			}
			if (id < 0) break;
			LockSlot s;
			s.target = id;
			kit.volley.push_back(s);
		}
		for (size_t i = 0; i < kit.volley.size(); ++i) {
			LockSlot& s = kit.volley[i];
			const float before = s.progress;
			s.progress = std::min(1.0f, before + quick * dt / (0.8f + 0.18f * static_cast<float>(i)));
			if (before < 1.0f && s.locked()) emit(Ev::Locked, get(s.target)->aim(), s.target, u.id, 1.0f);
		}
	} else kit.volley.clear();
}

void World::fightPlayer(Unit& u, const PilotInput& in, float dt) {
	const AirframeSpec& a = spec();
	const ModelInfo& info = modelInfo(a.model);
	const Vec3 f = u.forward();
	kit.rail[0] = std::max(0.0f, kit.rail[0] - dt);
	kit.rail[1] = std::max(0.0f, kit.rail[1] - dt);
	kit.specialReload = std::max(0.0f, kit.specialReload - dt);
	kit.flareCool = std::max(0.0f, kit.flareCool - dt);
	kit.grace = std::max(0.0f, kit.grace - dt);
	kit.hurtFlash = std::max(0.0f, kit.hurtFlash - dt * 1.6f);

	if (in.nextTarget && !kit.targetHeld) cycleTarget();
	kit.targetHeld = in.nextTarget;
	updateLocks(u, dt);

	kit.gunning = in.gun;
	u.gunTime -= dt;
	if (in.gun) {
		Vec3 aimDir = f;
		if (const Unit* t = live(kit.target)) {
			const float speed = kBulletSpeed + u.speed, eta = distance(t->aim(), u.pos) / speed;
			const Vec3 lead = normalize(t->aim() + t->vel * eta - u.pos);
			if (distance(t->aim(), u.pos) < 1500.0f && angleBetween(f, lead) < 0.06f) aimDir = normalize(lerp(f, lead, 0.88f));
		}
		if (u.gunTime < -0.2f) u.gunTime = 0.0f;
		while (u.gunTime <= 0.0f) {
			const float side = (kit.shots++ & 1) ? 1.0f : -1.0f;
			shoot(u, u.pos + u.rot.rotate(Vec3(info.gun.x, info.gun.y * side, info.gun.z)), aimDir, kBulletSpeed + u.speed, 3.1f, 0.0035f);
			u.gunTime += 1.0f / 28.0f;
		}
	}

	if (in.dart && !kit.dartHeld && kit.darts > 0) {
		const int railIndex = kit.rail[kit.railNext] <= 0.0f ? kit.railNext : 1 - kit.railNext;
		if (kit.rail[railIndex] <= 0.0f) {
			const Vec3 at = info.rails.empty() ? Vec3(0.0f, 0.0f, -1.0f) : info.rails[static_cast<size_t>(railIndex) % info.rails.size()];
			eject(launch(Ordnance::Dart, u, u.pos + u.rot.rotate(at), f, kit.dart.locked() ? kit.dart.target : -1), u, Vec3(0.0f, at.y > 0.0f ? 5.0f : -5.0f, -3.0f), 0.10f);
			kit.rail[railIndex] = 2.7f;
			kit.railNext = 1 - railIndex;
			--kit.darts;
		}
	}
	kit.dartHeld = in.dart;

	if (in.special && !kit.specialHeld && kit.special > 0 && kit.specialReload <= 0.0f) {
		switch (a.special) {
		case Special::Volley:
		case Special::Lance: {
			int n = 0;
			for (const LockSlot& s : kit.volley)
				if (s.locked() && kit.special > 0) {
					const float side = (n & 1) ? 1.0f : -1.0f;
					const Vec3 out = u.rot.rotate(Vec3(0.0f, side * (1.4f + 0.5f * static_cast<float>(n / 2)), -1.0f));
					const Vec3 from = info.racks.empty() ? out : u.rot.rotate(info.racks[static_cast<size_t>(n) % info.racks.size()]);
					eject(launch(a.special == Special::Lance ? Ordnance::Lance : Ordnance::Volley, u, u.pos + from, normalize(f + out * 0.05f), s.target), u, Vec3(0.0f, side * 1.0f, -7.5f), 0.26f + 0.07f * static_cast<float>(n));
					--kit.special;
					++n;
				}
			if (n > 0) { kit.specialReload = a.special == Special::Lance ? 4.6f : 5.2f; kit.volley.clear(); }
			break;
		}
		case Special::Hammer:
			launch(Ordnance::Hammer, u, u.pos + u.rot.rotate(Vec3(0.0f, 0.0f, -1.6f)), normalize(u.vel), -1);
			--kit.special;
			kit.specialReload = 0.9f;
			break;
		}
	}
	kit.specialHeld = in.special;

	if (in.flare && !kit.flareHeld && kit.flares > 0 && kit.flareCool <= 0.0f) {
		--kit.flares;
		kit.flareCool = 1.2f;
		emit(Ev::Flare, u.pos - f * 6.0f, u.id);
		for (Missile& m : missiles)
			if (m.team == Team::Authority && m.target == u.id && m.tracking) {
				m.tracking = false;
				emit(Ev::Evaded, m.pos, u.id);
			}
	}
	kit.flareHeld = in.flare;
}

// ---- Everyone else -----------------------------------------------------------------------------

void World::steer(Unit& u, Vec3 dir, float wantSpeed, float dt, float turnScale) {
	const Vec3 f = u.forward();
	dir = normalize(dir, f);
	// Look ahead and climb early.
	const float look = 2.4f;
	const Vec3 p1 = u.pos + f * (u.speed * 1.1f), p2 = u.pos + f * (u.speed * look);
	const float need = std::max(scenery.terrain.surface(p1.x, p1.y), scenery.terrain.surface(p2.x, p2.y)) + 120.0f;
	const float z = u.pos.z + std::min(0.0f, f.z) * u.speed * look;
	if (z < need) {
		const float k = saturate((need - z) / 160.0f + 0.2f);
		dir = normalize(dir * (1.0f - k) + normalize(Vec3(f.x, f.y, 0.0f)) * (0.6f * k) + kUp * k);
		turnScale = std::max(turnScale, 1.35f);
	} else if (u.pos.z > 7600.0f && dir.z > 0.0f) dir = normalize(Vec3(dir.x, dir.y, -0.1f));

	const float maxTurn = u.def().turn * turnScale * (0.85f + 0.3f * u.skill), ang = angleBetween(f, dir);
	Vec3 axis = cross(f, dir);
	if (lengthSq(axis) < 1e-6f) axis = ang > 1.0f ? u.rot.up() : Vec3();
	const Vec3 wantVel = normalize(axis, Vec3()) * std::min(maxTurn, ang * 2.8f);
	u.turnVel = lerp(u.turnVel, wantVel, 1.0f - std::exp(-3.6f * dt));
	const Vec3 lateral = cross(u.turnVel, f);
	const Vec3 nf = normalize(f + lateral * dt);
	// Bank so that lift points along the turn.
	u.upDir = normalize(lerp(u.upDir, normalize(kUp * 15.0f + lateral * u.speed), 1.0f - std::exp(-3.8f * dt)), kUp);
	u.rot = lookRotation(nf, u.upDir);
	u.throttle = damp(u.throttle, clampf((wantSpeed - u.speed) / 40.0f, -1.0f, 1.0f), 3.0f, dt);
	u.speed = approach(u.speed, wantSpeed, (wantSpeed > u.speed ? 36.0f : 48.0f) * dt);
	u.vel = nf * u.speed;
	u.pos += u.vel * dt;
	const float floorZ = scenery.terrain.surface(u.pos.x, u.pos.y) + 12.0f;
	if (u.pos.z < floorZ) u.pos.z = floorZ;
}

int World::pickFoe(const Unit& u) const {
	int onPlayer = 0;
	for (const Unit& o : units)
		if (o.alive && o.team == Team::Authority && o.mode == AiMode::Fight && o.focus == playerId && o.id != u.id) ++onPlayer;
	const int cap = level == 0 ? 2 : (level == 1 ? 4 : 6);
	float best = 1e9f;
	int id = -1;
	for (const Unit& o : units) {
		if (!o.alive || !o.targetable || o.team == u.team || o.team == Team::Neutral || !o.flying()) continue;
		float s = distance(o.pos, u.pos);
		if (u.team == Team::Authority) {
			if (o.id == playerId) s = onPlayer >= cap ? s + 9000.0f : s * 0.55f;
			else s += 1500.0f * latticeHash(o.id, u.id, 3);
		} else {
			// Wingmen spread out and leave the player's target alone.
			if (o.id == kit.target) s += 4000.0f;
			for (const Unit& w : units)
				if (w.alive && w.id != u.id && w.team == Team::Lantern && w.focus == o.id) s += 2500.0f;
			if (o.type == TypeId::Ace) s += 6000.0f;
		}
		if (s < best) { best = s; id = o.id; }
	}
	return best < 16000.0f ? id : -1;
}

void World::thinkFighter(Unit& u, float dt) {
	const Difficulty& diff = difficulty(level);
	const UnitType& t = u.def();
	u.thinkTime -= dt;
	Unit* foe = live(u.focus);
	if (!foe || u.thinkTime <= 0.0f) {
		u.focus = pickFoe(u);
		u.thinkTime = rng.range(3.0f, 6.5f);
		foe = live(u.focus);
	}
	const Vec3 f = u.forward();
	if (!foe) { // nothing to fight: circle the home point
		const Vec3 home = u.leader >= 0 && live(u.leader) ? live(u.leader)->pos + Vec3(0.0f, 0.0f, 250.0f) : u.point;
		const Vec3 to = home - u.pos;
		const Vec3 tangent = normalize(cross(kUp, normalize(Vec3(to.x, to.y, 0.0f))));
		steer(u, length(to.xy()) > 1800.0f ? to : tangent * 1.0f + normalize(to) * 0.35f, t.cruise * u.cruiseScale, dt, 0.6f);
		return;
	}
	const Vec3 to = foe->aim() - u.pos;
	const float dist = length(to);
	const Vec3 dir = to * (1.0f / std::max(dist, 1.0f));

	// Incoming missile: flares if carried, otherwise break across its path.
	if (u.evadeTime <= 0.0f)
		for (Missile& m : missiles) {
			if (m.target != u.id || !m.tracking) continue;
			const float eta = distance(m.pos, u.pos) / std::max(m.speed, 1.0f);
			if (eta > 0.9f + 0.7f * u.skill) continue;
			if (u.flares > 0 && rng.chance(0.75f)) {
				--u.flares;
				m.tracking = false;
				emit(Ev::Flare, u.pos - f * 6.0f, u.id);
			}
			const Vec3 side = normalize(cross(m.dir, kUp), u.rot.right());
			u.evadeDir = normalize(side * (dot(side, f) >= 0.0f ? 1.0f : -1.0f) + kUp * rng.range(-0.35f, 0.6f));
			u.evadeTime = rng.range(0.9f, 1.7f);
			break;
		}
	// Being chased: jink now and then.
	if (u.evadeTime <= 0.0f && dist < 1400.0f && dot(foe->forward(), dir) < -0.90f && dot(f, dir) < 0.2f && rng.chance((0.35f + 0.75f * u.skill) * dt)) {
		u.evadeDir = normalize(u.rot.right() * (rng.chance(0.5f) ? 1.0f : -1.0f) + kUp * rng.range(-0.5f, 0.8f) + f * 0.2f);
		u.evadeTime = rng.range(0.8f, 2.0f);
	}
	if (u.evadeTime > 0.0f) {
		u.evadeTime -= dt;
		steer(u, u.evadeDir + f * 0.25f, lerpf(t.cruise, t.top, 0.6f), dt, 1.2f);
		return;
	}
	if (u.extendTime > 0.0f) {
		u.extendTime -= dt;
		steer(u, u.evadeDir, t.top, dt);
		return;
	}
	if (dist < 230.0f + u.speed * 0.45f && dot(f, dir) > 0.2f) { // too close, fly through and come back
		u.extendTime = rng.range(1.4f, 3.0f);
		u.evadeDir = normalize(f + rng.inSphere() * 0.7f + kUp * 0.18f);
		return;
	}

	const Vec3 lead = foe->aim() + foe->vel * clampf(dist / (kBulletSpeed + u.speed), 0.0f, 2.0f);
	const float chase = dist > 2400.0f ? t.top : clampf(foe->speed + (dist - 650.0f) * 0.12f, t.cruise * 0.78f, t.top);
	steer(u, lead - u.pos, chase * u.cruiseScale, dt);
	if (u.gunSafe) return;

	const bool vsPlayer = foe->id == playerId;
	u.gunTime -= dt;
	u.missileTime -= dt * (vsPlayer ? diff.aggression : 1.0f);
	const Vec3 nose = u.pos + u.rot.rotate(modelInfo(t.model).gun);
	const float off = angleBetween(u.forward(), lead - u.pos);
	if (u.burstLeft > 0.0f) {
		u.burstLeft -= dt;
		if (u.gunTime <= 0.0f) {
			u.gunTime = 0.075f;
			const float err = 0.011f / (vsPlayer ? diff.aim : 1.0f);
			shoot(u, nose, normalize(lerp(u.forward(), normalize(lead - u.pos), 0.7f)), kBulletSpeed + u.speed, t.gunDamage * u.damageScale * (vsPlayer ? 1.0f : 1.6f), err);
		}
		if (u.burstLeft <= 0.0f) u.gunTime = rng.range(1.0f, 2.2f) / diff.aggression;
	} else if (t.gunRange > 0.0f && dist < t.gunRange && off < 0.075f && u.gunTime <= 0.0f) {
		int firing = 0;
		for (const Unit& o : units)
			if (o.alive && o.id != u.id && o.team == Team::Authority && o.burstLeft > 0.0f) ++firing;
		if (!vsPlayer || firing < diff.gunTokens) { u.burstLeft = rng.range(0.45f, 0.95f); u.gunTime = 0.0f; }
	}
	if (t.missileRange > 0.0f) {
		if (dist < t.missileRange && dist > 480.0f && angleBetween(u.forward(), to) < 0.42f) u.lockTime += dt * (vsPlayer ? 1.0f - 0.55f * spec().stealth : 1.0f);
		else u.lockTime = std::max(0.0f, u.lockTime - dt);
		if (u.lockTime > 1.5f && u.missileTime <= 0.0f && (!vsPlayer || missileTokenFree())) {
			launch(Ordnance::Writ, u, u.pos + u.rot.rotate(Vec3(0.0f, 0.0f, -1.4f)), u.forward(), foe->id);
			u.missileTime = t.missileEvery * rng.range(0.8f, 1.35f);
			u.lockTime = 0.0f;
		}
	}
}

void World::thinkEmplaced(Unit& u, float dt) {
	const UnitType& t = u.def();
	const Difficulty& diff = difficulty(level);
	if (u.gunSafe) return;
	if (u.type == TypeId::SiegeCar) { // lobs heavy shells at the liner
		Unit* ward = live(u.focus);
		if (!ward) return;
		const Vec3 to = ward->aim() - u.pos;
		const Vec3 local = u.rot.unrotate(to);
		u.aimYaw = damp(u.aimYaw, std::atan2(local.y, local.x), 1.2f, dt);
		u.missileTime -= dt;
		if (u.missileTime <= 0.0f && length(to) < t.gunRange) {
			u.missileTime = 13.0f / diff.aggression;
			Missile& m = launch(Ordnance::Shell, u, u.pos + Vec3(0.0f, 0.0f, 34.0f), to, ward->id);
			m.speed = m.topSpeed = 620.0f;
			m.life = 20.0f;
			m.damage = t.gunDamage;
			m.blast = 30.0f;
			m.tracking = true;
			m.turn = 0.4f;
			emit(Ev::BigBoom, u.pos + normalize(to) * 46.0f + Vec3(0.0f, 0.0f, 32.0f), -1, u.id, 0.4f);
		}
		return;
	}
	if (t.gunRange <= 0.0f && t.missileRange <= 0.0f) return;
	const float reach = std::max(t.gunRange, t.missileRange);
	const Unit* foe = nullptr;
	float best = reach;
	for (const Unit& o : units) {
		if (!o.alive || o.team == u.team || !o.flying() || !o.targetable) continue;
		const float d = distance(o.pos, u.pos) * (o.id == playerId ? 0.7f : 1.0f);
		if (d < best) { best = d; foe = &o; }
	}
	if (!foe) return;
	const Vec3 base = u.aim() + Vec3(0.0f, 0.0f, 4.0f), to = foe->aim() - base;
	const float dist = length(to);
	// Close to the surface an aircraft hides in the clutter: no locks, and the gunners guess.
	const bool hidden = foe->pos.z - scenery.terrain.surface(foe->pos.x, foe->pos.y) < 75.0f;
	const Vec3 local = u.rot.unrotate(to);
	u.aimYaw += wrapPi(std::atan2(local.y, local.x) - u.aimYaw) * (1.0f - std::exp(-4.0f * dt));
	u.aimPitch = damp(u.aimPitch, std::atan2(local.z, length(local.xy())), 4.0f, dt);
	u.gunTime -= dt * diff.aggression;
	u.missileTime -= dt * diff.aggression;
	if (t.flak && dist < t.gunRange && u.gunTime <= 0.0f) {
		u.burstLeft = u.burstLeft <= 0.0f ? 3.0f : u.burstLeft - 1.0f;
		u.gunTime = u.burstLeft > 0.0f ? 0.28f : rng.range(1.6f, 2.8f);
		// Only a few guns have the range at any moment; the rest fill the sky.
		int ranged = 0;
		for (const Unit& o : units) {
			if (o.id == u.id) break;
			if (o.alive && o.burstLeft > 0.0f && o.def().flak) ++ranged;
		}
		const float eta = dist / 900.0f, wild = (ranged < diff.flakTokens ? 1.0f : 2.6f) * (hidden ? 1.6f : 1.0f);
		const Vec3 aimAt = foe->aim() + foe->vel * eta + rng.inSphere() * ((30.0f + dist * 0.045f / diff.aim) * wild);
		Missile& m = launch(Ordnance::Shell, u, base, aimAt - base, -1);
		m.life = clampf(length(aimAt - base) / m.speed, 0.15f, 4.0f);
		m.damage = t.gunDamage;
		return;
	}
	if (t.missileRange > 0.0f && dist < t.missileRange && dist > 500.0f && !hidden) {
		u.lockTime += dt * (foe->id == playerId ? 1.0f - 0.55f * spec().stealth : 1.0f);
		if (u.missileTime <= 0.0f && u.lockTime > 1.8f && (foe->id != playerId || missileTokenFree())) {
			launch(Ordnance::Writ, u, base, normalize(normalize(to) + kUp * 0.35f), foe->id);
			u.missileTime = t.missileEvery * rng.range(0.85f, 1.3f);
			u.lockTime = 0.0f;
		}
	} else u.lockTime = 0.0f;
}

void World::think(Unit& u, float dt) {
	const UnitType& t = u.def();
	u.modeTime += dt;
	u.spin += dt;
	if (u.parent >= 0) {
		const Unit& p = units[static_cast<size_t>(u.parent)];
		u.pos = p.pos + p.rot.rotate(u.mount);
		u.rot = p.rot * u.mountRot;
		u.vel = p.vel;
		thinkEmplaced(u, dt);
		return;
	}
	const float cruise = t.cruise * u.cruiseScale;
	switch (u.mode) {
	case AiMode::Fight: thinkFighter(u, dt); break;
	case AiMode::Guard: {
		const Unit* ward = live(u.leader);
		const Vec3 home = ward ? ward->pos : u.point;
		if (live(u.focus) && distance(live(u.focus)->pos, home) < 7500.0f) thinkFighter(u, dt);
		else {
			const int foe = pickFoe(u);
			if (foe >= 0 && distance(units[static_cast<size_t>(foe)].pos, home) < 6500.0f) u.focus = foe;
			const Vec3 slotPos = home + (ward ? ward->rot.rotate(u.slot) : u.slot);
			steer(u, slotPos - u.pos, clampf(distance(slotPos, u.pos) * 0.4f, cruise * 0.6f, t.top), dt, 0.8f);
		}
		break;
	}
	case AiMode::Formation: {
		const Unit* l = live(u.leader);
		if (!l) { u.mode = AiMode::Fight; break; }
		const Vec3 slotPos = l->pos + l->rot.rotate(u.slot);
		const Vec3 to = slotPos - u.pos;
		const float along = dot(to, l->forward());
		const Vec3 aimAt = slotPos + l->forward() * std::max(260.0f, l->speed * 1.2f);
		steer(u, aimAt - u.pos, clampf(l->speed + along * 0.6f, l->speed * 0.55f, std::max(t.top, l->speed * 1.15f)), dt, 1.1f);
		break;
	}
	case AiMode::Bomb: { // runs at `focus`, releases, then swings round for another pass
		Unit* ward = live(u.focus);
		if (!ward) { steer(u, u.forward(), cruise, dt); break; }
		const Vec3 to = ward->aim() + Vec3(0.0f, 0.0f, 330.0f) - u.pos;
		if (u.extendTime > 0.0f) {
			u.extendTime -= dt;
			steer(u, u.evadeDir, cruise, dt);
			break;
		}
		steer(u, to, cruise, dt, 1.4f);
		if (length(to) < 1700.0f && dot(u.forward(), normalize(to)) > 0.8f) {
			for (int i = 0; i < 3; ++i) {
				Missile& m = launch(Ordnance::Writ, u, u.pos + u.rot.rotate(Vec3(0.0f, static_cast<float>(i - 1) * 3.0f, -3.0f)), to, ward->id);
				m.topSpeed = 330.0f;
				m.life = 10.0f;
				m.damage = 85.0f;
			}
			u.extendTime = rng.range(15.0f, 20.0f);
			u.evadeDir = normalize(Vec3(u.forward().x, u.forward().y, 0.05f));
		}
		break;
	}
	case AiMode::Leave: {
		steer(u, u.point - u.pos, t.top, dt);
		if (distance(u.pos, u.point) < 900.0f || (hasPlayer() && distance(u.pos, player().pos) > 15000.0f)) {
			emit(Ev::Escaped, u.pos, u.id);
			remove(u);
		}
		break;
	}
	case AiMode::Path: {
		if (u.pathAt >= u.path.size()) {
			if (u.pathLoop && !u.path.empty()) u.pathAt = 0;
			else { u.mode = u.flying() || t.cls == UnitClass::Airship || t.cls == UnitClass::Fortress ? AiMode::Hold : AiMode::Emplaced; break; }
		}
		const Vec3 goal = u.path[u.pathAt];
		if (u.flying()) {
			steer(u, goal - u.pos, cruise, dt);
			if (distance(goal, u.pos) < 320.0f) ++u.pathAt;
			break;
		}
		// Heavy movers: slow turn, constant speed.
		const Vec3 to = goal - u.pos;
		const float yaw = std::atan2(u.forward().y, u.forward().x), wantYaw = std::atan2(to.y, to.x);
		const float ny = yaw + clampf(wrapPi(wantYaw - yaw), -t.turn * dt, t.turn * dt);
		u.speed = approach(u.speed, cruise, 4.0f * dt);
		u.rot = yawRotation(ny);
		u.vel = u.forward() * u.speed;
		if (t.cls == UnitClass::Airship || t.cls == UnitClass::Fortress) u.vel.z = clampf(to.z * 0.05f, -9.0f, 9.0f);
		u.pos += u.vel * dt;
		if (t.cls == UnitClass::Ground) u.pos.z = scenery.terrain.surface(u.pos.x, u.pos.y);
		if (length(to.xy()) < std::max(60.0f, u.speed * 2.0f)) ++u.pathAt;
		if (t.cls == UnitClass::Ground || t.cls == UnitClass::Ship) thinkEmplaced(u, dt);
		break;
	}
	case AiMode::Hold:
		if (u.flying()) steer(u, Vec3(u.forward().x, u.forward().y, 0.0f), cruise, dt);
		else if (t.cls == UnitClass::Airship || t.cls == UnitClass::Fortress) {
			u.speed = approach(u.speed, cruise, 4.0f * dt);
			u.vel = u.forward() * u.speed;
			u.pos += u.vel * dt;
		}
		break;
	case AiMode::Emplaced: thinkEmplaced(u, dt); break;
	case AiMode::Drift:
	case AiMode::Scripted: break;
	}
}

void World::step(float dt, const PilotInput& in) {
	events.clear();
	time += dt;
	if (hasPlayer() && player().alive) {
		flyPlayer(player(), in, dt);
		if (player().alive) fightPlayer(player(), kit.safe || kit.grounded ? PilotInput() : in, dt);
	}
	for (size_t i = 0; i < units.size(); ++i) {
		Unit& u = units[i];
		if (u.gone) continue;
		u.flash = std::max(0.0f, u.flash - dt * 5.0f);
		if (u.alive) {
			if (u.id != playerId) think(u, dt);
			continue;
		}
		// Wrecks burn, fall or sink before they disappear.
		const float before = u.dying;
		u.dying += dt;
		const UnitClass c = u.def().cls;
		if (u.parent >= 0) {
			const Unit& p = units[static_cast<size_t>(u.parent)];
			u.pos = p.pos + p.rot.rotate(u.mount);
			u.rot = p.rot * u.mountRot;
			if (p.gone) u.gone = true;
		} else if (c == UnitClass::Fighter || c == UnitClass::Bomber) {
			u.vel.z -= kGravity * 1.4f * dt;
			u.pos += u.vel * dt;
			u.rot = normalize(u.rot * bodyRotation(-0.2f * dt, (u.id & 1 ? 3.8f : -3.8f) * dt, 0.3f * dt));
			if (u.dying > (c == UnitClass::Bomber ? 5.0f : 2.4f) || u.pos.z < scenery.terrain.surface(u.pos.x, u.pos.y) + 3.0f) {
				emit(c == UnitClass::Bomber ? Ev::BigBoom : Ev::Boom, u.pos, u.id);
				u.gone = true;
			}
		} else if (c == UnitClass::Ship || c == UnitClass::Structure || c == UnitClass::Ground) {
			const float span = c == UnitClass::Ship ? 12.0f : (c == UnitClass::Structure ? 6.0f : 4.0f);
			u.pos.z -= (c == UnitClass::Ship ? 2.2f : u.def().halfLen * 0.42f + 2.0f) * dt * smoothstep(0.6f, 2.0f, u.dying);
			u.rot = normalize(u.rot * bodyRotation((c == UnitClass::Ship ? 0.02f : 0.06f) * dt, 0.03f * dt, 0.0f));
			if (static_cast<int>(before / 0.55f) != static_cast<int>(u.dying / 0.55f) && u.dying < span * 0.7f)
				emit(rng.chance(0.3f) ? Ev::BigBoom : Ev::Boom, u.aim() + mul(rng.inSphere(), Vec3(u.def().halfLen * (u.def().vertical ? 0.4f : 0.9f), u.def().radius, u.def().vertical ? u.def().halfLen * 0.8f : u.def().radius)), u.id);
			if (u.dying > span) u.gone = true;
		} else { // airships and fortresses go down slowly
			u.vel = u.vel * (1.0f - 0.12f * dt);
			u.vel.z -= 3.2f * dt;
			u.pos += u.vel * dt;
			u.rot = normalize(u.rot * bodyRotation(-0.018f * dt, 0.03f * dt, 0.0f));
			if (static_cast<int>(before / 0.22f) != static_cast<int>(u.dying / 0.22f))
				emit(rng.chance(0.25f) ? Ev::BigBoom : Ev::Boom, u.pos + u.rot.rotate(mul(rng.inSphere(), Vec3(140.0f, 190.0f, 24.0f))), u.id);
			if (u.pos.z < scenery.terrain.surface(u.pos.x, u.pos.y) + 10.0f) {
				emit(Ev::HugeBoom, u.pos, u.id);
				u.gone = true;
			}
		}
	}
	traffic.step(*this, dt);
	stepMissiles(dt);
	stepBullets(dt);
	if (env.storm > 0.05f) {
		thunderTime -= dt * env.storm;
		if (thunderTime <= 0.0f) {
			thunderTime = rng.range(1.6f, 6.5f);
			const float a = rng.range(0.0f, kTau), d = rng.range(2500.0f, 11000.0f);
			const Vec3 c = hasPlayer() ? player().pos : Vec3();
			const float x = c.x + std::cos(a) * d, y = c.y + std::sin(a) * d;
			emit(Ev::Thunder, Vec3(x, y, env.cloudBase + 400.0f), -1, -1, 1.0f - d / 14000.0f, Vec3(x + rng.bipolar() * 700.0f, y + rng.bipolar() * 700.0f, scenery.terrain.surface(x, y)));
		}
	}
}

} // namespace sg
