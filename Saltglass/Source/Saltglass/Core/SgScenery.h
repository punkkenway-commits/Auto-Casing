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
	float seen = 0.0f; // not drawn from further away; 0: always drawn
	enum class Lies : uint8_t { Up, Flat, Painted } lies = Lies::Up; // things that stand; paving, which needs no shadow; paint, a finger above what it lies on
};

// Axis-aligned building volume used for crashes.
struct BoxCollider {
	float x = 0.0f, y = 0.0f, hx = 1.0f, hy = 1.0f, top = 10.0f;
};

// Where things are on an air base, in its own axes: X along the runway, Y towards the apron.
struct AirField {
	static constexpr float kTaxi = 130.0f; // the middle of the taxiway
	Vec2 at;
	bool north = false, large = true;
	float level = 0.0f, half = 1200.0f, reach = 520.0f, back = 380.0f;
	struct Stand { ModelId id; Vec3 pos; float yaw; }; // pos: on the ground, in world axes
	std::vector<Stand> stands; // parked aircraft
	std::vector<ModelId> fleet; // the aircraft that live here
	int links = 5; // ways between taxiway and runway
	float link(int k) const { return lerpf(-half + 18.0f, half - 18.0f, static_cast<float>(k) / static_cast<float>(links - 1)); }
	Vec3 turned(const Vec3& v, bool inwards = false) const { const Quat q = yawRotation(north ? kPi * 0.5f : 0.0f); return inwards ? q.unrotate(v) : q.rotate(v); }
	Vec3 local(const Vec3& p) const { return turned({p.x - at.x, p.y - at.y, p.z - level}, true); }
	Vec3 world(const Vec3& p) const { return turned(p) + Vec3(at.x, at.y, level); }
	float deck(float x, float y) const; // height of the paving above the ground, negative on grass
};

enum class CityStyle : uint8_t { Harbour, Authority, Village };

class Scenery {
public:
	Terrain terrain;
	std::vector<StaticChunk> chunks;
	std::vector<BoxCollider> boxes;
	struct Street { Vec3 a, b; };
	std::vector<Street> streets; // middle lines, for lamps and checks
	std::vector<AirField> fields;
	std::vector<BoxCollider> yards; // ground that belongs to an air base; nothing grows there

	void reset(const TerrainDesc& d) { terrain.setup(d); chunks.clear(); boxes.clear(); streets.clear(); yards.clear(); fields.clear(); lots = Lots(); }

	// Streets, rows, yards and towers, fitted together by wave function collapse.
	void city(const Vec2& centre, float radius, float maxHeight, uint32_t seed, CityStyle style);
	void trees(const Vec2& centre, float radius, int count, uint32_t seed, float size = 1.0f);
	void rocks(const Vec2& centre, float radius, int count, uint32_t seed, float size, const Color& c);
	// Runway, apron, hangars and tower on level ground; the runway lies east to west, or north to south.
	void airbase(const Vec2& centre, bool north, float len, const std::vector<ModelId>& fleet, uint32_t seed);
	void pier(const Vec2& a, const Vec2& b, float width, float top);
	void platform(const Vec2& centre, float radius, float top);
	void wreck(const Vec2& pos, float yaw, float roll, float sink, float scale, uint32_t seed);
	void rail(const Vec2& a, const Vec2& b);
	void bridge(const Vec3& a, const Vec3& b, float width);
	void model(ModelId id, const Vec3& pos, float yaw, float scale = 1.0f);

	// Height of the tallest solid thing under a point, buildings included.
	float obstacle(float x, float y) const;
	const AirField* fieldAt(float x, float y) const; // the base this place belongs to, or null

private:
	// Which volumes stand over each square of ground, so that a look-up touches only a few.
	struct Lots {
		size_t known = 0;
		float x0 = 0.0f, y0 = 0.0f;
		int nx = 0, ny = 0;
		std::vector<int> start, item;
	};
	mutable Lots lots;
	void sortLots() const;

	StaticChunk& chunk(const Vec3& origin) {
		chunks.emplace_back();
		chunks.back().origin = origin;
		return chunks.back();
	}
};

} // namespace sg
