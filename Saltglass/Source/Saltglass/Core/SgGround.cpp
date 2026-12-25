#include "SgGround.h"

#include "SgNoise.h"

namespace sg {

namespace {
int wrap(int v, int n) { return ((v % n) + n) % n; }

// Smooth noise on a lattice of `n` cells that meets itself at the edges; 0..1.
float smooth(float u, float v, int n, uint32_t seed) {
	const float x = u * static_cast<float>(n), y = v * static_cast<float>(n);
	const int i = static_cast<int>(std::floor(x)), j = static_cast<int>(std::floor(y));
	const float a = smooth01(x - static_cast<float>(i)), b = smooth01(y - static_cast<float>(j));
	auto at = [&](int p, int q) { return latticeHash(wrap(p, n), wrap(q, n), seed); };
	return lerpf(lerpf(at(i, j), at(i + 1, j), a), lerpf(at(i, j + 1), at(i + 1, j + 1), a), b);
}
float layered(float u, float v, int n, int octaves, uint32_t seed) {
	float sum = 0.0f, amp = 0.5f, all = 0.0f;
	for (int k = 0; k < octaves; ++k, amp *= 0.55f) {
		sum += amp * smooth(u, v, n << k, seed + static_cast<uint32_t>(k));
		all += amp;
	}
	return sum / all;
}
// Distances to the nearest two of n x n scattered points, in cells.
void scattered(float u, float v, int n, uint32_t seed, float& f1, float& f2, float& pick) {
	const float x = u * static_cast<float>(n), y = v * static_cast<float>(n);
	const int i = static_cast<int>(std::floor(x)), j = static_cast<int>(std::floor(y));
	f1 = f2 = 9.0f;
	pick = 0.0f;
	for (int q = j - 1; q <= j + 1; ++q)
		for (int p = i - 1; p <= i + 1; ++p) {
			const int a = wrap(p, n), b = wrap(q, n);
			const float dx = static_cast<float>(p) + 0.1f + 0.8f * latticeHash(a, b, seed) - x, dy = static_cast<float>(q) + 0.1f + 0.8f * latticeHash(a, b, seed + 9U) - y;
			const float d = std::sqrt(dx * dx + dy * dy);
			if (d < f1) { f2 = f1; f1 = d; pick = latticeHash(a, b, seed + 5U); } else if (d < f2) f2 = d;
		}
}
} // namespace

std::vector<uint8_t> groundTexture(int size) {
	std::vector<uint8_t> out(static_cast<size_t>(size * size * 4));
	auto byte = [](float v) { return static_cast<uint8_t>(saturate(v) * 255.0f + 0.5f); };
	for (int j = 0; j < size; ++j)
		for (int i = 0; i < size; ++i) {
			const float u = (static_cast<float>(i) + 0.5f) / static_cast<float>(size), v = (static_cast<float>(j) + 0.5f) / static_cast<float>(size);
			uint8_t* p = &out[static_cast<size_t>(j * size + i) * 4];
			float f1, f2, pick;

			// Sand: ripples that bend, with grain and a few stones.
			const float bend = layered(u, v, 4, 3, 11), ripple = 0.5f + 0.5f * std::sin(kTau * (9.0f * v + 3.0f * u + 1.7f * bend));
			scattered(u, v, 20, 31, f1, f2, pick);
			const float stone = pick > 0.86f ? smoothstep(0.30f, 0.12f, f1) : 0.0f;
			p[0] = byte(0.26f + 0.30f * ripple * smoothstep(0.25f, 0.65f, bend) + 0.30f * layered(u, v, 32, 3, 17) + 0.35f * stone);

			// Plants: round tufts of different height, thicker in some places.
			float tufts = 0.0f;
			for (int k = 0; k < 3; ++k) {
				scattered(u, v, 11 << k, 51U + static_cast<uint32_t>(k) * 7U, f1, f2, pick);
				tufts = std::max(tufts, smoothstep(0.62f, 0.05f, f1) * (0.45f + 0.55f * pick) * (k == 0 ? 1.0f : (k == 1 ? 0.78f : 0.55f)));
			}
			p[1] = byte(0.12f + 0.62f * tufts + 0.34f * layered(u, v, 6, 5, 61));

			// Rock: ledges and a rough face, crossed by a few cracks.
			const float wu = u + 0.09f * (layered(u, v, 5, 4, 71) - 0.5f), wv = v + 0.09f * (layered(u, v, 5, 4, 75) - 0.5f);
			scattered(wu, wv, 5, 81, f1, f2, pick);
			const float crack = lerpf(1.0f, smoothstep(0.0f, 0.07f, f2 - f1), smoothstep(0.45f, 0.62f, layered(u, v, 4, 2, 79)));
			const float rough = layered(wu, wv, 7, 6, 95), ledge = 1.0f - std::fabs(2.0f * layered(wu, wv, 9, 4, 99) - 1.0f);
			p[2] = byte((0.10f + 0.12f * pick + 0.85f * rough * rough * 1.3f + 0.42f * (ledge * ledge - 0.45f)) * (0.55f + 0.45f * crack));

			// Snow and salt: soft drifts with a crust that has cracked into plates.
			scattered(u, v, 5, 101, f1, f2, pick);
			const float ridge = smoothstep(0.10f, 0.0f, f2 - f1);
			p[3] = byte(0.42f + 0.22f * (layered(u, v, 3, 3, 111) - 0.5f) + 0.36f * ridge + 0.20f * (layered(u, v, 40, 3, 121) - 0.5f));
		}
	return out;
}

} // namespace sg
