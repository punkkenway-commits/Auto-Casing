#include "SgWave.h"

#include <queue>

namespace sg {

static const int kStepX[4] = {1, 0, -1, 0}, kStepY[4] = {0, 1, 0, -1};

static int countBits(uint64_t v) {
	int n = 0;
	for (; v != 0; v &= v - 1) ++n;
	return n;
}

void WaveField::addTurns(std::vector<WaveTile>& tiles, const WaveTile& t) {
	for (int k = 0; k < 4; ++k) {
		WaveTile r = t;
		r.turn = k;
		for (int i = 0; i < 4; ++i) r.side[(i + k) % 4] = t.side[i];
		bool known = false;
		for (const WaveTile& o : tiles) known = known || (o.kind == r.kind && o.side[0] == r.side[0] && o.side[1] == r.side[1] && o.side[2] == r.side[2] && o.side[3] == r.side[3]);
		if (!known) tiles.push_back(r);
	}
}

WaveField::WaveField(std::vector<WaveTile> tiles, int wide, int tall, uint32_t seed) : set(std::move(tiles)), nx(wide), ny(tall), rng(seed) {
	const size_t cells = static_cast<size_t>(nx * ny);
	const uint64_t all = set.size() >= 64 ? ~uint64_t{0} : (uint64_t{1} << set.size()) - 1;
	first.assign(cells, all);
	middle.assign(cells, 0.0f);
	gone.assign(cells, false);
	result.assign(cells, 0);
	for (int d = 0; d < 4; ++d)
		for (const WaveTile& a : set) {
			uint64_t m = 0;
			for (size_t k = 0; k < set.size(); ++k)
				if (set[k].side[(d + 2) % 4] == a.side[d]) m |= uint64_t{1} << k;
			fits[d].push_back(m);
		}
}

// Strikes out what no longer fits around the changed cells. Stops at a cell with nothing left.
bool WaveField::spread(std::vector<int>& changed, int& stuck) {
	while (!changed.empty()) {
		const int c = changed.back(), x = c % nx, y = c / nx;
		changed.pop_back();
		for (int d = 0; d < 4; ++d) {
			const int u = x + kStepX[d], v = y + kStepY[d];
			if (!used(u, v)) continue;
			uint64_t may = 0, left = open[static_cast<size_t>(c)];
			for (size_t k = 0; left != 0; ++k, left >>= 1)
				if (left & 1U) may |= fits[d][k];
			uint64_t& there = open[at(u, v)];
			const uint64_t now = there & may;
			if (now == there) continue;
			there = now;
			if (now == 0) { // what was not looked at yet is looked at after mending
				changed.push_back(c);
				stuck = v * nx + u;
				return false;
			}
			changed.push_back(v * nx + u);
		}
	}
	return true;
}

// Shannon entropy of what is still possible, with a grain of noise to break ties.
float WaveField::doubt(size_t cell) {
	float sum = 0.0f, logs = 0.0f;
	for (size_t k = 0; k < set.size(); ++k)
		if (open[cell] >> k & 1U) {
			const float w = std::max(lerpf(set[k].edge, set[k].core, middle[cell]), 1e-4f);
			sum += w;
			logs += w * std::log(w);
		}
	return std::log(sum) - logs / sum + 0.001f * rng.unit();
}

// Opens up the surroundings of a cell that ran out of tiles, so that they can settle differently.
void WaveField::mend(int cell, int reach, std::vector<int>& changed) {
	const int cx = cell % nx, cy = cell / nx;
	for (int y = cy - reach - 1; y <= cy + reach + 1; ++y)
		for (int x = cx - reach - 1; x <= cx + reach + 1; ++x) {
			if (!used(x, y)) continue;
			const bool rim = std::abs(x - cx) > reach || std::abs(y - cy) > reach;
			if (!rim) open[at(x, y)] = first[at(x, y)];
			changed.push_back(y * nx + x);
		}
}

bool WaveField::solve() {
	const int cells = nx * ny;
	open = first;
	std::vector<int> changed;
	for (int c = 0; c < cells; ++c)
		if (!gone[static_cast<size_t>(c)]) {
			if (open[static_cast<size_t>(c)] == 0) return false;
			changed.push_back(c);
		}
	int stuck = 0;
	if (!spread(changed, stuck)) return false;

	using Entry = std::pair<float, int>;
	std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> next;
	auto queueAll = [&] {
		next = {};
		for (int c = 0; c < cells; ++c)
			if (!gone[static_cast<size_t>(c)] && countBits(open[static_cast<size_t>(c)]) > 1) next.push({doubt(static_cast<size_t>(c)), c});
	};
	queueAll();
	int trouble = 0;
	while (!next.empty()) {
		const Entry e = next.top();
		next.pop();
		const size_t c = static_cast<size_t>(e.second);
		if (countBits(open[c]) <= 1) continue;
		const float now = doubt(c);
		if (now < e.first - 0.002f) { next.push({now, e.second}); continue; } // more certain than when it was queued
		float sum = 0.0f;
		for (size_t k = 0; k < set.size(); ++k)
			if (open[c] >> k & 1U) sum += std::max(lerpf(set[k].edge, set[k].core, middle[c]), 1e-4f);
		float pick = rng.unit() * sum;
		size_t chosen = 0;
		for (size_t k = 0; k < set.size(); ++k)
			if (open[c] >> k & 1U) {
				chosen = k;
				pick -= std::max(lerpf(set[k].edge, set[k].core, middle[c]), 1e-4f);
				if (pick <= 0.0f) break;
			}
		open[c] = uint64_t{1} << chosen;
		changed.assign(1, e.second);
		bool ok = spread(changed, stuck);
		if (ok) {
			// Only neighbours have become more certain in a way that matters for the order.
			for (int d = 0; d < 4; ++d) {
				const int u = e.second % nx + kStepX[d], v = e.second / nx + kStepY[d];
				if (used(u, v) && countBits(open[at(u, v)]) > 1) next.push({doubt(at(u, v)), v * nx + u});
			}
			continue;
		}
		while (!ok) {
			if (++trouble > 600) return false;
			++mended;
			mend(stuck, 2 + trouble / 40, changed);
			ok = spread(changed, stuck);
		}
		queueAll();
	}
	for (int c = 0; c < cells; ++c)
		if (!gone[static_cast<size_t>(c)])
			for (size_t k = 0; k < set.size(); ++k)
				if (open[static_cast<size_t>(c)] >> k & 1U) result[static_cast<size_t>(c)] = static_cast<int>(k);
	return true;
}

} // namespace sg
