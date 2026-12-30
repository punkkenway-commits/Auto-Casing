// Mirage F1, Mirage 2000C, Rafale C, F/A-18C, F-35A, A-10C, F-4E and JAS 39C. A part of SgAircraft.cpp, which
// includes it once, inside its unnamed namespace, after SgAircraftEast.h; it is not a header of its own.

// The cone in the mouth of a half-round intake.
void spike(MeshBuilder& b, const Vec3& tip, float len, float r, const Color& c) {
	turned(b, tip, {-1.0f, 0.0f, 0.0f}, {{0.0f, 0.003f}, {len * 0.30f, r * 0.42f}, {len * 0.55f, r * 0.80f}, {len * 0.75f, r}, {len * 1.5f, r * 1.02f}, {len * 2.4f, r * 0.55f}}, std::max(10, b.parts(30.0f)), [&](size_t i) { return i < 4 ? skinPaint(c, 0.4f) : dull(hexColor(0x34383A), 0.6f); });
}
// A rail at the tip of a wing.
void tipRail(MeshBuilder& b, float s, float y, float z, float len, const PaintFn& paint) {
	b.loft({{-s, y, z, 0.008f, 0.008f, 0.008f, 2.4f}, {-s - 0.22f, y, z, 0.045f, 0.055f, 0.055f, 3.0f}, {-s - len + 0.15f, y, z, 0.045f, 0.055f, 0.055f, 3.0f}, {-s - len, y, z, 0.02f, 0.03f, 0.03f, 3.0f}}, b.parts(3.0f), b.parts(12.0f), paint);
}
// The bent pipe of a refuelling probe that does not fold away.
void refuelProbe(Craft& k, const Vec3& root, const Vec3& bend, const Vec3& tip, const Paint& paint) {
	if (k.distant) return;
	MeshBuilder& b = k.body;
	b.tube(root, bend, 0.045f, 0.036f, 16, paint);
	b.ellipsoid(bend, {0.038f, 0.037f, 0.037f}, 14, plain(paint));
	b.tube(bend, tip, 0.036f, 0.032f, 16, paint);
	b.tube(tip, tip + Vec3(0.05f, 0.0f, 0.0f), 0.040f, 0.040f, 16, steelPaint(hexColor(0xA7A9A8)));
	b.tube(tip + Vec3(0.05f, 0.0f, 0.0f), tip + Vec3(0.17f, 0.0f, 0.0f), 0.040f, 0.018f, 16, steelPaint(hexColor(0xA7A9A8)));
}

// ---- Mirage F1 ------------------------------------------------------------------------------------
// 15.30 m long, span 8.40 m or 9.32 m over the missiles at its wing tips, height 4.50 m; a high swept wing,
// half-round intakes with movable half-cones, and one Atar engine.

void buildMirageF1(Craft& k) {
	const Color blue = hexColor(0x5F7788), silver = hexColor(0xA9B0B2), rim = hexColor(0x8E9799), sandy = hexColor(0xB39A70), brown = hexColor(0x80603F);
	const Tone tone = [=](const Vec3& p, const Vec3& n) {
		if (n.z < -0.25f) return silver;
		return lerp(sandy, lerp(brown, blue, 0.10f), smoothstep(0.0f, 0.07f, noise2(p.x * 0.36f + 5.0f, p.y * 0.42f + p.z * 0.5f, 71)));
	};
	Skin hull;
	hull.ribs = {oval(0.95f, -0.10f, 0.012f, 0.012f, 0.012f, 9), oval(1.35f, -0.10f, 0.155f, 0.15f, 0.15f, 9), oval(2.0f, -0.07f, 0.325f, 0.315f, 0.32f, 9), oval(2.75f, -0.03f, 0.46f, 0.445f, 0.46f, 9),
		rib(3.30f, {{0.0f, 0.47f}, {0.05f, 0.468f}, {0.10f, 0.46f}, {0.40f, 0.29f}, {0.545f, -0.02f}, {0.52f, -0.27f}, {0.40f, -0.47f}, {0.21f, -0.57f}, {0.0f, -0.60f}}),
		rib(3.85f, {{0.0f, 0.51f}, {0.17f, 0.505f}, {0.335f, 0.48f}, {0.51f, 0.27f}, {0.60f, -0.03f}, {0.57f, -0.30f}, {0.45f, -0.51f}, {0.24f, -0.62f}, {0.0f, -0.65f}}),
		rib(4.7f, {{0.0f, 0.55f}, {0.18f, 0.545f}, {0.36f, 0.52f}, {0.54f, 0.30f}, {0.63f, -0.02f}, {0.60f, -0.32f}, {0.47f, -0.55f}, {0.25f, -0.66f}, {0.0f, -0.69f}}),
		rib(5.45f, {{0.0f, 0.90f}, {0.10f, 0.89f}, {0.20f, 0.85f}, {0.57f, 0.54f}, {0.65f, 0.02f}, {0.62f, -0.32f}, {0.49f, -0.57f}, {0.27f, -0.69f}, {0.0f, -0.72f}}),
		rib(6.8f, {{0.0f, 0.93f}, {0.20f, 0.91f}, {0.40f, 0.84f}, {0.72f, 0.64f}, {0.78f, 0.10f}, {0.72f, -0.34f}, {0.55f, -0.62f}, {0.30f, -0.74f}, {0.0f, -0.77f}}),
		rib(9.0f, {{0.0f, 0.92f}, {0.22f, 0.90f}, {0.44f, 0.84f}, {0.78f, 0.62f}, {0.86f, 0.10f}, {0.78f, -0.34f}, {0.58f, -0.62f}, {0.31f, -0.73f}, {0.0f, -0.76f}}),
		rib(11.2f, {{0.0f, 0.82f}, {0.20f, 0.80f}, {0.38f, 0.73f}, {0.65f, 0.48f}, {0.75f, 0.04f}, {0.68f, -0.32f}, {0.51f, -0.56f}, {0.27f, -0.66f}, {0.0f, -0.68f}}),
		rib(13.0f, {{0.0f, 0.68f}, {0.17f, 0.66f}, {0.32f, 0.59f}, {0.54f, 0.37f}, {0.62f, 0.0f}, {0.57f, -0.27f}, {0.43f, -0.48f}, {0.23f, -0.57f}, {0.0f, -0.59f}}),
		oval(14.1f, 0.02f, 0.535f, 0.535f, 0.535f, 9)};
	hull.cuts = {-2.05f, -3.31f, -5.44f, -13.3f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.305f && s < 5.445f && q.u < 2.0f) return hole();
		if (s < 2.05f) return dull(hexColor(0x3A3F42), 0.45f);
		if (s > 13.3f) return hot(hexColor(0x857F76), 0.40f);
		return skinPaint(tone(q.p, q.n), 0.54f);
	};
	const PaintFn section = bodyPaint(tone, 0.54f);
	const SkinFn wingPaint = foilPaint(tone, 0.54f);
	Foil wing; // the outer panel begins with a saw-tooth
	wing.st = {ws(6.55f, 0.62f, 0.66f, 4.10f, 0.050f), ws(8.86f, 2.72f, 0.48f, 2.42f, 0.045f), ws(8.72f, 2.76f, 0.477f, 2.58f, 0.045f), ws(10.26f, 4.18f, 0.35f, 1.42f, 0.042f)};
	Foil tail;
	tail.st = {ws(12.45f, 0.48f, -0.02f, 2.05f, 0.042f), ws(14.42f, 2.24f, -0.02f, 0.86f, 0.036f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(9.65f, 0.0f, 0.80f, 4.05f, 0.050f), ws(12.62f, 0.0f, 2.86f, 1.62f, 0.036f)};
	fin.cuts = {0.92f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.92f ? hexColor(0x3F464A) : tone(q.p, {0.0f, 1.0f, 0.0f}), 0.54f); };
	const Section mouth{-5.02f, 0.80f, 0.06f, 0.345f, 0.50f, 0.50f, 2.1f, 0.10f};
	const std::vector<Section> duct = {mouth, {-5.9f, 0.80f, 0.06f, 0.40f, 0.55f, 0.55f, 2.2f}, {-7.4f, 0.70f, 0.05f, 0.44f, 0.58f, 0.60f, 2.4f}, {-9.2f, 0.54f, 0.02f, 0.40f, 0.52f, 0.56f, 2.4f}, {-10.8f, 0.36f, 0.0f, 0.33f, 0.40f, 0.46f, 2.2f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.16f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(38.0f), section, false, true);
		intake(b, mouth, {-7.2f, 0.62f, 0.02f, 0.32f, 0.38f, 0.38f, 2.0f}, rim, 0.02f);
		spike(b, st(4.70f, 0.645f, 0.06f), 0.95f, 0.245f, rim);
		b.foil(wing, 0.0f, 0.10f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.10f, 1.0f, 0.12f, 0.72f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.0f, 2.0f, 0.0f, 1.0f, 40.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 2.0f, 2.94f, 0.14f, 0.72f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 2.94f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.10f, 1.0f, 0.72f, side, Drive::Flap, 0.0f, 0.08f, 0.0f, wingPaint);
		k.flap(wing, 2.0f, 2.94f, 0.72f, side, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(13.7f, 0.48f, -0.02f), {0.0f, 1.0f, 0.0f}, side, 0.38f, 0.10f, 0.0f, [&](MeshBuilder& m) {
			m.foil(tail, 0.0f, 1.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint);
			if (!k.distant) spars(m, tail, 0.06f, 0.95f, {0.15f, 0.45f, 0.76f}, 0.10f);
		});
		Foil keel;
		keel.up = normalize(Vec3(0.0f, 0.95f, 0.30f));
		keel.st = {ws(10.9f, 0.36f, -0.56f, 2.5f, 0.03f), ws(11.75f, 0.52f, -1.02f, 1.55f, 0.03f)};
		b.foil(keel, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 14.0f, all(skinPaint(silver, 0.5f)));
		tipRail(b, 9.95f, 4.215f, 0.35f, 1.95f, section);
		buildStore(b, Store::Magic, st(10.75f, 4.34f, 0.35f));
		pylon(b, 7.95f, 2.30f, 0.47f, 2.1f, 0.30f, silver);
		buildStore(b, Store::Super530, st(9.0f, 2.30f, 0.03f));
		trimmings(k, b, wing, 2.1f, side);
		if (k.distant) { gear(k, side, st(8.55f, 0.56f, -0.52f), st(8.70f, 1.22f, -1.35f), 0.31f, 0.17f, true, silver); return; }
		noseNumber(b, hull, "14", 2.42f, 4.35f, side, 0.36f, ivory, hexColor(0x2C3033));
		badge(b, onFoil(wing, 2.35f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.33f, false, vermilion);
		badge(b, onFoil(fin, 0.45f, 0.40f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.30f, false, vermilion);
		quilt(b, hull, section, 71, 2.15f, 3.2f, 2.2f, 3.6f, 0.54f);
		quilt(b, hull, section, 72, 2.2f, 5.2f, 5.0f, 6.5f, 0.74f);
		quilt(b, hull, section, 73, 5.7f, 12.9f, 0.4f, 1.7f, 0.92f);
		quilt(b, hull, section, 74, 10.4f, 13.2f, 2.2f, 3.6f, 0.72f);
		quilt(b, hull, section, 75, 6.2f, 13.2f, 6.4f, 7.8f, 0.90f);
		hatches(b, duct, section, {{5.55f, 6.25f, -20.0f, 14.0f}, {6.5f, 7.3f, -45.0f, -8.0f}, {6.6f, 7.4f, 2.0f, 34.0f}, {7.8f, 8.7f, -52.0f, -14.0f}, {5.7f, 6.6f, -95.0f, -62.0f}});
		quilt(b, wing, 1.0f, section, 76, 0.14f, 0.96f, 0.18f, 0.66f, 3);
		quilt(b, wing, 1.0f, section, 77, 2.04f, 2.90f, 0.20f, 0.66f, 3);
		quilt(b, wing, -1.0f, section, 78, 0.40f, 0.96f, 0.18f, 0.66f, 2);
		quilt(b, fin, 1.0f, section, 79, 0.04f, 0.88f, 0.12f, 0.66f, 4);
		spars(b, wing, 0.12f, 0.97f, {0.17f, 0.42f, 0.68f}, 0.10f);
		spars(b, wing, 2.03f, 2.97f, {0.18f, 0.42f, 0.68f}, 0.10f);
		spars(b, fin, 0.03f, 0.88f, {0.10f, 0.40f, 0.70f}, 0.10f);
		hinges(b, wing, 0.13f, 0.97f, 0.72f, 4, dull(kDark, 0.6f));
		hinges(b, wing, 2.03f, 2.92f, 0.72f, 4, dull(kDark, 0.6f));
		hinges(b, fin, 0.08f, 0.80f, 0.76f, 4, dull(kDark, 0.6f));
		jacks(b, wing, {0.34f, 0.80f}, 0.74f, -1.0f, 0.70f, skinPaint(silver, 0.5f), 0.042f, 0.052f);
		jacks(b, wing, {2.42f}, 0.74f, -1.0f, 0.50f, skinPaint(silver, 0.5f), 0.036f, 0.044f);
		louvres(b, onLoft(duct, 6.0f, 6.45f, 0.70f, 0.98f), 8, section); // doors that open for the start
		louvres(b, onSkin(hull, 12.5f, 12.95f, 2.4f, 3.2f), 7, section);
		cells(b, onSkin(hull, 11.6f, 12.0f, 5.2f, 6.1f), 4, 6);
		vane(b, hull.spot(-2.95f, 4.6f), hull.normal(-2.95f, 4.6f));
		probe(b, hull.spot(-2.22f, 3.6f), hull.normal(-2.22f, 3.6f), 0.11f);
		for (const float s : {9.4f, 10.7f}) scoop(b, hull.spot(-s, 1.9f), hull.normal(-s, 1.9f), 0.24f, 0.12f, 0.05f, section(hull.spot(-s, 2.0f), {0.0f, 0.0f, 1.0f}));
		hatch(b, onLoft(duct, 5.7f, 6.7f, -1.50f, -1.12f), section); // air brakes under the intakes
		muzzle(b, st(5.35f, 0.62f, -0.66f), {0.0f, 0.5f, -1.0f}, 0.050f, 0.62f, 1);
		gear(k, side, st(8.55f, 0.56f, -0.52f), st(8.70f, 1.22f, -1.35f), 0.31f, 0.17f, true, silver);
	});
	gear(k, 1.0f, st(4.3f, 0.0f, -0.60f), st(4.45f, 0.0f, -1.43f), 0.22f, 0.13f, true, silver);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 0.06f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	b.foil(fin, 0.06f, 0.82f, 0.0f, 0.76f, 10.0f, 18.0f, finPaint);
	b.foil(fin, 0.82f, 1.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	k.flap(fin, 0.06f, 0.82f, 0.76f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	petals(k, 1.0f, st(14.05f, 0.0f, 0.02f), 0.505f, 0.435f, 0.72f, 18, hexColor(0x6A645C), Burner::Ejector, 0.95f);
	Canopy c;
	c.crown = {{3.31f, 0.475f}, {3.58f, 0.72f}, {3.95f, 0.93f}, {4.4f, 1.04f}, {4.9f, 1.02f}, {5.44f, 0.905f}};
	c.bows = {{3.92f, 3.965f}, {4.98f, 5.43f}};
	c.mirrorZ = 0.82f; c.mirrorSize = 0.62f;
	c.sillFrame = 0.48f;
	c.tint = hexColor(0x8C9A9C);
	c.frame = skinPaint(brown, 0.54f);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.44f; p.back = 5.15f; p.halfWidth = 0.37f; p.sill = 0.48f; p.floor = -0.42f;
	p.panelTop = 0.51f;
	p.seats = {{4.48f, 0.79f}};
	p.helmet = hexColor(0xE2E4E0);
	p.office = Office::MirageF1; p.levers = 1; p.glass = 0.066f; p.posts = 0.0055f;
	p.wall = hexColor(0x54595B); p.board = hexColor(0x3A3F42);
	pit(k, p);
	boom(k, 0.0f, 1.0f, 0.0f, -0.10f, 0.022f, false);
	if (!k.distant) {
		b.boxTapered(hull.spot(-6.2f, 0.0f) + Vec3(0.0f, 0.0f, 0.03f), {0.05f, 0.012f, 0.05f}, 0.6f, 1.0f, dull(kDark), dull(kDark));
		blade(b, 7.1f, 0.0f, 0.93f, 0.28f, 0.20f, kDark);
		blade(b, 5.6f, 0.0f, -0.72f, 0.26f, -0.16f, kDark);
		beacon(b, st(8.5f, 0.0f, 0.93f), hexColor(0xFF3020));
		beacon(b, st(9.2f, 0.0f, -0.77f), hexColor(0xFF3020));
		blister(k, b, 13.2f, 14.75f, 0.0f, 0.82f, 0.10f, 0.11f, section); // brake parachute
		hook(b, st(12.6f, 0.0f, -0.62f), st(14.0f, 0.0f, -0.56f));
	}
	k.info.nozzles = {k.at(14.72f, 0.0f, 0.02f)};
	k.info.nozzleRadius = 0.40f;
	k.info.wingtips = {k.at(11.6f, 4.22f, 0.35f), k.at(11.6f, -4.22f, 0.35f)};
	k.info.rails = {k.at(10.7f, 4.34f, 0.35f), k.at(10.7f, -4.34f, 0.35f)};
	k.info.gun = k.at(5.0f, 0.62f, -0.70f);
	k.info.ground = -1.66f;
}

// ---- Mirage 2000C ---------------------------------------------------------------------------------
// 14.36 m long, span 9.13 m, height 5.20 m; a delta swept 58 degrees without a tailplane, one M53 engine.

void buildMirage2000(Craft& k) {
	const Color dark = hexColor(0x5C7387), light = hexColor(0x8FA3B0), under = hexColor(0xA3B2BB), rim = hexColor(0x93A1AA);
	const Tone tone = fields(light, dark, under, 0.27f, 72.0f);
	Skin hull;
	hull.ribs = {oval(0.42f, -0.12f, 0.012f, 0.012f, 0.012f, 9), oval(0.85f, -0.115f, 0.165f, 0.16f, 0.16f, 9), oval(1.6f, -0.09f, 0.35f, 0.335f, 0.34f, 9), oval(2.35f, -0.04f, 0.465f, 0.445f, 0.47f, 9),
		rib(2.90f, {{0.0f, 0.455f}, {0.05f, 0.453f}, {0.10f, 0.445f}, {0.40f, 0.28f}, {0.545f, -0.03f}, {0.52f, -0.28f}, {0.40f, -0.48f}, {0.21f, -0.58f}, {0.0f, -0.61f}}),
		rib(3.45f, {{0.0f, 0.50f}, {0.18f, 0.495f}, {0.36f, 0.47f}, {0.52f, 0.26f}, {0.60f, -0.04f}, {0.57f, -0.31f}, {0.45f, -0.52f}, {0.24f, -0.63f}, {0.0f, -0.66f}}),
		rib(4.3f, {{0.0f, 0.54f}, {0.20f, 0.535f}, {0.40f, 0.51f}, {0.56f, 0.28f}, {0.64f, -0.03f}, {0.61f, -0.33f}, {0.48f, -0.56f}, {0.26f, -0.68f}, {0.0f, -0.71f}}),
		rib(5.25f, {{0.0f, 0.97f}, {0.10f, 0.96f}, {0.20f, 0.92f}, {0.60f, 0.52f}, {0.72f, 0.02f}, {0.68f, -0.34f}, {0.54f, -0.60f}, {0.30f, -0.72f}, {0.0f, -0.75f}}),
		rib(6.8f, {{0.0f, 0.99f}, {0.17f, 0.97f}, {0.33f, 0.88f}, {0.74f, 0.54f}, {0.88f, 0.03f}, {0.82f, -0.38f}, {0.64f, -0.64f}, {0.36f, -0.75f}, {0.0f, -0.78f}}),
		rib(9.0f, {{0.0f, 0.95f}, {0.17f, 0.92f}, {0.34f, 0.82f}, {0.74f, 0.52f}, {0.88f, 0.03f}, {0.82f, -0.38f}, {0.64f, -0.64f}, {0.36f, -0.74f}, {0.0f, -0.77f}}),
		rib(11.2f, {{0.0f, 0.84f}, {0.16f, 0.81f}, {0.32f, 0.72f}, {0.62f, 0.46f}, {0.75f, 0.02f}, {0.70f, -0.32f}, {0.54f, -0.55f}, {0.30f, -0.66f}, {0.0f, -0.68f}}),
		oval(13.15f, 0.02f, 0.59f, 0.60f, 0.585f, 9)};
	hull.cuts = {-1.95f, -2.91f, -5.24f, -12.4f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 2.905f && s < 5.245f && q.u < 2.0f) return hole();
		if (s < 1.95f) return dull(hexColor(0x2F3437), 0.42f);
		if (s > 12.4f) return hot(hexColor(0x857F76), 0.40f);
		return skinPaint(tone(q.p, q.n), 0.46f);
	};
	const PaintFn section = bodyPaint(tone, 0.46f);
	const SkinFn wingPaint = foilPaint(tone, 0.46f);
	Foil wing;
	wing.st = {ws(5.05f, 0.70f, -0.30f, 7.45f, 0.044f), ws(7.70f, 2.35f, -0.325f, 4.62f, 0.042f), ws(10.00f, 3.78f, -0.345f, 2.15f, 0.040f), ws(11.22f, 4.54f, -0.355f, 0.82f, 0.040f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(8.05f, 0.0f, 0.84f, 4.95f, 0.045f), ws(11.75f, 0.0f, 3.18f, 1.75f, 0.034f), ws(12.12f, 0.0f, 3.42f, 1.32f, 0.03f)};
	fin.cuts = {0.90f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.90f ? hexColor(0x3F464A) : tone(q.p, {0.0f, 1.0f, 0.0f}), 0.46f); };
	const Section mouth{-4.72f, 0.82f, 0.04f, 0.355f, 0.52f, 0.52f, 2.1f, 0.10f};
	const std::vector<Section> duct = {mouth, {-5.6f, 0.82f, 0.04f, 0.41f, 0.57f, 0.57f, 2.2f}, {-7.2f, 0.72f, 0.02f, 0.44f, 0.58f, 0.60f, 2.4f}, {-9.2f, 0.54f, 0.0f, 0.40f, 0.52f, 0.55f, 2.4f}, {-11.0f, 0.36f, 0.0f, 0.33f, 0.40f, 0.45f, 2.2f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.16f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(38.0f), section, false, true);
		intake(b, mouth, {-7.2f, 0.62f, 0.02f, 0.32f, 0.38f, 0.38f, 2.0f}, rim, 0.02f);
		spike(b, st(4.40f, 0.655f, 0.04f), 0.95f, 0.250f, rim);
		b.foil(wing, 0.0f, 0.06f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.06f, 1.0f, 0.06f, 0.86f, 7.0f, 20.0f, wingPaint);
		slatted(k, b, wing, 1.0f, 2.0f, 0.09f, 0.80f, 7.0f, 20.0f, wingPaint);
		b.foil(wing, 2.0f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.06f, 1.0f, 0.86f, side, Drive::Flap, 0.26f, 0.16f, 0.0f, wingPaint); // elevons
		k.flap(wing, 1.0f, 2.0f, 0.80f, side, Drive::Flap, 0.26f, 0.32f, 0.0f, wingPaint);
		Foil strake; // the small plate on the intake that keeps the air on the fin
		strake.st = {ws(5.05f, 1.14f, 0.22f, 0.85f, 0.022f), ws(5.55f, 1.42f, 0.34f, 0.32f, 0.022f)};
		b.foil(strake, 0.0f, 1.0f, 0.0f, 1.0f, 3.0f, 12.0f, wingPaint);
		pylon(b, 8.55f, 3.05f, -0.37f, 1.75f, 0.24f, under);
		buildStore(b, Store::Magic, st(9.35f, 3.05f, -0.70f));
		pylon(b, 7.35f, 2.15f, -0.36f, 2.2f, 0.30f, under);
		buildStore(b, Store::Super530, st(8.45f, 2.15f, -0.80f));
		trimmings(k, b, wing, 2.1f, side);
		if (k.distant) { gear(k, side, st(8.4f, 1.25f, -0.42f), st(8.55f, 1.70f, -1.40f), 0.37f, 0.21f, false, under); return; }
		badge(b, onFoil(wing, 1.35f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.40f, true, hexColor(0x3C4B58));
		badge(b, onFoil(fin, 0.30f, 0.52f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.32f, true, hexColor(0x3C4B58));
		noseNumber(b, hull, "20", 2.20f, 4.4f, side, 0.34f, hexColor(0xD8DEE0), hexColor(0x3C4B58));
		quilt(b, hull, section, 81, 2.05f, 2.9f, 2.2f, 3.5f, 0.48f);
		quilt(b, hull, section, 82, 2.1f, 5.0f, 5.0f, 6.5f, 0.74f);
		quilt(b, hull, section, 83, 5.6f, 12.2f, 0.4f, 1.7f, 0.92f);
		quilt(b, hull, section, 84, 10.3f, 12.3f, 2.2f, 3.6f, 0.68f);
		quilt(b, hull, section, 85, 6.0f, 12.3f, 6.4f, 7.8f, 0.90f);
		hatches(b, duct, section, {{5.4f, 6.1f, -18.0f, 10.0f}, {6.4f, 7.2f, -45.0f, -8.0f}, {6.4f, 7.2f, 2.0f, 34.0f}, {7.7f, 8.6f, -52.0f, -14.0f}});
		quilt(b, wing, 1.0f, section, 86, 0.10f, 1.90f, 0.16f, 0.74f, 7);
		quilt(b, wing, -1.0f, section, 87, 0.10f, 1.90f, 0.18f, 0.72f, 6);
		quilt(b, fin, 1.0f, section, 88, 0.04f, 0.86f, 0.12f, 0.68f, 5);
		spars(b, wing, 0.08f, 1.97f, {0.12f, 0.34f, 0.58f, 0.80f}, 0.11f);
		spars(b, fin, 0.03f, 0.88f, {0.10f, 0.40f, 0.72f}, 0.11f);
		hinges(b, wing, 0.09f, 0.97f, 0.86f, 5, dull(kDark, 0.6f));
		hinges(b, wing, 1.03f, 1.96f, 0.80f, 5, dull(kDark, 0.6f));
		hinges(b, fin, 0.08f, 0.80f, 0.78f, 5, dull(kDark, 0.6f));
		jacks(b, wing, {0.30f, 0.74f, 1.30f, 1.74f}, 0.86f, -1.0f, 0.86f, skinPaint(under), 0.048f, 0.060f);
		for (const float e : {1.0f, -1.0f}) hatch(b, onWing(wing, 0.10f, 0.34f, 0.36f, 0.46f, e), section, 0.10f, 0.006f); // air brakes above and below the wing
		louvres(b, onLoft(duct, 5.75f, 6.15f, 0.78f, 1.06f), 7, section);
		louvres(b, onSkin(hull, 11.7f, 12.15f, 2.4f, 3.2f), 7, section);
		cells(b, onSkin(hull, 11.0f, 11.4f, 5.2f, 6.1f), 4, 6);
		glow(b, onSkin(hull, 3.55f, 3.95f, 4.5f, 4.85f));
		vane(b, hull.spot(-2.60f, 4.6f), hull.normal(-2.60f, 4.6f));
		probe(b, hull.spot(-2.05f, 3.6f), hull.normal(-2.05f, 3.6f), 0.12f);
		for (const float s : {8.9f, 10.4f}) scoop(b, hull.spot(-s, 2.1f), hull.normal(-s, 2.1f), 0.24f, 0.12f, 0.05f, section(hull.spot(-s, 2.0f), {0.0f, 0.0f, 1.0f}));
		muzzle(b, st(5.05f, 0.60f, -0.68f), {0.0f, 0.5f, -1.0f}, 0.050f, 0.62f, 1);
		gear(k, side, st(8.4f, 1.25f, -0.42f), st(8.55f, 1.70f, -1.40f), 0.37f, 0.21f, false, under);
	});
	gear(k, 1.0f, st(4.5f, 0.0f, -0.64f), st(4.65f, 0.0f, -1.55f), 0.22f, 0.13f, true, under);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 0.06f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	b.foil(fin, 0.06f, 0.82f, 0.0f, 0.78f, 10.0f, 18.0f, finPaint);
	b.foil(fin, 0.82f, 2.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	k.flap(fin, 0.06f, 0.82f, 0.78f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	petals(k, 1.0f, st(13.05f, 0.0f, 0.02f), 0.57f, 0.475f, 1.29f, 18, hexColor(0x6A645C), Burner::Ejector, 0.95f);
	buildStore(b, Store::Tank, st(7.6f, 0.0f, -1.25f));
	b.boxTapered(st(7.6f, 0.0f, -0.86f), {0.75f, 0.045f, 0.10f}, 0.92f, 1.0f, skinPaint(under), skinPaint(under));
	Canopy c;
	c.crown = {{2.91f, 0.46f}, {3.2f, 0.72f}, {3.58f, 0.95f}, {4.05f, 1.10f}, {4.6f, 1.09f}, {5.24f, 0.975f}};
	c.bows = {{3.56f, 3.60f}, {4.86f, 5.23f}};
	c.mirrorZ = 0.84f; c.topMirror = true;
	c.sillFrame = 0.42f;
	c.tint = hexColor(0x8E9C9C);
	c.frame = skinPaint(dark, 0.46f);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.05f; p.back = 4.95f; p.halfWidth = 0.38f; p.sill = 0.47f; p.floor = -0.42f;
	p.panelTop = 0.54f;
	p.seats = {{4.14f, 0.83f}};
	p.office = Office::Mirage2000; p.levers = 1; p.glass = 0.088f; p.posts = 0.0042f;
	p.wall = hexColor(0x4C5254); p.board = hexColor(0x35393B);
	pit(k, p);
	boom(k, 0.0f, 0.55f, 0.0f, -0.12f, 0.018f, false);
	refuelProbe(k, st(2.92f, 0.13f, 0.42f), st(2.62f, 0.16f, 0.66f), st(1.72f, 0.16f, 0.72f), skinPaint(dark, 0.46f));
	if (!k.distant) {
		b.boxTapered(hull.spot(-8.6f, 0.0f) + Vec3(0.0f, 0.0f, 0.01f), {1.5f, 0.10f, 0.05f}, 0.95f, 0.6f, skinPaint(light), skinPaint(light));
		blade(b, 6.4f, 0.0f, 0.99f, 0.28f, 0.18f, kDark);
		blade(b, 5.4f, 0.0f, -0.75f, 0.26f, -0.15f, kDark);
		beacon(b, st(7.4f, 0.0f, 0.99f), hexColor(0xFF3020));
		beacon(b, st(10.2f, 0.0f, -0.74f), hexColor(0xFF3020));
		blister(k, b, 12.35f, 13.95f, 0.0f, 0.80f, 0.11f, 0.12f, section);
		hook(b, st(11.6f, 0.0f, -0.65f), st(13.1f, 0.0f, -0.60f));
	}
	k.info.nozzles = {k.at(14.25f, 0.0f, 0.02f)};
	k.info.nozzleRadius = 0.45f;
	k.info.wingtips = {k.at(12.0f, 4.54f, -0.355f), k.at(12.0f, -4.54f, -0.355f)};
	k.info.rails = {k.at(9.2f, 3.05f, -0.8f), k.at(9.2f, -3.05f, -0.8f)};
	k.info.gun = k.at(4.7f, 0.60f, -0.72f);
	k.info.ground = -1.77f;
}

// ---- Rafale C -------------------------------------------------------------------------------------
// 15.27 m long, span 10.90 m over the missiles, height 5.34 m; delta wing, foreplanes close to it, two M88
// engines, intakes tucked under the shoulders.

void buildRafale(Craft& k) {
	const Color grey = hexColor(0x767F86), under = hexColor(0x838C92), nose = hexColor(0x555C61);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(under, grey, smoothstep(-0.5f, 0.1f, n.z + 0.2f * noise2(p.x * 0.8f, p.y, 91))); };
	Skin hull;
	hull.ribs = {oval(0.38f, -0.17f, 0.012f, 0.012f, 0.012f, 9), oval(0.75f, -0.165f, 0.145f, 0.14f, 0.14f, 9), oval(1.4f, -0.13f, 0.325f, 0.305f, 0.31f, 9), oval(2.2f, -0.08f, 0.475f, 0.44f, 0.46f, 9),
		rib(2.95f, {{0.0f, 0.44f}, {0.05f, 0.438f}, {0.10f, 0.43f}, {0.42f, 0.27f}, {0.58f, -0.06f}, {0.55f, -0.30f}, {0.42f, -0.49f}, {0.22f, -0.59f}, {0.0f, -0.615f}}),
		rib(3.5f, {{0.0f, 0.485f}, {0.19f, 0.48f}, {0.38f, 0.455f}, {0.55f, 0.25f}, {0.66f, -0.05f}, {0.61f, -0.31f}, {0.47f, -0.52f}, {0.25f, -0.62f}, {0.0f, -0.65f}}),
		rib(4.6f, {{0.0f, 0.56f}, {0.23f, 0.555f}, {0.46f, 0.53f}, {0.68f, 0.34f}, {0.80f, 0.05f}, {0.66f, -0.28f}, {0.50f, -0.53f}, {0.27f, -0.64f}, {0.0f, -0.67f}}),
		rib(5.75f, {{0.0f, 1.0f}, {0.12f, 0.985f}, {0.24f, 0.93f}, {0.80f, 0.55f}, {1.04f, 0.22f}, {0.88f, -0.20f}, {0.60f, -0.48f}, {0.32f, -0.60f}, {0.0f, -0.64f}}),
		rib(7.2f, {{0.0f, 1.02f}, {0.20f, 0.99f}, {0.40f, 0.89f}, {0.92f, 0.56f}, {1.18f, 0.20f}, {1.14f, -0.28f}, {0.94f, -0.66f}, {0.52f, -0.80f}, {0.0f, -0.80f}}),
		rib(9.2f, {{0.0f, 0.98f}, {0.21f, 0.95f}, {0.42f, 0.85f}, {0.92f, 0.52f}, {1.16f, 0.14f}, {1.12f, -0.32f}, {0.92f, -0.69f}, {0.52f, -0.82f}, {0.0f, -0.84f}}),
		rib(11.4f, {{0.0f, 0.86f}, {0.22f, 0.83f}, {0.44f, 0.74f}, {0.86f, 0.46f}, {1.06f, 0.08f}, {1.0f, -0.32f}, {0.82f, -0.60f}, {0.48f, -0.71f}, {0.0f, -0.72f}}),
		rib(13.1f, {{0.0f, 0.68f}, {0.22f, 0.67f}, {0.46f, 0.60f}, {0.80f, 0.37f}, {0.95f, 0.03f}, {0.88f, -0.27f}, {0.70f, -0.47f}, {0.42f, -0.54f}, {0.0f, -0.50f}}),
		rib(14.1f, {{0.0f, 0.42f}, {0.22f, 0.47f}, {0.46f, 0.46f}, {0.76f, 0.30f}, {0.88f, 0.0f}, {0.82f, -0.25f}, {0.64f, -0.40f}, {0.40f, -0.42f}, {0.0f, -0.32f}})};
	hull.cuts = {-1.75f, -2.96f, -5.74f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 2.955f && s < 5.745f && q.u < 2.0f) return hole();
		if (s < 1.75f) return dull(nose, 0.45f);
		return skinPaint(tone(q.p, q.n), 0.48f);
	};
	const PaintFn section = bodyPaint(tone, 0.48f);
	const SkinFn wingPaint = foilPaint(tone, 0.48f);
	Foil wing;
	wing.st = {ws(6.35f, 1.02f, 0.16f, 6.35f, 0.044f), ws(8.75f, 3.20f, 0.12f, 3.75f, 0.042f), ws(10.90f, 5.16f, 0.09f, 1.42f, 0.040f)};
	Foil fore;
	fore.up = normalize(Vec3(0.0f, 0.10f, 0.99f));
	fore.st = {ws(4.95f, 0.86f, 0.44f, 1.62f, 0.05f), ws(6.10f, 1.94f, 0.33f, 0.98f, 0.045f), ws(6.55f, 2.16f, 0.31f, 0.52f, 0.035f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(9.55f, 0.0f, 0.76f, 4.45f, 0.045f), ws(12.85f, 0.0f, 3.18f, 1.62f, 0.034f), ws(13.22f, 0.0f, 3.42f, 1.18f, 0.03f)};
	fin.cuts = {0.88f, 0.93f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.93f ? nose : (q.v > 0.88f ? teal : tone(q.p, {0.0f, 1.0f, 0.0f})), 0.48f); };
	const Section mouth{-5.55f, 0.78f, -0.40f, 0.315f, 0.40f, 0.42f, 3.0f, 0.42f, 0.30f};
	const std::vector<Section> duct = {mouth, {-6.6f, 0.80f, -0.38f, 0.36f, 0.42f, 0.43f, 3.0f, 0.10f, 0.12f}, {-8.4f, 0.74f, -0.34f, 0.41f, 0.40f, 0.44f, 3.0f}, {-10.4f, 0.62f, -0.26f, 0.42f, 0.36f, 0.40f, 2.8f}, {-12.4f, 0.48f, -0.14f, 0.38f, 0.32f, 0.34f, 2.4f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.17f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(38.0f), section, false, true);
		intake(b, mouth, {-8.0f, 0.60f, -0.26f, 0.33f, 0.36f, 0.36f, 2.2f}, grey);
		b.foil(wing, 0.0f, 0.05f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.05f, 1.0f, 0.10f, 0.85f, 7.0f, 20.0f, wingPaint);
		slatted(k, b, wing, 1.0f, 1.94f, 0.13f, 0.78f, 7.0f, 20.0f, wingPaint);
		b.foil(wing, 1.94f, 2.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.05f, 1.0f, 0.85f, side, Drive::Flap, 0.16f, 0.24f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.94f, 0.78f, side, Drive::Flap, 0.16f, 0.32f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(5.95f, 0.88f, 0.43f), {0.0f, 0.99f, -0.10f}, side, -0.42f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			m.foil(fore, 0.0f, 2.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint);
			if (!k.distant) spars(m, fore, 0.06f, 0.96f, {0.16f, 0.48f, 0.80f}, 0.09f);
		});
		petals(k, side, st(13.92f, 0.435f, 0.02f), 0.425f, 0.335f, 1.33f, 15, hexColor(0x5F5A55), Burner::Feathers);
		tipRail(b, 10.75f, 5.20f, 0.09f, 1.75f, section);
		buildStore(b, Store::Mica, st(11.35f, 5.305f, 0.09f));
		pylon(b, 9.25f, 3.75f, 0.09f, 1.95f, 0.24f, under);
		buildStore(b, Store::Mica, st(10.3f, 3.75f, -0.24f));
		pylon(b, 7.9f, 2.55f, 0.09f, 2.4f, 0.32f, under);
		buildStore(b, Store::Tank, st(8.9f, 2.55f, -0.58f));
		buildStore(b, Store::Meteor, st(9.4f, 0.98f, -0.93f));
		trimmings(k, b, wing, 1.8f, side);
		if (k.distant) { gear(k, side, st(9.2f, 0.98f, -0.55f), st(9.35f, 1.55f, -1.51f), 0.40f, 0.24f, false, under); return; }
		badge(b, onFoil(wing, 1.35f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.40f, true, hexColor(0x4A5359));
		badge(b, onFoil(fin, 0.30f, 0.44f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.30f, true, hexColor(0x4A5359));
		stencil(b, "LF", onFoil(fin, 0.70f, side > 0.0f ? 0.62f : 0.34f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.24f, hexColor(0x4A5359));
		quilt(b, hull, section, 91, 1.9f, 2.9f, 2.2f, 3.5f, 0.54f);
		quilt(b, hull, section, 92, 1.9f, 5.3f, 5.0f, 6.5f, 0.78f);
		quilt(b, hull, section, 93, 5.9f, 13.6f, 0.5f, 1.7f, 0.96f);
		quilt(b, hull, section, 94, 6.2f, 13.6f, 2.2f, 3.4f, 0.90f);
		quilt(b, hull, section, 95, 9.0f, 13.6f, 6.6f, 7.8f, 0.88f);
		hatches(b, duct, section, {{6.3f, 7.1f, -40.0f, -8.0f}, {7.4f, 8.3f, -50.0f, -16.0f}, {6.5f, 7.5f, -100.0f, -64.0f}, {8.6f, 9.5f, -46.0f, -12.0f}, {9.9f, 10.8f, -86.0f, -50.0f}});
		quilt(b, wing, 1.0f, section, 96, 0.08f, 1.88f, 0.16f, 0.72f, 7);
		quilt(b, wing, -1.0f, section, 97, 0.08f, 1.88f, 0.18f, 0.70f, 6);
		quilt(b, fin, 1.0f, section, 98, 0.04f, 0.84f, 0.12f, 0.68f, 5);
		spars(b, wing, 0.07f, 1.95f, {0.14f, 0.36f, 0.58f, 0.77f}, 0.11f);
		spars(b, fin, 0.03f, 0.87f, {0.10f, 0.40f, 0.72f}, 0.11f);
		hinges(b, wing, 0.08f, 0.97f, 0.85f, 5, dull(kDark, 0.6f));
		hinges(b, wing, 1.03f, 1.92f, 0.78f, 5, dull(kDark, 0.6f));
		hinges(b, fin, 0.10f, 0.78f, 0.76f, 5, dull(kDark, 0.6f));
		jacks(b, wing, {0.28f, 0.74f, 1.26f, 1.70f}, 0.85f, -1.0f, 0.90f, skinPaint(under), 0.048f, 0.060f);
		glow(b, onSkin(hull, 3.60f, 4.05f, 4.45f, 4.80f));
		glow(b, onWing(fin, 0.64f, 0.69f, 0.16f, 0.36f, 1.0f));
		louvres(b, onSkin(hull, 6.35f, 6.75f, 2.2f, 2.8f), 7, section);
		louvres(b, onSkin(hull, 12.6f, 13.0f, 0.9f, 1.8f), 7, section);
		cells(b, onSkin(hull, 12.4f, 12.8f, 2.4f, 3.1f), 4, 6);
		for (const float u : {3.5f, 5.0f}) probe(b, hull.spot(-1.85f, u), hull.normal(-1.85f, u), 0.12f);
		blister(k, b, 11.4f, 13.3f, 0.93f, 0.16f, 0.12f, 0.13f, section); // housing of a jammer beside the engine
		for (const float s : {8.6f, 10.0f}) scoop(b, hull.spot(-s, 2.0f), hull.normal(-s, 2.0f), 0.26f, 0.13f, 0.05f, section(hull.spot(-s, 2.0f), {0.0f, 0.0f, 1.0f}));
		if (side > 0.0f) muzzle(b, hull.spot(-6.9f, 3.4f), hull.normal(-6.9f, 3.4f), 0.052f, 0.75f, 1);
		gear(k, side, st(9.2f, 0.98f, -0.55f), st(9.35f, 1.55f, -1.51f), 0.40f, 0.24f, false, under);
	});
	gear(k, 1.0f, st(4.75f, 0.0f, -0.62f), st(4.90f, 0.0f, -1.65f), 0.26f, 0.15f, true, under);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 0.06f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	b.foil(fin, 0.06f, 0.80f, 0.0f, 0.76f, 10.0f, 18.0f, finPaint);
	b.foil(fin, 0.80f, 2.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	k.flap(fin, 0.06f, 0.80f, 0.76f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	Canopy c;
	c.crown = {{2.96f, 0.445f}, {3.25f, 0.70f}, {3.62f, 0.94f}, {4.1f, 1.115f}, {4.65f, 1.165f}, {5.2f, 1.105f}, {5.74f, 1.005f}};
	c.bows = {{3.64f, 3.69f}, {5.30f, 5.36f}};
	c.mirrorZ = 0.88f; c.topMirror = true;
	c.sillFrame = 0.36f;
	c.tint = hexColor(0xA08E58);
	c.frame = skinPaint(grey, 0.48f);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.10f; p.back = 5.35f; p.halfWidth = 0.41f; p.sill = 0.46f; p.floor = -0.42f;
	p.panelTop = 0.58f;
	p.seats = {{4.36f, 0.89f}};
	p.sideStick = true;
	p.office = Office::Rafale; p.levers = 1; p.glass = 0.122f; p.posts = 0.0040f;
	p.wall = hexColor(0x3E4346); p.board = hexColor(0x303538);
	pit(k, p);
	boom(k, 0.0f, 0.50f, 0.0f, -0.17f, 0.014f, false);
	refuelProbe(k, st(2.95f, 0.20f, 0.36f), st(2.66f, 0.24f, 0.60f), st(1.95f, 0.24f, 0.66f), skinPaint(grey, 0.48f));
	if (!k.distant) {
		b.ellipsoid(st(2.42f, 0.0f, 0.42f), {0.16f, 0.10f, 0.12f}, 18, plain({hexColor(0x14181C), 0.3f, 0.06f})); // the eye that sees heat
		b.ellipsoid(st(2.50f, -0.17f, 0.38f), {0.12f, 0.07f, 0.08f}, 16, plain({hexColor(0x14181C), 0.3f, 0.06f}));
		blade(b, 6.7f, 0.0f, 1.01f, 0.26f, 0.17f, kDark);
		blade(b, 5.9f, 0.0f, -0.64f, 0.26f, -0.16f, kDark);
		beacon(b, st(7.7f, 0.0f, 1.01f), hexColor(0xFF3020));
		beacon(b, st(8.8f, 0.0f, -0.83f), hexColor(0xFF3020));
		b.loft({{-12.35f, 0.0f, 3.02f, 0.02f, 0.02f, 0.02f, 2.0f}, {-12.75f, 0.0f, 3.03f, 0.085f, 0.09f, 0.09f, 2.0f}, {-14.45f, 0.0f, 3.03f, 0.085f, 0.09f, 0.09f, 2.0f}, {-14.68f, 0.0f, 3.03f, 0.03f, 0.03f, 0.03f, 2.0f}}, 5, 20, plain(skinPaint(nose))); // the pod across the top of the fin
		hook(b, st(12.7f, 0.0f, -0.55f), st(14.2f, 0.0f, -0.44f));
	}
	nozzles(k, 15.1f, 0.435f, 0.02f, 0.31f);
	k.info.wingtips = {k.at(12.4f, 5.22f, 0.09f), k.at(12.4f, -5.22f, 0.09f)};
	k.info.rails = {k.at(10.3f, 3.75f, -0.4f), k.at(10.3f, -3.75f, -0.4f)};
	k.info.gun = k.at(6.6f, 1.1f, 0.35f);
	k.info.ground = -1.91f;
}

// ---- F/A-18C --------------------------------------------------------------------------------------
// 17.07 m long, span 11.43 m or 12.31 m over the missiles at the tips, height 4.66 m; made for ships: long
// extensions ahead of the wing, fins canted 20 degrees and set well forward.

void buildF18(Craft& k) {
	const Color top = hexColor(0x737E85), under = hexColor(0x98A2A8), nose = hexColor(0x8A9499);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(under, top, smoothstep(-0.05f, 0.35f, n.z + 0.35f * p.z + 0.12f * noise2(p.x * 0.6f, p.y, 101))); };
	Skin hull;
	hull.ribs = {oval(0.0f, -0.12f, 0.012f, 0.012f, 0.012f, 9), oval(0.45f, -0.115f, 0.165f, 0.16f, 0.16f, 9), oval(1.2f, -0.09f, 0.355f, 0.345f, 0.345f, 9), oval(2.1f, -0.04f, 0.49f, 0.475f, 0.50f, 9),
		rib(3.05f, {{0.0f, 0.50f}, {0.05f, 0.498f}, {0.10f, 0.49f}, {0.43f, 0.34f}, {0.585f, 0.02f}, {0.56f, -0.27f}, {0.43f, -0.50f}, {0.23f, -0.62f}, {0.0f, -0.65f}}),
		rib(3.7f, {{0.0f, 0.55f}, {0.19f, 0.545f}, {0.38f, 0.52f}, {0.55f, 0.33f}, {0.66f, 0.06f}, {0.61f, -0.27f}, {0.48f, -0.53f}, {0.26f, -0.66f}, {0.0f, -0.69f}}),
		rib(4.9f, {{0.0f, 0.60f}, {0.23f, 0.595f}, {0.46f, 0.57f}, {0.66f, 0.40f}, {0.94f, 0.30f}, {0.65f, -0.10f}, {0.53f, -0.50f}, {0.29f, -0.68f}, {0.0f, -0.71f}}, 0.9f),
		rib(6.5f, {{0.0f, 1.09f}, {0.11f, 1.08f}, {0.22f, 1.03f}, {0.62f, 0.58f}, {1.36f, 0.35f}, {0.68f, 0.05f}, {0.56f, -0.46f}, {0.31f, -0.67f}, {0.0f, -0.70f}}, 1.0f),
		rib(8.2f, {{0.0f, 1.08f}, {0.20f, 1.05f}, {0.40f, 0.94f}, {0.82f, 0.60f}, {1.62f, 0.36f}, {1.05f, -0.10f}, {0.86f, -0.58f}, {0.48f, -0.76f}, {0.0f, -0.78f}}, 1.0f),
		rib(10.2f, {{0.0f, 1.0f}, {0.24f, 0.97f}, {0.48f, 0.87f}, {0.92f, 0.60f}, {1.48f, 0.36f}, {1.24f, -0.16f}, {0.98f, -0.63f}, {0.54f, -0.79f}, {0.0f, -0.80f}}, 0.9f),
		rib(12.4f, {{0.0f, 0.86f}, {0.28f, 0.84f}, {0.56f, 0.77f}, {0.98f, 0.54f}, {1.38f, 0.28f}, {1.22f, -0.20f}, {0.95f, -0.58f}, {0.52f, -0.72f}, {0.0f, -0.72f}}, 0.7f),
		rib(14.4f, {{0.0f, 0.66f}, {0.28f, 0.67f}, {0.56f, 0.62f}, {0.92f, 0.42f}, {1.12f, 0.10f}, {1.02f, -0.22f}, {0.80f, -0.46f}, {0.46f, -0.54f}, {0.0f, -0.48f}}),
		rib(15.6f, {{0.0f, 0.34f}, {0.26f, 0.45f}, {0.52f, 0.46f}, {0.82f, 0.31f}, {0.96f, 0.03f}, {0.88f, -0.24f}, {0.68f, -0.40f}, {0.40f, -0.40f}, {0.0f, -0.26f}})};
	hull.creases = 1U << 4;
	hull.cuts = {-1.75f, -3.06f, -6.49f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.055f && s < 6.495f && q.u < 2.0f) return hole();
		if (s < 1.75f) return dull(nose, 0.45f);
		if (s > 2.0f && s < 3.05f && q.u < 1.2f) return dull(hexColor(0x3E464B), 0.75f);
		return skinPaint(tone(q.p, q.n), 0.50f);
	};
	const PaintFn section = bodyPaint(tone, 0.50f);
	const SkinFn wingPaint = foilPaint(tone, 0.50f);
	Foil wing;
	wing.st = {ws(7.95f, 1.25f, 0.33f, 4.35f, 0.050f), ws(9.17f, 3.62f, 0.21f, 2.85f, 0.045f), ws(10.18f, 5.62f, 0.11f, 1.72f, 0.040f)};
	Foil tail;
	tail.st = {ws(13.35f, 1.02f, -0.02f, 2.50f, 0.045f), ws(15.72f, 3.22f, -0.11f, 1.34f, 0.036f)};
	Foil fin;
	const float cant = 20.0f * kPi / 180.0f;
	fin.up = {0.0f, std::cos(cant), -std::sin(cant)};
	fin.st = {ws(10.65f, 1.02f, 0.50f, 3.15f, 0.045f), ws(12.72f, 1.78f, 2.58f, 1.32f, 0.034f)};
	fin.cuts = {0.88f, 0.94f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.94f ? teal : (q.v > 0.88f ? saffron : tone(q.p + Vec3(0.0f, 0.0f, 0.5f), {0.0f, 0.9f, 0.3f})), 0.50f); };
	const Section mouth{-7.45f, 1.02f, -0.24f, 0.325f, 0.36f, 0.40f, 3.2f, 0.30f, 0.12f};
	const std::vector<Section> duct = {mouth, {-8.4f, 1.02f, -0.25f, 0.38f, 0.38f, 0.42f, 3.2f, 0.08f}, {-10.2f, 0.94f, -0.24f, 0.44f, 0.38f, 0.44f, 3.0f}, {-12.4f, 0.76f, -0.18f, 0.46f, 0.38f, 0.42f, 2.6f}, {-14.4f, 0.56f, -0.06f, 0.44f, 0.36f, 0.38f, 2.2f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.18f, 4.8f, hullPaint);
		b.loft(duct, b.parts(8.0f), b.parts(38.0f), section, false, true);
		intake(b, mouth, {-9.8f, 0.72f, -0.18f, 0.35f, 0.36f, 0.36f, 2.2f}, nose);
		splitter(k, b, 6.95f, 7.95f, 0.70f, -0.60f, 0.10f, 0.12f, skinPaint(nose, 0.5f));
		b.foil(wing, 0.0f, 0.06f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.06f, 1.0f, 0.13f, 0.76f, 7.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 1.0f, 1.94f, 0.16f, 0.74f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.94f, 2.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.06f, 1.0f, 0.76f, side, Drive::Flap, 0.0f, 0.12f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.94f, 0.74f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(15.0f, 1.02f, -0.02f), {0.0f, 1.0f, 0.0f}, side, 0.38f, 0.16f, 0.0f, [&](MeshBuilder& m) {
			m.foil(tail, 0.0f, 1.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint);
			if (!k.distant) spars(m, tail, 0.06f, 0.95f, {0.15f, 0.45f, 0.76f}, 0.11f);
		});
		b.foil(fin, 0.0f, 0.10f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
		b.foil(fin, 0.10f, 0.62f, 0.0f, 0.74f, 10.0f, 18.0f, finPaint);
		b.foil(fin, 0.62f, 1.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
		k.flap(fin, 0.10f, 0.62f, 0.74f, side, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
		petals(k, side, st(15.45f, 0.50f, 0.02f), 0.455f, 0.355f, 1.12f, 12, hexColor(0x5F5A55), Burner::Feathers);
		tipRail(b, 9.90f, 5.68f, 0.11f, 2.35f, section);
		buildStore(b, Store::Aim9, st(10.95f, 5.86f, 0.11f));
		pylon(b, 9.35f, 4.05f, 0.17f, 2.0f, 0.36f, under);
		buildStore(b, Store::Aim120, st(10.4f, 4.05f, -0.29f));
		pylon(b, 8.75f, 2.62f, 0.23f, 2.3f, 0.42f, under);
		buildStore(b, Store::Aim120, st(9.9f, 2.62f, -0.29f));
		buildStore(b, Store::Aim120, st(10.9f, 1.18f, -0.66f));
		trimmings(k, b, wing, 1.8f, side);
		if (k.distant) { gear(k, side, st(10.55f, 0.95f, -0.62f), st(10.95f, 1.55f, -1.63f), 0.38f, 0.26f, false, under); return; }
		stencil(b, "LF", onFoil(fin, 0.66f, side > 0.0f ? 0.60f : 0.26f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.42f, hexColor(0x3E474D));
		badge(b, onFoil(wing, 1.35f, 0.44f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.38f, true, hexColor(0x4A5359));
		noseNumber(b, hull, "18", 2.12f, 4.25f, side, 0.36f, hexColor(0x3E474D), hexColor(0xA8B2B7));
		quilt(b, hull, section, 101, 1.85f, 3.0f, 2.2f, 3.5f, 0.56f);
		quilt(b, hull, section, 102, 1.85f, 6.9f, 5.1f, 6.6f, 0.82f);
		quilt(b, hull, section, 103, 6.7f, 14.8f, 0.4f, 1.8f, 1.02f);
		quilt(b, hull, section, 104, 5.4f, 7.7f, 3.1f, 3.8f, 0.78f);
		quilt(b, hull, section, 105, 11.0f, 15.0f, 6.4f, 7.8f, 0.95f);
		hatches(b, duct, section, {{8.0f, 8.8f, -34.0f, -4.0f}, {9.1f, 10.0f, -46.0f, -12.0f}, {8.2f, 9.2f, -102.0f, -66.0f}, {10.4f, 11.4f, -44.0f, -8.0f}, {11.8f, 12.7f, -80.0f, -44.0f}, {12.9f, 13.8f, -50.0f, -14.0f}});
		quilt(b, wing, 1.0f, section, 106, 0.10f, 1.88f, 0.20f, 0.68f, 6);
		quilt(b, wing, -1.0f, section, 107, 0.10f, 1.88f, 0.22f, 0.68f, 6);
		quilt(b, fin, 1.0f, section, 108, 0.04f, 0.84f, 0.12f, 0.66f, 4);
		spars(b, wing, 0.08f, 1.96f, {0.17f, 0.42f, 0.70f}, 0.11f);
		spars(b, fin, 0.03f, 0.86f, {0.10f, 0.40f, 0.70f}, 0.11f);
		hinges(b, wing, 0.09f, 0.97f, 0.76f, 4, dull(kDark, 0.6f));
		hinges(b, wing, 1.03f, 1.92f, 0.74f, 4, dull(kDark, 0.6f));
		hinges(b, fin, 0.12f, 0.60f, 0.74f, 4, dull(kDark, 0.6f));
		jacks(b, wing, {0.26f, 0.72f, 1.42f}, 0.76f, -1.0f, 0.72f, skinPaint(under), 0.045f, 0.055f);
		{ // where the wing folds: the joint across it
			const Paint seam = dull(hexColor(0x2A2E31), 0.6f);
			for (const float e : {1.0f, -1.0f}) for (int i = 0; i < 12; ++i) { const float u = 0.05f + 0.055f * static_cast<float>(i); b.tube(wing.spot(1.02f, u, e) + Vec3(0.0f, -0.035f, 0.0f), wing.spot(1.02f, u, e) + Vec3(0.0f, 0.035f, 0.0f), 0.020f, 0.020f, 8, i % 2 ? seam : steelPaint(hexColor(0x8E9498))); }
		}
		fence(b, wing, 0.02f, 0.02f, 0.16f, 0.16f, skinPaint(top, 0.5f));
		glow(b, onSkin(hull, 3.60f, 4.05f, 5.0f, 5.35f));
		glow(b, onWing(fin, 0.68f, 0.73f, 0.16f, 0.36f, 1.0f));
		louvres(b, onSkin(hull, 8.4f, 8.9f, 2.2f, 2.8f), 8, section);
		louvres(b, onSkin(hull, 13.6f, 14.1f, 0.8f, 1.8f), 8, section);
		cells(b, onLoft(duct, 9.6f, 10.0f, -1.45f, -1.15f), 5, 6);
		vane(b, hull.spot(-2.35f, 4.6f), hull.normal(-2.35f, 4.6f));
		for (const float u : {3.6f, 5.0f}) probe(b, hull.spot(-1.90f, u), hull.normal(-1.90f, u), 0.12f);
		b.tube(hull.spot(-1.95f, 1.2f) + Vec3(0.0f, 0.0f, 0.0f), hull.spot(-1.95f, 1.2f) + Vec3(0.02f, 0.03f, 0.10f), 0.010f, 0.008f, 8, steelPaint(hexColor(0x9CA2A5)));
		gear(k, side, st(10.55f, 0.95f, -0.62f), st(10.95f, 1.55f, -1.63f), 0.38f, 0.26f, false, under);
	});
	gear(k, 1.0f, st(4.95f, 0.0f, -0.70f), st(4.95f, 0.0f, -1.73f), 0.28f, 0.17f, true, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{3.06f, 0.505f}, {3.35f, 0.75f}, {3.75f, 1.0f}, {4.3f, 1.20f}, {4.9f, 1.275f}, {5.6f, 1.235f}, {6.49f, 1.095f}};
	c.bows = {{3.92f, 3.97f}, {5.86f, 5.92f}};
	c.mirrorZ = 0.98f; c.topMirror = true;
	c.sillFrame = 0.34f;
	c.tint = hexColor(0x9A9672);
	c.frame = skinPaint(top, 0.5f);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.20f; p.back = 5.85f; p.halfWidth = 0.42f; p.sill = 0.53f; p.floor = -0.34f;
	p.panelTop = 0.66f;
	p.seats = {{4.68f, 0.97f}};
	p.office = Office::F18; p.glass = 0.104f; p.posts = 0.0045f;
	p.wall = hexColor(0x565D61); p.board = hexColor(0x3A4044);
	pit(k, p);
	if (!k.distant) {
		for (int i = 0; i < 9; ++i) b.box(st(1.98f + 0.045f * static_cast<float>(i % 3), (static_cast<float>(i / 3) - 1.0f) * 0.045f, 0.425f + 0.004f * static_cast<float>(i % 3)), {0.014f, 0.010f, 0.012f}, dull(kDark, 0.6f)); // openings in front of the gun
		muzzle(b, st(1.75f, 0.0f, 0.375f), {0.10f, 0.0f, 1.0f}, 0.055f, 0.60f, 1);
		hatch(b, onSpine(hull, 11.4f, 13.1f, 1.35f), section, 0.14f); // the air brake between the fins
		blade(b, 7.1f, 0.0f, 1.09f, 0.28f, 0.19f, kDark);
		blade(b, 6.2f, 0.0f, -0.70f, 0.26f, -0.17f, kDark);
		beacon(b, st(8.6f, 0.0f, 1.07f), hexColor(0xFF3020));
		beacon(b, st(9.2f, 0.0f, -0.80f), hexColor(0xFF3020));
		hook(b, st(13.0f, 0.0f, -0.70f), st(15.6f, 0.0f, -0.36f));
		b.tube(st(4.62f, 0.0f, -1.70f), st(4.20f, 0.0f, -1.42f), 0.018f, 0.018f, 8, steelPaint(hexColor(0x8E9498))); // the bar for the catapult
		buildStore(b, Store::Tank, st(9.3f, 0.0f, -1.16f));
		b.boxTapered(st(9.3f, 0.0f, -0.86f), {0.85f, 0.05f, 0.08f}, 0.92f, 1.0f, skinPaint(under), skinPaint(under));
	}
	nozzles(k, 16.45f, 0.50f, 0.02f, 0.33f);
	k.info.wingtips = {k.at(12.2f, 5.70f, 0.11f), k.at(12.2f, -5.70f, 0.11f)};
	k.info.rails = {k.at(10.7f, 5.86f, 0.11f), k.at(10.7f, -5.86f, 0.11f)};
	k.info.gun = k.at(1.5f, 0.0f, 0.38f);
	k.info.ground = -2.01f;
}

// ---- F-35A ----------------------------------------------------------------------------------------
// 15.7 m long, span 10.67 m, height 4.38 m; edges aligned like those of the F-22, a bump instead of a plate in
// each intake, one very large engine, and weapons behind doors.

void buildF35(Craft& k) {
	const Color skin = hexColor(0x61686D), light = hexColor(0x767D82), rim = hexColor(0x8D9599);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(light, skin, smoothstep(-0.4f, 0.0f, n.z + 0.12f * noise2(p.x * 0.5f, p.y * 0.6f, 111))); };
	auto chined = [](float s, float z, float w, float t, float d) {
		return rib(s, {{0.0f, z + t}, {0.34f * w, z + 0.94f * t}, {0.63f * w, z + 0.74f * t}, {0.86f * w, z + 0.38f * t}, {w, z}, {0.86f * w, z - 0.38f * d}, {0.64f * w, z - 0.74f * d}, {0.34f * w, z - 0.94f * d}, {0.0f, z - d}}, 1.0f);
	};
	Skin hull;
	hull.ribs = {chined(0.0f, -0.14f, 0.012f, 0.01f, 0.01f), chined(0.35f, -0.14f, 0.17f, 0.13f, 0.14f), chined(1.0f, -0.12f, 0.42f, 0.31f, 0.33f), chined(1.8f, -0.09f, 0.64f, 0.45f, 0.49f),
		rib(2.65f, {{0.0f, 0.50f}, {0.05f, 0.498f}, {0.10f, 0.49f}, {0.56f, 0.28f}, {0.86f, -0.05f}, {0.76f, -0.30f}, {0.56f, -0.54f}, {0.30f, -0.67f}, {0.0f, -0.70f}}, 1.0f),
		rib(3.3f, {{0.0f, 0.55f}, {0.20f, 0.545f}, {0.41f, 0.52f}, {0.70f, 0.30f}, {0.98f, -0.02f}, {0.86f, -0.34f}, {0.65f, -0.62f}, {0.35f, -0.76f}, {0.0f, -0.79f}}, 1.0f),
		rib(4.5f, {{0.0f, 0.62f}, {0.24f, 0.615f}, {0.48f, 0.59f}, {0.86f, 0.38f}, {1.20f, 0.05f}, {0.96f, -0.36f}, {0.75f, -0.70f}, {0.42f, -0.86f}, {0.0f, -0.89f}}, 1.0f),
		rib(5.5f, {{0.0f, 1.10f}, {0.18f, 1.08f}, {0.36f, 1.0f}, {1.02f, 0.62f}, {1.46f, 0.18f}, {1.16f, -0.38f}, {0.92f, -0.76f}, {0.52f, -0.92f}, {0.0f, -0.95f}}, 1.0f),
		rib(7.2f, {{0.0f, 1.12f}, {0.32f, 1.09f}, {0.64f, 0.97f}, {1.26f, 0.60f}, {1.68f, 0.16f}, {1.55f, -0.40f}, {1.26f, -0.82f}, {0.68f, -0.97f}, {0.0f, -0.99f}}, 1.0f),
		rib(9.6f, {{0.0f, 1.04f}, {0.36f, 1.01f}, {0.70f, 0.90f}, {1.30f, 0.56f}, {1.72f, 0.12f}, {1.55f, -0.40f}, {1.24f, -0.80f}, {0.68f, -0.94f}, {0.0f, -0.96f}}, 1.0f),
		rib(11.6f, {{0.0f, 0.88f}, {0.34f, 0.86f}, {0.66f, 0.76f}, {1.22f, 0.46f}, {1.66f, 0.10f}, {1.38f, -0.34f}, {1.06f, -0.64f}, {0.58f, -0.76f}, {0.0f, -0.78f}}, 1.0f),
		rib(13.35f, {{0.0f, 0.68f}, {0.27f, 0.655f}, {0.50f, 0.56f}, {0.92f, 0.34f}, {1.58f, 0.08f}, {0.92f, -0.22f}, {0.52f, -0.50f}, {0.27f, -0.59f}, {0.0f, -0.615f}}, 1.0f)};
	hull.creases = 1U << 4;
	const float bay0 = 6.55f, bay1 = 10.55f;
	hull.cuts = {-1.75f, -2.66f, -5.49f, -bay0, -bay1};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 2.655f && s < 5.495f && q.u < 2.0f) return hole();
		if (s > bay0 && s < bay1 && q.u > 7.0f) return hole();
		if (s < 1.75f) return skinPaint(lerp(rim, light, 0.45f), 0.5f, 0.1f);
		return skinPaint(tone(q.p, q.n), 0.40f, 0.32f);
	};
	const PaintFn section = bodyPaint(tone, 0.40f, 0.32f);
	const SkinFn wingPaint = [=](const SkinSpot& q) { const bool edge = q.u < 0.05f || q.u > 0.97f; return skinPaint(edge ? rim : tone(q.p, q.n), edge ? 0.55f : 0.40f, 0.30f); };
	Foil wing;
	wing.st = {ws(6.05f, 1.50f, 0.13f, 5.75f, 0.050f), ws(7.80f, 3.95f, 0.09f, 3.32f, 0.045f), ws(8.74f, 5.12f, 0.07f, 2.05f, 0.042f), ws(9.24f, 5.33f, 0.07f, 1.35f, 0.035f)};
	Foil tail;
	tail.st = {ws(12.05f, 1.48f, 0.05f, 3.15f, 0.042f), ws(13.55f, 3.22f, 0.05f, 2.15f, 0.034f), ws(14.0f, 3.42f, 0.05f, 1.45f, 0.03f)};
	Foil fin;
	const float cant = 25.0f * kPi / 180.0f;
	fin.up = {0.0f, std::cos(cant), -std::sin(cant)};
	fin.st = {ws(10.10f, 1.36f, 0.36f, 3.65f, 0.045f), ws(11.90f, 2.48f, 2.57f, 1.62f, 0.032f)};
	fin.cuts = {0.93f, 0.965f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.965f ? teal : (q.v > 0.93f ? saffron : (q.u < 0.05f || q.u > 0.97f ? rim : skin)), 0.42f, 0.25f); };
	const Section mouth{-5.12f, 1.24f, -0.18f, 0.36f, 0.42f, 0.44f, 5.0f, -0.35f, -0.40f};
	const std::vector<Section> duct = {mouth, {-6.2f, 1.26f, -0.20f, 0.42f, 0.42f, 0.46f, 5.0f, -0.10f, -0.15f}, {-7.8f, 1.16f, -0.22f, 0.48f, 0.40f, 0.48f, 4.2f}, {-10.0f, 0.94f, -0.18f, 0.52f, 0.36f, 0.44f, 3.4f}, {-12.0f, 0.70f, -0.08f, 0.46f, 0.32f, 0.36f, 3.0f}};
	const Paint pale = dull(hexColor(0xC4C9C9), 0.5f);

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.17f, 5.0f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(48.0f), section, false, true);
		intake(b, mouth, {-7.6f, 0.86f, -0.08f, 0.40f, 0.42f, 0.42f, 2.4f}, rim);
		blister(k, b, 4.55f, 6.40f, 0.93f, -0.12f, 0.24f, 0.40f, section, 0.45f); // the bump that pushes slow air aside
		b.foil(wing, 0.0f, 0.06f, 0.0f, 1.0f, 2.0f, 18.0f, wingPaint);
		b.foil(wing, 0.06f, 1.0f, 0.0f, 0.77f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.0f, 1.90f, 0.0f, 0.74f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.90f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.06f, 1.0f, 0.77f, side, Drive::Flap, 0.0f, 0.22f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.90f, 0.74f, side, Drive::Flap, 0.0f, 0.34f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(13.9f, 1.48f, 0.05f), {0.0f, 1.0f, 0.0f}, side, 0.38f, 0.16f, 0.0f, [&](MeshBuilder& m) { m.foil(tail, 0.0f, 2.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint); });
		b.foil(fin, 0.0f, 0.10f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
		b.foil(fin, 0.10f, 0.84f, 0.0f, 0.70f, 10.0f, 16.0f, finPaint);
		b.foil(fin, 0.84f, 1.0f, 0.0f, 1.0f, 10.0f, 18.0f, finPaint);
		k.flap(fin, 0.10f, 0.84f, 0.70f, side, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
		b.loft({{-11.5f, 1.34f, 0.06f, 0.36f, 0.22f, 0.24f, 4.0f}, {-13.2f, 1.36f, 0.06f, 0.30f, 0.17f, 0.18f, 4.0f}, {-14.75f, 1.42f, 0.05f, 0.20f, 0.045f, 0.045f, 4.0f}}, b.parts(6.0f), b.parts(26.0f), section);
		trimmings(k, b, wing, 2.0f, side);
		weaponBay(k, b, side, hull, bay0, bay1, -0.24f, 2, Store::Aim120, light, pale, 0.18f, 0.36f);
		if (k.distant) return;
		stencil(b, "LF", onFoil(fin, 0.62f, side > 0.0f ? 0.58f : 0.26f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.38f, hexColor(0x363D42));
		badge(b, onFoil(wing, 1.35f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.38f, true, hexColor(0x3A4247));
		quilt(b, hull, section, 111, 1.9f, 2.7f, 2.2f, 3.3f, 0.48f);
		quilt(b, hull, section, 112, 2.0f, 5.0f, 4.7f, 6.3f, 0.84f);
		quilt(b, hull, section, 113, 5.8f, 12.8f, 0.4f, 1.8f, 1.05f);
		quilt(b, hull, section, 114, 5.9f, 12.6f, 2.2f, 3.4f, 0.98f);
		hatches(b, duct, section, {{6.1f, 7.0f, -40.0f, -6.0f}, {7.3f, 8.3f, -52.0f, -16.0f}, {6.3f, 7.4f, -100.0f, -64.0f}});
		quilt(b, wing, 1.0f, section, 115, 0.10f, 1.85f, 0.14f, 0.68f, 6);
		quilt(b, wing, -1.0f, section, 116, 0.10f, 1.85f, 0.16f, 0.68f, 5);
		quilt(b, fin, 1.0f, section, 117, 0.03f, 0.88f, 0.12f, 0.62f, 4);
		hinges(b, wing, 0.09f, 0.97f, 0.77f, 4, dull(kDark, 0.6f));
		hinges(b, wing, 1.03f, 1.88f, 0.74f, 4, dull(kDark, 0.6f));
		hinges(b, fin, 0.13f, 0.82f, 0.70f, 5, dull(kDark, 0.6f));
		// Windows of the cameras that look in every direction
		for (const Vec2& w : {Vec2(2.05f, 3.4f), Vec2(2.30f, 5.9f)}) { const Vec3 q = hull.spot(-w.x, w.y), n = hull.normal(-w.x, w.y); b.tube(q - n * 0.01f, q + n * 0.006f, 0.075f, 0.070f, 6, {hexColor(0x1C1A20), 0.4f, 0.05f}, false, true); }
		probe(b, hull.spot(-1.85f, 4.5f), hull.normal(-1.85f, 4.5f), 0.12f);
		louvres(b, onSkin(hull, 11.9f, 12.4f, 1.9f, 2.7f), 7, section);
		if (side < 0.0f) { // the gun sits in a hump above the left intake
			blister(k, b, 5.6f, 8.0f, 1.12f, 0.58f, 0.18f, 0.16f, section, 0.30f);
			muzzle(b, st(5.95f, 1.13f, 0.72f), {0.35f, 0.1f, 1.0f}, 0.060f, 0.55f, 4);
		}
		gear(k, side, st(9.35f, 1.28f, -0.56f), st(9.45f, 1.72f, -1.36f), 0.44f, 0.28f, false, light);
	});
	gear(k, 1.0f, st(3.85f, 0.0f, -0.74f), st(3.95f, 0.0f, -1.51f), 0.29f, 0.20f, false, light);
	MeshBuilder& b = k.body;
	petals(k, 1.0f, st(13.25f, 0.0f, 0.03f), 0.655f, 0.525f, 1.55f, 15, hexColor(0x5C5852), Burner::Feathers, 0.9f, 0.0f, true);
	if (!k.distant) { // a ring of teeth closes the gap around the nozzle
		b.tube(st(12.0f, 0.0f, 0.03f), st(13.26f, 0.0f, 0.03f), 0.660f, 0.668f, 40, skinPaint(rim, 0.5f, 0.2f), false, false); // the fairing that runs into it
		for (int i = 0; i < 24; ++i) {
			const float a0 = kTau * static_cast<float>(i) / 24.0f, a1 = kTau * static_cast<float>(i + 1) / 24.0f, m = (a0 + a1) * 0.5f;
			auto at = [](float s, float r, float a) { return st(s, std::sin(a) * r, 0.03f + std::cos(a) * r); };
			b.tri(at(13.25f, 0.672f, a0), at(13.25f, 0.672f, a1), at(13.62f, 0.640f, m), {0.0f, std::sin(m), std::cos(m)}, skinPaint(rim, 0.5f, 0.2f));
		}
	}
	Canopy c;
	c.crown = {{2.66f, 0.505f}, {2.95f, 0.75f}, {3.35f, 1.0f}, {3.9f, 1.20f}, {4.45f, 1.265f}, {5.0f, 1.215f}, {5.49f, 1.105f}};
	c.bows = {{3.55f, 3.62f}};
	c.sillFrame = 0.32f;
	c.tint = hexColor(0xA08A5A);
	c.frame = skinPaint(rim * 0.92f, 0.5f, 0.3f);
	canopy(k, hull, c);
	Pit p;
	p.front = 2.80f; p.back = 5.20f; p.halfWidth = 0.42f; p.sill = 0.53f; p.floor = -0.36f;
	p.panelTop = 0.62f;
	p.seats = {{4.14f, 0.97f}};
	p.sideStick = true;
	p.sight = false; // everything is shown inside the helmet
	p.office = Office::F35; p.levers = 1;
	p.wall = hexColor(0x3A3F42); p.board = hexColor(0x2C3033);
	p.helmet = hexColor(0x34393C);
	pit(k, p);
	if (!k.distant) {
		b.loft({{-1.62f, 0.0f, -0.52f, 0.03f, 0.03f, 0.03f, 2.0f}, {-1.80f, 0.0f, -0.56f, 0.17f, 0.10f, 0.14f, 4.0f}, {-2.15f, 0.0f, -0.62f, 0.20f, 0.12f, 0.17f, 4.0f}, {-2.55f, 0.0f, -0.68f, 0.10f, 0.06f, 0.05f, 3.0f}}, 5, 20, plain({hexColor(0x2A2836), 0.6f, 0.05f})); // the facetted window under the nose
		receptacle(b, onSpine(hull, 6.2f, 7.0f, 1.2f), light);
		beacon(b, hull.spot(-8.6f, 0.0f), hexColor(0xFF3020));
		beacon(b, st(5.9f, 0.0f, -0.96f), hexColor(0xFF3020));
		blade(b, 5.2f, 0.0f, -0.93f, 0.24f, -0.10f, hexColor(0x4A5156));
	}
	k.info.nozzles = {k.at(14.75f, 0.0f, 0.03f)};
	k.info.nozzleRadius = 0.50f;
	k.info.wingtips = {k.at(10.5f, 5.32f, 0.07f), k.at(10.5f, -5.32f, 0.07f)};
	k.info.rails = {k.at(9.6f, 0.9f, -0.75f), k.at(9.6f, -0.9f, -0.75f)};
	k.info.racks = {k.at(8.4f, 0.36f, -0.95f), k.at(8.4f, -0.36f, -0.95f), k.at(8.4f, 0.18f, -0.95f), k.at(8.4f, -0.18f, -0.95f)};
	k.info.gun = k.at(5.4f, -1.13f, 0.78f);
	k.info.ground = -1.80f;
}

// ---- A-10C ----------------------------------------------------------------------------------------
// 16.26 m long, span 17.53 m, height 4.47 m; built around a gun with seven barrels, with its two engines out
// of harm's way above the tail.

void buildA10(Craft& k) {
	const Color grey = hexColor(0x6B7378), under = hexColor(0x8E979C);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(under, grey, smoothstep(-0.15f, 0.20f, n.z + 0.25f * p.z + 0.12f * noise2(p.x * 0.5f, p.y * 0.7f, 121))); };
	Skin hull;
	hull.ribs = {oval(0.42f, -0.36f, 0.05f, 0.05f, 0.05f, 9), oval(0.62f, -0.34f, 0.24f, 0.23f, 0.25f, 9),
		rib(1.1f, {{0.0f, 0.03f}, {0.12f, 0.025f}, {0.23f, -0.02f}, {0.34f, -0.13f}, {0.39f, -0.32f}, {0.36f, -0.52f}, {0.27f, -0.67f}, {0.14f, -0.74f}, {0.0f, -0.755f}}),
		rib(1.85f, {{0.0f, 0.27f}, {0.05f, 0.268f}, {0.10f, 0.26f}, {0.42f, 0.10f}, {0.53f, -0.20f}, {0.50f, -0.50f}, {0.38f, -0.73f}, {0.20f, -0.83f}, {0.0f, -0.85f}}),
		rib(2.4f, {{0.0f, 0.36f}, {0.20f, 0.355f}, {0.40f, 0.33f}, {0.54f, 0.13f}, {0.61f, -0.18f}, {0.58f, -0.51f}, {0.45f, -0.76f}, {0.24f, -0.87f}, {0.0f, -0.89f}}),
		rib(3.6f, {{0.0f, 0.44f}, {0.23f, 0.435f}, {0.46f, 0.41f}, {0.61f, 0.19f}, {0.68f, -0.14f}, {0.65f, -0.52f}, {0.51f, -0.79f}, {0.28f, -0.91f}, {0.0f, -0.93f}}),
		rib(4.75f, {{0.0f, 0.90f}, {0.16f, 0.88f}, {0.31f, 0.80f}, {0.61f, 0.42f}, {0.70f, -0.08f}, {0.67f, -0.52f}, {0.53f, -0.80f}, {0.29f, -0.92f}, {0.0f, -0.94f}}),
		rib(6.6f, {{0.0f, 0.88f}, {0.21f, 0.86f}, {0.41f, 0.77f}, {0.63f, 0.42f}, {0.70f, -0.06f}, {0.67f, -0.52f}, {0.53f, -0.80f}, {0.29f, -0.92f}, {0.0f, -0.94f}}),
		rib(9.2f, {{0.0f, 0.84f}, {0.21f, 0.82f}, {0.41f, 0.73f}, {0.62f, 0.42f}, {0.68f, 0.0f}, {0.64f, -0.40f}, {0.50f, -0.65f}, {0.27f, -0.76f}, {0.0f, -0.78f}}),
		rib(12.0f, {{0.0f, 0.72f}, {0.18f, 0.70f}, {0.34f, 0.62f}, {0.50f, 0.40f}, {0.55f, 0.08f}, {0.51f, -0.20f}, {0.39f, -0.37f}, {0.21f, -0.44f}, {0.0f, -0.45f}}),
		rib(14.2f, {{0.0f, 0.56f}, {0.12f, 0.545f}, {0.23f, 0.49f}, {0.33f, 0.36f}, {0.36f, 0.18f}, {0.33f, 0.02f}, {0.25f, -0.08f}, {0.13f, -0.12f}, {0.0f, -0.13f}}),
		oval(15.35f, 0.24f, 0.11f, 0.11f, 0.11f, 9)};
	hull.cuts = {-1.86f, -4.74f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 1.855f && s < 4.745f && q.u < 2.0f) return hole();
		if (s > 1.0f && s < 1.86f && q.u < 1.6f) return dull(hexColor(0x33393C), 0.75f);
		return skinPaint(tone(q.p, q.n), 0.62f);
	};
	const PaintFn section = bodyPaint(tone, 0.62f);
	const SkinFn wingPaint = foilPaint(tone, 0.62f);
	Foil wing; // straight; the outer panels rise by seven degrees and their tips hang down
	wing.st = {ws(5.95f, 0.45f, -0.44f, 3.04f, 0.155f), ws(5.95f, 2.72f, -0.44f, 3.04f, 0.155f), ws(6.42f, 8.10f, 0.22f, 2.05f, 0.130f), ws(6.52f, 8.52f, 0.23f, 1.86f, 0.120f), ws(6.95f, 8.76f, 0.10f, 1.10f, 0.08f)};
	Foil tail;
	tail.st = {ws(13.55f, 0.20f, 0.20f, 1.98f, 0.105f), ws(13.55f, 2.82f, 0.20f, 1.98f, 0.105f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(13.90f, 2.86f, -0.42f, 1.60f, 0.06f), ws(13.42f, 2.86f, 0.10f, 2.45f, 0.075f), ws(14.10f, 2.86f, 2.22f, 1.90f, 0.070f), ws(14.55f, 2.86f, 2.34f, 1.35f, 0.05f)};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 1.90f ? saffron : tone(q.p, {0.0f, 1.0f, 0.0f}), 0.62f); };
	const Section mouth{-8.52f, 1.36f, 1.06f, 0.56f, 0.57f, 0.57f, 2.0f, -0.06f};
	const std::vector<Section> pod = {mouth, {-8.95f, 1.36f, 1.05f, 0.665f, 0.67f, 0.67f, 2.0f}, {-9.7f, 1.36f, 1.04f, 0.70f, 0.70f, 0.70f, 2.0f}, {-10.6f, 1.36f, 1.05f, 0.665f, 0.665f, 0.665f, 2.0f}, {-11.25f, 1.36f, 1.08f, 0.59f, 0.59f, 0.59f, 2.0f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.16f, 4.8f, hullPaint);
		b.foil(wing, 0.0f, 0.06f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.06f, 1.0f, 0.08f, 0.70f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 1.0f, 1.55f, 0.0f, 0.70f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 1.55f, 1.96f, 0.0f, 0.68f, 6.0f, 18.0f, wingPaint);
		b.foil(wing, 1.96f, 4.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint);
		k.flap(wing, 0.06f, 1.0f, 0.70f, side, Drive::Flap, 0.0f, 0.05f, 0.0f, wingPaint);
		k.flap(wing, 1.0f, 1.55f, 0.70f, side, Drive::Flap, 0.0f, 0.05f, 0.0f, wingPaint);
		k.flap(wing, 1.55f, 1.96f, 0.68f, side, Drive::Flap, 0.0f, 0.40f, 0.0f, wingPaint);
		b.foil(tail, 0.0f, 0.06f, 0.0f, 1.0f, 4.0f, 18.0f, wingPaint);
		b.foil(tail, 0.06f, 0.96f, 0.0f, 0.62f, 7.0f, 18.0f, wingPaint);
		b.foil(tail, 0.96f, 1.0f, 0.0f, 1.0f, 8.0f, 18.0f, wingPaint);
		k.flap(tail, 0.06f, 0.96f, 0.62f, side, Drive::Elevator, 0.42f, 0.0f, 0.0f, wingPaint);
		b.foil(fin, 0.0f, 1.10f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
		b.foil(fin, 1.10f, 1.90f, 0.0f, 0.66f, 9.0f, 18.0f, finPaint);
		b.foil(fin, 1.90f, 3.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
		k.flap(fin, 1.10f, 1.90f, 0.66f, side, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
		// Engines, each on a stub of its own
		b.loft(pod, b.parts(9.0f), b.parts(48.0f), section, false, false);
		intake(b, mouth, {-9.35f, 1.36f, 1.06f, 0.555f, 0.555f, 0.555f, 2.0f}, hexColor(0x9AA2A5), 0.035f);
		Foil stub;
		stub.up = normalize(Vec3(0.0f, -0.45f, 0.89f));
		stub.st = {ws(8.85f, 0.42f, 0.52f, 2.3f, 0.14f), ws(8.95f, 0.98f, 0.82f, 2.0f, 0.14f)};
		b.foil(stub, 0.0f, 1.0f, 0.0f, 1.0f, 4.0f, 16.0f, wingPaint);
		jetPipe(k, b, st(11.22f, 1.36f, 1.08f), 0.50f, 0.42f, hexColor(0x77716A));
		if (!k.distant) { // the fan behind the mouth, and the hot core that ends further back
			for (int i = 0; i < 28; ++i) {
				const float a = kTau * static_cast<float>(i) / 28.0f, e = a + 0.17f;
				auto at = [&](float s, float r, float w) { return st(s, 1.36f + std::sin(w) * r, 1.06f + std::cos(w) * r); };
				for (const float n : {1.0f, -1.0f}) b.quad(at(9.10f, 0.17f, a), at(9.06f, 0.545f, a), at(9.15f, 0.545f, e), at(9.18f, 0.17f, e), {n, 0.0f, 0.0f}, steelPaint(hexColor(0x74797C), 0.35f));
			}
			turned(b, st(8.93f, 1.36f, 1.06f), {-1.0f, 0.0f, 0.0f}, {{0.0f, 0.002f}, {0.05f, 0.08f}, {0.14f, 0.15f}, {0.24f, 0.18f}}, 28, [&](size_t) { return steelPaint(hexColor(0x8A8F92), 0.3f); });
			for (const float a0 : {0.2f, 1.7f}) b.tube(st(9.02f, 1.36f + 0.62f * std::sin(a0), 1.05f + 0.62f * std::cos(a0)), st(9.02f, 1.36f + 0.685f * std::sin(a0), 1.05f + 0.685f * std::cos(a0)), 0.02f, 0.02f, 8, steelPaint(hexColor(0x8E9498)));
		}
		// Pods that carry the wheels, even when they are up
		b.loft({{-5.05f, 2.72f, -0.66f, 0.03f, 0.03f, 0.03f, 2.0f}, {-5.45f, 2.72f, -0.67f, 0.21f, 0.20f, 0.20f, 2.4f}, {-6.3f, 2.72f, -0.68f, 0.29f, 0.26f, 0.28f, 2.8f}, {-7.7f, 2.72f, -0.67f, 0.28f, 0.26f, 0.26f, 2.8f}, {-8.75f, 2.72f, -0.60f, 0.17f, 0.18f, 0.14f, 2.4f}, {-9.25f, 2.72f, -0.55f, 0.03f, 0.03f, 0.03f, 2.0f}}, b.parts(6.0f), b.parts(26.0f), section);
		const float at[4] = {1.25f, 2.05f, 3.90f, 5.85f};
		for (int i = 0; i < 4; ++i) {
			const float z = i < 2 ? -0.66f : -0.62f + (at[i] - 2.72f) * 0.123f, s = 6.15f + (i > 1 ? (at[i] - 2.72f) * 0.087f : 0.0f);
			pylon(b, s, at[i], z, 1.9f, 0.24f, under);
			if (i == 0) buildStore(b, Store::Jdam, st(s + 0.95f, at[i], z - 0.49f));
			else if (i == 1) buildStore(b, Store::Jdam, st(s + 0.95f, at[i], z - 0.49f));
			else if (i == 2) for (const float e : {-0.20f, 0.20f}) buildStore(b, Store::Agm65, st(s + 0.85f, at[i] + e, z - 0.42f));
			else for (const float e : {-0.16f, 0.16f}) buildStore(b, Store::Aim9, st(s + 0.85f, at[i] + e, z - 0.33f));
			if (i > 1) b.box(st(s + 0.9f, at[i], z - 0.255f), {0.75f, 0.24f, 0.025f}, skinPaint(under));
		}
		trimmings(k, b, wing, 2.2f, side);
		if (k.distant) { gear(k, side, st(7.35f, 2.72f, -0.66f), st(7.35f, 2.72f, -1.68f), 0.45f, 0.30f, false, under); return; }
		stencil(b, "LF", onFoil(fin, 1.42f, side > 0.0f ? 0.56f : 0.14f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.55f, hexColor(0x33393C));
		badge(b, onFoil(wing, 1.72f, 0.38f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.46f, true, hexColor(0x444B50));
		quilt(b, hull, section, 121, 1.0f, 1.8f, 2.2f, 3.6f, 0.42f);
		quilt(b, hull, section, 122, 1.0f, 5.6f, 4.8f, 6.5f, 0.80f);
		quilt(b, hull, section, 123, 2.3f, 5.6f, 2.4f, 3.4f, 0.78f);
		quilt(b, hull, section, 124, 5.0f, 14.0f, 0.4f, 1.8f, 1.02f);
		quilt(b, hull, section, 125, 9.4f, 14.2f, 2.3f, 3.8f, 0.92f);
		quilt(b, hull, section, 126, 9.3f, 14.0f, 5.0f, 7.0f, 0.96f);
		hatches(b, pod, section, {{9.1f, 10.1f, -40.0f, 10.0f}, {9.1f, 10.1f, -100.0f, -50.0f}, {10.3f, 11.1f, -40.0f, 10.0f}, {10.3f, 11.1f, 30.0f, 70.0f}, {9.1f, 10.1f, 25.0f, 70.0f}});
		quilt(b, wing, 1.0f, section, 127, 0.10f, 1.92f, 0.16f, 0.62f, 8);
		quilt(b, wing, -1.0f, section, 128, 0.10f, 1.92f, 0.18f, 0.62f, 7);
		quilt(b, fin, 1.0f, section, 129, 1.14f, 1.86f, 0.12f, 0.58f, 4);
		spars(b, wing, 0.08f, 1.98f, {0.16f, 0.40f, 0.66f}, 0.13f, 0.0065f);
		spars(b, fin, 1.02f, 1.98f, {0.12f, 0.40f, 0.63f}, 0.12f, 0.0065f);
		spars(b, tail, 0.08f, 0.94f, {0.12f, 0.36f, 0.58f}, 0.12f, 0.0065f);
		hinges(b, wing, 0.09f, 0.97f, 0.70f, 4, dull(kDark, 0.6f));
		hinges(b, wing, 1.02f, 1.94f, 0.69f, 8, dull(kDark, 0.6f));
		hinges(b, tail, 0.10f, 0.94f, 0.62f, 5, dull(kDark, 0.6f));
		hinges(b, fin, 1.14f, 1.88f, 0.66f, 5, dull(kDark, 0.6f));
		jacks(b, wing, {0.28f, 0.74f, 1.20f, 1.42f, 1.74f}, 0.70f, -1.0f, 0.62f, skinPaint(under, 0.6f), 0.045f, 0.055f);
		louvres(b, onLoft(pod, 10.7f, 11.05f, -0.95f, -0.55f), 6, section);
		cells(b, onWing(wing, 1.90f, 1.95f, 0.50f, 0.66f, -1.0f), 4, 6);
		cells(b, onSkin(hull, 11.2f, 11.6f, 5.0f, 5.9f), 4, 6);
		vane(b, hull.spot(-1.55f, 4.3f), hull.normal(-1.55f, 4.3f));
		for (int i = 0; i < 4; ++i) hatch(b, onSkin(hull, 2.62f + 0.05f * static_cast<float>(i), 2.86f + 0.05f * static_cast<float>(i), 3.3f + 0.70f * static_cast<float>(i), 3.62f + 0.70f * static_cast<float>(i)), plain(dull(hexColor(0x3A4044), 0.6f))); // steps of the ladder
		gear(k, side, st(7.35f, 2.72f, -0.66f), st(7.35f, 2.72f, -1.68f), 0.45f, 0.30f, false, under);
	});
	gear(k, 1.0f, st(3.15f, 0.0f, -0.80f), st(3.05f, 0.0f, -1.82f), 0.31f, 0.20f, false, under);
	MeshBuilder& b = k.body;
	Canopy c;
	c.crown = {{1.86f, 0.275f}, {2.12f, 0.58f}, {2.5f, 0.88f}, {3.0f, 1.09f}, {3.55f, 1.15f}, {4.15f, 1.06f}, {4.74f, 0.905f}};
	c.bows = {{2.62f, 2.68f}};
	c.mirrorZ = 0.86f; c.topMirror = true;
	c.sillFrame = 0.36f;
	c.tint = hexColor(0x93A09C);
	c.frame = skinPaint(grey, 0.6f);
	canopy(k, hull, c);
	Pit p;
	p.front = 2.0f; p.back = 4.35f; p.halfWidth = 0.43f; p.sill = 0.34f; p.floor = -0.52f;
	p.panelTop = 0.49f;
	p.seats = {{3.36f, 0.80f}};
	p.office = Office::A10; p.glass = 0.092f; p.posts = 0.0050f;
	p.wall = hexColor(0x5B6266); p.board = hexColor(0x3E4448);
	pit(k, p);
	// The gun: seven barrels in a ring, a little to the left so that the firing barrel lies on the middle line
	{
		const Vec3 m = st(0.0f, -0.05f, -0.52f);
		const Paint steel = steelPaint(hexColor(0x4A4D50), 0.38f), soot = dull(kDark);
		b.tube(m + Vec3(-0.12f, 0.0f, 0.0f), m + Vec3(-1.6f, 0.0f, 0.0f), 0.125f, 0.150f, std::max(12, b.parts(30.0f)), steel, false, false);
		if (!k.distant) {
			for (int i = 0; i < 7; ++i) {
				const float a = kTau * static_cast<float>(i) / 7.0f;
				const Vec3 d(0.0f, std::sin(a) * 0.088f, std::cos(a) * 0.088f);
				b.tube(m + d, m + d + Vec3(-0.9f, 0.0f, 0.0f), 0.029f, 0.031f, 16, steel, false, false);
				b.tube(m + d, m + d + Vec3(-0.002f, 0.0f, 0.0f), 0.029f, 0.016f, 16, steel, false, false);
				b.tube(m + d + Vec3(-0.05f, 0.0f, 0.0f), m + d + Vec3(-0.09f, 0.0f, 0.0f), 0.016f, 0.016f, 10, soot, false, true);
			}
			b.ring(m + Vec3(-0.07f, 0.0f, 0.0f), {1.0f, 0.0f, 0.0f}, 0.122f, 0.012f, 30, 6, steel);
			b.tube(m + Vec3(-0.10f, 0.0f, 0.0f), m + Vec3(-0.12f, 0.0f, 0.0f), 0.118f, 0.118f, 24, soot, false, true);
		} else b.tube(m, m + Vec3(-0.2f, 0.0f, 0.0f), 0.118f, 0.118f, 10, steel, true, false);
		b.loft({{-0.46f, -0.03f, -0.52f, 0.15f, 0.14f, 0.15f, 2.2f}, {-0.75f, -0.03f, -0.53f, 0.24f, 0.18f, 0.20f, 2.4f}, {-1.5f, -0.02f, -0.60f, 0.26f, 0.2f, 0.20f, 2.4f}, {-2.3f, 0.0f, -0.72f, 0.18f, 0.12f, 0.12f, 2.2f}}, b.parts(6.0f), b.parts(26.0f), section, true, true);
	}
	if (!k.distant) {
		b.tube(st(0.02f, 0.62f * 0.2f, -0.10f), st(0.85f, 0.62f * 0.2f, -0.10f), 0.008f, 0.012f, 8, steelPaint(hexColor(0x8E9498)));
		receptacle(b, onSkin(hull, 1.05f, 1.55f, 0.0f, 0.9f), grey);
		b.tube(st(4.7f, 0.78f, -0.62f), st(6.3f, 0.78f, -0.62f), 0.10f, 0.12f, 20, skinPaint(under)); // the pod that finds laser spots
		b.ellipsoid(st(4.68f, 0.78f, -0.62f), {0.10f, 0.10f, 0.10f}, 18, plain({hexColor(0x15191D), 0.4f, 0.05f}));
		b.box(st(5.5f, 0.72f, -0.50f), {0.45f, 0.05f, 0.06f}, skinPaint(under));
		blade(b, 6.3f, 0.0f, 0.88f, 0.34f, 0.24f, kDark);
		blade(b, 5.3f, 0.0f, -0.94f, 0.30f, -0.20f, kDark);
		blade(b, 12.6f, 0.0f, 0.69f, 0.24f, 0.18f, kDark);
		beacon(b, st(7.6f, 0.0f, 0.87f), hexColor(0xFF3020));
		beacon(b, st(9.8f, 0.0f, -0.75f), hexColor(0xFF3020));
		b.ellipsoid(st(15.40f, 0.0f, 0.24f), {0.05f, 0.04f, 0.04f}, 12, plain(lamp_(hexColor(0xF4F2E8), 3.0f)));
	}
	nozzles(k, 11.65f, 1.36f, 1.08f, 0.44f);
	k.info.reheat = false;
	k.info.wingtips = {k.at(8.0f, 8.70f, 0.15f), k.at(8.0f, -8.70f, 0.15f)};
	k.info.rails = {k.at(7.3f, 5.85f, -0.6f), k.at(7.3f, -5.85f, -0.6f)};
	k.info.gun = k.at(-0.1f, -0.05f, -0.52f);
	k.info.ground = -2.13f;
}

// ---- F-4E -----------------------------------------------------------------------------------------
// 19.20 m long, span 11.70 m, height 5.02 m; outer wings bent up by 12 degrees, tailplanes bent down by 23,
// two smoky J79 engines, a gun under a long nose, two seats.

void buildF4(Craft& k) {
	const Color tan_ = hexColor(0x9C8760), green = hexColor(0x4F5B3E), deep = hexColor(0x37452F), under = hexColor(0xB4B9B4), bare = hexColor(0x8A847A);
	const Tone tone = [=](const Vec3& p, const Vec3& n) {
		if (n.z < -0.30f) return under;
		const float one = noise2(p.x * 0.33f + 2.0f, p.y * 0.38f + p.z * 0.4f, 131), two = noise2(p.x * 0.30f - 7.0f, p.y * 0.34f - p.z * 0.3f, 132);
		return lerp(lerp(tan_, green, smoothstep(-0.03f, 0.04f, one)), deep, smoothstep(0.10f, 0.16f, two));
	};
	Skin hull;
	hull.ribs = {oval(0.35f, -0.22f, 0.012f, 0.012f, 0.012f, 9), oval(0.75f, -0.215f, 0.165f, 0.16f, 0.165f, 9), oval(1.5f, -0.18f, 0.355f, 0.34f, 0.36f, 9), oval(2.5f, -0.10f, 0.52f, 0.49f, 0.55f, 9),
		rib(3.55f, {{0.0f, 0.48f}, {0.05f, 0.478f}, {0.10f, 0.47f}, {0.44f, 0.30f}, {0.60f, -0.04f}, {0.58f, -0.34f}, {0.45f, -0.59f}, {0.24f, -0.71f}, {0.0f, -0.74f}}),
		rib(4.2f, {{0.0f, 0.55f}, {0.19f, 0.545f}, {0.38f, 0.52f}, {0.55f, 0.31f}, {0.65f, -0.02f}, {0.62f, -0.34f}, {0.49f, -0.61f}, {0.26f, -0.74f}, {0.0f, -0.77f}}),
		rib(5.9f, {{0.0f, 0.66f}, {0.22f, 0.655f}, {0.44f, 0.63f}, {0.62f, 0.38f}, {0.71f, 0.0f}, {0.68f, -0.34f}, {0.54f, -0.62f}, {0.29f, -0.75f}, {0.0f, -0.78f}}),
		rib(7.55f, {{0.0f, 1.13f}, {0.13f, 1.11f}, {0.26f, 1.03f}, {0.68f, 0.56f}, {0.78f, 0.03f}, {0.75f, -0.36f}, {0.60f, -0.64f}, {0.33f, -0.76f}, {0.0f, -0.79f}}),
		rib(9.4f, {{0.0f, 1.08f}, {0.24f, 1.05f}, {0.48f, 0.95f}, {0.96f, 0.58f}, {1.12f, 0.03f}, {1.05f, -0.40f}, {0.84f, -0.68f}, {0.46f, -0.78f}, {0.0f, -0.80f}}),
		rib(11.8f, {{0.0f, 0.98f}, {0.26f, 0.95f}, {0.50f, 0.86f}, {0.98f, 0.52f}, {1.16f, -0.04f}, {1.09f, -0.46f}, {0.88f, -0.72f}, {0.48f, -0.79f}, {0.0f, -0.78f}}),
		rib(13.8f, {{0.0f, 0.87f}, {0.24f, 0.84f}, {0.45f, 0.75f}, {0.84f, 0.44f}, {1.04f, -0.08f}, {0.98f, -0.46f}, {0.78f, -0.68f}, {0.42f, -0.66f}, {0.0f, -0.55f}}),
		rib(15.6f, {{0.0f, 0.79f}, {0.21f, 0.77f}, {0.37f, 0.70f}, {0.49f, 0.55f}, {0.53f, 0.34f}, {0.47f, 0.15f}, {0.34f, 0.04f}, {0.18f, 0.0f}, {0.0f, -0.01f}}),
		rib(17.6f, {{0.0f, 0.71f}, {0.14f, 0.695f}, {0.26f, 0.64f}, {0.34f, 0.54f}, {0.37f, 0.40f}, {0.33f, 0.27f}, {0.24f, 0.19f}, {0.13f, 0.155f}, {0.0f, 0.15f}}),
		oval(18.85f, 0.48f, 0.13f, 0.14f, 0.14f, 9), oval(19.20f, 0.50f, 0.03f, 0.03f, 0.03f, 9)};
	hull.cuts = {-2.35f, -3.56f, -7.54f, -14.6f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 3.555f && s < 7.545f && q.u < 2.0f) return hole();
		if (s < 2.35f) return dull(hexColor(0x2B2F2C), 0.5f);
		if (s > 14.6f && q.u > 3.6f) return hot(bare * (0.8f + 0.35f * latticeHash(static_cast<int>(s * 3.0f), static_cast<int>(q.u * 2.0f), 133)), 0.38f);
		return skinPaint(tone(q.p, q.n), 0.58f);
	};
	const PaintFn section = bodyPaint(tone, 0.58f);
	const SkinFn wingPaint = foilPaint(tone, 0.58f);
	Foil wing;
	wing.st = {ws(8.15f, 0.85f, -0.50f, 6.55f, 0.055f), ws(11.10f, 3.86f, -0.48f, 3.72f, 0.045f), ws(10.88f, 3.90f, -0.475f, 3.94f, 0.045f), ws(12.76f, 5.83f, -0.065f, 2.12f, 0.036f)};
	Foil tail;
	tail.up = normalize(Vec3(0.0f, 0.42f, 0.90f));
	tail.st = {ws(15.35f, 0.42f, 0.44f, 2.72f, 0.045f), ws(17.60f, 2.62f, -0.50f, 1.05f, 0.035f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(12.45f, 0.0f, 0.88f, 5.25f, 0.045f), ws(16.35f, 0.0f, 2.60f, 1.95f, 0.034f), ws(16.75f, 0.0f, 2.82f, 1.35f, 0.03f)};
	fin.cuts = {0.92f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.92f ? hexColor(0x2B2F2C) : tone(q.p, {0.0f, 1.0f, 0.0f}), 0.58f); };
	const Section mouth{-7.42f, 1.02f, 0.02f, 0.30f, 0.56f, 0.56f, 4.0f, 0.10f, 0.05f};
	const std::vector<Section> duct = {mouth, {-8.3f, 1.05f, 0.02f, 0.38f, 0.62f, 0.62f, 4.0f}, {-10.2f, 1.0f, -0.04f, 0.46f, 0.62f, 0.66f, 3.4f}, {-12.6f, 0.80f, -0.18f, 0.55f, 0.56f, 0.60f, 2.6f}, {-15.05f, 0.62f, -0.26f, 0.53f, 0.53f, 0.53f, 2.1f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.18f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(42.0f), cowling(section, 13.7f, 0.62f, -0.26f, hexColor(0x8E887E)), false, false);
		intake(b, mouth, {-9.8f, 0.78f, 0.0f, 0.36f, 0.42f, 0.42f, 2.2f}, under);
		splitter(k, b, 6.25f, 7.80f, 0.79f, -0.50f, 0.52f, 0.10f, skinPaint(under, 0.5f));
		b.foil(wing, 0.0f, 0.06f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.06f, 0.58f, 0.07f, 0.82f, 7.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.58f, 1.0f, 0.10f, 0.76f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.0f, 2.0f, 0.0f, 1.0f, 40.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 2.0f, 2.94f, 0.13f, 1.0f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 2.94f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.06f, 0.58f, 0.82f, side, Drive::Flap, 0.0f, 0.05f, 0.0f, wingPaint);
		k.flap(wing, 0.58f, 1.0f, 0.76f, side, Drive::Flap, 0.0f, 0.36f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(17.0f, 0.42f, 0.44f), normalize(Vec3(0.0f, 0.90f, -0.42f)), side, 0.36f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			const PaintFn metal = [=](const Vec3& p, const Vec3& n) { return p.y < 1.25f ? hot(bare, 0.38f) : skinPaint(tone(p, n), 0.58f); };
			m.foil(tail, 0.0f, 1.0f, 0.0f, 1.0f, 8.0f, 18.0f, [&](const SkinSpot& q) { return metal(q.p, q.n); });
			if (!k.distant) spars(m, tail, 0.06f, 0.95f, {0.15f, 0.45f, 0.78f}, 0.11f);
		});
		petals(k, side, st(14.98f, 0.62f, -0.26f), 0.505f, 0.425f, 0.88f, 14, hexColor(0x6A635B), Burner::Ejector, 0.9f);
		pylon(b, 10.0f, 2.05f, -0.58f, 2.3f, 0.32f, under);
		for (const float e : {-0.21f, 0.21f}) buildStore(b, Store::Aim9, st(11.0f, 2.05f + e, -0.88f));
		pylon(b, 11.4f, 3.60f, -0.56f, 2.3f, 0.26f, under);
		buildStore(b, Store::Tank, st(12.2f, 3.60f, -1.08f));
		buildStore(b, Store::Aim7, st(9.55f, 0.62f, -0.86f));
		buildStore(b, Store::Aim7, st(13.05f, 0.62f, -0.84f));
		trimmings(k, b, wing, 2.1f, side);
		if (k.distant) { gear(k, side, st(11.15f, 2.55f, -0.60f), st(11.25f, 2.75f, -1.76f), 0.38f, 0.22f, false, under); return; }
		stencil(b, "LF", onFoil(fin, 0.56f, side > 0.0f ? 0.60f : 0.30f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.42f, hexColor(0xD8DCD6));
		badge(b, onFoil(wing, 2.45f, 0.44f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.42f, true, hexColor(0xD8DCD6));
		badge(b, [&](float x, float z) { const Vec3 q = hull.spot(-9.9f - x * side * -1.0f, 3.1f - z * 1.7f); return q + hull.normal(q.x, 3.1f) * 0.008f; }, {0.0f, 1.0f, 0.3f}, 0.26f, true, hexColor(0xD8DCD6));
		quilt(b, hull, section, 131, 2.45f, 3.5f, 2.2f, 3.5f, 0.54f);
		quilt(b, hull, section, 132, 2.5f, 7.2f, 5.0f, 6.5f, 0.88f);
		quilt(b, hull, section, 133, 4.4f, 7.2f, 2.6f, 3.6f, 0.76f);
		quilt(b, hull, section, 134, 7.8f, 14.4f, 0.4f, 1.8f, 1.0f);
		quilt(b, hull, section, 135, 15.0f, 18.4f, 0.6f, 3.0f, 0.88f);
		hatches(b, duct, section, {{8.1f, 9.0f, -16.0f, 12.0f}, {9.3f, 10.3f, -44.0f, -10.0f}, {8.5f, 9.6f, -96.0f, -60.0f}, {10.6f, 11.7f, -30.0f, 6.0f}, {12.0f, 13.1f, -50.0f, -12.0f}, {12.4f, 13.4f, 4.0f, 34.0f}});
		quilt(b, wing, 1.0f, section, 136, 0.10f, 0.95f, 0.14f, 0.70f, 5);
		quilt(b, wing, 1.0f, section, 137, 2.05f, 2.90f, 0.18f, 0.80f, 3);
		quilt(b, wing, -1.0f, section, 138, 0.10f, 0.95f, 0.16f, 0.70f, 4);
		quilt(b, fin, 1.0f, section, 139, 0.05f, 0.86f, 0.12f, 0.70f, 5);
		spars(b, wing, 0.08f, 0.98f, {0.12f, 0.36f, 0.60f}, 0.12f);
		spars(b, wing, 2.03f, 2.97f, {0.17f, 0.45f, 0.75f}, 0.12f);
		spars(b, fin, 0.03f, 0.90f, {0.10f, 0.42f, 0.74f}, 0.12f);
		hinges(b, wing, 0.08f, 0.56f, 0.82f, 4, dull(kDark, 0.6f));
		hinges(b, wing, 0.60f, 0.98f, 0.76f, 4, dull(kDark, 0.6f));
		hinges(b, fin, 0.10f, 0.76f, 0.80f, 5, dull(kDark, 0.6f));
		jacks(b, wing, {0.20f, 0.46f, 0.80f}, 0.80f, -1.0f, 0.90f, skinPaint(under), 0.046f, 0.058f);
		for (int i = 0; i < 12; ++i) { const float u = 0.05f + 0.075f * static_cast<float>(i); for (const float e : {1.0f, -1.0f}) b.tube(wing.spot(2.01f, u, e) + Vec3(0.0f, -0.04f, 0.0f), wing.spot(2.01f, u, e) + Vec3(0.0f, 0.04f, 0.0f), 0.022f, 0.022f, 8, i % 2 ? dull(kDark, 0.6f) : steelPaint(hexColor(0x8E9498))); } // where it folds
		louvres(b, onLoft(duct, 12.9f, 13.4f, 0.60f, 0.92f), 7, section);
		louvres(b, onLoft(duct, 10.9f, 11.4f, 0.70f, 1.0f), 7, section);
		vane(b, hull.spot(-3.05f, 4.4f), hull.normal(-3.05f, 4.4f));
		for (int i = 0; i < 3; ++i) scoop(b, hull.spot(-(3.0f + 0.02f * static_cast<float>(i)), 3.4f + 0.9f * static_cast<float>(i)), hull.normal(-3.0f, 3.4f + 0.9f * static_cast<float>(i)), 0.26f, 0.12f, 0.06f, section(hull.spot(-3.0f, 3.4f), {0.0f, 1.0f, 0.0f}));
		hatch(b, onWing(wing, 0.24f, 0.50f, 0.42f, 0.50f, -1.0f), section, 0.10f, 0.006f); // air brake
		gear(k, side, st(11.15f, 2.55f, -0.60f), st(11.25f, 2.75f, -1.76f), 0.38f, 0.22f, false, under);
	});
	gear(k, 1.0f, st(5.2f, 0.0f, -0.74f), st(5.45f, 0.0f, -1.91f), 0.23f, 0.16f, true, under);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 0.06f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	b.foil(fin, 0.06f, 0.78f, 0.0f, 0.80f, 10.0f, 18.0f, finPaint);
	b.foil(fin, 0.78f, 2.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	k.flap(fin, 0.06f, 0.78f, 0.80f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.40f, finPaint);
	// The housing of the gun under the nose
	b.loft({{-1.35f, 0.0f, -0.62f, 0.05f, 0.05f, 0.05f, 2.0f}, {-1.55f, 0.0f, -0.64f, 0.135f, 0.12f, 0.12f, 2.2f}, {-2.4f, 0.0f, -0.72f, 0.17f, 0.15f, 0.16f, 2.4f}, {-3.6f, 0.0f, -0.80f, 0.17f, 0.14f, 0.12f, 2.4f}, {-4.4f, 0.0f, -0.80f, 0.05f, 0.05f, 0.03f, 2.2f}}, b.parts(6.0f), b.parts(26.0f), section);
	Canopy c;
	c.crown = {{3.56f, 0.485f}, {3.85f, 0.76f}, {4.2f, 0.98f}, {4.75f, 1.12f}, {5.5f, 1.16f}, {6.4f, 1.195f}, {7.0f, 1.19f}, {7.54f, 1.135f}};
	c.bows = {{4.18f, 4.23f}, {5.52f, 5.80f}, {7.02f, 7.53f}};
	c.mirrorZ = 0.88f; c.topMirror = true;
	c.sillFrame = 0.46f;
	c.tint = hexColor(0x8E9A92);
	c.frame = skinPaint(green, 0.58f);
	canopy(k, hull, c);
	Pit p;
	p.front = 3.70f; p.back = 7.20f; p.halfWidth = 0.41f; p.sill = 0.54f; p.floor = -0.40f;
	p.panelTop = 0.60f;
	p.seats = {{4.86f, 0.87f}, {6.42f, 0.92f}};
	p.helmet = hexColor(0xD8DCD6);
	p.office = Office::F4; p.glass = 0.060f; p.posts = 0.0060f;
	p.wall = hexColor(0x5B6266); p.board = hexColor(0x33383B);
	pit(k, p);
	boom(k, 0.0f, 0.42f, 0.0f, -0.22f, 0.015f, false);
	if (!k.distant) {
		muzzle(b, st(1.62f, 0.0f, -0.765f), {0.25f, 0.0f, -1.0f}, 0.060f, 0.50f, 6);
		receptacle(b, onSpine(hull, 8.4f, 9.2f, 1.4f), green);
		blade(b, 8.0f, 0.0f, 1.12f, 0.30f, 0.20f, kDark);
		blade(b, 6.4f, 0.0f, -0.78f, 0.28f, -0.18f, kDark);
		beacon(b, st(10.4f, 0.0f, 1.05f), hexColor(0xFF3020));
		beacon(b, st(8.6f, 0.0f, -0.80f), hexColor(0xFF3020));
		hook(b, st(14.2f, 0.0f, -0.52f), st(16.7f, 0.0f, 0.02f));
		b.tube(fin.spot(0.55f, 0.02f, 1.0f), fin.spot(0.55f, 0.02f, 1.0f) + Vec3(0.55f, 0.0f, 0.0f), 0.016f, 0.007f, 10, steelPaint(hexColor(0x8E9498)));
	}
	nozzles(k, 15.80f, 0.62f, -0.26f, 0.39f);
	k.info.wingtips = {k.at(14.7f, 5.82f, -0.065f), k.at(14.7f, -5.82f, -0.065f)};
	k.info.rails = {k.at(10.9f, 2.05f, -1.0f), k.at(10.9f, -2.05f, -1.0f)};
	k.info.gun = k.at(1.3f, 0.0f, -0.77f);
	k.info.ground = -2.14f;
}

// ---- JAS 39C --------------------------------------------------------------------------------------
// 14.10 m long, span 8.40 m, height 4.50 m; the smallest of its kind, made to live on stretches of road.

void buildGripen(Craft& k) {
	const Color top = hexColor(0x808A91), under = hexColor(0x98A2A8), nose = hexColor(0x6C757B);
	const Tone tone = [=](const Vec3& p, const Vec3& n) { return lerp(under, top, smoothstep(-0.3f, 0.2f, n.z + 0.3f * p.z + 0.10f * noise2(p.x * 0.7f, p.y, 141))); };
	Skin hull;
	hull.ribs = {oval(0.48f, -0.14f, 0.012f, 0.012f, 0.012f, 9), oval(0.85f, -0.135f, 0.15f, 0.145f, 0.145f, 9), oval(1.5f, -0.11f, 0.325f, 0.31f, 0.315f, 9), oval(2.2f, -0.06f, 0.455f, 0.43f, 0.45f, 9),
		rib(2.75f, {{0.0f, 0.44f}, {0.05f, 0.438f}, {0.10f, 0.43f}, {0.40f, 0.27f}, {0.55f, -0.04f}, {0.525f, -0.29f}, {0.40f, -0.49f}, {0.21f, -0.59f}, {0.0f, -0.61f}}),
		rib(3.3f, {{0.0f, 0.48f}, {0.18f, 0.475f}, {0.36f, 0.45f}, {0.52f, 0.25f}, {0.61f, -0.05f}, {0.58f, -0.31f}, {0.46f, -0.52f}, {0.24f, -0.63f}, {0.0f, -0.66f}}),
		rib(4.3f, {{0.0f, 0.54f}, {0.21f, 0.535f}, {0.42f, 0.51f}, {0.58f, 0.29f}, {0.67f, -0.02f}, {0.64f, -0.32f}, {0.51f, -0.55f}, {0.28f, -0.67f}, {0.0f, -0.70f}}),
		rib(5.35f, {{0.0f, 0.97f}, {0.11f, 0.96f}, {0.22f, 0.91f}, {0.64f, 0.54f}, {0.75f, 0.04f}, {0.71f, -0.34f}, {0.56f, -0.59f}, {0.31f, -0.71f}, {0.0f, -0.74f}}),
		rib(6.9f, {{0.0f, 0.99f}, {0.18f, 0.97f}, {0.36f, 0.88f}, {0.80f, 0.56f}, {0.96f, 0.05f}, {0.90f, -0.36f}, {0.72f, -0.65f}, {0.40f, -0.77f}, {0.0f, -0.79f}}),
		rib(9.0f, {{0.0f, 0.94f}, {0.19f, 0.91f}, {0.38f, 0.81f}, {0.78f, 0.51f}, {0.93f, 0.02f}, {0.87f, -0.36f}, {0.69f, -0.62f}, {0.39f, -0.73f}, {0.0f, -0.75f}}),
		rib(11.0f, {{0.0f, 0.80f}, {0.18f, 0.77f}, {0.35f, 0.68f}, {0.64f, 0.41f}, {0.76f, 0.0f}, {0.71f, -0.31f}, {0.55f, -0.53f}, {0.31f, -0.62f}, {0.0f, -0.64f}}),
		oval(12.75f, 0.02f, 0.545f, 0.555f, 0.545f, 9)};
	hull.cuts = {-1.75f, -2.76f, -5.34f};
	const SkinFn hullPaint = [=](const SkinSpot& q) {
		const float s = -q.p.x;
		if (s > 2.755f && s < 5.345f && q.u < 2.0f) return hole();
		if (s < 1.75f) return dull(nose, 0.45f);
		return skinPaint(tone(q.p, q.n), 0.48f);
	};
	const PaintFn section = bodyPaint(tone, 0.48f);
	const SkinFn wingPaint = foilPaint(tone, 0.48f);
	Foil wing;
	wing.st = {ws(6.45f, 0.86f, 0.04f, 5.05f, 0.048f), ws(8.52f, 2.72f, 0.02f, 2.82f, 0.044f), ws(8.36f, 2.76f, 0.02f, 2.98f, 0.044f), ws(9.92f, 4.12f, 0.0f, 1.35f, 0.040f)};
	Foil fore;
	fore.up = normalize(Vec3(0.0f, -0.18f, 0.98f));
	fore.st = {ws(4.62f, 0.90f, 0.36f, 1.95f, 0.045f), ws(6.12f, 2.06f, 0.57f, 0.62f, 0.035f)};
	Foil fin;
	fin.up = {0.0f, 1.0f, 0.0f};
	fin.st = {ws(8.85f, 0.0f, 0.82f, 3.95f, 0.048f), ws(11.42f, 0.0f, 2.66f, 1.55f, 0.034f), ws(11.75f, 0.0f, 2.86f, 1.12f, 0.03f)};
	fin.cuts = {0.88f, 0.93f};
	const SkinFn finPaint = [=](const SkinSpot& q) { return skinPaint(q.v > 0.93f ? teal : (q.v > 0.88f ? saffron : tone(q.p, {0.0f, 1.0f, 0.0f})), 0.48f); };
	const Section mouth{-5.02f, 0.93f, 0.0f, 0.255f, 0.43f, 0.45f, 6.0f, 0.10f, -0.08f};
	const std::vector<Section> duct = {mouth, {-5.9f, 0.94f, 0.0f, 0.31f, 0.46f, 0.48f, 6.0f}, {-7.4f, 0.84f, -0.02f, 0.37f, 0.48f, 0.52f, 4.4f}, {-9.4f, 0.62f, -0.02f, 0.38f, 0.44f, 0.50f, 3.0f}, {-11.0f, 0.42f, 0.0f, 0.32f, 0.36f, 0.42f, 2.4f}};

	k.both([&](MeshBuilder& b, float side) {
		b.skin(hull, 0.16f, 4.8f, hullPaint);
		b.loft(duct, b.parts(9.0f), b.parts(40.0f), section, false, true);
		intake(b, mouth, {-7.2f, 0.68f, 0.0f, 0.30f, 0.38f, 0.38f, 2.2f}, nose);
		splitter(k, b, 4.55f, 5.35f, 0.685f, -0.44f, 0.42f, 0.14f, skinPaint(nose, 0.5f));
		b.foil(wing, 0.0f, 0.06f, 0.0f, 1.0f, 3.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 0.06f, 1.0f, 0.10f, 0.80f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 1.0f, 2.0f, 0.0f, 1.0f, 40.0f, 18.0f, wingPaint);
		slatted(k, b, wing, 2.0f, 2.94f, 0.13f, 0.75f, 7.0f, 18.0f, wingPaint);
		b.foil(wing, 2.94f, 3.0f, 0.0f, 1.0f, 6.0f, 18.0f, wingPaint);
		k.flap(wing, 0.06f, 1.0f, 0.80f, side, Drive::Flap, 0.14f, 0.26f, 0.0f, wingPaint);
		k.flap(wing, 2.0f, 2.94f, 0.75f, side, Drive::Flap, 0.14f, 0.32f, 0.0f, wingPaint);
		k.moving(Drive::Elevator, st(5.75f, 0.92f, 0.37f), normalize(Vec3(0.0f, 0.98f, 0.18f)), side, -0.42f, 0.0f, 0.0f, [&](MeshBuilder& m) {
			m.foil(fore, 0.0f, 1.0f, 0.0f, 1.0f, 7.0f, 18.0f, wingPaint);
			if (!k.distant) spars(m, fore, 0.06f, 0.95f, {0.16f, 0.48f, 0.80f}, 0.09f);
		});
		tipRail(b, 9.70f, 4.145f, 0.0f, 1.95f, section);
		pylon(b, 9.05f, 3.42f, -0.02f, 1.6f, 0.20f, under);
		buildStore(b, Store::Aim9, st(10.0f, 3.42f, -0.30f));
		pylon(b, 7.95f, 2.12f, -0.02f, 2.2f, 0.28f, under);
		buildStore(b, Store::Meteor, st(9.1f, 2.12f, -0.42f));
		trimmings(k, b, wing, 2.1f, side);
		if (k.distant) { gear(k, side, st(8.35f, 0.82f, -0.52f), st(8.50f, 1.20f, -1.32f), 0.32f, 0.20f, false, under); return; }
		noseNumber(b, hull, "39", 2.02f, 4.3f, side, 0.34f, hexColor(0x4A5359), hexColor(0xB4BEC3));
		badge(b, onFoil(wing, 2.40f, 0.42f, 1.0f), {0.0f, 0.0f, 1.0f}, 0.32f, true, hexColor(0x4A5359));
		badge(b, onFoil(fin, 0.38f, 0.48f, 1.0f, -side), {0.0f, 1.0f, 0.0f}, 0.28f, true, hexColor(0x4A5359));
		quilt(b, hull, section, 141, 1.85f, 2.7f, 2.2f, 3.5f, 0.46f);
		quilt(b, hull, section, 142, 1.9f, 5.2f, 5.0f, 6.5f, 0.74f);
		quilt(b, hull, section, 143, 5.6f, 12.3f, 0.4f, 1.7f, 0.92f);
		quilt(b, hull, section, 144, 10.4f, 12.5f, 2.2f, 3.6f, 0.70f);
		quilt(b, hull, section, 145, 6.2f, 12.3f, 6.4f, 7.8f, 0.90f);
		hatches(b, duct, section, {{5.55f, 6.3f, -14.0f, 10.0f}, {6.6f, 7.5f, -40.0f, -8.0f}, {6.0f, 7.0f, -100.0f, -66.0f}, {7.8f, 8.7f, -48.0f, -12.0f}});
		quilt(b, wing, 1.0f, section, 146, 0.10f, 0.95f, 0.16f, 0.72f, 4);
		quilt(b, wing, 1.0f, section, 147, 2.05f, 2.90f, 0.18f, 0.68f, 3);
		quilt(b, wing, -1.0f, section, 148, 0.10f, 0.95f, 0.18f, 0.72f, 4);
		quilt(b, fin, 1.0f, section, 149, 0.04f, 0.84f, 0.12f, 0.66f, 4);
		spars(b, wing, 0.08f, 0.98f, {0.14f, 0.40f, 0.66f}, 0.10f);
		spars(b, wing, 2.03f, 2.97f, {0.17f, 0.44f, 0.71f}, 0.10f);
		spars(b, fin, 0.03f, 0.86f, {0.10f, 0.40f, 0.70f}, 0.10f);
		hinges(b, wing, 0.08f, 0.98f, 0.80f, 4, dull(kDark, 0.6f));
		hinges(b, wing, 2.03f, 2.92f, 0.75f, 4, dull(kDark, 0.6f));
		hinges(b, fin, 0.10f, 0.78f, 0.75f, 4, dull(kDark, 0.6f));
		jacks(b, wing, {0.30f, 0.76f, 2.46f}, 0.79f, -1.0f, 0.70f, skinPaint(under), 0.042f, 0.054f);
		glow(b, onSkin(hull, 3.40f, 3.80f, 4.45f, 4.80f));
		glow(b, onWing(fin, 0.66f, 0.71f, 0.18f, 0.38f, 1.0f));
		louvres(b, onSkin(hull, 11.5f, 11.95f, 2.4f, 3.2f), 7, section);
		louvres(b, onLoft(duct, 6.6f, 7.0f, 0.80f, 1.10f), 7, section);
		cells(b, onSkin(hull, 10.2f, 10.6f, 5.1f, 6.0f), 4, 6);
		hatch(b, onSkin(hull, 11.2f, 12.3f, 3.5f, 4.7f), section, 0.10f, 0.006f); // air brakes beside the engine
		vane(b, hull.spot(-2.45f, 4.6f), hull.normal(-2.45f, 4.6f));
		probe(b, hull.spot(-1.85f, 3.6f), hull.normal(-1.85f, 3.6f), 0.11f);
		for (const float s : {7.6f, 9.3f}) scoop(b, hull.spot(-s, 1.9f), hull.normal(-s, 1.9f), 0.24f, 0.12f, 0.05f, section(hull.spot(-s, 2.0f), {0.0f, 0.0f, 1.0f}));
		gear(k, side, st(8.35f, 0.82f, -0.52f), st(8.50f, 1.20f, -1.32f), 0.32f, 0.20f, false, under);
	});
	gear(k, 1.0f, st(4.05f, 0.0f, -0.62f), st(4.20f, 0.0f, -1.42f), 0.22f, 0.13f, true, under);
	MeshBuilder& b = k.body;
	b.foil(fin, 0.0f, 0.06f, 0.0f, 1.0f, 8.0f, 18.0f, finPaint);
	b.foil(fin, 0.06f, 0.80f, 0.0f, 0.75f, 10.0f, 18.0f, finPaint);
	b.foil(fin, 0.80f, 2.0f, 0.0f, 1.0f, 9.0f, 18.0f, finPaint);
	k.flap(fin, 0.06f, 0.80f, 0.75f, 1.0f, Drive::Rudder, 0.0f, 0.0f, -0.42f, finPaint);
	petals(k, 1.0f, st(12.65f, 0.0f, 0.02f), 0.525f, 0.405f, 1.40f, 12, hexColor(0x625D57), Burner::Feathers);
	Canopy c;
	c.crown = {{2.76f, 0.445f}, {3.05f, 0.70f}, {3.45f, 0.94f}, {3.95f, 1.11f}, {4.5f, 1.13f}, {5.0f, 1.055f}, {5.34f, 0.975f}};
	c.bows = {{3.42f, 3.47f}, {4.96f, 5.02f}};
	c.mirrorZ = 0.86f; c.topMirror = true;
	c.sillFrame = 0.36f;
	c.tint = hexColor(0x95A09A);
	c.frame = skinPaint(top, 0.48f);
	canopy(k, hull, c);
	Pit p;
	p.front = 2.90f; p.back = 5.0f; p.halfWidth = 0.39f; p.sill = 0.45f; p.floor = -0.42f;
	p.panelTop = 0.55f;
	p.seats = {{4.10f, 0.86f}};
	p.office = Office::Gripen; p.levers = 1; p.glass = 0.118f; p.posts = 0.0042f;
	p.wall = hexColor(0x44494C); p.board = hexColor(0x34393C);
	pit(k, p);
	boom(k, 0.0f, 0.62f, 0.0f, -0.14f, 0.016f, true);
	if (!k.distant) {
		muzzle(b, st(3.65f, -0.34f, -0.63f), {0.0f, -0.55f, -1.0f}, 0.052f, 0.70f, 1);
		blade(b, 6.5f, 0.0f, 0.99f, 0.26f, 0.17f, kDark);
		blade(b, 5.6f, 0.0f, -0.74f, 0.24f, -0.15f, kDark);
		beacon(b, st(7.6f, 0.0f, 0.98f), hexColor(0xFF3020));
		beacon(b, st(9.6f, 0.0f, -0.73f), hexColor(0xFF3020));
		b.boxTapered(hull.spot(-8.0f, 0.0f) + Vec3(0.0f, 0.0f, 0.03f), {0.45f, 0.12f, 0.06f}, 0.7f, 0.7f, skinPaint(top), skinPaint(top));
		b.loft({{-11.05f, 0.0f, 2.48f, 0.02f, 0.02f, 0.02f, 2.0f}, {-11.3f, 0.0f, 2.48f, 0.06f, 0.065f, 0.065f, 2.0f}, {-12.8f, 0.0f, 2.48f, 0.06f, 0.065f, 0.065f, 2.0f}, {-13.05f, 0.0f, 2.48f, 0.02f, 0.02f, 0.02f, 2.0f}}, 4, 18, plain(skinPaint(nose)));
	}
	k.info.nozzles = {k.at(13.9f, 0.0f, 0.02f)};
	k.info.nozzleRadius = 0.38f;
	k.info.wingtips = {k.at(11.4f, 4.15f, 0.0f), k.at(11.4f, -4.15f, 0.0f)};
	k.info.rails = {k.at(9.8f, 3.42f, -0.4f), k.at(9.8f, -3.42f, -0.4f)};
	k.info.gun = k.at(3.2f, -0.36f, -0.68f);
	k.info.ground = -1.64f;
}
