#include "SgClipmap.h"

namespace sg {

void Clipmap::follow(const Terrain& land, uint32_t landSerial, const Vec3& eye) {
	const bool fresh = landSerial != known;
	known = landSerial;
	for (int l = 0; l < kLevels; ++l) {
		Grid& g = grid[l];
		g.face.cell = kFinest * static_cast<float>(1 << l);
		// Centres sit on points of the next coarser grid.
		const float two = 2.0f * g.face.cell;
		const int cx = 2 * static_cast<int>(std::floor(eye.x / two + 0.5f)), cy = 2 * static_cast<int>(std::floor(eye.y / two + 0.5f));
		const bool all = fresh || !g.ready;
		if (!all && cx == g.face.cx && cy == g.face.cy) continue;
		const int ox = g.face.cx, oy = g.face.cy;
		g.face.cx = cx;
		g.face.cy = cy;
		fill(land, g, ox, oy, all);
		shape(g, l == kLevels - 1);
		g.ready = true;
		++g.face.serial;
	}
}

void Clipmap::fill(const Terrain& land, Grid& g, int ox, int oy, bool all) {
	const size_t size = static_cast<size_t>(kStore) * static_cast<size_t>(kStore);
	if (g.h.size() != size) {
		g.h.resize(size);
		g.n.resize(size);
		g.mix.resize(size);
	}
	const int cx = g.face.cx, cy = g.face.cy;
	const float cell = g.face.cell;
	// Runs over the points within `reach` of the new centre that were not within reach of the old one.
	auto each = [&](int reach, auto&& work) {
		for (int iy = cy - reach; iy <= cy + reach; ++iy) {
			const bool rowKnown = !all && iy >= oy - reach && iy <= oy + reach;
			for (int ix = cx - reach; ix <= cx + reach; ++ix) {
				if (rowKnown && ix >= ox - reach && ix <= ox + reach) {
					ix = std::min(ox + reach, cx + reach); // skip what is known
					continue;
				}
				work(ix, iy);
			}
		}
	};
	each(kHalf + kRim, [&](int ix, int iy) { g.h[slot(ix, iy)] = land.height(static_cast<float>(ix) * cell, static_cast<float>(iy) * cell); });
	each(kHalf, [&](int ix, int iy) {
		const Vec3 n = normalize(Vec3(g.h[slot(ix - 1, iy)] - g.h[slot(ix + 1, iy)], g.h[slot(ix, iy - 1)] - g.h[slot(ix, iy + 1)], 2.0f * cell));
		const size_t k = slot(ix, iy);
		const float x = static_cast<float>(ix) * cell, y = static_cast<float>(iy) * cell, h = g.h[k];
		g.n[k] = n;
		// A coarse grid is too blunt to tell a cliff from a slope, so the paint looks closer.
		g.mix[k] = land.mix(x, y, h, cell > 50.0f ? land.broadNormal(x, y, h) : n);
	});
}

void Clipmap::shape(Grid& g, bool last) {
	Level& f = g.face;
	f.verts.resize(static_cast<size_t>(kSide) * static_cast<size_t>(kSide));
	f.low = 1e9f;
	f.high = -1e9f;
	size_t to = 0;
	for (int j = -kHalf; j <= kHalf; ++j)
		for (int i = -kHalf; i <= kHalf; ++i) {
			const int ix = f.cx + i, iy = f.cy + j;
			const size_t k = slot(ix, iy);
			float h = g.h[k];
			Vec3 n = g.n[k];
			GroundMix m = g.mix[k];
			const int away = std::max(i < 0 ? -i : i, j < 0 ? -j : j);
			// The rim is as coarse as the next level for a few cells, because the two overlap there.
			const float t = last ? 0.0f : smoothstep(static_cast<float>(kHalf) * 0.66f, static_cast<float>(kHalf - 7), static_cast<float>(away));
			if (t > 0.0f) {
				// Where this point lies on the triangles of the coarser grid: on a point of it, or halfway between two.
				const int dx = i & 1, dy = j & 1;
				const size_t a = slot(ix - dx, iy - dy), b = slot(ix + dx, iy + dy);
				auto slope = [&](int px, int py) { return normalize(Vec3(g.h[slot(px - 2, py)] - g.h[slot(px + 2, py)], g.h[slot(px, py - 2)] - g.h[slot(px, py + 2)], 4.0f * f.cell)); };
				h = lerpf(h, 0.5f * (g.h[a] + g.h[b]), t);
				n = normalize(lerp(n, dx + dy > 0 ? (slope(ix - dx, iy - dy) + slope(ix + dx, iy + dy)) * 0.5f : slope(ix, iy), t));
				for (int c = 0; c < kLayers; ++c) m.w[c] = lerpf(m.w[c], 0.5f * (g.mix[a].w[c] + g.mix[b].w[c]), t);
			}
			LandVertex& v = f.verts[to++];
			v.p = Vec3(static_cast<float>(i) * f.cell, static_cast<float>(j) * f.cell, h);
			v.n = n;
			v.mix = m;
			f.low = std::min(f.low, h);
			f.high = std::max(f.high, h);
		}
}

namespace {
struct Weave {
	std::vector<uint32_t> index;
	std::vector<Clipmap::Block> blocks;
	explicit Weave(bool finest) {
		const int half = Clipmap::kHalf, side = Clipmap::kSide, step = 2 * half / Clipmap::kBlocks;
		// The finer level may sit up to one of these cells off centre, so the hole is a cell smaller than that level.
		const int hole = finest ? 0 : half / 2 - 1;
		auto id = [&](int i, int j) { return static_cast<uint32_t>((j + half) * side + i + half); };
		for (int bj = -half; bj < half; bj += step)
			for (int bi = -half; bi < half; bi += step) {
				Clipmap::Block b;
				b.first = static_cast<int>(index.size());
				b.i0 = bi; b.j0 = bj; b.i1 = bi + step; b.j1 = bj + step;
				for (int j = bj; j < bj + step; ++j)
					for (int i = bi; i < bi + step; ++i) {
						if (i >= -hole && i < hole && j >= -hole && j < hole) continue;
						const uint32_t p = id(i, j), q = id(i, j + 1), r = id(i + 1, j + 1), s = id(i + 1, j);
						index.insert(index.end(), {p, q, r, p, r, s}); // counter-clockwise from above in Unreal's axes
					}
				b.count = static_cast<int>(index.size()) - b.first;
				if (b.count > 0) blocks.push_back(b);
			}
	}
};
const Weave& weave(bool finest) {
	static const Weave full(true), ring(false);
	return finest ? full : ring;
}
} // namespace

const std::vector<uint32_t>& Clipmap::indices(bool finest) { return weave(finest).index; }
const std::vector<Clipmap::Block>& Clipmap::blocks(bool finest) { return weave(finest).blocks; }

} // namespace sg
