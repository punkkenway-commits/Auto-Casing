// The simulated battlefield: aircraft, vessels, guns, missiles and the rules between them.
#pragma once

#include <string>
#include <vector>

#include "SgScenery.h"
#include "SgTraffic.h"

namespace sg {

enum class Team : uint8_t { Lantern = 0, Authority = 1, Neutral = 2 };

enum class TypeId : uint8_t {
	Player = 0, Wingman, Roake, Perennial,
	S70, MiG29, MiG31, Tu95, Ace, AceWing,
	Ledger, LedgerEngine, LedgerTurret, LedgerCore,
	Flak, Sam, Radar, Crawler, TrainEngine, TrainCar, SiegeCar,
	Corvette, Cruiser, Tanker,
	ClampTower, JammerMast, RelayTower, FuelTank, VaultTower, Governor, Searchlight,
	MiG21, MiG23, MiG25, MirageF1, Su24, F4,
	Count
};

enum class UnitClass : uint8_t { Fighter, Bomber, Airship, Fortress, Ground, Ship, Structure };

struct UnitType {
	const char* name;
	ModelId model;
	UnitClass cls;
	float hp;
	int score;
	// Hit volume: a capsule along local X (or Z for towers) around `centre`.
	Vec3 centre;
	float halfLen, radius;
	bool vertical;
	// Flight
	float cruise, top, turn; // m/s, m/s, rad/s
	// Weapons
	float gunRange, gunDamage;
	float missileRange, missileEvery;
	bool flak;
};
const UnitType& unitType(TypeId t);

// Volley: one missile for each of several targets. Hammer: a guided bomb. Lance: a missile of very long range.
enum class Special : uint8_t { Volley = 0, Hammer, Lance };

struct AirframeSpec {
	const char* name;
	const char* role;
	const char* blurb;
	ModelId model;
	ModelId shortRange, heavy; // what hangs on the rails
	const char* shortName;
	const char* heavyName;
	Special special;
	int specialAmmo, specialTargets, darts, flares;
	float hp;
	float minSpeed, cruise, top, accel, brake;
	float pitch, roll, yaw; // rad/s
	float stealth;          // 0..1, slows enemy lock-on
	int barSpeed, barAgility, barArmour, barStrike; // hangar bars, 1..10
};
constexpr int kAirframeCount = 26;
const AirframeSpec& airframe(int index);
const char* specialHint(Special s);

enum class AiMode : uint8_t { Hold, Path, Formation, Fight, Bomb, Guard, Leave, Emplaced, Drift, Scripted };

struct Unit {
	int id = -1;
	TypeId type = TypeId::S70;
	Team team = Team::Authority;
	std::string name;
	Vec3 pos, vel;
	Quat rot;
	float hp = 1.0f, maxHp = 1.0f;
	bool alive = true;         // still fighting
	bool gone = false;         // removed from the world
	bool targetable = true;
	bool objective = false;
	bool invulnerable = false;
	bool gunSafe = false;      // weapons held
	bool manualOnly = false;   // only locked when the pilot picks it on purpose
	float floorHp = -1.0f;     // damage cannot take it below this
	float dying = -1.0f;       // seconds since destroyed while the wreck still burns

	// Flight state
	float speed = 0.0f, throttle = 0.0f; // throttle -1..1 drives the exhaust
	float pitchRate = 0.0f, rollRate = 0.0f, yawRate = 0.0f, load = 1.0f;
	Vec3 turnVel, upDir{0.0f, 0.0f, 1.0f};
	bool stalled = false, highG = false;

	// Attachment to a larger craft
	int parent = -1;
	Vec3 mount;
	Quat mountRot;

	// Mind
	AiMode mode = AiMode::Hold;
	int focus = -1, leader = -1;
	Vec3 slot, point;
	std::vector<Vec3> path;
	size_t pathAt = 0;
	bool pathLoop = false;
	float skill = 0.5f, cruiseScale = 1.0f;
	float modeTime = 0.0f, extendTime = 0.0f, evadeTime = 0.0f, thinkTime = 0.0f;
	Vec3 evadeDir;
	float gunTime = 0.0f, burstLeft = 0.0f, missileTime = 4.0f, lockTime = 0.0f;
	int flares = 0;
	float aimYaw = 0.0f, aimPitch = 0.2f;
	float spin = 0.0f, flash = 0.0f, smokeTime = 0.0f;
	float damageScale = 1.0f; // outgoing damage
	float gear = 0.0f;        // wheels, 1 = down

	const UnitType& def() const { return unitType(type); }
	bool flying() const { const UnitClass c = def().cls; return c == UnitClass::Fighter || c == UnitClass::Bomber; }
	Vec3 aim() const { return pos + rot.rotate(def().centre); }
	Vec3 forward() const { return rot.forward(); }
	float health() const { return maxHp > 0.0f ? saturate(hp / maxHp) : 0.0f; }
};

enum class Ordnance : uint8_t { Dart, Volley, Lance, Hammer, Writ, Shell };

struct Missile {
	Ordnance kind = Ordnance::Dart;
	Team team = Team::Lantern;
	int id = 0, owner = -1, target = -1;
	Vec3 pos, dir;
	float speed = 0.0f, topSpeed = 800.0f, turn = 1.0f, damage = 50.0f, fuse = 8.0f, life = 5.0f, age = 0.0f, blast = 0.0f;
	bool tracking = true;
	bool warned = false;
	float drop = 0.0f; // seconds of free fall left before the motor lights
	Vec3 carry;        // velocity during that time
};

struct Bullet {
	Vec3 pos, vel;
	float life = 1.0f, damage = 2.0f;
	Team team = Team::Lantern;
	int owner = -1;
};

enum class Ev : uint8_t {
	GunShot, MissileShot, Boom, BigBoom, HugeBoom, Hit, Kill, Flare, FlakBurst, Splash, PlayerHurt, PlayerDown, Evaded, Locked, WarnMissile, Dirt, ShellShot, Thunder, Escaped, Ignite, Touchdown
};
struct SimEvent {
	Ev type;
	Vec3 pos, to;
	int a = -1, b = -1; // subject, instigator
	float value = 0.0f;
};

struct WindRoad {
	std::vector<Vec3> pts;
	float radius = 170.0f;
};

struct Environment {
	Vec3 sunDir{0.4f, 0.4f, 0.5f};
	Color sun{1.0f, 0.95f, 0.85f};
	float sunPower = 1.0f;
	Color zenith{0.16f, 0.30f, 0.55f}, horizon{0.65f, 0.72f, 0.80f}, fog{0.65f, 0.72f, 0.80f};
	Color water{0.02f, 0.09f, 0.11f};
	float haze = 24000.0f;      // distance at which fog reaches 63 %
	float cloudCover = 0.4f, cloudBase = 2400.0f, cloudTop = 3400.0f;
	float night = 0.0f;         // 0..1, lights windows and stars
	float rain = 0.0f, storm = 0.0f, heat = 0.0f;
	float exposure = 1.0f;
	float hour = 12.0f;
	float air = 0.75f;          // how far the colours follow real air rather than the palette above
};

struct Difficulty {
	const char* name;
	float damageTaken, aim, missileTurn, aggression;
	int missileTokens, gunTokens, flakTokens; // how many may fire accurately at once
	bool softFloor;                           // assisted flight pulls out of dives by itself
};
const Difficulty& difficulty(int level); // 0..2

struct PilotInput {
	float pitch = 0.0f, roll = 0.0f, yaw = 0.0f; // -1..1: nose up, right wing down, nose right
	float accelerate = 0.0f, brake = 0.0f;       // 0..1
	bool gun = false, dart = false, special = false, flare = false, nextTarget = false;
};

struct LockSlot {
	int target = -1;
	float progress = 0.0f;
	bool locked() const { return progress >= 1.0f; }
};

// Weapons and sensors that only the player has.
struct PlayerKit {
	int frame = 0;
	int darts = 60, special = 20, flares = 4;
	float rail[2] = {0.0f, 0.0f};       // seconds until reloaded
	float specialReload = 0.0f, flareCool = 0.0f;
	int target = -1;
	LockSlot dart;                       // lock for the standard missile
	std::vector<LockSlot> volley;        // simultaneous locks for the special
	int railNext = 0;
	bool gunning = false;
	float hurtFlash = 0.0f, grace = 0.0f;
	int incoming = 0;                    // enemy missiles tracking the player
	float incomingDist = 1e9f;
	bool pullUp = false, inWind = false;
	Vec3 bombImpact;
	bool dartHeld = false, specialHeld = false, flareHeld = false, targetHeld = false;
	bool assisted = true;
	// On the wheels
	bool grounded = false, rolledOut = false, bump = false; // rolling; slowing down after a landing; on grass
	bool safe = false;                   // weapons locked: taxiing, or on the way home
	float gear = 0.0f, gearWant = 0.0f;  // 1 = down
	float noseUp = 0.0f, climbOut = 0.0f, touchSink = 0.0f;
	Vec2 tilt;                           // slope of the ground under the wheels: along the aircraft, and to its right
	int footing = 0;                     // what lies ahead of lowered wheels: 0 nothing near, 1 good, 2 too steep, 3 water, 4 something solid
	int kills = 0, score = 0, shots = 0, hits = 0;
	float damageTaken = 0.0f;
};

class World {
public:
	Scenery scenery;
	Environment env;
	Rng rng{1};
	float time = 0.0f;
	float areaRadius = 21000.0f;
	std::vector<Unit> units;
	std::vector<Missile> missiles;
	std::vector<Bullet> bullets;
	std::vector<SimEvent> events; // everything that happened during the last step
	std::vector<WindRoad> windRoads;
	PlayerKit kit;
	Traffic traffic;             // others who take off from the base
	int playerId = -1;
	int level = 1;               // difficulty index
	bool playerImmortal = false; // demo flights and tests
	struct Strip { bool on = false; Vec3 aim; float yaw = 0.0f, slope = 0.055f, run = 1200.0f; } strip; // the runway to land on: place, heading, glide path, and how far along one may still touch down
	bool crashed = false;        // the player flew into something rather than being shot down

	World() { units.reserve(512); }
	void reset(uint32_t seed);
	void step(float dt, const PilotInput& in);

	// Spawning
	Unit& spawn(TypeId type, const Vec3& pos, float yaw, Team team = Team::Authority);
	Unit& spawnPlayer(int frame, const Vec3& pos, float yaw);
	Unit& attach(int parent, TypeId type, const Vec3& mount, const Quat& mountRot, Team team = Team::Authority);
	// Places a ground unit on the terrain.
	Unit& place(TypeId type, float x, float y, float yaw, Team team = Team::Authority);

	Unit* get(int id) { return id >= 0 && id < static_cast<int>(units.size()) ? &units[static_cast<size_t>(id)] : nullptr; }
	const Unit* get(int id) const { return id >= 0 && id < static_cast<int>(units.size()) ? &units[static_cast<size_t>(id)] : nullptr; }
	Unit* live(int id) { Unit* u = get(id); return u && u->alive ? u : nullptr; }
	const Unit* live(int id) const { const Unit* u = get(id); return u && u->alive ? u : nullptr; }
	Unit& player() { return units[static_cast<size_t>(playerId)]; }
	const Unit& player() const { return units[static_cast<size_t>(playerId)]; }
	bool hasPlayer() const { return playerId >= 0; }
	const AirframeSpec& spec() const { return airframe(kit.frame); }

	void damage(Unit& u, float amount, int by);
	void destroy(Unit& u, int by, bool credit = true);
	void remove(Unit& u) { u.alive = false; u.gone = true; }
	void clearTeam(Team t);
	int countAlive(Team t, bool objectivesOnly = false) const;
	int countAlive(TypeId t) const;
	void emit(Ev type, const Vec3& pos, int a = -1, int b = -1, float value = 0.0f, const Vec3& to = Vec3());
	Missile& launch(Ordnance kind, const Unit& from, const Vec3& pos, const Vec3& dir, int target);
	void eject(Missile& m, const Unit& from, const Vec3& push, float seconds);
	void selectTarget(int id) { kit.target = id; kit.dart = LockSlot(); }
	float dartRange() const { return 2700.0f; }
	float specialRange() const;
	float groundAt(const Vec3& p) const { return scenery.obstacle(p.x, p.y); }
	void resupply(float repair);
	float wheelsAt(const Vec3& p, bool* paved = nullptr) const; // the ground under the wheels, paving included
	float stance() const;        // how high the aircraft stands on them
	float liftSpeed() const;     // when it can leave the ground
	Vec2 onStrip(const Vec3& p) const;       // metres to the place of touch-down, and to the right of the middle line
	bool approaching(const Unit& u) const;
	bool settling(const Unit& u) const; // wheels down, slow and low, away from the runway
	bool wetAt(const Vec3& p) const { return scenery.terrain.hasWater() && scenery.terrain.surface(p.x, p.y) <= scenery.terrain.waterLevel() + 0.05f; }
	Vec2 slopeAt(const Vec3& p, float yaw) const; // rise per metre ahead, and to the right
	int footingAt(const Vec3& p, float yaw) const; // as PlayerKit::footing   // in front of that runway, low, and pointing at it

private:
	int nextMissileId = 1;
	float thunderTime = 4.0f;
	bool recoveryNeeded(const Unit& u, float margin) const;
	void flyPlayer(Unit& u, const PilotInput& in, float dt);
	void rollPlayer(Unit& u, const PilotInput& in, float dt);
	void settle(const Unit& u, const PilotInput& in, float climb, float& climbWant, float& bankWant) const;
	bool touchDown(Unit& u);
	void moveWheels(const Unit& u, float dt);
	void fightPlayer(Unit& u, const PilotInput& in, float dt);
	void updateLocks(Unit& u, float dt);
	void cycleTarget();
	void autoTarget();
	void think(Unit& u, float dt);
	void thinkFighter(Unit& u, float dt);
	void thinkEmplaced(Unit& u, float dt);
	void steer(Unit& u, Vec3 dir, float wantSpeed, float dt, float turnScale = 1.0f);
	int pickFoe(const Unit& u) const;
	void shoot(Unit& u, const Vec3& muzzle, const Vec3& dir, float speed, float damageAmount, float spread);
	void stepMissiles(float dt);
	void stepBullets(float dt);
	void blast(const Vec3& pos, float radius, float amount, Team by, int owner);
	bool missileTokenFree() const;
	void hurtPlayer(float amount, const Vec3& from, int by);
};

float segmentDistance(const Vec3& a0, const Vec3& a1, const Vec3& b0, const Vec3& b1);

} // namespace sg
