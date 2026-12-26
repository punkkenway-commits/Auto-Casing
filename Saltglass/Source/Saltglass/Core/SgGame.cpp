#include "SgGame.h"

#include "SgNoise.h"

namespace sg {

using namespace ink;

namespace {
const char* boomName(const Unit& u) { return u.def().cls == UnitClass::Fighter || u.def().cls == UnitClass::Bomber ? " DOWN" : " DESTROYED"; }

Environment hangarLight() {
	Environment e;
	e.sunDir = normalize(Vec3(0.35f, -0.55f, 0.75f));
	e.sun = hexColor(0xFFD9A3);
	e.sunPower = 0.9f;
	e.zenith = hexColor(0x2B4652);
	e.horizon = hexColor(0x18262D);
	e.fog = hexColor(0x070C10);
	e.haze = 95.0f;
	e.cloudCover = 0.0f;
	e.exposure = 1.0f;
	e.air = 0.0f;
	return e;
}
} // namespace

Game::Game() {
	ui.width = 1920.0f;
	Environment e = hangarLight();
	inside.settle(e, e.fog);
}

void Game::start(const std::string& savedText) {
	camp.load(savedText);
	chartAt = std::min(camp.next, kMissionCount - 1);
	enterScreen(Screen::Title);
	fade = 1.0f;
}

// ---- Flow ----------------------------------------------------------------------------------------

void Game::go(Screen s) {
	if (busy()) return;
	nextScreen = s;
	leaving = true;
	builds = s == Screen::Flying || (s == Screen::Title && !demo);
}

void Game::launch(MissionId id, int frame, int stage) {
	picked = id;
	screen = Screen::Flying;
	panel = Panel::None;
	leaving = false;
	switching = 0;
	fade = 0.0f;
	startMission(id, frame, stage);
}

bool Game::canPick(MissionId id) const {
	const int i = static_cast<int>(id);
	if (camp.next >= kMissionCount || camp.flown(id) || i == camp.next) return true;
	// The road divides after the toll spire.
	const bool forked = camp.next == static_cast<int>(MissionId::MirrorRoad) || camp.next == static_cast<int>(MissionId::LowCeiling);
	return forked && (id == MissionId::MirrorRoad || id == MissionId::LowCeiling);
}

void Game::openPanel(Panel p) {
	if (p == Panel::Options || p == Panel::Keys) panelBack = panel;
	panel = p;
	panelTime = 0.0f;
	cursor = 0;
	controls.centre();
}

void Game::enterScreen(Screen s) {
	screen = s;
	screenTime = 0.0f;
	cursor = 0;
	panel = Panel::None;
	typedOut = false;
	showWorld = s == Screen::Title || s == Screen::Hangar || s == Screen::Flying;
	outdoors = s != Screen::Hangar;
	switch (s) {
	case Screen::Title:
		if (!demo) startDemo();
		break;
	case Screen::Chart: chartAt = std::min(camp.next, kMissionCount - 1); break;
	case Screen::Hangar:
		hangarAt = camp.frame;
		spin = 0.6f;
		fx.reset();
		break;
	case Screen::Flying: startMission(picked, camp.frame, 0); break;
	default: break;
	}
}

void Game::startDemo() {
	mission.reset();
	demo = true;
	world.reset(4242);
	TerrainDesc t;
	t.biome = Biome::CloudPeaks;
	t.seed = 11;
	world.scenery.reset(t);
	world.env = Environment();
	world.env.sunDir = normalize(Vec3(0.75f, 0.45f, 0.24f));
	world.env.sun = hexColor(0xFFC58A);
	world.env.sunPower = 1.05f;
	world.env.zenith = hexColor(0x35607F);
	world.env.horizon = hexColor(0xF2C7A0);
	world.env.fog = hexColor(0xE3BFA4);
	world.env.cloudCover = 0.97f;
	world.env.cloudBase = 700.0f;
	world.env.cloudTop = 1350.0f;
	world.env.hour = 6.5f;
	outside.settle(world.env, world.scenery.terrain.tone());
	world.kit.assisted = true;
	world.spawnPlayer(0, Vec3(-3000.0f, -600.0f, 2500.0f), 0.2f);
	Unit& ship = world.spawn(TypeId::Perennial, Vec3(1800.0f, 700.0f, 2300.0f), 0.35f, Team::Lantern);
	ship.mode = AiMode::Hold;
	for (int i = 0; i < 2; ++i) {
		const Vec3 slot(-46.0f - 26.0f * static_cast<float>(i), i == 0 ? 44.0f : -50.0f, 5.0f);
		const Unit lead = world.player();
		Unit& u = world.spawn(TypeId::Wingman, lead.pos + lead.rot.rotate(slot), 0.2f, Team::Lantern);
		u.mode = AiMode::Guard;
		u.leader = lead.id;
		u.slot = slot;
	}
	demoWave = 7.0f;
	pilot = Autopilot();
	fx.reset();
	radio.clear();
	hud = HudState();
	++sceneSerial;
	rig.mode = ViewMode::Chase;
	rig.snap(world);
}

void Game::startMission(MissionId id, int frame, int stage) {
	demo = false;
	camp.frame = frame;
	mission = Mission::create(id);
	mission->begin(id, world, radio, camp, frame, stage, true);
	outside.settle(world.env, world.scenery.terrain.tone());
	++sceneSerial;
	fx.reset();
	hud = HudState();
	hud.titleTime = 5.2f;
	rig.mode = ViewMode::Chase;
	rig.shakeOn = camp.shake;
	rig.snap(world);
	rig.swingIn(3.2f);
	controls.centre();
	pilot = Autopilot();
	slow = 0.0f;
	tension = 0.0f;
	goalsDone = 0;
	goalsSeen = 0;
	radioSerial = radio.serial();
	saveWanted = true;
}

void Game::finishSortie() {
	result = Result();
	result.force = rateSortie(*mission, world);
	result.kills = world.kit.kills;
	result.score = world.kit.score;
	result.retries = mission->retries;
	result.time = mission->missionTime;
	result.hull = world.player().health();
	result.ending = mission->ending;
	result.best = camp.best[static_cast<size_t>(mission->id)];
	result.gained = camp.complete(mission->id, result.force);
	if (result.ending != Ending::None) camp.endings |= 1U << static_cast<uint32_t>(result.ending);
	saveWanted = true;
	audio.play(Sfx::Won, 0.8f);
	go(Screen::Debrief);
}

void Game::update(float dt, const RawInput& raw, float aspect) {
	dt = clampf(dt, 0.0f, 0.1f);
	uiTime += dt;
	screenTime += dt;
	panelTime += dt;
	aspect = clampf(aspect, 0.4f, 4.0f);
	ui.clear();
	const bool instruments = screen == Screen::Flying && panel == Panel::None;
	const float tall = instruments ? clampf(displayHeight * 1.5f, 720.0f, 1080.0f) : 1080.0f;
	ui.width = std::max(instruments ? 1500.0f * std::max(tall / 1000.0f, 0.86f) : 1620.0f, tall * aspect);
	ui.height = ui.width / aspect;

	const bool flying = screen == Screen::Flying && panel == Panel::None && !busy();
	controls.update(raw, camp, Vec2(ui.width, ui.height), flying, dt);

	// ---- Fades. The switch waits until the black frame with the caption has really been shown.
	if (leaving) {
		fade += dt * 3.6f;
		if (fade >= 1.0f) { fade = 1.0f; leaving = false; switching = 3; }
	} else if (switching > 0) {
		if (--switching == 0) enterScreen(nextScreen);
	} else fade = std::max(0.0f, fade - dt * 2.4f);

	// ---- Simulation
	hud.step(dt);
	const bool paused = screen == Screen::Flying && (panel != Panel::None || leaving);
	if ((screen == Screen::Title || screen == Screen::Flying) && !paused && switching == 0) {
		const float scale = slow > 0.0f ? 0.30f + 0.70f * (1.0f - smooth01(std::min(slow, 0.5f) * 2.0f)) : 1.0f;
		slow = std::max(0.0f, slow - dt);
		advance(dt * scale, controls.pilot);
		if (screen == Screen::Flying) {
			if (controls.menu.pause && mission->result == Mission::Result::Running) openPanel(Panel::Pause);
			if (controls.cycleView) {
				rig.mode = static_cast<ViewMode>((static_cast<int>(rig.mode) + 1) % 3);
				audio.play(Sfx::Move, 0.8f);
			}
			if (mission->result == Mission::Result::Won) finishSortie();
			else if (mission->result == Mission::Result::Lost) { openPanel(Panel::Failed); audio.play(Sfx::Fail, 0.8f); }
		}
	}
	fx.softFlashes = camp.softFlashes;
	rig.view.aspect = aspect;
	view = rig.view;
	light = world.env;
	if (screen == Screen::Hangar) gatherHangar(dt);
	else if (showWorld) {
		gather();
		fx.build(world, view);
	}

	drawScreen(dt);
	if (fade > 0.001f) {
		ui.globalAlpha = 1.0f;
		ui.rect(0.0f, 0.0f, ui.width, ui.height, Color(0.004f, 0.007f, 0.009f, smooth01(fade)));
		if (builds && (switching > 0 || (leaving && fade > 0.7f))) {
			const Vec2 c = ui.center();
			for (int i = 0; i < 3; ++i) ui.arc(c, 26.0f + 11.0f * static_cast<float>(i), uiTime * (2.4f - 0.6f * static_cast<float>(i)), uiTime * (2.4f - 0.6f * static_cast<float>(i)) + 3.8f - static_cast<float>(i), ivory.alpha(0.7f), 2.0f);
			ui.text(c.x, c.y + 92.0f, "Reading the wind", Font::Body, 24.0f, ivory.alpha(0.75f), Align::Center);
		}
	}
	sound();
}

// ---- Flight --------------------------------------------------------------------------------------

void Game::advance(float dt, const PilotInput& in) {
	const int n = std::max(1, std::min(6, static_cast<int>(std::ceil(dt * 60.0f - 0.05f))));
	const float h = dt / static_cast<float>(n);
	for (int i = 0; i < n && dt > 0.0f; ++i) {
		PilotInput stick = in;
		if (demo || autoFly) {
			if (autoFly && !demo) pilot.holdFire = mission && mission->flagChoice;
			stick = pilot.fly(world, h);
		}
		if (demo) world.playerImmortal = true;
		world.step(h, stick);
		if (mission) mission->update(h);
		for (size_t k = 0; k < world.events.size(); ++k) react(world.events[k]);
	}
	if (demo) {
		demoWave -= dt;
		if (demoWave <= 0.0f && world.countAlive(Team::Authority) == 0 && world.units.size() < 200) {
			demoWave = 16.0f;
			const Unit p = world.player();
			for (int i = 0; i < 4; ++i) world.spawn(i % 3 ? TypeId::S70 : TypeId::MiG29, p.pos + p.forward() * 4200.0f + Vec3(0.0f, (static_cast<float>(i) - 1.5f) * 240.0f, 150.0f), std::atan2(-p.forward().y, -p.forward().x));
		}
		if (world.units.size() >= 200) startDemo();
		rig.showreel(world, dt);
	} else if (world.player().alive) rig.follow(world, dt, controls.lookTarget ? world.kit.target : -1, controls.look);
	else rig.orbit(world.player().pos + Vec3(0.0f, 0.0f, 10.0f), 210.0f, 70.0f, dt, 0.22f);
	fx.step(dt, world, rig.view);
	if (!mission) return;

	// Radio clicks and finished objectives
	if (radio.serial() != radioSerial) { radioSerial = radio.serial(); audio.play(Sfx::RadioOn, 0.8f); }
	int done = 0;
	for (const Objective& g : mission->goals) done += g.done ? 1 : 0;
	if (done > goalsDone) audio.play(Sfx::Goal, 0.7f);
	goalsDone = done;
	goalsSeen = mission->goals.size();
	if (hud.titleTime <= 0.0f) return;
	if (controls.menu.any) hud.titleTime = std::min(hud.titleTime, 0.8f);
}

void Game::heard(Sfx s, const Vec3& at, float gain, float range, float pitch, bool late) {
	const float d = distance(at, rig.view.pos);
	if (d > range * 4.0f) return;
	const Vec3 v = rig.view.rot.unrotate(at - rig.view.pos);
	const float loud = gain / (1.0f + (d / range) * (d / range) * 2.0f);
	audio.play(s, loud, d > 5.0f ? clampf(v.y / d, -1.0f, 1.0f) * 0.8f : 0.0f, pitch, late ? std::min(d / 900.0f, 2.5f) : 0.0f);
}

void Game::react(const SimEvent& e) {
	fx.event(e, world, rig.view);
	if (demo) return; // the title flight is silent apart from the music
	const bool mine = e.b == world.playerId, meSubject = e.a == world.playerId;
	const float near01 = 1.0f - saturate(distance(e.pos, rig.view.pos) / 1100.0f);
	const float vary = 0.92f + 0.16f * latticeHash(static_cast<int>(world.time * 97.0f), e.a + 7, 3);
	switch (e.type) {
	case Ev::GunShot:
		if (!meSubject) heard(Sfx::Gun, e.pos, 0.35f, 260.0f, vary);
		break;
	case Ev::MissileShot:
		if (meSubject) {
			const Ordnance k = static_cast<Ordnance>(static_cast<int>(e.value));
			audio.play(k == Ordnance::Lance ? Sfx::Lance : (k == Ordnance::Hammer ? Sfx::Bomb : Sfx::Dart), k == Ordnance::Volley ? 0.5f : 0.75f, 0.0f, vary);
		} else heard(Sfx::Dart, e.pos, 0.5f, 400.0f, 0.8f * vary);
		break;
	case Ev::ShellShot: heard(Sfx::Shell, e.pos, 0.6f, 900.0f, vary, true); break;
	case Ev::Boom: heard(Sfx::Boom, e.pos, 1.0f, 700.0f, vary, true); rig.shake(0.35f * near01); break;
	case Ev::BigBoom: heard(Sfx::BigBoom, e.pos, 1.0f, 1300.0f, vary, true); rig.shake(0.6f * near01); break;
	case Ev::HugeBoom: heard(Sfx::HugeBoom, e.pos, 1.2f, 5000.0f, 1.0f, true); rig.shake(0.9f); break;
	case Ev::Hit:
		if (mine && !meSubject) { hud.hitTime = 0.14f; audio.play(Sfx::Hit, e.value > 20.0f ? 0.8f : 0.45f, 0.0f, vary); }
		break;
	case Ev::Kill: {
		const Unit* u = world.get(e.a);
		if (!u || u->team != Team::Authority) break;
		if (mine) {
			std::string s = u->name + boomName(*u);
			for (char& ch : s)
				if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
			hud.message(s + "   +" + std::to_string(static_cast<int>(e.value)), u->objective ? saffron : ivory);
			audio.play(Sfx::Kill, 0.65f);
		}
		if (u->type == TypeId::Ace || u->type == TypeId::LedgerCore) slow = 1.6f;
		break;
	}
	case Ev::Flare: heard(Sfx::Flare, e.pos, meSubject ? 0.9f : 0.4f, 500.0f, vary); break;
	case Ev::FlakBurst: heard(Sfx::Flak, e.pos, 0.9f, 260.0f, vary); rig.shake(0.35f * smoothstep(0.75f, 1.0f, near01)); break;
	case Ev::Splash: heard(Sfx::Splash, e.pos, e.value > 0.0f ? 0.8f : 0.2f, 300.0f, vary); break;
	case Ev::Locked: audio.play(Sfx::Locked, e.value > 0.5f ? 0.5f : 0.8f, 0.0f, e.value > 0.5f ? 1.19f : 1.0f); break;
	case Ev::Evaded: if (meSubject) { audio.play(Sfx::Evaded, 0.7f); hud.message("EVADED", teal, 1.2f); } break;
	case Ev::PlayerHurt:
		hud.hurtFrom = e.pos;
		hud.hurtTime = 1.1f;
		rig.shake(0.30f + e.value * 0.018f);
		audio.play(Sfx::Hurt, clampf(0.35f + e.value * 0.02f, 0.35f, 1.0f), 0.0f, vary);
		break;
	case Ev::PlayerDown: rig.shake(1.0f); slow = 1.2f; break;
	case Ev::Thunder: heard(Sfx::Thunder, e.pos, 0.9f, 5200.0f, vary, true); break;
	case Ev::Escaped: hud.message("ONE GOT THROUGH", vermilion); break;
	default: break;
	}
}

// ---- What to draw --------------------------------------------------------------------------------

// An aircraft and the pieces of it that move. `stick` holds pitch, roll and yaw, each -1..1.
void Game::addAircraft(const Instance& whole, const Vec3& stick, bool wheels, bool distant) {
	const ModelInfo& info = modelInfo(whole.model);
	Instance i = whole;
	if (distant) i.model = info.distant;
	instances.push_back(i);
	if (distant) return;
	uint32_t number = 0;
	for (const ModelPart& p : info.parts) {
		++number;
		if (p.drive == Drive::Gear && !wheels) continue;
		const float angle = p.drive == Drive::Propeller ? std::fmod(uiTime * p.roll, kTau) : p.pitch * stick.x + p.roll * stick.y + p.yaw * stick.z;
		i.model = p.model;
		i.pos = whole.pos + whole.rot.rotate(p.hinge);
		i.rot = whole.rot * axisAngle(p.axis, angle);
		i.key = whole.key + 15U + number;
		instances.push_back(i);
	}
}

void Game::gather() {
	instances.clear();
	const Vec3 eye = view.pos;
	const bool nose = rig.mode == ViewMode::Nose && !demo && world.hasPlayer() && world.player().alive;
	auto flame = [&](const Vec3& at, const Quat& rot, float len, float r, float glow, uint32_t key) {
		Instance f;
		f.model = ModelId::Flame;
		f.pos = at;
		f.rot = rot;
		f.scale = Vec3(len, r, r);
		f.glow = glow;
		f.key = key;
		instances.push_back(f);
	};
	for (const Unit& u : world.units) {
		if (u.gone) continue;
		const bool me = u.id == world.playerId;
		if (me && !u.alive) continue;
		const ModelId model = me ? world.spec().model : u.def().model;
		if (model == ModelId::None) continue;
		const ModelInfo& info = modelInfo(model);
		const float dist = distance(u.pos, eye);
		if (dist > info.radius * 1400.0f) continue; // smaller than a pixel
		Instance i;
		i.model = model;
		i.pos = u.pos;
		i.rot = u.rot;
		if (u.type == TypeId::Flak || u.type == TypeId::LedgerTurret) i.rot = u.rot * yawRotation(u.aimYaw);
		if (u.type == TypeId::Radar) i.rot = u.rot * yawRotation(u.spin * 0.8f);
		i.flash = u.flash * (u.def().radius > 14.0f ? 0.35f : 0.8f);
		i.glow = u.alive ? 1.0f : 0.15f;
		i.key = static_cast<uint32_t>(u.id + 1) * 32U;
		if (isAircraft(model)) {
			i.inside = me && nose;
			Vec3 stick;
			if (me) {
				const AirframeSpec& a = world.spec();
				stick = Vec3(u.pitchRate / a.pitch, world.kit.assisted ? u.rollRate / a.roll * 0.6f : u.rollRate / a.roll, u.yawRate / (world.kit.assisted ? a.pitch : a.yaw) * (world.kit.assisted ? 0.3f : 1.0f));
			} else { // the others steer by a rate of turn in world axes
				const Vec3 turn = u.rot.unrotate(u.turnVel);
				stick = Vec3(-turn.y * 1.6f, u.rollRate * 0.4f, turn.z * 1.2f);
			}
			if (!u.alive) stick = Vec3(-0.4f, 1.0f, 0.5f);
			addAircraft(i, Vec3(clampf(stick.x, -1.0f, 1.0f), clampf(stick.y, -1.0f, 1.0f), clampf(stick.z, -1.0f, 1.0f)), false, !i.inside && dist * view.fov > info.radius * 24.0f);
			if (i.inside) continue;
		} else instances.push_back(i);
		if (!u.alive || info.nozzles.empty() || dist > 3500.0f + info.radius * 20.0f) continue;
		const float flick = 0.88f + 0.24f * latticeHash(static_cast<int>(uiTime * 60.0f), u.id, 9);
		const float push = u.def().cls == UnitClass::Fighter ? saturate(u.throttle) : (u.def().cls == UnitClass::Bomber ? 0.15f : 0.0f);
		const float len = info.nozzleRadius * (4.0f + 11.0f * push) * flick;
		uint32_t part = 0;
		for (const Vec3& q : info.nozzles) flame(u.pos + u.rot.rotate(q), u.rot, len, info.nozzleRadius * (0.82f + 0.12f * push), 0.55f + 0.75f * push, i.key + std::min(++part, 31U));
	}
	for (const Missile& m : world.missiles) {
		if (distance(m.pos, eye) > 1800.0f || m.kind == Ordnance::Shell) continue;
		Instance i;
		i.model = missileModel(m);
		i.pos = m.pos;
		i.rot = lookRotation(m.dir);
		i.key = 0x80000000U | (static_cast<uint32_t>(m.id) * 2U);
		instances.push_back(i);
		if (m.kind != Ordnance::Hammer) flame(m.pos - m.dir * 1.6f, i.rot, 5.0f, 0.22f, 1.3f, i.key + 1U);
	}
}

// Every missile looks like the ones that its aircraft carries.
ModelId Game::missileModel(const Missile& m) const {
	const Unit* from = world.get(m.owner);
	const ModelId craft = m.owner == world.playerId ? world.spec().model : (from ? from->def().model : ModelId::None);
	if (m.owner == world.playerId && m.kind != Ordnance::Writ) return m.kind == Ordnance::Dart ? world.spec().shortRange : world.spec().heavy;
	switch (craft) {
	case ModelId::MiG29:
	case ModelId::Su35:
	case ModelId::Su57: return ModelId::R73;
	case ModelId::MiG31: return ModelId::R33;
	case ModelId::F16C: return ModelId::Aim9;
	default: return ModelId::MissileWrit;
	}
}

void Game::gatherHangar(float dt) {
	spin += dt * 0.32f;
	light = hangarLight();
	instances.clear();
	Instance slab;
	slab.model = ModelId::HangarFloor;
	slab.key = 1;
	instances.push_back(slab);
	const AirframeSpec& a = airframe(hangarAt);
	const ModelInfo& info = modelInfo(a.model);
	Instance craft;
	craft.model = a.model;
	craft.key = 2;
	craft.pos = Vec3(0.0f, 0.0f, -info.ground); // on its wheels
	craft.rot = yawRotation(spin);
	addAircraft(craft, Vec3(0.55f * std::sin(uiTime * 0.9f), 0.8f * std::sin(uiTime * 0.63f), 0.7f * std::sin(uiTime * 0.41f)), true, false); // the pilot tries the controls
	const float r = info.radius * 2.45f + 6.0f;
	view.pos = Vec3(-r * 0.92f, -r * 0.30f, 5.4f);
	// Aim beside the aircraft, so that it sits to the right of the text.
	view.rot = lookRotation(Vec3(0.0f, 0.0f, 2.0f) - view.pos) * yawRotation(-0.19f);
	view.fov = 0.72f;
	view.aspect = ui.width / ui.height;
	fx.verts.clear();
	fx.lights.clear();
	fx.lights.push_back({Vec3(-6.0f, -10.0f, 9.0f), hexColor(0xFFC27A), 34.0f, 1.5f});
	fx.lights.push_back({Vec3(8.0f, 11.0f, 5.0f), hexColor(0x79D5C8), 30.0f, 1.1f});
	fx.skyFlash = 0.0f;
}

// ---- Sound ---------------------------------------------------------------------------------------

void Game::sound() {
	SoundState s;
	s.music = static_cast<float>(camp.music) / 10.0f;
	s.effects = static_cast<float>(camp.effects) / 10.0f;
	const bool inFlight = screen == Screen::Flying && mission && switching == 0;
	if (inFlight) {
		const Unit& p = world.player();
		const AirframeSpec& a = world.spec();
		const bool live = p.alive && panel == Panel::None;
		if (live) {
			s.engine = 0.45f + 0.55f * saturate(p.throttle * 0.5f + 0.5f);
			s.boost = saturate(p.throttle);
			s.speed = saturate((p.speed - a.minSpeed) / (a.top - a.minSpeed));
			s.strain = saturate((p.load - 3.0f) / 5.0f);
			s.gun = world.kit.gunning;
			s.lock = world.kit.dart.progress;
			s.missile = world.kit.incoming > 0 ? clampf(1.0f - world.kit.incomingDist / 3000.0f, 0.05f, 1.0f) : 0.0f;
			s.stall = p.stalled;
			s.pullUp = world.kit.pullUp;
		}
		s.rain = world.env.rain;
		s.storm = world.env.storm;
		s.muffled = panel != Panel::None;
		s.voice = radio.speaking() && panel == Panel::None && radio.remaining() > 1.1f ? static_cast<int>(radio.line().who) : 0;
		s.track = mission->music;
		float want = 0.30f;
		for (const Unit& u : world.units)
			if (u.alive && u.team == Team::Authority && u.targetable && u.def().gunRange + u.def().missileRange > 0.0f) want += 0.11f * (1.0f - saturate(distance(u.pos, p.pos) / 6000.0f));
		if (world.kit.incoming > 0) want += 0.3f;
		if (mission->music == 3 || mission->music == 4) want += 0.25f;
		if (mission->ceiling > 0.0f) want = 0.42f + 0.5f * mission->exposure;
		tension = damp(tension, saturate(want), 0.8f, 1.0f / 60.0f);
		s.tension = tension;
	}
	audio.setState(s);
}

} // namespace sg
