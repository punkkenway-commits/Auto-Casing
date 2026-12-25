#include "SgErosion.h"

namespace sg {

void rainOn(HeightGrid& g, const RainRules& rules) {
	const size_t cells = static_cast<size_t>(g.nx) * static_cast<size_t>(g.ny);
	g.flow.assign(cells, 0.0f);
	g.silt.assign(cells, 0.0f);
	if (g.nx < 8 || g.ny < 8) return;
	const float inv = 1.0f / g.cell, sea = rules.seaLevel * inv;
	for (float& v : g.h) v *= inv; // heights in cells, so that a slope is a plain ratio

	// Soil is taken from a small disc; taking it from one point would dig pits.
	struct Dab { int at; float share; };
	std::vector<Dab> brush;
	float sum = 0.0f;
	for (int j = -2; j <= 2; ++j)
		for (int i = -2; i <= 2; ++i) {
			const float w = 2.4f - std::sqrt(static_cast<float>(i * i + j * j));
			if (w > 0.0f) { brush.push_back({j * g.nx + i, w}); sum += w; }
		}
	for (Dab& b : brush) b.share /= sum;

	Rng rng(rules.seed);
	const float maxX = static_cast<float>(g.nx - 4), maxY = static_cast<float>(g.ny - 4);
	for (int k = 0; k < rules.drops; ++k) {
		float x = rng.range(3.0f, maxX), y = rng.range(3.0f, maxY), dx = 0.0f, dy = 0.0f;
		float speed = 1.0f, water = 1.0f, load = 0.0f;
		for (int step = 0; step < rules.life; ++step) {
			const int ix = static_cast<int>(x), iy = static_cast<int>(y), at = iy * g.nx + ix;
			const float u = x - static_cast<float>(ix), v = y - static_cast<float>(iy);
			float* p = &g.h[static_cast<size_t>(at)];
			const float a = p[0], b = p[1], c = p[g.nx], d = p[g.nx + 1];
			const float gx = lerpf(b - a, d - c, v), gy = lerpf(c - a, d - b, u);
			const float here = lerpf(lerpf(a, b, u), lerpf(c, d, u), v);
			if (here < sea) break;
			dx = dx * rules.inertia - gx * (1.0f - rules.inertia);
			dy = dy * rules.inertia - gy * (1.0f - rules.inertia);
			const float len = std::sqrt(dx * dx + dy * dy);
			if (len < 1e-5f) break;
			dx /= len;
			dy /= len;
			const float x2 = x + dx, y2 = y + dy;
			if (x2 < 3.0f || y2 < 3.0f || x2 >= maxX || y2 >= maxY) break;
			const int jx = static_cast<int>(x2), jy = static_cast<int>(y2);
			const float s = x2 - static_cast<float>(jx), t = y2 - static_cast<float>(jy);
			const float* q = &g.h[static_cast<size_t>(jy * g.nx + jx)];
			const float fall = here - lerpf(lerpf(q[0], q[1], s), lerpf(q[g.nx], q[g.nx + 1], s), t);
			g.flow[static_cast<size_t>(at)] += water;
			const float room = std::max(fall * speed * water * rules.capacity, 0.002f);
			if (fall < 0.0f || load > room) { // uphill: fill the hollow; full: drop the surplus
				const float lay = fall < 0.0f ? std::min(-fall, load) : (load - room) * rules.lay;
				load -= lay;
				const float share[4] = {(1.0f - u) * (1.0f - v), u * (1.0f - v), (1.0f - u) * v, u * v};
				const int to[4] = {0, 1, g.nx, g.nx + 1};
				for (int i = 0; i < 4; ++i) {
					p[to[i]] += lay * share[i];
					g.silt[static_cast<size_t>(at + to[i])] += lay * share[i];
				}
			} else {
				const float take = std::min((room - load) * rules.take, fall); // never deeper than the next point
				load += take;
				for (const Dab& e : brush) {
					p[e.at] -= take * e.share;
					g.silt[static_cast<size_t>(at + e.at)] -= take * e.share;
				}
			}
			speed = std::sqrt(std::max(speed * speed * 0.9f + fall * rules.gravity, 0.01f));
			water *= 1.0f - rules.evaporate;
			x = x2;
			y = y2;
		}
	}
	for (float& v : g.h) v *= g.cell;
	for (float& v : g.silt) v *= g.cell;
}

} // namespace sg
