// Deterministic gradient noise used for terrain, clouds and scatter.
#pragma once

#include "SgMath.h"

namespace sg {

inline float latticeHash(int x, int y, uint32_t seed) {
	const uint32_t h = hash32(static_cast<uint32_t>(x) * 374761393U + static_cast<uint32_t>(y) * 668265263U + seed * 2246822519U);
	return static_cast<float>(h >> 8) * (1.0f / 16777216.0f);
}

// Gradient noise in roughly [-1, 1].
inline float noise2(float x, float y, uint32_t seed) {
	const float fx = std::floor(x), fy = std::floor(y);
	const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
	const float dx = x - fx, dy = y - fy;
	const float u = dx * dx * dx * (dx * (dx * 6.0f - 15.0f) + 10.0f);
	const float v = dy * dy * dy * (dy * (dy * 6.0f - 15.0f) + 10.0f);
	auto corner = [&](int cx, int cy) {
		static const float gx[8] = {1.0f, 0.7071f, 0.0f, -0.7071f, -1.0f, -0.7071f, 0.0f, 0.7071f};
		static const float gy[8] = {0.0f, 0.7071f, 1.0f, 0.7071f, 0.0f, -0.7071f, -1.0f, -0.7071f};
		const uint32_t h = hash32(static_cast<uint32_t>(ix + cx) * 374761393U + static_cast<uint32_t>(iy + cy) * 668265263U + seed * 2246822519U) & 7U;
		return gx[h] * (dx - static_cast<float>(cx)) + gy[h] * (dy - static_cast<float>(cy));
	};
	return 1.55f * lerpf(lerpf(corner(0, 0), corner(1, 0), u), lerpf(corner(0, 1), corner(1, 1), u), v);
}

inline float fbm2(float x, float y, int octaves, uint32_t seed, float gain = 0.5f, float lacunarity = 2.03f) {
	float sum = 0.0f, amp = 1.0f, norm = 0.0f;
	for (int i = 0; i < octaves; ++i) {
		sum += amp * noise2(x, y, seed + static_cast<uint32_t>(i) * 17U);
		norm += amp;
		amp *= gain;
		// Rotate between octaves to hide the lattice.
		const float nx = (x * 0.8f - y * 0.6f) * lacunarity, ny = (x * 0.6f + y * 0.8f) * lacunarity;
		x = nx; y = ny;
	}
	return sum / norm;
}

// Sharp-crested mountains, 0..1.
inline float ridged2(float x, float y, int octaves, uint32_t seed) {
	float sum = 0.0f, amp = 0.5f, prev = 1.0f, norm = 0.0f;
	for (int i = 0; i < octaves; ++i) {
		float n = 1.0f - std::fabs(noise2(x, y, seed + static_cast<uint32_t>(i) * 31U));
		n = n * n * prev;
		sum += n * amp;
		norm += amp;
		prev = saturate(n * 1.6f);
		amp *= 0.5f;
		const float nx = (x * 0.8f - y * 0.6f) * 2.07f, ny = (x * 0.6f + y * 0.8f) * 2.07f;
		x = nx; y = ny;
	}
	return sum / norm;
}

// Distance to the nearest jittered cell point and to the nearest cell border.
inline void cellular2(float x, float y, uint32_t seed, float& f1, float& f2) {
	const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
	f1 = f2 = 9.0f;
	for (int j = -1; j <= 1; ++j)
		for (int i = -1; i <= 1; ++i) {
			const float px = static_cast<float>(ix + i) + 0.15f + 0.7f * latticeHash(ix + i, iy + j, seed);
			const float py = static_cast<float>(iy + j) + 0.15f + 0.7f * latticeHash(ix + i, iy + j, seed + 7U);
			const float d = std::sqrt((px - x) * (px - x) + (py - y) * (py - y));
			if (d < f1) { f2 = f1; f1 = d; } else if (d < f2) f2 = d;
		}
}

} // namespace sg
