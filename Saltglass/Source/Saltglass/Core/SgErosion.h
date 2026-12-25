// Hydraulic erosion. Thousands of raindrops run down a height field; each picks up soil where it speeds
// up and lays it down where it slows, which carves gullies and river beds and builds fans at their feet.
#pragma once

#include <vector>

#include "SgMath.h"

namespace sg {

struct HeightGrid {
	int nx = 0, ny = 0;
	float cell = 50.0f;       // metres between points
	std::vector<float> h;     // metres, row by row
	std::vector<float> flow;  // how much water has passed
	std::vector<float> silt;  // metres of soil laid down (positive) or taken away (negative)
};

struct RainRules {
	int drops = 100000;
	int life = 44;            // steps of one cell each
	float inertia = 0.10f;    // how far a drop keeps its direction
	float capacity = 5.0f;    // soil carried per unit of slope, speed and water
	float take = 0.32f, lay = 0.28f; // share of the difference picked up or dropped in one step
	float evaporate = 0.022f;
	float gravity = 3.0f;
	float seaLevel = -1e9f;   // drops end here
	uint32_t seed = 1;
};

void rainOn(HeightGrid& g, const RainRules& rules);

} // namespace sg
