#include "SgMesh.h"

#include <cstring>
#include <unordered_map>

namespace sg {

float MeshData::boundingRadius() const {
	float r2 = 0.0f;
	for (const MeshVertex& v : verts) r2 = std::max(r2, lengthSq(v.p));
	return std::sqrt(r2);
}

void MeshData::append(const MeshData& o, const Vec3& pos, const Quat& rot, float scale) {
	const uint32_t base = static_cast<uint32_t>(verts.size());
	verts.reserve(verts.size() + o.verts.size());
	for (MeshVertex v : o.verts) {
		v.p = pos + rot.rotate(v.p * scale);
		v.n = rot.rotate(v.n);
		verts.push_back(v);
	}
	indices.reserve(indices.size() + o.indices.size());
	for (const uint32_t i : o.indices) indices.push_back(base + i);
}

void MeshData::finish() {
	struct Key {
		uint32_t w[14];
		bool operator==(const Key& o) const { return std::memcmp(w, o.w, sizeof(w)) == 0; }
	};
	struct Mix {
		size_t operator()(const Key& k) const {
			uint32_t h = 2166136261U;
			for (const uint32_t v : k.w) h = (h ^ v) * 16777619U ^ (h >> 15);
			return h;
		}
	};
	std::unordered_map<Key, uint32_t, Mix> seen;
	seen.reserve(verts.size());
	std::vector<MeshVertex> kept;
	std::vector<uint32_t> place(verts.size());
	for (size_t i = 0; i < verts.size(); ++i) {
		const MeshVertex& v = verts[i];
		const float f[14] = {v.p.x, v.p.y, v.p.z, v.n.x, v.n.y, v.n.z, v.c.r, v.c.g, v.c.b, v.c.a, v.metal, v.rough, v.emissive, v.detail};
		Key key;
		for (int k = 0; k < 14; ++k) key.w[k] = static_cast<uint32_t>(static_cast<int32_t>(std::floor(f[k] * (k < 3 ? 8192.0f : 1024.0f) + 0.5f)));
		const auto found = seen.emplace(key, static_cast<uint32_t>(kept.size()));
		if (found.second) kept.push_back(v);
		place[i] = found.first->second;
	}
	std::vector<uint32_t> front, back;
	for (size_t i = 0; i + 2 < indices.size(); i += 3) {
		const uint32_t a = place[indices[i]], b = place[indices[i + 1]], c = place[indices[i + 2]];
		if (a == b || b == c || a == c) continue;
		std::vector<uint32_t>& to = kept[a].detail == static_cast<float>(Detail::Glass) ? back : front;
		to.push_back(a);
		to.push_back(b);
		to.push_back(c);
	}
	solid = front.size();
	front.insert(front.end(), back.begin(), back.end());
	indices.swap(front);
	verts.swap(kept);
}

// Adds a convex fan and winds it so that it faces along its normals.
void MeshBuilder::emit(const Vec3* pos, const Vec3* nrm, int count, const Paint& p) {
	Vec3 wp[4], wn[4], avg;
	for (int i = 0; i < count; ++i) {
		wp[i] = xfPos(pos[i]);
		wn[i] = normalize(xfDir(nrm[i]), Vec3(0.0f, 0.0f, 1.0f));
		avg += wn[i];
	}
	const uint32_t base = static_cast<uint32_t>(out.verts.size());
	for (int i = 0; i < count; ++i) {
		MeshVertex v;
		v.p = wp[i];
		v.n = wn[i];
		v.c = p.c;
		v.metal = p.metal;
		v.rough = p.rough;
		v.emissive = p.emissive;
		v.detail = static_cast<float>(p.detail);
		out.verts.push_back(v);
	}
	for (int i = 2; i < count; ++i) {
		const Vec3 g = cross(wp[i] - wp[0], wp[i - 1] - wp[0]);
		if (lengthSq(g) < 1e-14f) continue;
		const bool ok = dot(g, avg) >= 0.0f;
		out.indices.push_back(base);
		out.indices.push_back(base + static_cast<uint32_t>(ok ? i - 1 : i));
		out.indices.push_back(base + static_cast<uint32_t>(ok ? i : i - 1));
	}
}

// A square of skin whose corners may differ in paint.
void MeshBuilder::emitMixed(const Vec3* pos, const Vec3* nrm, const Paint* p) {
	const size_t base = out.verts.size();
	emit(pos, nrm, 4, p[0]);
	for (size_t i = 1; i < 4; ++i) {
		MeshVertex& v = out.verts[base + i];
		v.c = p[i].c;
		v.metal = p[i].metal;
		v.rough = p[i].rough;
	}
}

void MeshBuilder::tri(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& outward, const Paint& p) {
	Vec3 n = normalize(cross(c - a, b - a), outward);
	if (dot(n, outward) < 0.0f) n = -n;
	const Vec3 pos[3] = {a, b, c}, nrm[3] = {n, n, n};
	emit(pos, nrm, 3, p);
}

void MeshBuilder::quad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& outward, const Paint& p) {
	Vec3 n = normalize(cross(c - a, b - d), outward);
	if (dot(n, outward) < 0.0f) n = -n;
	const Vec3 pos[4] = {a, b, c, d}, nrm[4] = {n, n, n, n};
	emit(pos, nrm, 4, p);
}

void MeshBuilder::quadSmooth(const Vec3 pos[4], const Vec3 nrm[4], const Paint& p) { emit(pos, nrm, 4, p); }

void MeshBuilder::boxTapered(const Vec3& c, const Vec3& h, float tx, float ty, const Paint& side, const Paint& top) {
	const Vec3 b[4] = {c + Vec3(-h.x, -h.y, -h.z), c + Vec3(h.x, -h.y, -h.z), c + Vec3(h.x, h.y, -h.z), c + Vec3(-h.x, h.y, -h.z)};
	const Vec3 t[4] = {c + Vec3(-h.x * tx, -h.y * ty, h.z), c + Vec3(h.x * tx, -h.y * ty, h.z), c + Vec3(h.x * tx, h.y * ty, h.z), c + Vec3(-h.x * tx, h.y * ty, h.z)};
	const Vec3 out4[4] = {{0.0f, -1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}};
	for (int i = 0; i < 4; ++i) {
		const int j = (i + 1) & 3;
		quad(b[i], b[j], t[j], t[i], out4[i], side);
	}
	quad(t[0], t[1], t[2], t[3], {0.0f, 0.0f, 1.0f}, top);
	quad(b[0], b[1], b[2], b[3], {0.0f, 0.0f, -1.0f}, side);
}

void MeshBuilder::tube(const Vec3& a, const Vec3& b, float ra, float rb, int segs, const Paint& p, bool capA, bool capB) {
	const Vec3 ax = normalize(b - a, Vec3(0.0f, 0.0f, 1.0f));
	const Vec3 u = normalize(cross(std::fabs(ax.z) < 0.9f ? Vec3(0.0f, 0.0f, 1.0f) : Vec3(1.0f, 0.0f, 0.0f), ax));
	const Vec3 v = cross(ax, u);
	const float slope = (ra - rb) / std::max(distance(a, b), 1e-4f);
	for (int i = 0; i < segs; ++i) {
		const float t0 = kTau * static_cast<float>(i) / static_cast<float>(segs), t1 = kTau * static_cast<float>(i + 1) / static_cast<float>(segs);
		const Vec3 d0 = u * std::cos(t0) + v * std::sin(t0), d1 = u * std::cos(t1) + v * std::sin(t1);
		const Vec3 pos[4] = {a + d0 * ra, a + d1 * ra, b + d1 * rb, b + d0 * rb};
		const Vec3 n0 = normalize(d0 + ax * slope), n1 = normalize(d1 + ax * slope);
		const Vec3 nrm[4] = {n0, n1, n1, n0};
		emit(pos, nrm, 4, p);
		if (capA && ra > 1e-4f) tri(a, pos[0], pos[1], -ax, p);
		if (capB && rb > 1e-4f) tri(b, pos[3], pos[2], ax, p);
	}
}

void MeshBuilder::ellipsoid(const Vec3& c, const Vec3& r, int segs, const PaintFn& paint) {
	const int rows = std::max(4, segs / 2);
	auto at = [&](int i, int j, Vec3& pos, Vec3& nrm) {
		const float th = kTau * static_cast<float>(i) / static_cast<float>(segs), ph = kPi * (static_cast<float>(j) / static_cast<float>(rows) - 0.5f);
		const Vec3 d(std::cos(ph) * std::cos(th), std::cos(ph) * std::sin(th), std::sin(ph));
		pos = c + mul(d, r);
		nrm = normalize(Vec3(d.x / r.x, d.y / r.y, d.z / r.z));
	};
	for (int j = 0; j < rows; ++j)
		for (int i = 0; i < segs; ++i) {
			Vec3 pos[4], nrm[4];
			at(i, j, pos[0], nrm[0]);
			at(i + 1, j, pos[1], nrm[1]);
			at(i + 1, j + 1, pos[2], nrm[2]);
			at(i, j + 1, pos[3], nrm[3]);
			emit(pos, nrm, 4, paint((pos[0] + pos[1] + pos[2] + pos[3]) * 0.25f, normalize(nrm[0] + nrm[2])));
		}
}

void MeshBuilder::ring(const Vec3& c, const Vec3& axis, float radius, float tr, int segs, int tubeSegs, const Paint& p) {
	const Vec3 ax = normalize(axis);
	const Vec3 u = normalize(cross(std::fabs(ax.z) < 0.9f ? Vec3(0.0f, 0.0f, 1.0f) : Vec3(1.0f, 0.0f, 0.0f), ax));
	const Vec3 v = cross(ax, u);
	auto at = [&](int i, int j, Vec3& pos, Vec3& nrm) {
		const float a = kTau * static_cast<float>(i) / static_cast<float>(segs), b = kTau * static_cast<float>(j) / static_cast<float>(tubeSegs);
		const Vec3 d = u * std::cos(a) + v * std::sin(a);
		nrm = d * std::cos(b) + ax * std::sin(b);
		pos = c + d * radius + nrm * tr;
	};
	for (int i = 0; i < segs; ++i)
		for (int j = 0; j < tubeSegs; ++j) {
			Vec3 pos[4], nrm[4];
			at(i, j, pos[0], nrm[0]);
			at(i + 1, j, pos[1], nrm[1]);
			at(i + 1, j + 1, pos[2], nrm[2]);
			at(i, j + 1, pos[3], nrm[3]);
			emit(pos, nrm, 4, p);
		}
}

void MeshBuilder::prism(const std::vector<Vec2>& o, float z0, float z1, float ts, const Paint& side, const Paint& top) {
	const size_t n = o.size();
	Vec2 ctr;
	for (const Vec2& p : o) ctr = ctr + p * (1.0f / static_cast<float>(n));
	for (size_t i = 0; i < n; ++i) {
		const Vec2 a = o[i], b = o[(i + 1) % n];
		const Vec2 at = ctr + (a - ctr) * ts, bt = ctr + (b - ctr) * ts;
		const Vec2 mid = (a + b) * 0.5f - ctr;
		quad({a.x, a.y, z0}, {b.x, b.y, z0}, {bt.x, bt.y, z1}, {at.x, at.y, z1}, normalize(Vec3(mid.x, mid.y, 0.0f)), side);
		tri({ctr.x, ctr.y, z1}, {at.x, at.y, z1}, {bt.x, bt.y, z1}, {0.0f, 0.0f, 1.0f}, top);
		tri({ctr.x, ctr.y, z0}, {a.x, a.y, z0}, {b.x, b.y, z0}, {0.0f, 0.0f, -1.0f}, side);
	}
}

static float catmull(float p0, float p1, float p2, float p3, float t) {
	return 0.5f * ((2.0f * p1) + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t);
}

Vec3 Section::at(float angle) const {
	const float c = std::cos(angle), sn = std::sin(angle), e = 2.0f / shape;
	const float py = w * signf(c) * std::pow(std::fabs(c), e), pz = (sn > 0.0f ? top : bottom) * signf(sn) * std::pow(std::fabs(sn), e);
	return {x + rake * pz + skew * py, y + py, z + pz + curl * std::fabs(c) * std::fabs(c)};
}

void MeshBuilder::loft(const std::vector<Section>& s, int subdiv, int segs, const PaintFn& paint, bool capStart, bool capEnd) {
	const int ns = static_cast<int>(s.size());
	std::vector<Section> rows;
	for (int i = 0; i + 1 < ns; ++i) {
		const Section &a = s[static_cast<size_t>(std::max(i - 1, 0))], &b = s[static_cast<size_t>(i)];
		const Section &c = s[static_cast<size_t>(i + 1)], &d = s[static_cast<size_t>(std::min(i + 2, ns - 1))];
		for (int k = 0; k < subdiv; ++k) {
			const float t = static_cast<float>(k) / static_cast<float>(subdiv);
			Section r;
			r.x = lerpf(b.x, c.x, t);
			r.y = catmull(a.y, b.y, c.y, d.y, t);
			r.z = catmull(a.z, b.z, c.z, d.z, t);
			r.w = std::max(0.001f, catmull(a.w, b.w, c.w, d.w, t));
			r.top = std::max(0.001f, catmull(a.top, b.top, c.top, d.top, t));
			r.bottom = std::max(0.001f, catmull(a.bottom, b.bottom, c.bottom, d.bottom, t));
			r.shape = lerpf(b.shape, c.shape, t);
			r.rake = lerpf(b.rake, c.rake, t);
			r.skew = lerpf(b.skew, c.skew, t);
			r.curl = lerpf(b.curl, c.curl, t);
			rows.push_back(r);
		}
	}
	rows.push_back(s.back());
	const int nr = static_cast<int>(rows.size());
	auto pointAt = [&](int i, int j) {
		const Section& r = rows[static_cast<size_t>(clampf(static_cast<float>(i), 0.0f, static_cast<float>(nr - 1)))];
		return r.at(kTau * static_cast<float>(j) / static_cast<float>(segs));
	};
	std::vector<Vec3> P(static_cast<size_t>(nr * (segs + 1))), N(P.size());
	auto idx = [&](int i, int j) { return static_cast<size_t>(i * (segs + 1) + j); };
	for (int i = 0; i < nr; ++i)
		for (int j = 0; j <= segs; ++j) P[idx(i, j)] = pointAt(i, j);
	for (int i = 0; i < nr; ++i)
		for (int j = 0; j <= segs; ++j) {
			const Vec3 du = pointAt(std::min(i + 1, nr - 1), j) - pointAt(std::max(i - 1, 0), j);
			const Vec3 dv = pointAt(i, j + 1) - pointAt(i, j - 1);
			const Section& r = rows[static_cast<size_t>(i)];
			const Vec3 radial = P[idx(i, j)] - Vec3(r.x, r.y, r.z);
			Vec3 n = normalize(cross(du, dv), radial);
			if (dot(n, radial) < 0.0f) n = -n;
			N[idx(i, j)] = n;
		}
	for (int i = 0; i + 1 < nr; ++i)
		for (int j = 0; j < segs; ++j) {
			const Vec3 pos[4] = {P[idx(i, j)], P[idx(i, j + 1)], P[idx(i + 1, j + 1)], P[idx(i + 1, j)]};
			const Vec3 nrm[4] = {N[idx(i, j)], N[idx(i, j + 1)], N[idx(i + 1, j + 1)], N[idx(i + 1, j)]};
			emit(pos, nrm, 4, paint((pos[0] + pos[1] + pos[2] + pos[3]) * 0.25f, normalize(nrm[0] + nrm[2])));
		}
	for (int e = 0; e < 2; ++e) {
		if ((e == 0 && !capStart) || (e == 1 && !capEnd)) continue;
		const int i = e == 0 ? 0 : nr - 1;
		const Section& r = rows[static_cast<size_t>(i)];
		const float into = rows.back().x > rows.front().x ? 1.0f : -1.0f;
		const Vec3 ctr(r.x, r.y, r.z), nrm(e == 0 ? -into : into, 0.0f, 0.0f);
		for (int j = 0; j < segs; ++j) tri(ctr, P[idx(i, j)], P[idx(i, j + 1)], nrm, paint(ctr, nrm));
	}
}

void MeshBuilder::wing(const std::vector<WingStation>& st, int bands, int cs, const PaintFn& paint, const Vec3& up) {
	// Symmetric aerofoil, cosine spaced so that the leading edge stays round.
	auto profile = [](float t) { return 5.0f * (0.2969f * std::sqrt(t) - 0.1260f * t - 0.3516f * t * t + 0.2843f * t * t * t - 0.1036f * t * t * t * t); };
	auto chordT = [&](int k) { return 0.5f * (1.0f - std::cos(kPi * static_cast<float>(k) / static_cast<float>(cs))); };
	auto at = [&](const WingStation& w, int k, float side) {
		const float t = chordT(k);
		return w.le + Vec3(-t * w.chord, 0.0f, 0.0f) + up * (side * profile(t) * w.thick * w.chord);
	};
	auto mix = [](const WingStation& a, const WingStation& b, float t) {
		WingStation r;
		r.le = lerp(a.le, b.le, t);
		r.chord = lerpf(a.chord, b.chord, t);
		r.thick = lerpf(a.thick, b.thick, t);
		return r;
	};
	for (size_t s = 0; s + 1 < st.size(); ++s)
		for (int b = 0; b < bands; ++b) {
			const WingStation w0 = mix(st[s], st[s + 1], static_cast<float>(b) / static_cast<float>(bands));
			const WingStation w1 = mix(st[s], st[s + 1], static_cast<float>(b + 1) / static_cast<float>(bands));
			for (int side = 0; side < 2; ++side) {
				const float sg1 = side == 0 ? 1.0f : -1.0f;
				auto normalAt = [&](int k) {
					const Vec3 dc = at(w0, std::min(k + 1, cs), sg1) - at(w0, std::max(k - 1, 0), sg1);
					const Vec3 ds = at(w1, k, sg1) - at(w0, k, sg1);
					Vec3 n = normalize(cross(dc, ds), up * sg1);
					if (k == 0) n = normalize(n * 0.4f + Vec3(1.0f, 0.0f, 0.0f));
					return dot(n, up * sg1) < 0.0f ? -n : n;
				};
				for (int k = 0; k < cs; ++k) {
					const Vec3 pos[4] = {at(w0, k, sg1), at(w0, k + 1, sg1), at(w1, k + 1, sg1), at(w1, k, sg1)};
					const Vec3 na = normalAt(k), nb = normalAt(k + 1);
					const Vec3 nrm[4] = {na, nb, nb, na};
					emit(pos, nrm, 4, paint((pos[0] + pos[1] + pos[2] + pos[3]) * 0.25f, up * sg1));
				}
			}
		}
	for (int e = 0; e < 2; ++e) {
		const WingStation& w = e == 0 ? st.front() : st.back();
		const Vec3 span = normalize(e == 0 ? st.front().le - st[1].le : st.back().le - st[st.size() - 2].le);
		const Vec3 o = normalize(Vec3(0.0f, span.y, span.z), Vec3(0.0f, 1.0f, 0.0f));
		for (int k = 0; k < cs; ++k) quad(at(w, k, 1.0f), at(w, k + 1, 1.0f), at(w, k + 1, -1.0f), at(w, k, -1.0f), o, paint(at(w, k, 0.0f), o));
	}
}

// ---- Skins over ribs ------------------------------------------------------------------------------

namespace {

// A cubic between two values with given slopes.
float hermite(float a, float b, float slopeA, float slopeB, float len, float t) {
	const float t2 = t * t, t3 = t2 * t;
	return a * (2.0f * t3 - 3.0f * t2 + 1.0f) + b * (3.0f * t2 - 2.0f * t3) + (slopeA * (t3 - 2.0f * t2 + t) + slopeB * (t3 - t2)) * len;
}
// Slope at the middle one of three points that need not be evenly spaced.
float slopeAt(float before, float here, float after, float lenBefore, float lenAfter) {
	const float a = (here - before) / lenBefore, b = (after - here) / lenAfter;
	if (a * b <= 0.0f) return 0.0f; // a peak stays a peak
	const float s = (a * lenAfter + b * lenBefore) / (lenBefore + lenAfter), most = 3.0f * std::min(std::fabs(a), std::fabs(b));
	return clampf(s, -most, most);
}

} // namespace

Vec2 Skin::point(float x, float u) const {
	const size_t n = ribs.size();
	size_t i = 0;
	while (i + 2 < n && x < ribs[i + 1].x) ++i;
	const Rib &a = ribs[i], &b = ribs[i + 1];
	const float len = std::max(a.x - b.x, 1e-4f), t = saturate((a.x - x) / len);
	const Rib* before = i > 0 && !a.hard ? &ribs[i - 1] : nullptr;
	const Rib* after = i + 2 < n && !b.hard ? &ribs[i + 2] : nullptr;
	auto along = [&](float p0, float p1, float p2, float p3) {
		const float chord = (p2 - p1) / len;
		const float sa = before ? slopeAt(p0, p1, p2, std::max(before->x - a.x, 1e-4f), len) : chord;
		const float sb = after ? slopeAt(p1, p2, p3, len, std::max(b.x - after->x, 1e-4f)) : chord;
		return hermite(p1, p2, sa, sb, len, t);
	};
	const int last = static_cast<int>(a.at.size()) - 1;
	auto node = [&](int k) {
		const size_t j = static_cast<size_t>(k < 0 ? -k : (k > last ? 2 * last - k : k));
		const Vec2 z;
		const Vec2 p0 = before ? before->at[j] : z, p3 = after ? after->at[j] : z;
		Vec2 q(along(p0.x, a.at[j].x, b.at[j].x, p3.x), along(p0.y, a.at[j].y, b.at[j].y, p3.y));
		if (k < 0 || k > last) q.x = -q.x; // the other half of the aircraft
		return q;
	};
	const int k = static_cast<int>(clampf(std::floor(u), 0.0f, static_cast<float>(last - 1)));
	const float w = clampf(u - static_cast<float>(k), 0.0f, 1.0f), sharp = lerpf(a.sharp, b.sharp, t);
	const Vec2 p0 = node(k - 1), p1 = node(k), p2 = node(k + 1), p3 = node(k + 2);
	auto length2 = [](const Vec2& p, const Vec2& q) { return std::max(std::sqrt((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y)), 1e-4f); };
	const float d0 = length2(p0, p1), d1 = length2(p1, p2), d2 = length2(p2, p3);
	auto around = [&](float q0, float q1, float q2, float q3) {
		const float chord = (q2 - q1) / d1;
		float s1 = ((q1 - q0) / d0 * d1 + chord * d0) / (d0 + d1), s2 = (chord * d2 + (q3 - q2) / d2 * d1) / (d1 + d2);
		const float e1 = (creases >> static_cast<uint32_t>(k)) & 1U ? sharp : 0.0f, e2 = (creases >> static_cast<uint32_t>(k + 1)) & 1U ? sharp : 0.0f;
		const float o1 = lerpf(1.5f * chord - 0.5f * s2, chord, e2), o2 = lerpf(1.5f * chord - 0.5f * s1, chord, e1);
		s1 = lerpf(s1, o1, e1);
		s2 = lerpf(s2, o2, e2);
		return hermite(q1, q2, s1, s2, d1, w);
	};
	return {around(p0.x, p1.x, p2.x, p3.x), around(p0.y, p1.y, p2.y, p3.y)};
}

Vec3 Skin::normal(float x, float u, float wayX, float wayU) const {
	constexpr float ex = 0.012f, eu = 0.04f;
	const float top = static_cast<float>(ribs.front().at.size() - 1);
	const float x0 = std::min(x + (wayX < 0.0f ? 0.0f : ex), ribs.front().x), x1 = std::max(x - (wayX > 0.0f ? 0.0f : ex), ribs.back().x);
	const float u0 = u - (wayU > 0.0f ? 0.0f : eu), u1 = u + (wayU < 0.0f ? 0.0f : eu);
	// Beyond the crown and the keel lies the mirrored half.
	auto wrapped = [&](float w) {
		if (w < 0.0f) { Vec3 p = spot(x, -w); p.y = -p.y; return p; }
		if (w > top) { Vec3 p = spot(x, 2.0f * top - w); p.y = -p.y; return p; }
		return spot(x, w);
	};
	const Vec3 dx = spot(x0, u) - spot(x1, u), du = wrapped(u1) - wrapped(u0);
	return normalize(cross(dx, du), Vec3(1.0f, 0.0f, 0.0f));
}

void MeshBuilder::skin(const Skin& s, float along, float around, const SkinFn& paint) {
	const int last = static_cast<int>(s.ribs.front().at.size()) - 1, steps = parts(around);
	std::vector<float> rows;
	for (size_t i = 0; i + 1 < s.ribs.size(); ++i) {
		const float a = s.ribs[i].x, b = s.ribs[i + 1].x;
		const int n = parts(std::ceil((a - b) / along));
		for (int k = 0; k < n; ++k) rows.push_back(lerpf(a, b, static_cast<float>(k) / static_cast<float>(n)));
	}
	rows.push_back(s.ribs.back().x);
	for (const float c : s.cuts) {
		if (c >= s.ribs.front().x || c <= s.ribs.back().x) continue;
		rows.push_back(c);
	}
	std::sort(rows.begin(), rows.end(), [](float a, float b) { return a > b; });
	std::vector<float> even;
	for (const float r : rows) {
		if (!even.empty() && even.back() - r < 0.004f) continue;
		even.push_back(r);
	}
	auto isHard = [&](float x) {
		for (const Rib& r : s.ribs)
			if (r.hard && std::fabs(r.x - x) < 0.005f) return true;
		return false;
	};
	for (size_t i = 0; i + 1 < even.size(); ++i) {
		const float xa = even[i], xb = even[i + 1];
		const float wa = isHard(xa) ? -1.0f : 0.0f, wb = isHard(xb) ? 1.0f : 0.0f;
		for (int j = 0; j < last * steps; ++j) {
			const float ua = static_cast<float>(j) / static_cast<float>(steps), ub = static_cast<float>(j + 1) / static_cast<float>(steps);
			const int ka = j / steps, kb = (j + 1) / steps;
			const bool ea = j % steps == 0 && ((s.creases >> static_cast<uint32_t>(ka)) & 1U), eb = (j + 1) % steps == 0 && ((s.creases >> static_cast<uint32_t>(kb)) & 1U);
			const Vec3 pos[4] = {s.spot(xa, ua), s.spot(xa, ub), s.spot(xb, ub), s.spot(xb, ua)};
			const Vec3 mid = (pos[0] + pos[1] + pos[2] + pos[3]) * 0.25f;
			SkinSpot at;
			at.p = mid;
			at.u = 0.5f * (ua + ub);
			at.n = s.normal(0.5f * (xa + xb), at.u);
			const Paint whole = paint(at);
			if (whole.detail == Detail::Hole) continue;
			const Vec3 nrm[4] = {s.normal(xa, ua, wa, ea ? 1.0f : 0.0f), s.normal(xa, ub, wa, eb ? -1.0f : 0.0f), s.normal(xb, ub, wb, eb ? -1.0f : 0.0f), s.normal(xb, ua, wb, ea ? 1.0f : 0.0f)};
			Paint corner[4];
			const float us[4] = {ua, ub, ub, ua};
			for (int k = 0; k < 4; ++k) {
				SkinSpot q;
				q.p = lerp(pos[k], mid, 0.04f);
				q.n = nrm[k];
				q.u = lerpf(us[k], at.u, 0.04f);
				corner[k] = paint(q);
				if (corner[k].detail != whole.detail) corner[k] = whole;
				corner[k].emissive = whole.emissive;
			}
			emitMixed(pos, nrm, corner);
		}
	}
}

// ---- Wings and tails ------------------------------------------------------------------------------

WingStation Foil::station(float v) const {
	const size_t k = static_cast<size_t>(clampf(std::floor(v), 0.0f, static_cast<float>(st.size() - 2)));
	const float t = v - static_cast<float>(k);
	WingStation r;
	r.le = lerp(st[k].le, st[k + 1].le, t);
	r.chord = lerpf(st[k].chord, st[k + 1].chord, t);
	r.thick = lerpf(st[k].thick * st[k].chord, st[k + 1].thick * st[k + 1].chord, t) / std::max(r.chord, 1e-4f);
	return r;
}

Vec3 Foil::spot(float v, float u, float side) const {
	const WingStation w = station(v);
	const float t = clampf(u, 0.0f, 1.0f);
	const float half = 5.0f * (0.2969f * std::sqrt(t) - 0.1260f * t - 0.3516f * t * t + 0.2843f * t * t * t - 0.1036f * t * t * t * t);
	return w.le + Vec3(-t * w.chord, 0.0f, 0.0f) + up * (side * half * w.thick * w.chord);
}

Vec3 Foil::normal(float v, float u, float side) const {
	const float end = static_cast<float>(st.size() - 1), k = std::floor(clampf(v, 0.0f, end - 0.001f));
	const float v0 = std::max(v - 0.05f, k), v1 = std::min(v + 0.05f, k + 1.0f);
	const Vec3 dc = spot(v, std::min(u + 0.01f, 1.0f), side) - spot(v, std::max(u - 0.01f, 0.0f), side), ds = spot(v1, u, side) - spot(v0, u, side);
	Vec3 n = normalize(cross(dc, ds), up * side);
	if (dot(n, up * side) < 0.0f) n = -n;
	return u < 0.0005f ? normalize(n * 0.35f + Vec3(1.0f, 0.0f, 0.0f)) : n;
}

void MeshBuilder::foil(const Foil& f, float v0, float v1, float u0, float u1, float bands, float chordSteps, const SkinFn& paint) {
	const int cs = std::max(2, parts(chordSteps));
	std::vector<float> spans;
	for (float v = v0; v < v1 - 0.001f;) {
		const float next = std::min(std::floor(v + 0.001f) + 1.0f, v1);
		const int n = parts(std::ceil(bands * (next - v)));
		for (int k = 0; k < n; ++k) spans.push_back(lerpf(v, next, static_cast<float>(k) / static_cast<float>(n)));
		v = next;
	}
	spans.push_back(v1);
	for (const float c : f.cuts)
		if (c > v0 + 0.002f && c < v1 - 0.002f) spans.push_back(c);
	std::sort(spans.begin(), spans.end());
	// Steps are shortest at the round leading edge.
	auto chordAt = [&](int k) {
		const float t = static_cast<float>(k) / static_cast<float>(cs);
		return lerpf(u0, u1, u0 < 0.01f ? t * t * (1.6f - 0.6f * t) : t);
	};
	auto spotPaint = [&](const Vec3& p, const Vec3& n, float u, float v) {
		SkinSpot q;
		q.p = p;
		q.n = n;
		q.u = u;
		q.v = v;
		return paint(q);
	};
	for (size_t b = 0; b + 1 < spans.size(); ++b)
		for (const float side : {1.0f, -1.0f})
			for (int k = 0; k < cs; ++k) {
				const float va = spans[b], vb = spans[b + 1], ua = chordAt(k), ub = chordAt(k + 1), vm = 0.5f * (va + vb), um = 0.5f * (ua + ub);
				const Vec3 pos[4] = {f.spot(va, ua, side), f.spot(va, ub, side), f.spot(vb, ub, side), f.spot(vb, ua, side)};
				// Normals are taken just inside the band, so that a kink between stations stays a kink.
				const float ia = lerpf(va, vb, 0.02f), ib = lerpf(va, vb, 0.98f);
				const Vec3 nrm[4] = {f.normal(ia, ua, side), f.normal(ia, ub, side), f.normal(ib, ub, side), f.normal(ib, ua, side)};
				const Vec3 mid = (pos[0] + pos[1] + pos[2] + pos[3]) * 0.25f;
				const Paint whole = spotPaint(mid, normalize(nrm[0] + nrm[2]), um, vm);
				if (whole.detail == Detail::Hole) continue;
				const float us[4] = {ua, ub, ub, ua}, vs[4] = {va, va, vb, vb};
				Paint corner[4];
				for (int i = 0; i < 4; ++i) {
					corner[i] = spotPaint(lerp(pos[i], mid, 0.04f), nrm[i], lerpf(us[i], um, 0.04f), lerpf(vs[i], vm, 0.04f));
					if (corner[i].detail != whole.detail) corner[i] = whole;
					corner[i].emissive = whole.emissive;
				}
				emitMixed(pos, nrm, corner);
			}
	const Vec3 out0 = normalize(f.spot(v0, 0.5f, 0.0f) - f.spot(v1, 0.5f, 0.0f));
	const Vec3 ends[2] = {normalize(Vec3(0.0f, out0.y, out0.z), Vec3(0.0f, -1.0f, 0.0f)), normalize(Vec3(0.0f, -out0.y, -out0.z), Vec3(0.0f, 1.0f, 0.0f))};
	for (int e = 0; e < 2; ++e) {
		const float v = e == 0 ? v0 : v1;
		for (int k = 0; k < cs; ++k) {
			const Vec3 a = f.spot(v, chordAt(k), 1.0f), b = f.spot(v, chordAt(k + 1), 1.0f), c = f.spot(v, chordAt(k + 1), -1.0f), d = f.spot(v, chordAt(k), -1.0f);
			quad(a, b, c, d, ends[e], spotPaint((a + c) * 0.5f, ends[e], chordAt(k), v));
		}
	}
	for (int e = 0; e < 2; ++e) {
		const float u = e == 0 ? u0 : u1;
		if (u < 0.01f || u > 0.99f) continue;
		const Vec3 way(e == 0 ? 1.0f : -1.0f, 0.0f, 0.0f);
		for (size_t b = 0; b + 1 < spans.size(); ++b) {
			const Vec3 p0 = f.spot(spans[b], u, 1.0f), p1 = f.spot(spans[b + 1], u, 1.0f), p2 = f.spot(spans[b + 1], u, -1.0f), p3 = f.spot(spans[b], u, -1.0f);
			Paint dark = spotPaint((p0 + p2) * 0.5f, way, u, spans[b]);
			dark.c = Color(dark.c.r * 0.12f, dark.c.g * 0.12f, dark.c.b * 0.12f);
			quad(p0, p1, p2, p3, way, dark);
		}
	}
}

} // namespace sg
