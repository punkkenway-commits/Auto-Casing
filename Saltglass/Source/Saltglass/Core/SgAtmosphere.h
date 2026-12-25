// The colour of the sky. Sunlight is scattered by air (Rayleigh: blue far more than red), by haze (Mie:
// mostly forwards) and dimmed by ozone, once or many times over. The result is kept in a table by
// direction, together with everything needed to light a surface with that sky (image-based lighting).
#pragma once

#include <vector>

#include "SgWorld.h"

namespace sg {

class Atmosphere {
public:
	// One picture of the sky per roughness, from a mirror to fully matt, stacked in one table.
	// Across: sine of half the angle away from the sun, sideways. Up: 0.5 + 0.5 * sign(z) * sqrt(|z|).
	static constexpr int kWide = 64, kTall = 64, kSlices = 6;

	// Works out the sky for a light, and moves its palette (zenith, horizon, fog) towards what the air does.
	// `ground` is what lies below: its colour lights things from underneath.
	void settle(Environment& e, const Color& ground);

	const std::vector<Color>& table() const { return texels; } // kWide x (kTall * kSlices), first row lowest
	// Light arriving at a matt surface from all around, by its normal: nine spherical harmonics.
	const Color* harmonics() const { return sh; }
	const Color& below() const { return groundLight; }
	uint32_t serial() const { return count; }

	Color look(const Vec3& d, float rough = 0.0f) const;
	Color ambient(const Vec3& n) const;

private:
	std::vector<Color> texels;
	Color sh[9];
	Color groundLight;
	Vec3 sunDir{1.0f, 0.0f, 0.0f};
	uint32_t count = 0;
};

} // namespace sg
