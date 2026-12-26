// Every model in the game, generated from code. The aircraft are real types (SgAircraft.cpp); ships,
// machines and buildings are original to SALTGLASS.
#pragma once

#include <vector>

#include "SgMesh.h"

namespace sg {

enum class ModelId : uint8_t {
	None = 0,
	// Aircraft
	F16C, Typhoon, F15E, F22A, Su57, S70, MiG29, MiG31, Tu95, Su35,
	// Lantern Flight
	Perennial,
	// Corridor Authority
	Ledger, LedgerEngine, LedgerCore,
	Turret, FlakGun, SamTruck, RadarDish, Crawler, TrainEngine, TrainCar, SiegeCar,
	Corvette, Cruiser, Tanker,
	ClampTower, Crane, TollSpire, JammerMast, RelayTower, FuelTank, VaultTower, Governor, Searchlight,
	// Ordnance and shared pieces
	Aim9, Aim120, Meteor, R73, R77, R33, Gbu31, MissileWrit, Flame, HangarFloor, Lighthouse,
	Count
};

// Pieces of aircraft that move. They are models of their own, numbered after the ones above.
enum class Drive : uint8_t { Elevator, Rudder, Flap, Propeller, Gear };
struct ModelPart {
	Vec3 hinge, axis;
	Drive drive = Drive::Flap;
	float pitch = 0.0f, roll = 0.0f, yaw = 0.0f; // radians of turn for full stick; a propeller has its speed in `roll`
	ModelId model = ModelId::None;
};

struct ModelInfo {
	std::vector<Vec3> nozzles;
	std::vector<Vec3> wingtips;
	std::vector<Vec3> rails;
	Vec3 gun{6.0f, 0.0f, 0.0f};
	Vec3 eye{3.0f, 0.0f, 1.0f};
	float nozzleRadius = 0.5f;
	float radius = 8.0f; // bounding radius of the mesh
	std::vector<ModelPart> parts;
	float ground = 0.0f; // height of the ground below an aircraft on its wheels
	ModelId distant = ModelId::None; // one light mesh for a distant aircraft
};

constexpr int kAircraftModels = 10, kPartsEach = 14;
constexpr int kModelTotal = static_cast<int>(ModelId::Count) + kAircraftModels * (kPartsEach + 1);
constexpr bool isAircraft(ModelId id) { return id >= ModelId::F16C && id <= ModelId::Su35; }

const char* modelName(ModelId id);
void buildModel(ModelId id, MeshData& out);
// Mesh and metadata are built on first use and cached. Call from the game thread only.
const MeshData& modelMesh(ModelId id);
const ModelInfo& modelInfo(ModelId id);

namespace palette {
extern const Color ivory, saffron, teal, deepTeal, vermilion, slate, iron, gunmetal, canvas, leaf, sand, lamp, black, rust, concrete;
}

} // namespace sg
