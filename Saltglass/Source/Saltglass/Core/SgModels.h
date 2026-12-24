// Every model in the game, generated from code. The designs are original to SALTGLASS.
#pragma once

#include <vector>

#include "SgMesh.h"

namespace sg {

enum class ModelId : uint8_t {
	None = 0,
	// Lantern Flight (player side)
	Tern, Shrike, Heron, Nightjar, Magpie, Perennial,
	// Corridor Authority
	Tithe, Lien, Excise, Escrow, Ledger, LedgerEngine, LedgerCore,
	Turret, FlakGun, SamTruck, RadarDish, Crawler, TrainEngine, TrainCar, SiegeCar,
	Corvette, Cruiser, Tanker,
	ClampTower, Crane, TollSpire, JammerMast, RelayTower, FuelTank, VaultTower, Governor, Searchlight,
	// Ordnance and shared pieces
	MissileDart, MissileVolley, MissileLance, BombHammer, MissileWrit, Flame, HangarFloor, Lighthouse,
	Count
};

struct ModelInfo {
	std::vector<Vec3> nozzles;
	std::vector<Vec3> wingtips;
	std::vector<Vec3> rails;
	Vec3 gun{6.0f, 0.0f, 0.0f};
	Vec3 eye{3.0f, 0.0f, 1.0f};
	float nozzleRadius = 0.5f;
	float radius = 8.0f; // bounding radius of the mesh
};

const char* modelName(ModelId id);
void buildModel(ModelId id, MeshData& out);
// Mesh and metadata are built on first use and cached. Call from the game thread only.
const MeshData& modelMesh(ModelId id);
const ModelInfo& modelInfo(ModelId id);

namespace palette {
extern const Color ivory, saffron, teal, deepTeal, vermilion, slate, iron, gunmetal, canvas, leaf, sand, lamp, black, rust, concrete;
}

} // namespace sg
