// Geometry clipmaps: the ground is a nest of square grids around the camera, each twice as coarse and
// twice as wide as the one inside it. When the camera moves, a grid slides by whole cells and only the
// strip that comes into view is worked out; the store wraps round, so nothing is copied. Towards its rim
// a grid takes on the shape of the next coarser one, so the nest has no cracks and no sudden steps.
#pragma once

#include <vector>

#include "SgTerrain.h"

namespace sg {

struct LandVertex {
	Vec3 p; // relative to the centre of the level
	Vec3 n;
	GroundMix mix;
};

class Clipmap {
public:
	static constexpr int kLevels = 8;
	static constexpr int kHalf = 96;          // cells from the centre to the rim
	static constexpr int kSide = 2 * kHalf + 1; // vertices along an edge
	static constexpr float kFinest = 12.0f;   // metres
	static constexpr int kBlocks = 8;         // each level is drawn in blocks of kBlocks x kBlocks, for culling

	struct Level {
		float cell = kFinest;
		int cx = 0, cy = 0;             // the centre, in cells of this level
		std::vector<LandVertex> verts;  // kSide x kSide
		float low = 0.0f, high = 0.0f;  // heights in view
		uint32_t serial = 0;            // increases when the vertices change
		Vec3 centre() const { return {static_cast<float>(cx) * cell, static_cast<float>(cy) * cell, 0.0f}; }
	};
	struct Block {
		int first = 0, count = 0;     // indices
		int i0 = 0, j0 = 0, i1 = 0, j1 = 0; // corners in cells from the centre
	};

	// Works everything out afresh when the landscape is new; otherwise only what the move brings into view.
	void follow(const Terrain& land, uint32_t landSerial, const Vec3& eye);

	const Level& level(int i) const { return grid[i].face; }
	// Shared by all levels: the finest is a full square, the others leave out what the finer one covers.
	static const std::vector<uint32_t>& indices(bool finest);
	static const std::vector<Block>& blocks(bool finest);

private:
	static constexpr int kRim = 2;                       // more heights around, for slopes
	static constexpr int kStore = kSide + 2 * kRim;
	struct Grid {
		Level face;
		std::vector<float> h;        // wraps round: a point keeps its place while it is in view
		std::vector<Vec3> n;
		std::vector<GroundMix> mix;
		bool ready = false;
	};
	Grid grid[kLevels];
	uint32_t known = 0;

	static size_t slot(int ix, int iy) {
		const int x = ((ix % kStore) + kStore) % kStore, y = ((iy % kStore) + kStore) % kStore;
		return static_cast<size_t>(y * kStore + x);
	}
	void fill(const Terrain& land, Grid& g, int ox, int oy, bool all);
	void shape(Grid& g, bool last);
};

} // namespace sg
