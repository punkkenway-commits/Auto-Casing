// Every model in the game, generated from code. The aircraft are real types (SgAircraft.cpp); ships,
// machines and buildings are original to SALTGLASS.
#pragma once

#include <vector>

#include "SgMesh.h"

namespace sg {

enum class ModelId : uint16_t {
	None = 0,
	// Aircraft
	F16C, Typhoon, F15E, F22A, Su57, S70, MiG29, MiG31, Tu95, Su35, Su25, B2, F14, Su34,
	MiG25, MiG23, MirageF1, MiG21, Su24, Mirage2000, Rafale, F18, F35, A10, F4, Gripen,
	// Lantern Flight
	Perennial,
	// Corridor Authority
	Ledger, LedgerEngine, LedgerCore,
	Turret, FlakGun, SamTruck, RadarDish, Crawler, TrainEngine, TrainCar, SiegeCar,
	Corvette, Cruiser, Tanker,
	ClampTower, Crane, TollSpire, JammerMast, RelayTower, FuelTank, VaultTower, Governor, Searchlight,
	// Ordnance and shared pieces
	Aim9, Aim120, Meteor, R73, R77, R33, Gbu31, R60, Fab500, Kab500, Kh101, Aim54, Kh31, R3, R24, R40, Magic, Super530, Mica, Aim7, Agm65, MissileWrit, Flame, HangarFloor, Lighthouse,
	Count
};

constexpr float kFlameRoom = 16.0f; // the exhaust has room for 16 nozzle radii (buildFlame and the flame shaders)

// Pieces of aircraft that move. They are models of their own, numbered after the ones above.
enum class Drive : uint8_t {
	Elevator, Rudder, Flap, Propeller,
	Leg, LegDoor, LegWell,    // landing gear: a leg folds away behind its doors
	BayDoor,                  // the main weapon bay
	SideDoor, SideWell,       // small bays for short-range missiles
	Nozzle, Stick, Lever,     // exhaust, control stick, throttle
	Sweep,                    // a wing that swings back at speed
	Head                      // of a pilot
};
struct ModelPart {
	Vec3 hinge, axis;
	Drive drive = Drive::Flap;
	float pitch = 0.0f, roll = 0.0f, yaw = 0.0f; // radians of turn for full stick; a propeller has its speed in `roll`
	float swing = 0.0f;                          // radians of turn when a leg is folded, a door open, a nozzle wide, a throttle pushed or a wing swept back
	float grow = 0.0f;                           // how much wider a round nozzle gets
	ModelId model = ModelId::None;
};
// What the moving parts of an aircraft are doing.
struct Pose {
	Vec3 stick;                               // pitch, roll and yaw, each -1..1
	float gear = 0.0f;                        // 0 folded away, 1 down
	float bay = 0.0f, side = 0.0f;            // 0 closed, 1 open
	float throttle = 0.0f;                    // -1..1
	float turn = 0.0f;                        // seconds, for propellers
	float sweep = 0.0f;                       // 0 wings spread, 1 swept back
	// Position, rotation and size of a part relative to the aircraft. False while the part cannot be seen.
	bool place(const ModelPart& p, Vec3& pos, Quat& rot, Vec3& scale) const;
};

struct ModelInfo {
	std::vector<Vec3> nozzles;
	std::vector<Vec3> wingtips;
	std::vector<Vec3> rails;  // where short-range missiles leave
	std::vector<Vec3> racks;  // where the heavy ones leave, for aircraft with a weapon bay
	Vec3 gun{6.0f, 0.0f, 0.0f};
	Vec3 eye{3.0f, 0.0f, 1.0f};
	float nozzleRadius = 0.5f;
	Vec2 sight;             // the head-up display as the pilot sees it: half its width, and its top above the line of flight, radians; 0: none
	bool reheat = true;     // has afterburners
	float vectoring = 0.0f; // how far the exhaust turns with the elevators, radians
	float radius = 8.0f; // bounding radius of the mesh
	std::vector<ModelPart> parts;
	float ground = 0.0f; // height of the ground below an aircraft on its wheels
	ModelId distant = ModelId::None; // one light mesh for a distant aircraft
};

constexpr int kAircraftModels = 26, kPartsEach = 40;
constexpr int kModelTotal = static_cast<int>(ModelId::Count) + kAircraftModels * (kPartsEach + 1);
constexpr bool isAircraft(ModelId id) { return id >= ModelId::F16C && id <= ModelId::Gripen; }

// How far swing wings are swept back at a speed in m/s.
inline float sweepAt(float speed) { return smoothstep(215.0f, 400.0f, speed); }

const char* modelName(ModelId id);
void buildModel(ModelId id, MeshData& out);
// Mesh and metadata are built on first use and cached. Call from the game thread only.
const MeshData& modelMesh(ModelId id);
const ModelInfo& modelInfo(ModelId id);

namespace palette {
extern const Color ivory, saffron, teal, deepTeal, vermilion, slate, iron, gunmetal, canvas, leaf, sand, lamp, black, rust, concrete;
}

} // namespace sg
