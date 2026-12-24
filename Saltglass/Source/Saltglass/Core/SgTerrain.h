// Procedural landscapes. Height is an analytic function of position, so gameplay collision and the
// rendered mesh always agree and any region can be built at any level of detail.
#pragma once

#include <vector>

#include "SgMesh.h"
#include "SgNoise.h"

namespace sg {

enum class Biome : uint8_t { Coast, CloudPeaks, SaltFlat, Canyon, Archipelago, OpenSea, StormGlass };

struct FlatZone {
	Vec2 c;
	float radius = 500.0f, falloff = 400.0f, height = 8.0f;
};

struct TerrainDesc {
	Biome biome = Biome::Coast;
	uint32_t seed = 1;
	std::vector<FlatZone> flats;
	std::vector<Vec3> canyon; // x, y, half width
	std::vector<Vec3> focus;  // x, y, radius kept in fine detail
};

struct TileDesc {
	float x = 0.0f, y = 0.0f, size = 1000.0f; // minimum corner and edge length
};

class Terrain {
public:
	static constexpr float kExtent = 48000.0f; // half size of the detailed area
	static constexpr int kCells = 32;

	void setup(const TerrainDesc& d);
	const TerrainDesc& desc() const { return td; }
	bool hasWater() const { return waterOn; }
	float waterLevel() const { return waterZ; }

	float height(float x, float y) const;
	// What an aircraft would hit: ground or water, whichever is higher.
	float surface(float x, float y) const { const float h = height(x, y); return waterOn ? std::max(h, waterZ) : h; }
	Vec3 normal(float x, float y, float step = 20.0f) const;
	Paint shade(float x, float y, float h, const Vec3& n) const;

	const std::vector<TileDesc>& tiles() const { return tileList; }
	void buildTile(const TileDesc& t, MeshData& out) const;
	void buildWater(MeshData& out) const;
	// Signed distance to the canyon wall (negative inside); large when there is no canyon.
	float canyonDistance(float x, float y) const;

private:
	TerrainDesc td;
	std::vector<TileDesc> tileList;
	bool waterOn = false;
	float waterZ = 0.0f;

	float rawHeight(float x, float y) const;
	void split(float x, float y, float size, float minSize);
};

} // namespace sg
