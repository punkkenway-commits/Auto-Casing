// Close-up patterns of the ground, one per channel: sand ripples, plants, rock, and snow or salt crust.
// The picture repeats without a seam. The shaders mix the channels by the weights of the four layers.
#pragma once

#include <cstdint>
#include <vector>

namespace sg {

std::vector<uint8_t> groundTexture(int size); // size x size x RGBA; size is a power of two

} // namespace sg
