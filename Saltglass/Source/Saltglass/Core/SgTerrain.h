// Procedural landscapes. Height is a function of position (noise, then the marks that running water left
// on it), so gameplay collision and the drawn ground always agree at any level of detail.
#pragma once

#include <memory>
#include <vector>

#include "SgErosion.h"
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
};

// The ground is painted with four materials per landscape, mixed by weight.
constexpr int kLayers = 4;
enum class GroundStyle : uint8_t { Sand = 0, Plants = 1, Rock = 2, Snow = 3, Salt = 4 };
struct GroundLayer {
	Color a, b; // patches vary between these two
	float rough = 0.9f;
	GroundStyle style = GroundStyle::Sand;
};
struct GroundMix {
	float w[kLayers] = {1.0f, 0.0f, 0.0f, 0.0f}; // adds up to 1
};

// What erosion left behind on a grid around the place where the sortie is flown.
struct Relief {
	int nx = 0, ny = 0;
	float cell = 50.0f, x0 = 0.0f, y0 = 0.0f; // the first point
	std::vector<float> change;  // metres added to the raw height
	std::vector<uint8_t> map;   // per point: slope normal X and Y, water flow, soil laid down (0.5 = none)
	float sizeX() const { return static_cast<float>(nx) * cell; }
	float sizeY() const { return static_cast<float>(ny) * cell; }
};

class Terrain {
public:
	void setup(const TerrainDesc& d);
	const TerrainDesc& desc() const { return td; }
	uint32_t serial() const { return number; } // another number for every landscape
	Color tone() const;                        // the ground as a whole
	bool hasWater() const { return waterOn; }
	float waterLevel() const { return waterZ; }

	float height(float x, float y) const;
	// What an aircraft would hit: ground or water, whichever is higher.
	float surface(float x, float y) const { const float h = height(x, y); return waterOn ? std::max(h, waterZ) : h; }
	Vec3 normal(float x, float y, float step = 20.0f) const;

	const GroundLayer* layers() const; // kLayers of them
	GroundMix mix(float x, float y, float h, const Vec3& n) const;
	// The slope at a scale of about fifty metres, given the height there. Cheap where water has run.
	Vec3 broadNormal(float x, float y, float h) const;
	const Relief* relief() const { return worn.get(); } // null where no water has run

	void buildWater(MeshData& out) const;
	// Signed distance to the canyon wall (negative inside); large when there is no canyon.
	float canyonDistance(float x, float y) const;

private:
	TerrainDesc td;
	std::shared_ptr<const Relief> worn;
	uint32_t number = 0;
	bool waterOn = false;
	float waterZ = 0.0f;

	float rawHeight(float x, float y) const;
	float levelled(float x, float y, float h) const;
	bool readMap(float x, float y, float out[4]) const; // false outside the worn area
	std::shared_ptr<const Relief> erode() const;
};

} // namespace sg
