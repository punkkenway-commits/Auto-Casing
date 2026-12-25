// Wave function collapse. Every cell of a grid starts as all tiles at once. The most certain cell is
// settled at random, what no longer fits is struck out around it, and so on until every cell is one tile
// and all neighbours match along their edges.
#pragma once

#include <vector>

#include "SgMath.h"

namespace sg {

struct WaveTile {
	uint8_t side[4] = {0, 0, 0, 0}; // what the edges carry: +X, +Y, -X, -Y; only equal edges meet
	float edge = 1.0f, core = 1.0f; // how likely it is at the edge and in the middle of the picture
	int kind = 0, turn = 0;         // for the reader of the result; quarter turns from +X to +Y
};

class WaveField {
public:
	WaveField(std::vector<WaveTile> tiles, int wide, int tall, uint32_t seed); // at most 64 tiles
	// Adds a tile in each of its different quarter turns.
	static void addTurns(std::vector<WaveTile>& tiles, const WaveTile& t);

	void lean(int x, int y, float core) { middle[at(x, y)] = core; }    // 0..1, picks between `edge` and `core`
	void allow(int x, int y, uint64_t which) { first[at(x, y)] &= which; } // before solving
	void leaveOut(int x, int y) { gone[at(x, y)] = true; }               // no tile here, and nothing asked of the neighbours
	bool solve();                                                       // false if no arrangement was found

	bool used(int x, int y) const { return x >= 0 && y >= 0 && x < nx && y < ny && !gone[at(x, y)]; }
	const WaveTile& tile(int x, int y) const { return set[static_cast<size_t>(result[at(x, y)])]; }
	int repairs() const { return mended; }

private:
	std::vector<WaveTile> set;
	int nx, ny, mended = 0;
	Rng rng;
	std::vector<uint64_t> first, open; // tiles allowed at the start and still possible
	std::vector<float> middle;
	std::vector<bool> gone;
	std::vector<int> result;
	std::vector<uint64_t> fits[4];     // by direction and tile: which tiles may stand next to it

	size_t at(int x, int y) const { return static_cast<size_t>(y * nx + x); }
	bool spread(std::vector<int>& changed, int& stuck);
	float doubt(size_t cell);
	void mend(int cell, int reach, std::vector<int>& changed);
};

} // namespace sg
