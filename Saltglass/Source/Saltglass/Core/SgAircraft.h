// Real military aircraft, modelled from their published dimensions. The markings are the game's own.
#pragma once

#include "SgModels.h"

namespace sg {

struct AircraftMeshes {
	MeshData body;               // the airframe without its moving parts
	std::vector<MeshData> parts; // one per ModelInfo::parts, around the hinge
	MeshData distant;                // everything in one piece and with few triangles
	ModelInfo info;
};
// False if the model is not an aircraft of this file.
// What is published about the real aircraft, in metres. The makers of the Su-57 and the S-70 have given
// no official sizes; those are estimates.
struct AircraftFacts {
	float length = 0.0f, span = 0.0f, height = 0.0f;
	bool estimated = false;
};
AircraftFacts aircraftFacts(ModelId id);

bool buildAircraft(ModelId id, AircraftMeshes& out);

// Weapons with the nose pointing forward and the centre of the body at the origin.
enum class Store : uint8_t { Aim9, Aim120, Meteor, R73, R77, R33, Jdam, Tank, R60, Fab500, Kab500, Kh101, B8, Drop800, Aim54, Kh31, R3, R24, R40, Magic, Super530, Mica, Aim7, Agm65 };
void buildStore(MeshBuilder& b, Store s, const Vec3& centre);

} // namespace sg
