// MiG-21bis, MiG-23MLD, MiG-25PD and Su-24M. A part of SgAircraft.cpp, which includes it once, inside its
// unnamed namespace; it is not a header of its own.

// ---- Shared by the newer types --------------------------------------------------------------------

// Access panels spread over a stretch of skin. Every type gets a pattern of its own from its seed.
void quilt(MeshBuilder& b, const Skin& hull, const PaintFn& paint, int seed, float s0, float s1, float u0, float u1, float step) {
	const int n = std::max(1, static_cast<int>((s1 - s0) / step + 0.5f));
	for (int i = 0; i < n; ++i) {
		const float a = latticeHash(i, seed, 131), c = latticeHash(i, seed, 132), d = latticeHash(i, seed, 133), each = (s1 - s0) / static_cast<float>(n), at = s0 + each * (static_cast<float>(i) + 0.08f + 0.14f * a);
		if (d > 0.88f) continue;
		const float low = lerpf(u0, u1, 0.22f * c), high = lerpf(u1, u0, 0.30f * d);
		hatch(b, onSkin(hull, at, at + each * (0.56f + 0.20f * c), low, high), paint);
	}
}
void quilt(MeshBuilder& b, const Foil& f, float side, const PaintFn& paint, int seed, float v0, float v1, float u0, float u1, int n) {
	for (int i = 0; i < n; ++i) {
		const float a = latticeHash(i, seed, 134), c = latticeHash(i, seed, 135), each = (v1 - v0) / static_cast<float>(n), at = v0 + each * (static_cast<float>(i) + 0.10f + 0.15f * a), mid = lerpf(u0, u1, 0.30f + 0.40f * c), half = (u1 - u0) * (0.18f + 0.12f * a);
		hatch(b, onWing(f, at, at + each * 0.62f, mid - half, mid + half, side), paint);
	}
}
// A rod ahead of the nose with the openings for the air data and small vanes.
void boom(Craft& k, float s0, float s1, float y, float z, float r, bool vanes) {
	MeshBuilder& b = k.body;
	const Paint metal = steelPaint(hexColor(0x8E9498));
	const float mid = lerpf(s0, s1, 0.45f);
	b.tube(st(s0, y, z), st(mid, y, z), r * 0.45f, r * 0.75f, 10, metal);
	b.tube(st(mid, y, z), st(s1, y, z), r * 0.95f, r * 1.35f, 12, metal);
	if (k.distant || !vanes) return;
	for (const float e : {-1.0f, 1.0f}) {
		b.quad(st(mid + 0.02f, y, z), st(mid + 0.11f, y, z), st(mid + 0.13f, y + 0.08f * e, z), st(mid + 0.09f, y + 0.08f * e, z), {0.0f, 0.0f, 1.0f}, metal);
		b.quad(st(mid + 0.02f, y, z - 0.002f), st(mid + 0.11f, y, z - 0.002f), st(mid + 0.13f, y + 0.08f * e, z - 0.002f), st(mid + 0.09f, y + 0.08f * e, z - 0.002f), {0.0f, 0.0f, -1.0f}, metal);
		b.quad(st(mid + 0.20f, y + 0.002f, z), st(mid + 0.28f, y + 0.002f, z), st(mid + 0.30f, y + 0.002f, z + 0.07f * e), st(mid + 0.26f, y + 0.002f, z + 0.07f * e), {0.0f, 1.0f, 0.0f}, metal);
		b.quad(st(mid + 0.20f, y - 0.002f, z), st(mid + 0.28f, y - 0.002f, z), st(mid + 0.30f, y - 0.002f, z + 0.07f * e), st(mid + 0.26f, y - 0.002f, z + 0.07f * e), {0.0f, -1.0f, 0.0f}, metal);
	}
}
// A thin fence along the airflow on the upper side of a wing.
void fence(MeshBuilder& b, const Foil& f, float v, float u0, float u1, float high, const Paint& paint) {
	constexpr int n = 8;
	const Vec3 up(0.0f, 0.0f, 1.0f), y(0.0f, 0.007f, 0.0f);
	auto top = [&](float t) { return high * std::min(1.0f, std::min(t * 5.0f, (1.0f - t) * 8.0f)); };
	for (int i = 0; i < n; ++i) {
		const float t0 = static_cast<float>(i) / n, t1 = static_cast<float>(i + 1) / n;
		const Vec3 a = f.spot(v, lerpf(u0, u1, t0), 1.0f), c = f.spot(v, lerpf(u0, u1, t1), 1.0f), au = a + up * top(t0), cu = c + up * top(t1);
		for (const float e : {-1.0f, 1.0f}) b.quad(a + y * e, c + y * e, cu + y * e, au + y * e, {0.0f, e, 0.0f}, paint);
		b.quad(au - y, cu - y, cu + y, au + y, up, paint);
	}
}
// The plate that stands between the body and the mouth of an intake, with rows of small holes.
void splitter(Craft& k, MeshBuilder& b, float s0, float s1, float y, float z0, float z1, float lean, const Paint& paint) {
	const Vec3 c[4] = {st(s0 + lean, y, z0), st(s0, y, z1), st(s1, y, z1), st(s1, y, z0)}, w(0.0f, 0.014f, 0.0f);
	b.quad(c[0] + w, c[1] + w, c[2] + w, c[3] + w, {0.0f, 1.0f, 0.0f}, paint);
	b.quad(c[0] - w, c[1] - w, c[2] - w, c[3] - w, {0.0f, -1.0f, 0.0f}, paint);
	b.quad(c[0] + w, c[1] + w, c[1] - w, c[0] - w, {1.0f, 0.0f, 0.0f}, paint);
	b.quad(c[1] + w, c[2] + w, c[2] - w, c[1] - w, {0.0f, 0.0f, 1.0f}, paint);
	b.quad(c[0] + w, c[3] + w, c[3] - w, c[0] - w, {0.0f, 0.0f, -1.0f}, paint);
	if (k.distant) return;
	for (int i = 0; i < 7; ++i)
		for (int j = 0; j < 12; ++j) stud(b, st(lerpf(s0 + lean, s1, 0.45f + 0.07f * static_cast<float>(i)), y + 0.0142f, lerpf(z0, z1, 0.10f + 0.072f * static_cast<float>(j))), {0.0f, 1.0f, 0.0f}, 0.0075f, dull(hexColor(0x17191B), 0.9f));
}
// A long smooth fairing: stations, half width and half height at its thickest.
void blister(Craft& k, MeshBuilder& b, float s0, float s1, float y, float z, float w, float h, const PaintFn& paint, float full = 0.35f) {
	auto at = [&](float t, float q) { return Section{-lerpf(s0, s1, t), y, z, std::max(w * q, 0.006f), std::max(h * q, 0.006f), std::max(h * q, 0.006f), 2.3f}; };
	b.loft({at(0.0f, 0.0f), at(full * 0.35f, 0.72f), at(full, 1.0f), at(0.70f, 0.94f), at(0.90f, 0.55f), at(1.0f, 0.04f)}, b.parts(4.0f), std::max(8, b.parts(20.0f)), paint);
	(void)k;
}
// Two barrels side by side below the body, in a housing.
void twinGun(Craft& k, float s, float y, float z, const Paint& paint) {
	if (k.distant) return;
	MeshBuilder& b = k.body;
	b.loft({{-s - 0.02f, y, z + 0.02f, 0.10f, 0.04f, 0.04f, 3.0f}, {-s - 0.30f, y, z + 0.02f, 0.14f, 0.09f, 0.07f, 3.0f}, {-s - 1.3f, y, z + 0.03f, 0.15f, 0.10f, 0.08f, 3.0f}, {-s - 1.75f, y, z + 0.06f, 0.05f, 0.04f, 0.03f, 2.4f}}, 4, 22, plain(paint));
	for (const float e : {-1.0f, 1.0f}) {
		b.tube(st(s - 0.42f, y + 0.045f * e, z), st(s + 0.05f, y + 0.045f * e, z), 0.024f, 0.026f, 14, steelPaint(hexColor(0x44474A), 0.4f), false, false);
		b.tube(st(s - 0.42f, y + 0.045f * e, z), st(s - 0.418f, y + 0.045f * e, z), 0.024f, 0.015f, 14, dull(kDark), false, false);
		b.tube(st(s - 0.37f, y + 0.045f * e, z), st(s - 0.33f, y + 0.045f * e, z), 0.015f, 0.015f, 10, dull(kDark), false, true);
	}
}

// ---- MiG-21bis ------------------------------------------------------------------------------------
// 15.76 m long with its probe, span 7.15 m, height 4.10 m; a delta swept 57 degrees, a tailplane, and one
// engine that breathes through the nose around a cone that holds the radar.

void buildMig21(Craft& k) {
	const Color metal = hexColor(0xA3A8AA), warm = hexColor(0x928F88), under = hexColor(0xA9AEB0), dielectric = hexColor(0x3F6B52);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { // bare plates, each reflecting a little differently
		const int along = static_cast<int>(-p.x * 1.35f + 40.0f), around = static_cast<int>(std::atan2(n.y, n.z) * 2.2f + 20.0f);
		return lerp(n.z < -0.3f ? under : metal, warm, 0.45f * latticeHash(along, around, 121)) * (0.93f + 0.12f * latticeHash(along, around, 122));
	};
	Skin hull;
	hull.ribs = {oval(1.15f, 0.0f, 0.455f, 0.455f, 0.455f, 9), oval(1.40f, 0.0f, 0.492f, 0.492f, 0.492f, 9), oval(2.2f, 0.0f, 0.565f, 0.565f, 0.565f, 9), oval(3.1f, 0.01f, 0.605f, 0.605f, 0.605f, 9),
		rib(3.75f, {{0.0f, 0.655f}, {0.05f, 0.653f}, {0.10f, 0.645f}, {0.43f, 0.46f}, {0.62f, 0.03f}, {0.585f, -0.22f}, {0.43f, -0.44f}, {0.23f, -0.55f}, {0.0f, -0.595f}}),
		rib(4.3f, {{0.0f, 0.70f}, {0.15f, 0.695f}, {0.31f, 0.67f}, {0.52f, 0.42f}, {0.635f, 0.03f}, {0.60f, -0.23f}, {0.44f, -0.45f}, {0.23f, -0.56f}, {0.0f, -0.605f}}),
		rib(5.2f, {{0.0f, 0.74f}, {0.17f, 0.735f}, {0.345f, 0.71f}, {0.55f, 0.43f}, {0.645f, 0.02f}, {0.61f, -0.24f}, {0.45f, -0.46f}, {0.23f, -0.57f}, {0.0f, -0.615f}}),
		rib(5.95f, {{0.0f, 1.06f}, {0.10f, 1.05f}, {0.20f, 1.005f}, {0.54f, 0.52f}, {0.65f, 0.02f}, {0.615f, -0.25f}, {0.45f, -0.47f}, {0.23f, -0.58f}, {0.0f, -0.625f}}),
		rib(7.0f, {{0.0f, 1.08f}, {0.135f, 1.06f}, {0.26f, 0.98f}, {0.55f, 0.53f}, {0.66f, 0.01f}, {0.62f, -0.25f}, {0.455f, -0.475f}, {0.235f, -0.585f}, {0.0f, -0.63f}}),
		rib(9.0f, {{0.0f, 1.05f}, {0.14f, 1.03f}, {0.265f, 0.95f}, {0.55f, 0.51f}, {0.66f, 0.0f}, {0.62f, -0.25f}, {0.455f, -0.475f}, {0.235f, -0.585f}, {0.0f, -0.63f}}),
		rib(11.0f, {{0.0f, 0.97f}, {0.13f, 0.95f}, {0.245f, 0.875f}, {0.52f, 0.47f}, {0.64f, 0.0f}, {0.60f, -0.25f}, {0.44f, -0.46f}, {0.225f, -0.575f}, {0.0f, -0.615f}}),
		rib(12.7f, {{0.0f, 0.83f}, {0.125f, 0.81f}, {0.235f, 0.745f}, {0.48f, 0.42f}, {0.60f, 0.0f}, {0.565f, -0.23f}, {0.415f, -0.43f}, {0.215f, -0.54f}, {0.0f, -0.575f}}),
		oval(14.0f, 0.0f, 0.515f, 0.515f, 0.515f, 9)};
	hull.cuts = {-1.42f, -3.76f, -5.94f, -13.0f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.755f && s < 5.945f && q.u < 2.0f) return hole();
		if (s < 1.42f) return steelPaint(hexColor(0xB4B9BA), 0.30f);
		if (s > 2.3f && s < 3.8f && q.u < 1.9f) return dull(hexColor(0x3A4643), 0.75f); // keeps the light out of the pilot's eyes
		if (s > 13.0f) return hot(hexColor(0x8A857C) * (0.8f + 0.4f * latticeHash(static_cast<int>(s * 4.0f), static_cast<int>(q.u * 1.5f), 123)), 0.38f);
		return skinPaint(tone(q.p, q.n), 0.36f, 0.55f);
	};
	const PaintFn section = bodyPaint(tone, 0.36f, 0.55f);
	const SkinFn wingPaint = foilPaint(tone, 0.36f, 0.55f);
	Foil wing;
	wing.st = {ws(6.35f, 0.58f, -0.05f, 5.75f, 0.046f), ws(8.66f, 2.08f, -0.08f, 3.30f, 0.045f), ws(10.72f, 3.42f, -0.105f, 0.92f, 0.045f), ws(11.02f, 3.577f, -0.11f, 0.45f, 0.045f)};
	Foil tail;
	tail.st = {ws(13.0f, 0.50f, -0.02f, 1.98f, 0.045f), ws(14.90f, 1.84f, -0.02f, 0.80f, 0.040f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(10.05f, 0.0f, 0.88f, 4.30f, 0.055f), ws(12.85f, 0.0f, 2.48f, 1.60f, 0.045f)};
	fin.cuts = {0.80f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return q.v > 0.80f ? skinPaint(dielectric, 0.5f) : skinPaint(tone(q.p, {0.0f, 1.0f, 0.0f}), 0.36f, 0.55f); };

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.16f, 4.8f, hullPaint);
		b.foil(wing, 0.0f, 0.08f, 0.0f, 1.0f, 2.0f, 18.0f, wingPaint);
		b.foil(wing, 0.08f, 1.0f, 0.0f, 0.79f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.0f, 1.85f, 0.0f, 0.70f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.85f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.08f, 1.0f, 0.79f, side, Drive::Flap, 0.0f, 0.06f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.85f, 0.70f, side, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(14.15f, 0.5f, -0.02f), {0.0f, 1.0f, 0.0f}, side, 0.38f, 0.06f, 0.0f, [&](MeshBuilder& m) {
			m.foil(tail, 0.0f, 1.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint);
			m.loft({{-14.45f, 1.86f, -0.02f, 0.008f, 0.008f, 0.008f, 2.0f}, {-14.75f, 1.86f, -0.02f, 0.030f, 0.030f, 0.030f, 2.0f}, {-15.60f, 1.86f, -0.02f, 0.028f, 0.028f, 0.028f, 2.0f}, {-15.74f, 1.86f, -0.02f, 0.012f, 0.012f, 0.012f, 2.0f}}, 2, m.parts(12.0f), section); // a weight against flutter
			if (!k.distant) spars(m, tail, 0.06f, 0.94f, {0.16f, 0.46f, 0.76f}, 0.10f);
		});
		pylon(b, 8.55f, 1.95f, -0.12f, 1.75f, 0.24f, under);
		buildStore(b, Store::R3, st(9.35f, 1.95f, -0.45f));
		pylon(b, 9.45f, 2.75f, -0.13f, 1.35f, 0.20f, under);
		buildStore(b, Store::R60, st(10.05f, 2.75f, -0.42f));
		trimmings(k, b, wing, 2.0f, side);
		if (k.distant) { gear(k, side, st(7.95f, 0.95f, -0.18f), st(8.10f, 1.36f, -1.22f), 0.40f, 0.22f, false, under); return; }
		noseNumber(b, hull, "46", 2.55f, 4.35f, side, 0.44f, vermilion, hexColor(0xE8ECEA));
		badge(b, onFoil(wing, 1.35f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.34f, false, vermilion);
		badge(b, onFoil(fin, 0.46f, 0.40f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.27f, false, vermilion);
		quilt(b, hull, section, 21, 1.5f, 3.6f, 2.4f, 3.7f, 0.70f);
		quilt(b, hull, section, 22, 1.5f, 5.6f, 5.2f, 6.6f, 0.82f);
		quilt(b, hull, section, 23, 6.1f, 12.8f, 0.4f, 1.7f, 0.95f);
		quilt(b, hull, section, 24, 6.0f, 12.8f, 2.2f, 3.3f, 0.90f);
		quilt(b, hull, section, 25, 6.4f, 13.4f, 6.3f, 7.8f, 0.95f);
		quilt(b, hull, section, 26, 11.9f, 13.9f, 4.4f, 5.9f, 0.65f);
		quilt(b, wing, 1.0f, section, 27, 0.12f, 1.8f, 0.15f, 0.70f, 6);
		quilt(b, wing, -1.0f, section, 28, 0.50f, 1.8f, 0.20f, 0.68f, 4);
		quilt(b, fin, 1.0f, section, 29, 0.05f, 0.74f, 0.12f, 0.66f, 4);
		spars(b, wing, 0.10f, 2.9f, {0.12f, 0.36f, 0.68f}, 0.10f);
		spars(b, fin, 0.03f, 0.78f, {0.10f, 0.40f, 0.68f}, 0.10f);
		hinges(b, wing, 0.12f, 0.98f, 0.79f, 4, dull(kDark, 0.6f));
		hinges(b, wing, 1.03f, 1.83f, 0.70f, 4, dull(kDark, 0.6f));
		hinges(b, fin, 0.10f, 0.76f, 0.74f, 4, dull(kDark, 0.6f));
		jacks(b, wing, {0.55f}, 0.80f, -1.0f, 0.70f, skinPaint(under, 0.4f, 0.4f), 0.040f, 0.050f);
		jacks(b, wing, {1.42f}, 0.72f, -1.0f, 0.60f, skinPaint(under, 0.4f, 0.4f), 0.040f, 0.050f);
		fence(b, wing, 1.88f, 0.05f, 0.72f, 0.10f, section(st(10.0f, 3.0f, 0.0f), {0.0f, 1.0f, 0.0f}));
		// Doors in the flank that let in more air on the ground, and the slots of the bleed air behind the lip
		louvres(b, onSkin(hull, 3.15f, 3.62f, 3.6f, 4.8f), 7, section);
		louvres(b, onSkin(hull, 1.55f, 1.80f, 3.5f, 4.6f), 4, section, 0.010f);
		louvres(b, onSkin(hull, 12.15f, 12.55f, 2.5f, 3.2f), 6, section);
		vane(b, hull.spot(-2.35f, 4.9f), hull.normal(-2.35f, 4.9f));
		for (const float s : {7.4f, 9.6f, 11.3f}) scoop(b, hull.spot(-s, 2.55f), hull.normal(-s, 2.55f), 0.24f, 0.12f, 0.05f, section(hull.spot(-s, 2.5f), {0.0f, 0.0f, 1.0f}));
		hatch(b, onSkin(hull, 6.4f, 7.1f, 5.1f, 6.1f), section); // air brakes at the sides of the belly
		gear(k, side, st(7.95f, 0.95f, -0.18f), st(8.10f, 1.36f, -1.22f), 0.40f, 0.22f, false, under);
	});
	gear(k, 1.0f, st(4.75f, 0.0f, -0.50f), st(4.60f, 0.0f, -1.38f), 0.24f, 0.16f, false, under);
	MeshBuilder& b = k.body;
	// The mouth, and the cone that slides in it
	const Section mouth{-1.15f, 0.0f, 0.0f, 0.455f, 0.455f, 0.455f, 2.0f};
	intake(b, mouth, {-3.4f, 0.0f, -0.02f, 0.38f, 0.38f, 0.38f, 2.0f}, hexColor(0xB4B9BA), 0.018f);
	turned(b, st(0.80f, 0.0f, 0.0f), {-1.0f, 0.0f, 0.0f}, {{0.0f, 0.004f}, {0.04f, 0.020f}, {0.34f, 0.150f}, {0.56f, 0.262f}, {0.70f, 0.310f}, {1.05f, 0.330f}, {1.9f, 0.24f}}, std::max(12, b.parts(40.0f)), [&](size_t i) { return i < 5 ? dull(dielectric, 0.42f) : dull(hexColor(0x3A3E40), 0.5f); });
	b.foil(fin, 0.0f, 0.06f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	b.foil(fin, 0.06f, 0.78f, 0.0f, 0.74f, 10.0f, 18.0f, finPaint);
	b.foil(fin, 0.78f, 1.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	k.flap(fin, 0.06f, 0.78f, 0.74f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	Foil fillet;
	fillet.up = fin.up;
	fillet.st = {ws(9.0f, 0.0f, 0.98f, 1.9f, 0.05f), ws(10.55f, 0.0f, 1.20f, 0.6f, 0.08f)};
	b.foil(fillet, 0.0f, 1.0f, 0.0f, 1.0f, 4.0f, 12.0f, finPaint);
	Foil keel;
	keel.up = fin.up;
	keel.st = {ws(9.95f, 0.0f, -0.56f, 2.85f, 0.03f), ws(10.75f, 0.0f, -0.98f, 1.80f, 0.025f)};
	b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 14.0f, all(section(st(11.0f, 0.0f, -0.8f), {0.0f, 1.0f, 0.0f})));
	petals(k, 1.0f, st(13.95f, 0.0f, 0.0f), 0.485f, 0.405f, 0.66f, 14, hexColor(0x6C665E), Burner::Ejector, 1.1f);
	b.loft({{-12.6f, 0.0f, 0.80f, 0.05f, 0.05f, 0.05f, 2.2f}, {-13.2f, 0.0f, 0.79f, 0.14f, 0.13f, 0.14f, 2.2f}, {-14.4f, 0.0f, 0.76f, 0.135f, 0.13f, 0.13f, 2.1f}, {-14.68f, 0.0f, 0.75f, 0.08f, 0.08f, 0.08f, 2.0f}}, b.parts(5.0f), b.parts(22.0f), section); // holds the brake parachute
	b.boxTapered(st(8.3f, 0.0f, -0.68f), {0.85f, 0.045f, 0.05f}, 0.92f, 1.0f, skinPaint(under), skinPaint(under));
	buildStore(b, Store::Drop800, st(8.5f, 0.0f, -0.97f));

	Canopy c;
	c.crown = {{3.76f, 0.66f}, {4.02f, 0.89f}, {4.36f, 1.09f}, {4.8f, 1.195f}, {5.3f, 1.18f}, {5.94f, 1.065f}};
	c.bows = {{4.36f, 4.41f}, {5.46f, 5.93f}};
	c.mirrorZ = 0.98f; c.mirrorSize = 0.62f;
	c.sillFrame = 0.55f;
	c.tint = hexColor(0x8C9C96);
	c.frame = skinPaint(metal, 0.36f, 0.55f);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.88f; p.back = 5.62f; p.halfWidth = 0.37f; p.sill = 0.67f; p.floor = -0.30f;
	p.panelTop = 0.655f;
	p.seats = {{4.92f, 0.925f}};
	p.helmet = hexColor(0xE2E4E0);
	p.office = Office::MiG21; p.levers = 1; p.glass = 0.052f; p.posts = 0.0075f;
	p.wall = hexColor(0x3F6E70); p.board = hexColor(0x477A7E);
	pit(k, p);
	boom(k, 0.0f, 1.35f, 0.0f, 0.545f, 0.026f, true);
	b.boxTapered(st(1.55f, 0.0f, 0.54f), {0.34f, 0.045f, 0.045f}, 0.6f, 0.5f, section(st(1.5f, 0.0f, 0.5f), {0.0f, 0.0f, 1.0f}), section(st(1.5f, 0.0f, 0.5f), {0.0f, 0.0f, 1.0f}));
	twinGun(k, 5.35f, 0.0f, -0.71f, skinPaint(under, 0.4f, 0.4f));
	if (!k.distant) {
		b.ring(st(1.155f, 0.0f, 0.0f), {1.0f, 0.0f, 0.0f}, 0.446f, 0.010f, 48, 8, steelPaint(hexColor(0xC4C8C9), 0.25f));
		for (const float s : {6.7f, 9.1f}) blade(b, s, 0.0f, 1.07f, 0.26f, 0.16f, kDark);
		for (const float y : {-0.035f, 0.0f, 0.035f}) b.tube(st(2.62f + std::fabs(y) * 2.0f, y, 0.60f), st(2.66f + std::fabs(y) * 2.0f, y, 0.69f), 0.005f, 0.004f, 6, dull(kDark)); // the answers to a friend's question
		beacon(b, st(7.7f, 0.0f, 1.07f), hexColor(0xFF3020));
		b.ellipsoid(st(14.42f, 0.0f, 2.30f), {0.05f, 0.03f, 0.04f}, 12, plain(lamp_(hexColor(0xF4F2E8), 3.0f)));
	}
	k.info.nozzles = {k.at(14.55f, 0.0f, 0.0f)};
	k.info.nozzleRadius = 0.38f;
	k.info.wingtips = {k.at(11.4f, 3.57f, -0.11f), k.at(11.4f, -3.57f, -0.11f)};
	k.info.rails = {k.at(9.3f, 1.95f, -0.6f), k.at(9.3f, -1.95f, -0.6f)};
	k.info.gun = k.at(4.90f, 0.0f, -0.71f);
	k.info.ground = -1.62f;
}

// ---- MiG-23MLD ------------------------------------------------------------------------------------
// 16.70 m long with its probe, span 13.97 m spread and 7.78 m swept, height 4.82 m; one engine, wings that
// swing from 16 to 72 degrees, and a fin below the tail that folds aside before the wheels touch.

void buildMig23(Craft& k) {
	const Color sand = hexColor(0xB49C72), brown = hexColor(0x7E5E40), green = hexColor(0x5E6B47), under = hexColor(0x9FB3BE), rim = hexColor(0x99A1A3), bare = hexColor(0x807A71);
	const Tone tone = [=](const Vec3& p, const Vec3& n) {
		if (n.z < -0.28f) return under;
		const float one = noise2(p.x * 0.40f + 11.0f, p.y * 0.40f + p.z * 0.45f, 41), two = noise2(p.x * 0.34f - 4.0f, p.y * 0.36f - p.z * 0.35f, 42);
		return lerp(lerp(sand, green, smoothstep(0.02f, 0.10f, one)), brown, smoothstep(0.08f, 0.16f, two));
	};
	Skin hull;
	hull.ribs = {oval(1.0f, -0.08f, 0.012f, 0.012f, 0.012f, 9), oval(1.35f, -0.08f, 0.14f, 0.14f, 0.14f, 9), oval(2.05f, -0.06f, 0.325f, 0.32f, 0.32f, 9), oval(2.95f, -0.03f, 0.475f, 0.465f, 0.47f, 9),
		rib(3.7f, {{0.0f, 0.50f}, {0.05f, 0.498f}, {0.10f, 0.49f}, {0.40f, 0.33f}, {0.555f, 0.0f}, {0.535f, -0.26f}, {0.42f, -0.48f}, {0.23f, -0.59f}, {0.0f, -0.62f}}),
		rib(4.3f, {{0.0f, 0.56f}, {0.17f, 0.555f}, {0.35f, 0.53f}, {0.54f, 0.30f}, {0.625f, -0.02f}, {0.605f, -0.31f}, {0.48f, -0.55f}, {0.26f, -0.67f}, {0.0f, -0.70f}}),
		rib(5.3f, {{0.0f, 0.62f}, {0.19f, 0.615f}, {0.38f, 0.59f}, {0.58f, 0.34f}, {0.665f, -0.02f}, {0.645f, -0.35f}, {0.52f, -0.62f}, {0.28f, -0.75f}, {0.0f, -0.78f}}),
		rib(6.1f, {{0.0f, 0.985f}, {0.10f, 0.975f}, {0.20f, 0.935f}, {0.62f, 0.62f}, {0.70f, 0.05f}, {0.68f, -0.36f}, {0.55f, -0.67f}, {0.30f, -0.80f}, {0.0f, -0.83f}}),
		rib(7.4f, {{0.0f, 1.01f}, {0.20f, 0.99f}, {0.40f, 0.93f}, {0.86f, 0.77f}, {0.98f, 0.30f}, {0.90f, -0.34f}, {0.66f, -0.70f}, {0.36f, -0.83f}, {0.0f, -0.86f}}),
		rib(9.6f, {{0.0f, 1.01f}, {0.22f, 0.99f}, {0.44f, 0.94f}, {0.92f, 0.79f}, {1.06f, 0.30f}, {0.96f, -0.34f}, {0.70f, -0.71f}, {0.38f, -0.84f}, {0.0f, -0.87f}}),
		rib(12.0f, {{0.0f, 0.93f}, {0.20f, 0.91f}, {0.40f, 0.85f}, {0.76f, 0.64f}, {0.89f, 0.15f}, {0.81f, -0.33f}, {0.60f, -0.65f}, {0.32f, -0.77f}, {0.0f, -0.80f}}),
		rib(13.8f, {{0.0f, 0.76f}, {0.18f, 0.74f}, {0.35f, 0.67f}, {0.61f, 0.45f}, {0.73f, 0.06f}, {0.67f, -0.31f}, {0.50f, -0.56f}, {0.27f, -0.67f}, {0.0f, -0.70f}}),
		oval(15.0f, 0.0f, 0.645f, 0.635f, 0.645f, 9)};
	hull.cuts = {-2.9f, -3.71f, -6.09f, -13.9f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.705f && s < 6.095f && q.u < 2.0f) return hole();
		if (s < 2.9f) return dull(hexColor(0x7C8584), 0.45f);
		if (s > 13.9f) return hot(bare, 0.42f);
		return skinPaint(tone(q.p, q.n), 0.58f);
	};
	const PaintFn section = bodyPaint(tone, 0.58f);
	const SkinFn wingPaint = foilPaint(tone, 0.58f);
	Foil glove; // the root, which does not move
	glove.st = {ws(6.25f, 0.80f, 0.68f, 5.05f, 0.052f), ws(8.75f, 1.72f, 0.66f, 2.50f, 0.105f)};
	Foil wing;  // the outer wing, spread. Its root stays inside the glove
	wing.st = {ws(8.62f, 1.35f, 0.66f, 2.72f, 0.085f), ws(9.52f, 4.10f, 0.55f, 1.90f, 0.085f), ws(10.42f, 6.84f, 0.44f, 1.06f, 0.075f), ws(10.66f, 6.98f, 0.435f, 0.66f, 0.06f)};
	Foil tail;
	tail.st = {ws(12.65f, 0.74f, 0.05f, 3.25f, 0.042f), ws(15.70f, 2.74f, 0.05f, 0.96f, 0.036f), ws(16.0f, 2.87f, 0.05f, 0.64f, 0.03f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(10.75f, 0.0f, 0.86f, 4.55f, 0.050f), ws(14.10f, 0.0f, 2.97f, 1.55f, 0.034f)};
	fin.cuts = {0.88f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.88f ? hexColor(0x52695A) : tone(q.p, {0.0f, 1.0f, 0.0f}), 0.58f); };
	const Section mouth{-5.35f, 0.935f, -0.02f, 0.245f, 0.58f, 0.60f, 9.0f, 0.06f};
	const std::vector<Section> duct = {mouth, {-6.5f, 0.92f, 0.0f, 0.30f, 0.62f, 0.63f, 8.0f}, {-8.3f, 0.80f, 0.02f, 0.36f, 0.66f, 0.65f, 5.0f}, {-10.2f, 0.62f, 0.02f, 0.38f, 0.58f, 0.62f, 3.4f}, {-12.0f, 0.40f, 0.0f, 0.34f, 0.44f, 0.50f, 2.6f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.17f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(42.0f), section, false, true);
		intake(b, mouth, {-8.0f, 0.72f, 0.0f, 0.30f, 0.42f, 0.42f, 2.4f}, rim, 0.03f);
		splitter(k, b, 4.62f, 5.62f, 0.70f, -0.60f, 0.56f, 0.22f, skinPaint(rim, 0.45f));
		b.foil(glove, 0.0f, 1.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.moving(Drive::Sweep, st(9.45f, 1.50f, 0.66f), {0.0f, 0.0f, 1.0f}, side, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			m.foil(wing, 0.0f, 0.16f, 0.0f, 1.0f, 8.0f, 18.0f, wingPaint);
			slatted(k, m, wing, 0.16f, 1.95f, 0.12f, 0.75f, 8.0f, 18.0f, wingPaint);
			m.foil(wing, 0.16f, 0.72f, 0.755f, 1.0f, 8.0f, 6.0f, wingPaint);
			m.foil(wing, 0.725f, 1.32f, 0.755f, 1.0f, 8.0f, 6.0f, wingPaint);
			m.foil(wing, 1.325f, 1.95f, 0.755f, 1.0f, 8.0f, 6.0f, wingPaint);
			m.foil(wing, 1.95f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
			trimmings(k, m, wing, 1.3f, side);
			if (k.distant) return;
			badge(m, onFoil(wing, 1.05f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.36f, false, vermilion);
			for (const float v : {0.55f, 1.05f}) hatch(m, onWing(wing, v, v + 0.42f, 0.56f, 0.72f, 1.0f), section, 0.10f, 0.006f); // spoilers steer the roll
			quilt(m, wing, 1.0f, section, 31, 0.22f, 1.90f, 0.16f, 0.50f, 6);
			quilt(m, wing, -1.0f, section, 32, 0.22f, 1.90f, 0.18f, 0.68f, 6);
			spars(m, wing, 0.18f, 2.0f, {0.15f, 0.46f, 0.73f}, 0.11f);
			hinges(m, wing, 0.20f, 1.92f, 0.755f, 9, dull(kDark, 0.6f));
			jacks(m, wing, {0.42f, 1.0f, 1.62f}, 0.76f, -1.0f, 0.48f, skinPaint(under, 0.58f), 0.034f, 0.042f);
		}, 0.977f);
		k.moving(Drive::Elevator, st(14.5f, 0.74f, 0.05f), {0.0f, 1.0f, 0.0f}, side, 0.38f, 0.16f, 0.0f, [&](MeshBuilder& m) {
			m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint);
			if (!k.distant) spars(m, tail, 0.05f, 0.96f, {0.14f, 0.44f, 0.76f}, 0.12f);
		});
		pylon(b, 7.75f, 1.42f, 0.56f, 2.4f, 0.42f, under);
		buildStore(b, Store::R24, st(8.85f, 1.42f, 0.02f));
		pylon(b, 7.05f, 0.62f, -0.64f, 1.5f, 0.16f, under);
		buildStore(b, Store::R60, st(7.75f, 0.70f, -0.87f));
		b.box(st(7.75f, 0.60f, -0.82f), {0.62f, 0.10f, 0.022f}, skinPaint(under, 0.58f));
		if (k.distant) { gear(k, side, st(9.55f, 0.70f, -0.50f), st(9.75f, 1.36f, -1.43f), 0.42f, 0.24f, false, under); return; }
		noseNumber(b, hull, "63", 3.05f, 4.35f, side, 0.40f, ivory, hexColor(0x2C3033));
		badge(b, onFoil(fin, 0.48f, 0.42f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.33f, false, vermilion);
		quilt(b, hull, section, 33, 2.95f, 5.2f, 5.1f, 6.5f, 0.72f);
		quilt(b, hull, section, 34, 4.0f, 6.0f, 2.6f, 3.5f, 0.68f);
		quilt(b, hull, section, 35, 6.4f, 13.6f, 0.4f, 1.7f, 0.98f);
		quilt(b, hull, section, 36, 11.4f, 13.8f, 2.2f, 3.5f, 0.80f);
		quilt(b, hull, section, 37, 10.6f, 13.9f, 5.0f, 6.4f, 0.82f);
		quilt(b, hull, section, 38, 8.6f, 13.9f, 6.7f, 7.8f, 0.90f);
		hatches(b, duct, section, {{5.75f, 6.45f, -14.0f, 14.0f}, {6.7f, 7.6f, -40.0f, -4.0f}, {6.8f, 7.6f, 8.0f, 40.0f}, {8.0f, 9.0f, -50.0f, -14.0f}, {5.8f, 6.6f, -100.0f, -72.0f}});
		quilt(b, glove, 1.0f, section, 39, 0.05f, 0.90f, 0.15f, 0.85f, 2);
		quilt(b, fin, 1.0f, section, 40, 0.04f, 0.82f, 0.12f, 0.66f, 4);
		spars(b, fin, 0.03f, 0.86f, {0.10f, 0.40f, 0.70f}, 0.12f);
		hinges(b, fin, 0.10f, 0.76f, 0.76f, 4, dull(kDark, 0.6f));
		louvres(b, onLoft(duct, 7.75f, 8.25f, -0.12f, 0.14f), 8, section);
		louvres(b, onSkin(hull, 12.95f, 13.4f, 2.4f, 3.2f), 7, section);
		vane(b, hull.spot(-3.35f, 4.7f), hull.normal(-3.35f, 4.7f));
		probe(b, hull.spot(-3.05f, 3.6f), hull.normal(-3.05f, 3.6f), 0.13f);
		for (const float s : {10.6f, 12.4f}) scoop(b, hull.spot(-s, 2.2f), hull.normal(-s, 2.2f), 0.30f, 0.14f, 0.06f, section(hull.spot(-s, 2.2f), {0.0f, 0.0f, 1.0f}));
		cells(b, onSkin(hull, 10.2f, 11.2f, 0.9f, 1.9f), 2, 12, true);
		hatch(b, onSkin(hull, 13.95f, 14.6f, 2.0f, 3.4f), plain(hot(bare, 0.42f))); // air brakes around the tail
		hatch(b, onSkin(hull, 13.95f, 14.6f, 4.8f, 6.2f), plain(hot(bare, 0.42f)));
		gear(k, side, st(9.55f, 0.70f, -0.50f), st(9.75f, 1.36f, -1.43f), 0.42f, 0.24f, false, under);
	});
	gear(k, 1.0f, st(5.0f, 0.0f, -0.70f), st(4.95f, 0.0f, -1.58f), 0.27f, 0.15f, true, under);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 0.06f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	b.foil(fin, 0.06f, 0.80f, 0.0f, 0.76f, 10.0f, 18.0f, finPaint);
	b.foil(fin, 0.80f, 1.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	k.flap(fin, 0.06f, 0.80f, 0.76f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	Foil fillet;
	fillet.up = fin.up;
	fillet.st = {ws(8.7f, 0.0f, 0.92f, 3.4f, 0.035f), ws(11.45f, 0.0f, 1.42f, 0.9f, 0.09f)};
	b.foil(fillet, 0.0f, 1.0f, 0.0f, 1.0f, 5.0f, 12.0f, finPaint);
	Foil keel;
	keel.up = fin.up;
	keel.st = {ws(12.05f, 0.0f, -0.70f, 2.45f, 0.032f), ws(13.35f, 0.0f, -1.56f, 1.25f, 0.03f)};
	const auto lowFin = [&](MeshBuilder& m) { m.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 5.0f, 16.0f, all(skinPaint(under, 0.55f))); if (!k.distant) spars(m, keel, 0.10f, 0.95f, {0.14f, 0.5f, 0.84f}, 0.12f); };
	if (k.distant) lowFin(b);
	else k.moving(Drive::LegDoor, st(12.05f, 0.0f, -0.72f), {1.0f, 0.0f, 0.0f}, 1.0f, 0.0f, 0.0f, 0.0f, lowFin, 1.62f);
	petals(k, 1.0f, st(14.95f, 0.0f, 0.0f), 0.61f, 0.485f, 1.02f, 16, hexColor(0x6A635B), Burner::Ejector, 0.9f);

	Canopy c;
	c.crown = {{3.71f, 0.505f}, {4.0f, 0.77f}, {4.38f, 0.98f}, {4.85f, 1.10f}, {5.4f, 1.10f}, {6.09f, 0.985f}};
	c.bows = {{4.40f, 4.445f}, {5.66f, 6.08f}};
	c.mirrorZ = 0.87f; c.topMirror = true;
	c.sillFrame = 0.50f;
	c.tint = hexColor(0x8C9C96);
	c.frame = skinPaint(brown, 0.58f);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.84f; p.back = 5.80f; p.halfWidth = 0.38f; p.sill = 0.53f; p.floor = -0.42f;
	p.panelTop = 0.55f;
	p.seats = {{4.98f, 0.83f}};
	p.helmet = hexColor(0xE2E4E0);
	p.office = Office::MiG23; p.levers = 1; p.glass = 0.070f; p.posts = 0.0070f;
	p.wall = hexColor(0x42706F); p.board = hexColor(0x4C7F80);
	pit(k, p);
	boom(k, 0.0f, 1.05f, 0.0f, -0.08f, 0.024f, true);
	twinGun(k, 6.35f, 0.0f, -0.93f, skinPaint(under, 0.58f));
	if (!k.distant) {
		blister(k, b, 3.35f, 4.15f, 0.0f, -0.62f, 0.13f, 0.10f, plain(skinPaint(under, 0.58f))); // the infrared eye below the nose
		b.ellipsoid(st(3.50f, 0.0f, -0.64f), {0.09f, 0.075f, 0.065f}, 16, plain({hexColor(0x15191D), 0.4f, 0.05f}));
		blade(b, 7.4f, 0.0f, 1.0f, 0.34f, 0.24f, kDark);
		blade(b, 5.9f, 0.0f, -0.82f, 0.26f, -0.16f, kDark);
		beacon(b, hull.spot(-8.3f, 0.0f), hexColor(0xFF3020));
		beacon(b, st(10.2f, 0.0f, -0.87f), hexColor(0xFF3020));
		b.tube(st(15.15f, 0.0f, 0.84f), st(15.36f, 0.0f, 0.84f), 0.12f, 0.08f, 20, skinPaint(green, 0.58f), true, true); // cover of the brake parachute
		b.loft({{-13.6f, 0.0f, 0.80f, 0.04f, 0.05f, 0.05f, 2.0f}, {-14.2f, 0.0f, 0.83f, 0.12f, 0.12f, 0.12f, 2.0f}, {-15.16f, 0.0f, 0.84f, 0.12f, 0.12f, 0.12f, 2.0f}}, 4, 20, section);
	}
	k.info.nozzles = {k.at(15.9f, 0.0f, 0.0f)};
	k.info.nozzleRadius = 0.46f;
	k.info.wingtips = {k.at(11.2f, 6.95f, 0.44f), k.at(11.2f, -6.95f, 0.44f)};
	k.info.rails = {k.at(8.6f, 1.5f, -0.4f), k.at(8.6f, -1.5f, -0.4f)};
	k.info.gun = k.at(5.90f, 0.0f, -0.93f);
	k.info.ground = -1.85f;
}

// ---- MiG-25PD -------------------------------------------------------------------------------------
// 23.82 m long with its probe, span 14.02 m, height 6.10 m; mostly nickel steel, made for one straight line
// at nearly three times the speed of sound.

void buildMig25(Craft& k) {
	const Color grey = hexColor(0xA2A8A8), under = hexColor(0xAEB3B2), bare = hexColor(0x8C877E), rim = hexColor(0x8E9494);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(under, grey, smoothstep(-0.4f, 0.1f, n.z + 0.15f * noise2(p.x * 0.6f, p.y, 51))) * (0.95f + 0.08f * latticeHash(static_cast<int>(-p.x * 0.9f), static_cast<int>(p.z * 2.0f + 30.0f), 52)); };
	Skin hull;
	hull.ribs = {oval(0.95f, -0.20f, 0.015f, 0.015f, 0.015f, 9), oval(1.6f, -0.19f, 0.215f, 0.215f, 0.215f, 9), oval(2.9f, -0.16f, 0.465f, 0.455f, 0.455f, 9), oval(4.2f, -0.13f, 0.60f, 0.58f, 0.585f, 9),
		rib(5.15f, {{0.0f, 0.48f}, {0.05f, 0.478f}, {0.10f, 0.47f}, {0.48f, 0.28f}, {0.665f, -0.06f}, {0.63f, -0.38f}, {0.48f, -0.62f}, {0.26f, -0.74f}, {0.0f, -0.765f}}),
		rib(5.9f, {{0.0f, 0.55f}, {0.19f, 0.545f}, {0.39f, 0.52f}, {0.62f, 0.30f}, {0.73f, -0.03f}, {0.69f, -0.39f}, {0.53f, -0.66f}, {0.28f, -0.78f}, {0.0f, -0.81f}}),
		rib(7.25f, {{0.0f, 0.94f}, {0.09f, 0.935f}, {0.18f, 0.90f}, {0.72f, 0.56f}, {0.86f, 0.05f}, {0.81f, -0.37f}, {0.63f, -0.70f}, {0.34f, -0.83f}, {0.0f, -0.86f}}),
		rib(8.8f, {{0.0f, 0.99f}, {0.20f, 0.975f}, {0.42f, 0.915f}, {0.90f, 0.70f}, {1.06f, 0.18f}, {0.95f, -0.36f}, {0.76f, -0.73f}, {0.42f, -0.87f}, {0.0f, -0.89f}}),
		rib(11.0f, {{0.0f, 1.0f}, {0.26f, 0.985f}, {0.54f, 0.94f}, {1.20f, 0.80f}, {1.50f, 0.36f}, {1.10f, -0.30f}, {0.90f, -0.74f}, {0.50f, -0.89f}, {0.0f, -0.91f}}),
		rib(14.6f, {{0.0f, 0.98f}, {0.30f, 0.97f}, {0.62f, 0.93f}, {1.25f, 0.80f}, {1.60f, 0.36f}, {1.15f, -0.30f}, {0.92f, -0.74f}, {0.50f, -0.88f}, {0.0f, -0.90f}}),
		rib(18.5f, {{0.0f, 0.86f}, {0.32f, 0.86f}, {0.66f, 0.85f}, {1.20f, 0.74f}, {1.54f, 0.30f}, {1.12f, -0.30f}, {0.87f, -0.68f}, {0.46f, -0.80f}, {0.0f, -0.80f}}),
		rib(20.95f, {{0.0f, 0.52f}, {0.30f, 0.64f}, {0.66f, 0.74f}, {1.16f, 0.64f}, {1.50f, 0.16f}, {1.18f, -0.38f}, {0.86f, -0.64f}, {0.42f, -0.56f}, {0.0f, -0.42f}})};
	hull.cuts = {-4.2f, -5.16f, -7.24f, -19.4f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 5.155f && s < 7.245f && q.u < 2.0f) return hole();
		if (s < 4.2f) return dull(hexColor(0x565F60), 0.42f);
		if (s > 19.4f) return hot(bare, 0.40f);
		return skinPaint(tone(q.p, q.n), 0.42f, 0.20f);
	};
	const PaintFn section = [=](const Vec3& p, const Vec3& n) { return p.x < -19.4f ? hot(bare, 0.40f) : skinPaint(tone(p, n), 0.42f, 0.20f); };
	const SkinFn wingPaint = foilPaint(tone, 0.42f, 0.20f);
	Foil wing;
	wing.st = {ws(10.05f, 1.50f, 0.62f, 6.55f, 0.040f), ws(12.60f, 4.38f, 0.36f, 4.05f, 0.040f), ws(14.85f, 6.92f, 0.14f, 1.98f, 0.038f)};
	Foil tail;
	tail.st = {ws(18.0f, 1.46f, -0.18f, 4.45f, 0.038f), ws(21.72f, 4.42f, -0.22f, 1.66f, 0.03f)};
	Foil fin;
	const float cant = 8.0f * kPi / 180.0f;
	fin.up = {0.0f, std::cos(cant), -std::sin(cant)};
	fin.st = {ws(15.45f, 1.24f, 0.62f, 5.75f, 0.036f), ws(19.80f, 1.66f, 3.52f, 2.00f, 0.03f), ws(20.25f, 1.69f, 3.75f, 1.35f, 0.03f)};
	fin.cuts = {0.74f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return q.v > 0.74f ? dull(hexColor(0x5D6668), 0.45f) : skinPaint(tone(q.p, {0.0f, 1.0f, 0.0f}), 0.42f, 0.20f); };
	const Section mouth{-7.95f, 1.36f, -0.10f, 0.47f, 0.78f, 0.76f, 10.0f, 0.95f};
	const std::vector<Section> duct = {mouth, {-9.7f, 1.37f, -0.10f, 0.49f, 0.80f, 0.78f, 9.0f, 0.2f}, {-13.0f, 1.32f, -0.12f, 0.56f, 0.80f, 0.78f, 6.0f}, {-17.0f, 1.04f, -0.08f, 0.74f, 0.82f, 0.77f, 3.2f}, {-20.95f, 0.82f, -0.02f, 0.78f, 0.77f, 0.77f, 2.1f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.20f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(42.0f), cowling(section, 18.7f, 0.82f, -0.02f, hexColor(0x928D85)), false, false);
		intake(b, mouth, {-11.8f, 1.12f, -0.05f, 0.44f, 0.58f, 0.58f, 2.4f}, rim);
		b.foil(wing, 0.0f, 0.06f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		b.foil(wing, 0.06f, 0.84f, 0.0f, 0.79f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 0.84f, 1.72f, 0.0f, 0.75f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.72f, 2.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.06f, 0.84f, 0.79f, side, Drive::Flap, 0.0f, 0.06f, 0.0f, wingPaint);
		k.flap(wing, 0.84f, 1.72f, 0.75f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(20.4f, 1.48f, -0.18f), {0.0f, 1.0f, 0.0f}, side, 0.34f, 0.12f, 0.0f, [&](MeshBuilder& m) {
			m.foil(tail, 0.0f, 1.0f, 0.0f, 1.0f, 8.0f, 18.0f, wingPaint);
			if (!k.distant) spars(m, tail, 0.08f, 0.95f, {0.14f, 0.44f, 0.76f}, 0.15f, 0.0065f);
		});
		b.foil(fin, 0.0f, 0.12f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
		b.foil(fin, 0.12f, 0.60f, 0.0f, 0.79f, 9.0f, 18.0f, finPaint);
		b.foil(fin, 0.60f, 2.0f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
		k.flap(fin, 0.12f, 0.60f, 0.79f, side, Drive::Rudder, 0.0f, 0.0f, -0.38f, finPaint);
		Foil keel;
		keel.up = normalize(Vec3(0.0f, 0.97f, 0.24f));
		keel.st = {ws(16.9f, 1.12f, -0.52f, 3.6f, 0.03f), ws(18.6f, 1.38f, -1.46f, 1.65f, 0.03f)};
		b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 5.0f, 12.0f, all(skinPaint(under, 0.42f, 0.2f)));
		petals(k, side, st(20.9f, 0.82f, -0.02f), 0.75f, 0.665f, 1.45f, 18, hexColor(0x767067), Burner::Ejector, 0.9f);
		// Weights against flutter at the wing tips
		b.loft({{-14.30f, 6.96f, 0.14f, 0.010f, 0.010f, 0.010f, 2.0f}, {-14.70f, 6.96f, 0.14f, 0.055f, 0.062f, 0.062f, 2.2f}, {-16.60f, 6.96f, 0.14f, 0.055f, 0.062f, 0.062f, 2.2f}, {-17.05f, 6.96f, 0.14f, 0.012f, 0.012f, 0.012f, 2.0f}}, b.parts(4.0f), b.parts(16.0f), section);
		// Four of the largest missiles a fighter ever carried
		pylon(b, 11.75f, 3.05f, 0.46f, 3.1f, 0.32f, under);
		buildStore(b, Store::R40, st(13.2f, 3.05f, -0.06f));
		pylon(b, 13.35f, 4.95f, 0.28f, 2.6f, 0.30f, under);
		buildStore(b, Store::R60, st(14.3f, 4.80f, -0.10f));
		buildStore(b, Store::R60, st(14.3f, 5.10f, -0.10f));
		b.box(st(14.3f, 4.95f, -0.03f), {0.62f, 0.15f, 0.022f}, skinPaint(under));
		trimmings(k, b, wing, 1.72f, side);
		if (k.distant) { gear(k, side, st(13.5f, 1.40f, -0.60f), st(13.7f, 1.92f, -1.77f), 0.60f, 0.34f, false, under); return; }
		fence(b, wing, 0.52f, 0.01f, 0.50f, 0.15f, skinPaint(grey, 0.42f, 0.2f));
		fence(b, wing, 1.18f, 0.01f, 0.36f, 0.13f, skinPaint(grey, 0.42f, 0.2f));
		noseNumber(b, hull, "91", 4.30f, 4.45f, side, 0.46f, vermilion, hexColor(0xE8ECEA));
		badge(b, onFoil(wing, 1.05f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.50f, false, vermilion);
		badge(b, onFoil(fin, 0.40f, 0.42f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.38f, false, vermilion);
		quilt(b, hull, section, 51, 4.3f, 7.4f, 5.0f, 6.5f, 0.92f);
		quilt(b, hull, section, 52, 5.4f, 7.7f, 2.6f, 3.6f, 0.80f);
		quilt(b, hull, section, 53, 7.6f, 18.8f, 0.4f, 1.75f, 1.18f);
		quilt(b, hull, section, 54, 12.0f, 18.6f, 6.6f, 7.8f, 1.20f);
		hatches(b, duct, section, {{9.1f, 10.2f, -12.0f, 12.0f}, {9.9f, 11.2f, -110.0f, -70.0f}, {10.7f, 12.0f, -14.0f, 10.0f}, {15.1f, 16.4f, -45.0f, -8.0f}, {15.6f, 17.0f, -100.0f, -62.0f}, {16.7f, 18.1f, -45.0f, -5.0f}});
		quilt(b, wing, 1.0f, section, 55, 0.10f, 1.68f, 0.14f, 0.72f, 7);
		quilt(b, wing, -1.0f, section, 56, 0.10f, 1.68f, 0.16f, 0.70f, 6);
		quilt(b, fin, 1.0f, section, 57, 0.03f, 0.70f, 0.12f, 0.70f, 4);
		spars(b, wing, 0.08f, 1.98f, {0.12f, 0.40f, 0.70f}, 0.15f, 0.0065f);
		spars(b, fin, 0.02f, 0.72f, {0.10f, 0.40f, 0.72f}, 0.15f, 0.0065f);
		hinges(b, wing, 0.09f, 0.82f, 0.79f, 5, dull(kDark, 0.6f));
		hinges(b, wing, 0.87f, 1.70f, 0.75f, 5, dull(kDark, 0.6f));
		hinges(b, fin, 0.14f, 0.58f, 0.79f, 4, dull(kDark, 0.6f));
		jacks(b, wing, {0.30f, 0.64f}, 0.80f, -1.0f, 1.05f, skinPaint(under, 0.42f, 0.2f), 0.060f, 0.075f);
		jacks(b, wing, {1.05f, 1.45f}, 0.76f, -1.0f, 0.78f, skinPaint(under, 0.42f, 0.2f), 0.050f, 0.060f);
		louvres(b, onLoft(duct, 12.3f, 12.9f, -0.14f, 0.12f), 9, section);
		louvres(b, onSkin(hull, 18.7f, 19.25f, 0.7f, 1.7f), 8, section);
		for (const float s : {9.0f, 9.4f}) scoop(b, hull.spot(-s, 2.45f), hull.normal(-s, 2.45f), 0.24f, 0.15f, 0.055f, skinPaint(grey, 0.42f, 0.2f));
		vane(b, hull.spot(-5.0f, 4.7f), hull.normal(-5.0f, 4.7f));
		for (const float u : {3.6f, 5.2f}) probe(b, hull.spot(-4.32f, u), hull.normal(-4.32f, u), 0.15f);
		gear(k, side, st(13.5f, 1.40f, -0.60f), st(13.7f, 1.92f, -1.77f), 0.60f, 0.34f, false, under);
	});
	gear(k, 1.0f, st(7.7f, 0.0f, -0.80f), st(7.9f, 0.0f, -2.01f), 0.35f, 0.20f, true, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{5.16f, 0.485f}, {5.5f, 0.77f}, {5.9f, 0.97f}, {6.35f, 1.06f}, {6.8f, 1.03f}, {7.24f, 0.945f}};
	c.bows = {{5.86f, 5.91f}, {6.84f, 7.23f}};
	c.mirrorZ = 0.86f; c.mirrorSize = 0.70f;
	c.sillFrame = 0.55f;
	c.tint = hexColor(0x84928E);
	c.frame = skinPaint(grey, 0.42f, 0.2f);
	canopy(k, hull, c);
	Pit p;
	p.front = 5.30f; p.back = 7.0f; p.halfWidth = 0.40f; p.sill = 0.52f; p.floor = -0.44f;
	p.panelTop = 0.545f;
	p.seats = {{6.36f, 0.82f}};
	p.helmet = hexColor(0xE2E4E0);
	p.office = Office::MiG25; p.glass = 0.074f; p.posts = 0.0070f;
	p.wall = hexColor(0x45716F); p.board = hexColor(0x4F8280);
	pit(k, p);
	boom(k, 0.0f, 1.05f, 0.0f, -0.20f, 0.028f, true);
	if (!k.distant) {
		b.boxTapered(hull.spot(-13.0f, 0.0f) + Vec3(0.0f, 0.0f, 0.02f), {3.8f, 0.11f, 0.05f}, 0.98f, 0.7f, skinPaint(grey, 0.42f, 0.2f), skinPaint(grey, 0.42f, 0.2f)); // the duct for cables along the back
		blister(k, b, 4.55f, 5.35f, 0.0f, -0.73f, 0.12f, 0.09f, section);
		b.ellipsoid(st(4.72f, 0.0f, -0.76f), {0.10f, 0.08f, 0.07f}, 16, plain({hexColor(0x15191D), 0.4f, 0.05f}));
		blade(b, 10.4f, 0.0f, 1.03f, 0.42f, 0.26f, hexColor(0x596064));
		blade(b, 8.9f, 0.0f, -0.88f, 0.36f, -0.24f, hexColor(0x596064));
		beacon(b, st(9.3f, 0.0f, 1.02f), hexColor(0xFF3020));
		beacon(b, st(10.4f, 0.0f, -0.91f), hexColor(0xFF3020));
		b.loft({{-19.9f, 0.0f, 0.62f, 0.05f, 0.05f, 0.10f, 2.0f}, {-20.6f, 0.0f, 0.60f, 0.20f, 0.20f, 0.22f, 2.0f}, {-21.6f, 0.0f, 0.56f, 0.19f, 0.19f, 0.19f, 2.0f}, {-21.85f, 0.0f, 0.55f, 0.10f, 0.10f, 0.10f, 2.0f}}, 5, 22, plain(hot(bare, 0.4f))); // two brake parachutes
	}
	nozzles(k, 22.2f, 0.82f, -0.02f, 0.62f);
	k.info.wingtips = {k.at(16.8f, 6.96f, 0.14f), k.at(16.8f, -6.96f, 0.14f)};
	k.info.rails = {k.at(12.2f, 3.05f, -0.4f), k.at(12.2f, -3.05f, -0.4f)};
	k.info.gun = k.at(8.0f, 1.0f, -0.80f);
	k.info.ground = -2.37f;
}

// ---- Su-24M ---------------------------------------------------------------------------------------
// 24.53 m long with its probe, span 17.64 m spread and 10.37 m swept, height 6.19 m; a bomber for bad weather
// whose crew of two sits next to each other.

void buildSu24(Craft& k) {
	const Color top = hexColor(0x8E9BA2), low = hexColor(0xC4C9C9), rim = hexColor(0x9AA2A5), white = hexColor(0xCFD2CF), bare = hexColor(0x7C776F);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(low, top, smoothstep(-0.10f, 0.10f, p.z + 0.30f + 0.5f * n.z + 0.10f * noise2(p.x * 0.7f, p.y, 61))); };
	Skin hull;
	hull.ribs = {oval(1.25f, -0.22f, 0.012f, 0.012f, 0.012f, 9), oval(1.75f, -0.21f, 0.20f, 0.19f, 0.19f, 9), oval(2.75f, -0.17f, 0.50f, 0.46f, 0.48f, 9), oval(3.75f, -0.11f, 0.77f, 0.63f, 0.70f, 9),
		rib(4.7f, {{0.0f, 0.62f}, {0.36f, 0.605f}, {0.70f, 0.51f}, {0.92f, 0.24f}, {1.02f, -0.12f}, {0.96f, -0.47f}, {0.74f, -0.77f}, {0.40f, -0.90f}, {0.0f, -0.93f}}),
		rib(5.7f, {{0.0f, 0.78f}, {0.44f, 0.765f}, {0.84f, 0.67f}, {1.06f, 0.34f}, {1.16f, -0.08f}, {1.10f, -0.50f}, {0.86f, -0.86f}, {0.46f, -1.0f}, {0.0f, -1.02f}}),
		rib(7.6f, {{0.0f, 1.62f}, {0.52f, 1.46f}, {0.94f, 0.87f}, {1.18f, 0.46f}, {1.24f, -0.02f}, {1.18f, -0.52f}, {0.94f, -0.90f}, {0.50f, -1.04f}, {0.0f, -1.06f}}),
		rib(9.4f, {{0.0f, 1.48f}, {0.46f, 1.38f}, {0.94f, 1.08f}, {1.42f, 0.88f}, {1.55f, 0.30f}, {1.42f, -0.40f}, {1.08f, -0.88f}, {0.56f, -1.04f}, {0.0f, -1.06f}}),
		rib(12.5f, {{0.0f, 1.38f}, {0.46f, 1.30f}, {0.94f, 1.09f}, {1.48f, 0.91f}, {1.66f, 0.32f}, {1.50f, -0.42f}, {1.12f, -0.88f}, {0.58f, -1.02f}, {0.0f, -1.04f}}),
		rib(16.0f, {{0.0f, 1.28f}, {0.44f, 1.20f}, {0.88f, 1.0f}, {1.40f, 0.78f}, {1.58f, 0.25f}, {1.42f, -0.40f}, {1.06f, -0.80f}, {0.55f, -0.93f}, {0.0f, -0.95f}}),
		rib(19.5f, {{0.0f, 1.07f}, {0.40f, 1.01f}, {0.80f, 0.88f}, {1.30f, 0.64f}, {1.50f, 0.12f}, {1.34f, -0.40f}, {0.98f, -0.68f}, {0.50f, -0.74f}, {0.0f, -0.74f}}),
		rib(21.4f, {{0.0f, 0.74f}, {0.36f, 0.74f}, {0.74f, 0.71f}, {1.20f, 0.54f}, {1.42f, 0.04f}, {1.22f, -0.40f}, {0.90f, -0.58f}, {0.46f, -0.50f}, {0.0f, -0.36f}})};
	hull.cuts = {-3.6f, -4.71f, -7.59f, -20.2f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 4.705f && s < 7.595f && q.u < 2.0f) return hole();
		if (s < 3.6f) return dull(white, 0.45f);
		if (s > 20.2f) return hot(bare, 0.42f);
		return skinPaint(tone(q.p, q.n), 0.50f);
	};
	const PaintFn section = [=](const Vec3& p, const Vec3& n) { return p.x < -20.2f ? hot(bare, 0.42f) : skinPaint(tone(p, n), 0.50f); };
	const SkinFn wingPaint = foilPaint(tone, 0.50f);
	Foil glove;
	glove.st = {ws(8.35f, 1.30f, 0.94f, 6.75f, 0.050f), ws(11.05f, 2.42f, 0.94f, 3.45f, 0.095f)};
	Foil wing;
	wing.st = {ws(10.90f, 1.85f, 0.94f, 3.45f, 0.085f), ws(11.95f, 5.35f, 0.82f, 2.42f, 0.085f), ws(12.92f, 8.62f, 0.71f, 1.48f, 0.075f), ws(13.25f, 8.82f, 0.705f, 0.90f, 0.06f)};
	Foil tail;
	tail.st = {ws(18.65f, 1.45f, 0.06f, 4.05f, 0.042f), ws(22.15f, 3.92f, 0.06f, 1.95f, 0.036f), ws(22.60f, 4.18f, 0.06f, 1.50f, 0.03f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(15.0f, 0.0f, 1.20f, 6.05f, 0.045f), ws(19.10f, 0.0f, 3.82f, 2.45f, 0.032f)};
	fin.cuts = {0.90f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.90f ? white : tone(q.p + Vec3(0.0f, 0.0f, 1.0f), {0.0f, 1.0f, 0.0f}), 0.50f); };
	const Section mouth{-7.75f, 1.63f, -0.06f, 0.345f, 0.72f, 0.74f, 10.0f, 0.18f};
	const std::vector<Section> duct = {mouth, {-9.2f, 1.60f, -0.04f, 0.38f, 0.76f, 0.78f, 9.0f, 0.05f}, {-11.6f, 1.46f, -0.04f, 0.42f, 0.78f, 0.80f, 6.0f}, {-14.4f, 1.20f, -0.02f, 0.46f, 0.74f, 0.76f, 4.0f}, {-17.0f, 0.95f, 0.02f, 0.44f, 0.60f, 0.62f, 3.0f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.20f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(42.0f), section, false, true);
		intake(b, mouth, {-11.0f, 1.25f, -0.02f, 0.40f, 0.52f, 0.52f, 2.6f}, rim);
		splitter(k, b, 6.95f, 8.10f, 1.27f, -0.78f, 0.62f, 0.30f, skinPaint(rim, 0.45f));
		b.foil(glove, 0.0f, 1.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.moving(Drive::Sweep, st(12.15f, 2.12f, 0.94f), {0.0f, 0.0f, 1.0f}, side, 0.0f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			m.foil(wing, 0.0f, 0.14f, 0.0f, 1.0f, 8.0f, 18.0f, wingPaint);
			slatted(k, m, wing, 0.14f, 1.95f, 0.13f, 0.72f, 8.0f, 18.0f, wingPaint);
			m.foil(wing, 0.14f, 1.02f, 0.725f, 1.0f, 8.0f, 6.0f, wingPaint);
			m.foil(wing, 1.025f, 1.95f, 0.725f, 1.0f, 8.0f, 6.0f, wingPaint);
			m.foil(wing, 1.95f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
			trimmings(k, m, wing, 1.3f, side);
			if (k.distant) return;
			badge(m, onFoil(wing, 1.05f, 0.40f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.46f, false, vermilion);
			for (const float v : {0.40f, 0.86f}) hatch(m, onWing(wing, v, v + 0.40f, 0.55f, 0.69f, 1.0f), section, 0.12f, 0.006f);
			quilt(m, wing, 1.0f, section, 61, 0.20f, 1.90f, 0.17f, 0.50f, 7);
			quilt(m, wing, -1.0f, section, 62, 0.20f, 1.90f, 0.18f, 0.66f, 7);
			spars(m, wing, 0.18f, 2.0f, {0.16f, 0.44f, 0.70f}, 0.13f);
			hinges(m, wing, 0.20f, 1.92f, 0.725f, 10, dull(kDark, 0.6f));
			jacks(m, wing, {0.38f, 0.80f, 1.25f, 1.70f}, 0.74f, -1.0f, 0.62f, skinPaint(low, 0.5f), 0.042f, 0.052f);
		}, 0.925f);
		k.moving(Drive::Elevator, st(21.0f, 1.46f, 0.06f), {0.0f, 1.0f, 0.0f}, side, 0.36f, 0.14f, 0.0f, [&](MeshBuilder& m) {
			m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 8.0f, 18.0f, wingPaint);
			if (!k.distant) spars(m, tail, 0.05f, 0.96f, {0.14f, 0.44f, 0.76f}, 0.14f);
		});
		Foil keel;
		keel.up = normalize(Vec3(0.0f, 0.92f, 0.38f));
		keel.st = {ws(16.7f, 1.16f, -0.62f, 3.3f, 0.03f), ws(17.9f, 1.50f, -1.32f, 1.7f, 0.03f)};
		b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 4.0f, 12.0f, all(skinPaint(low, 0.5f)));
		petals(k, side, st(21.35f, 0.76f, 0.04f), 0.645f, 0.525f, 1.40f, 16, hexColor(0x6A635B), Burner::Ejector, 0.8f);
		pylon(b, 9.95f, 2.0f, 0.80f, 2.9f, 0.36f, low);
		buildStore(b, Store::Kab500, st(11.4f, 2.05f, 0.20f));
		buildStore(b, Store::Fab500, st(10.3f, 0.42f, -1.30f));
		buildStore(b, Store::Fab500, st(13.6f, 0.42f, -1.27f));
		b.boxTapered(st(10.3f, 0.42f, -1.07f), {0.55f, 0.04f, 0.05f}, 0.95f, 1.0f, skinPaint(low), skinPaint(low));
		b.boxTapered(st(13.6f, 0.42f, -1.04f), {0.55f, 0.04f, 0.05f}, 0.95f, 1.0f, skinPaint(low), skinPaint(low));
		pylon(b, 12.0f, 1.22f, -0.78f, 1.4f, 0.16f, low);
		buildStore(b, Store::R60, st(12.6f, 1.30f, -1.01f));
		if (k.distant) { gear(k, side, st(14.4f, 1.12f, -0.72f), st(14.6f, 1.66f, -1.90f), 0.47f, 0.30f, true, low); return; }
		noseNumber(b, hull, "77", 3.95f, 4.45f, side, 0.44f, vermilion, hexColor(0xE8ECEA));
		badge(b, onFoil(fin, 0.50f, 0.40f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.42f, false, vermilion);
		quilt(b, hull, section, 63, 3.8f, 7.4f, 5.0f, 6.4f, 0.96f);
		quilt(b, hull, section, 64, 4.8f, 7.5f, 2.5f, 3.4f, 0.92f);
		quilt(b, hull, section, 65, 7.9f, 19.8f, 0.4f, 1.8f, 1.20f);
		quilt(b, hull, section, 66, 15.8f, 20.0f, 2.2f, 3.6f, 1.05f);
		quilt(b, hull, section, 67, 15.0f, 20.0f, 6.3f, 7.7f, 1.15f);
		hatches(b, duct, section, {{8.3f, 9.4f, -12.0f, 12.0f}, {9.7f, 10.8f, -45.0f, -6.0f}, {9.0f, 10.2f, -108.0f, -72.0f}, {11.2f, 12.3f, -40.0f, -4.0f}, {11.0f, 12.2f, -105.0f, -68.0f}});
		quilt(b, glove, 1.0f, section, 68, 0.05f, 0.90f, 0.12f, 0.88f, 3);
		quilt(b, fin, 1.0f, section, 69, 0.04f, 0.84f, 0.12f, 0.68f, 5);
		spars(b, fin, 0.03f, 0.88f, {0.10f, 0.40f, 0.72f}, 0.14f);
		hinges(b, fin, 0.10f, 0.76f, 0.77f, 5, dull(kDark, 0.6f));
		louvres(b, onLoft(duct, 10.1f, 10.7f, 0.16f, 0.42f), 9, section);
		louvres(b, onSkin(hull, 19.6f, 20.1f, 0.8f, 1.8f), 8, section);
		cells(b, onSkin(hull, 17.2f, 18.3f, 1.0f, 1.9f), 2, 12, true);
		vane(b, hull.spot(-4.35f, 4.6f), hull.normal(-4.35f, 4.6f));
		for (const float u : {3.5f, 5.2f}) probe(b, hull.spot(-3.72f, u), hull.normal(-3.72f, u), 0.15f);
		for (const float s : {13.4f, 15.0f, 16.6f}) scoop(b, hull.spot(-s, 1.9f), hull.normal(-s, 1.9f), 0.30f, 0.16f, 0.06f, skinPaint(top, 0.5f));
		hatch(b, onSkin(hull, 11.2f, 12.9f, 6.0f, 7.3f), section, 0.12f, 0.006f); // the air brakes are doors of the wheel wells
		gear(k, side, st(14.4f, 1.12f, -0.72f), st(14.6f, 1.66f, -1.90f), 0.47f, 0.30f, true, low);
	});
	gear(k, 1.0f, st(6.2f, 0.0f, -0.92f), st(6.4f, 0.0f, -2.05f), 0.32f, 0.20f, true, low);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 0.06f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	b.foil(fin, 0.06f, 0.80f, 0.0f, 0.77f, 11.0f, 18.0f, finPaint);
	b.foil(fin, 0.80f, 1.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	k.flap(fin, 0.06f, 0.80f, 0.77f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
	const Section air{-14.0f, 0.0f, 1.50f, 0.11f, 0.12f, 0.13f, 2.6f, 0.3f}; // scoop at the foot of the fin
	b.loft({air, {-15.0f, 0.0f, 1.45f, 0.12f, 0.14f, 0.20f, 2.6f}, {-16.6f, 0.0f, 1.36f, 0.05f, 0.08f, 0.2f, 2.4f}}, b.parts(4.0f), b.parts(16.0f), section, false, true);
	intake(b, air, {-14.5f, 0.0f, 1.48f, 0.05f, 0.05f, 0.05f, 2.0f}, rim, 0.02f);

	Canopy c;
	c.crown = {{4.71f, 0.625f}, {5.0f, 0.93f}, {5.35f, 1.22f}, {5.8f, 1.45f}, {6.4f, 1.59f}, {7.0f, 1.635f}, {7.59f, 1.62f}};
	c.shape = 2.30f;
	c.bulge = 1.03f;
	const Skin roof = canopySkin(hull, c);
	Glasshouse g;
	g.shape = [&roof](float s, float e) { return roof.spot(-s, e); };
	g.rows = {4.71f, 4.80f, 5.62f, 5.73f, 6.98f, 7.12f, 7.59f};
	g.edges = {0.0f, 0.12f, 2.60f, 2.80f, 5.55f, 6.0f};
	g.glazed = [](float s, float e) {
		if (s > 4.80f && s < 5.62f) return (e > 0.12f && e < 2.60f) || (e > 2.80f && e < 5.55f);
		return s > 5.73f && s < 6.98f && e > 0.12f && e < 5.55f;
	};
	g.room0 = 4.71f; g.room1 = 7.12f;
	g.middle = 0.4f;
	g.tint = hexColor(0x8E9A8C);
	g.frame = skinPaint(top, 0.5f);
	g.skin = section;
	glasshouse(k, g);
	Cabin in;
	in.front = 5.0f; in.back = 7.10f;
	in.seat = 6.18f; in.eye = 1.13f;
	in.half = 0.90f; in.top = 1.50f; in.shelf = 0.63f;
	in.wall = hexColor(0x55787A); in.helmet = hexColor(0xE2E4E0);
	in.sight = true;
	in.office = Office::Su24;
	in.board = hexColor(0x53777B);
	cabin(k, in);
	if (k.distant) k.info.eye = k.at(in.seat, -0.47f, in.eye);
	boom(k, 0.0f, 1.35f, 0.0f, -0.22f, 0.028f, true);
	if (!k.distant) {
		b.tube(st(4.05f, 0.0f, 0.62f), st(3.35f, 0.0f, 0.58f), 0.045f, 0.035f, 14, skinPaint(top, 0.5f)); // the refuelling probe in front of the windscreen
		b.ellipsoid(st(3.30f, 0.0f, 0.58f), {0.10f, 0.05f, 0.05f}, 14, plain(steelPaint(hexColor(0xA7A9A8))));
		b.ellipsoid(st(8.5f, 0.0f, 1.56f), {0.46f, 0.16f, 0.16f}, 20, plain(skinPaint(white, 0.5f)));
		for (const float y : {-0.62f, 0.62f}) b.boxTapered(st(4.45f, y, -0.86f), {0.30f, 0.06f, 0.08f}, 0.7f, 0.8f, skinPaint(low), skinPaint(low));
		blister(k, b, 4.1f, 5.3f, 0.0f, -0.93f, 0.17f, 0.15f, plain(skinPaint(low, 0.5f))); // the window of the laser and the camera
		b.ellipsoid(st(4.36f, 0.0f, -0.96f), {0.14f, 0.12f, 0.11f}, 18, plain({hexColor(0x15191D), 0.4f, 0.05f}));
		blade(b, 10.6f, 0.0f, 1.42f, 0.40f, 0.26f, kDark);
		blade(b, 9.0f, 0.0f, -1.05f, 0.34f, -0.20f, kDark);
		beacon(b, st(11.8f, 0.0f, 1.42f), hexColor(0xFF3020));
		beacon(b, st(12.2f, 0.0f, -1.04f), hexColor(0xFF3020));
		b.loft({{-20.4f, 0.0f, 0.95f, 0.05f, 0.05f, 0.08f, 2.0f}, {-21.0f, 0.0f, 0.95f, 0.18f, 0.18f, 0.18f, 2.0f}, {-21.9f, 0.0f, 0.93f, 0.17f, 0.17f, 0.17f, 2.0f}, {-22.1f, 0.0f, 0.92f, 0.10f, 0.10f, 0.10f, 2.0f}}, 5, 22, section); // two brake parachutes
		// The rotary gun lies under the right side of the belly
		const Vec3 m = st(8.7f, 0.62f, -1.05f);
		muzzle(b, m, {0.0f, 0.10f, -1.0f}, 0.080f, 0.85f, 6);
	}
	nozzles(k, 22.6f, 0.76f, 0.04f, 0.50f);
	k.info.wingtips = {k.at(14.0f, 8.80f, 0.71f), k.at(14.0f, -8.80f, 0.71f)};
	k.info.rails = {k.at(12.2f, 1.6f, -1.1f), k.at(12.2f, -1.6f, -1.1f)};
	k.info.gun = k.at(8.0f, 0.62f, -1.12f);
	k.info.ground = -2.37f;
}
