// Static world: terrain plus baked props. Props are merged into chunks so either renderer can draw a
// whole district in one call.
#pragma once

#include <vector>

#include "SgModels.h"
#include "SgTerrain.h"

namespace sg {

struct StaticChunk {
	MeshData mesh; // relative to origin
	Vec3 origin;
};

// Axis-aligned building volume used for crashes.
struct BoxCollider {
	float x = 0.0f, y = 0.0f, hx = 1.0f, hy = 1.0f, top = 10.0f;
};

enum class CityStyle : uint8_t { Harbour, Authority, Village };

class Scenery {
public:
	Terrain terrain;
	std::vector<StaticChunk> chunks;
	std::vector<BoxCollider> boxes;

	void reset(const TerrainDesc& d) { terrain.setup(d); chunks.clear(); boxes.clear(); }

	void city(const Vec2& centre, float radius, float maxHeight, uint32_t seed, CityStyle style);
	void trees(const Vec2& centre, float radius, int count, uint32_t seed, float size = 1.0f);
	void rocks(const Vec2& centre, float radius, int count, uint32_t seed, float size, const Color& c);
	void runway(const Vec2& centre, float yaw, float len, float width);
	void pier(const Vec2& a, const Vec2& b, float width, float top);
	void platform(const Vec2& centre, float radius, float top);
	void wreck(const Vec2& pos, float yaw, float roll, float sink, float scale, uint32_t seed);
	void rail(const Vec2& a, const Vec2& b);
	void bridge(const Vec3& a, const Vec3& b, float width);
	void model(ModelId id, const Vec3& pos, float yaw, float scale = 1.0f);

	// Height of the tallest solid thing under a point, buildings included.
	float obstacle(float x, float y) const;

private:
	StaticChunk& chunk(const Vec3& origin) {
		chunks.emplace_back();
		chunks.back().origin = origin;
		return chunks.back();
	}
};

} // namespace sg
