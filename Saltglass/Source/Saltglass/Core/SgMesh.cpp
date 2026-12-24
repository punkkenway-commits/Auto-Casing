#include "SgMesh.h"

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
			rows.push_back(r);
		}
	}
	rows.push_back(s.back());
	const int nr = static_cast<int>(rows.size());
	auto pointAt = [&](int i, int j) {
		const Section& r = rows[static_cast<size_t>(clampf(static_cast<float>(i), 0.0f, static_cast<float>(nr - 1)))];
		const float th = kTau * static_cast<float>(j) / static_cast<float>(segs);
		const float c = std::cos(th), sn = std::sin(th), e = 2.0f / r.shape;
		const float py = r.w * signf(c) * std::pow(std::fabs(c), e), pz = (sn > 0.0f ? r.top : r.bottom) * signf(sn) * std::pow(std::fabs(sn), e);
		return Vec3(r.x, r.y + py, r.z + pz);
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

} // namespace sg
