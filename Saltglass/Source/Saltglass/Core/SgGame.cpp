#include "SgGame.h"

#include "SgNoise.h"

namespace sg {

using namespace ink;

namespace {
const char* boomName(const Unit& u) { return u.def().cls == UnitClass::Fighter || u.def().cls == UnitClass::Bomber ? " DOWN" : " DESTROYED"; }

Environment hangarLight() {
	Environment e;
	e.sunDir = normalize(Vec3(0.35f, -0.55f, 0.75f));
	e.sun = hexColor(0xFFE4C2);
	e.sunPower = 0.95f;
	e.zenith = hexColor(0x46545E);
	e.horizon = hexColor(0x27323A);
	e.fog = hexColor(0x141B20);
	e.haze = 230.0f;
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
	chartAt = std::min(camp.next, kStoryCount - 1);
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

void Game::launch(MissionId id, int frame, int stage, bool fromBase) {
	picked = id;
	screen = Screen::Flying;
	panel = Panel::None;
	leaving = false;
	switching = 0;
	fade = 0.0f;
	outdoors = true; // also when it starts from the hangar
	startMission(id, frame, stage, fromBase);
}

bool Game::canPick(MissionId id) const {
	const int i = static_cast<int>(id);
	if (i >= kStoryCount || camp.next >= kStoryCount || camp.flown(id) || i == camp.next) return true;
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
	case Screen::Chart: chartAt = std::min(camp.next, kStoryCount - 1); break;
	case Screen::Hangar:
		hangarAt = camp.frame;
		spin = 0.6f;
		inspect = 0;
		fx.reset();
		break;
	case Screen::Flying: startMission(picked, camp.frame, 0, true); break;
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
	show = Pose();
	bayHold = sideHold = 0.0f;
}

void Game::startMission(MissionId id, int frame, int stage, bool fromBase) {
	demo = false;
	camp.frame = frame;
	mission = Mission::create(id);
	mission->begin(id, world, radio, camp, frame, stage, true, fromBase);
	hop = skipHeld = 0.0f;
	outside.settle(world.env, world.scenery.terrain.tone());
	++sceneSerial;
	fx.reset();
	hud = HudState();
	hud.titleTime = 5.2f;
	rig.mode = ViewMode::Chase;
	rig.shakeOn = camp.shake;
	rig.snap(world);
	rig.swingIn(3.2f);
	// After a low start the wheels are still coming up while the camera swings round.
	show = Pose();
	if (world.player().pos.z - world.groundAt(world.player().pos) < 900.0f && stage == 0) world.kit.gear = 1.0f;
	show.gear = world.kit.gear;
	bayHold = sideHold = 0.0f;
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
	camp.complete(mission->id, result.force);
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
			if (controls.cycleView || controls.swapView) {
				static const char* names[] = {"CHASE", "WIDE", "COCKPIT", "WING", "FLY-BY", "TARGET"};
				if (controls.swapView) rig.swap();
				else rig.change(static_cast<ViewMode>((static_cast<int>(rig.mode) + 1) % static_cast<int>(ViewMode::Count)));
				hud.message(std::string("VIEW  ") + names[static_cast<size_t>(rig.mode)], ivory, 1.0f);
				audio.play(Sfx::Move, 0.8f);
			}
			ground(dt);
			if (mission->result == Mission::Result::Won) finishSortie();
			else if (mission->result == Mission::Result::Lost) { openPanel(Panel::Failed); audio.play(Sfx::Fail, 0.8f); }
		}
	}
	fx.softFlashes = camp.softFlashes;
	rig.view.aspect = aspect;
	view = rig.view;
	if (stand && standRide && world.hasPlayer()) {
		const Unit& me = world.player();
		const ModelInfo& info = modelInfo(world.spec().model);
		Vec3 tail;
		for (const Vec3& q : info.nozzles) tail = tail + Vec3(q.x, 0.0f, q.z) * (1.0f / static_cast<float>(info.nozzles.size()));
		view.pos = me.pos + me.rot.rotate(tail + standAt);
		view.rot = me.rot * standRot;
	} else if (stand) { view.pos = standAt; view.rot = standRot; }
	light = world.env;
	if (screen == Screen::Hangar) gatherHangar(dt);
	else if (showWorld) {
		gather();
		fx.build(world, view);
		if (!demo && world.hasPlayer() && world.player().alive && world.kit.gear > 0.5f && world.env.night + world.env.storm > 0.3f) { // the lamp on the nose leg
			const Unit& p = world.player();
			if (fx.lights.size() > 2) fx.lights.resize(2);
			fx.lights.push_back({p.pos + p.rot.rotate({modelInfo(world.spec().model).radius + 14.0f, 0.0f, 3.5f}), hexColor(0xFFF3DC), 48.0f, 1.6f});
		}
		if (rig.seated() && !demo && world.hasPlayer() && world.player().alive) { // daylight that the walls throw back, and the flood lamps at night
			if (fx.lights.size() > 3) fx.lights.resize(3);
			fx.lights.push_back({view.pos + world.player().rot.rotate({-0.05f, 0.0f, 0.20f}), hexColor(0xFFF0DC), 2.4f, 0.10f + 0.75f * saturate(world.env.sunPower)});
		}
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
			const bool based = !demo && mission && mission->phase != Mission::Phase::Sortie;
			stick = based ? pilot.base(world, mission->guide.point, mission->guide.speed) : pilot.fly(world, h);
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
	} else if (world.player().alive) rig.follow(world, dt, controls.lookTarget ? world.kit.target : -1, controls.look, controls.lookDown);
	else rig.orbit(world.player().pos + Vec3(0.0f, 0.0f, 10.0f), 210.0f, 70.0f, dt, 0.22f);
	moveParts(dt);
	hud.instruments = rig.atInstruments();
	hud.seated = rig.seated();
	fx.step(dt, world, stand ? view : rig.view);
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
			(static_cast<Ordnance>(static_cast<int>(e.value)) == Ordnance::Dart ? sideHold : bayHold) = 1.1f;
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
	case Ev::Touchdown:
		rig.shake(0.20f + 0.05f * e.value);
		audio.play(Sfx::Hit, 0.55f, 0.0f, 0.55f);
		break;
	default: break;
	}
}

// Between the fight and the base: the wish to skip, and the blink in which one becomes the other.
void Game::ground(float dt) {
	const bool based = mission && mission->phase != Mission::Phase::Sortie;
	controls.onGround = based;
	skipHeld = based && controls.skip && hop <= 0.0f ? skipHeld + dt : 0.0f;
	hud.skip = based ? saturate(skipHeld / 0.6f) : 0.0f;
	if (!based) return;
	if (skipHeld >= 0.6f) { mission->skip(); skipHeld = 0.0f; }
	if (!mission->arrived || mission->result != Mission::Result::Running) return;
	hop += dt * 2.8f;
	fade = std::max(fade, saturate(hop));
	if (hop < 1.0f) return;
	hop = 0.0f;
	fade = 1.0f;
	mission = mission->sortie();
	fx.reset();
	hud = HudState();
	rig.snap(world);
	controls.centre();
	goalsDone = 0;
}

// ---- What to draw --------------------------------------------------------------------------------

// An aircraft and the pieces of it that move.
void Game::addAircraft(const Instance& whole, const Pose& pose, bool distant) {
	const ModelInfo& info = modelInfo(whole.model);
	Instance i = whole;
	if (distant) i.model = info.distant;
	instances.push_back(i);
	if (distant) return;
	uint32_t number = 0;
	for (const ModelPart& p : info.parts) {
		++number;
		if (p.drive == Drive::Head && (whole.inside || inPilotSeat())) continue; // the eye is in its place
		Vec3 at;
		Quat turned;
		if (!pose.place(p, at, turned, i.scale)) continue;
		i.model = p.model;
		i.scale = i.scale * whole.scale.x;
		i.pos = whole.pos + whole.rot.rotate(at * whole.scale.x);
		i.rot = whole.rot * turned;
		i.key = whole.key + 20U + number;
		instances.push_back(i);
	}
}

// Wheels, weapon doors and exhaust of the player's aircraft.
void Game::moveParts(float dt) {
	if (!world.hasPlayer()) return;
	const Unit& p = world.player();
	if (controls.wheels && !demo) {
		if (world.kit.grounded) audio.play(Sfx::Back, 0.5f);
		else if (world.kit.gearWant < 0.5f && p.speed > world.spec().cruise * 1.02f) hud.message("TOO FAST FOR THE WHEELS", ivory, 1.4f);
		else { world.kit.gearWant = 1.0f - world.kit.gearWant; audio.play(Sfx::Move, 0.6f, 0.0f, 0.6f); }
	}
	show.gear = world.kit.gear;
	if (world.kit.bump) rig.shake((0.018f + 0.0004f * std::min(p.speed, 70.0f)) * std::min(dt * 60.0f, 2.0f));
	bayHold = std::max(0.0f, bayHold - dt);
	sideHold = std::max(0.0f, sideHold - dt);
	bool ready = false; // the doors open as soon as a heavy missile has its target
	for (const LockSlot& s : world.kit.volley) ready = ready || s.locked();
	show.bay = approach(show.bay, ready || bayHold > 0.0f ? 1.0f : 0.0f, dt * 3.6f);
	show.side = approach(show.side, world.kit.dart.locked() || sideHold > 0.0f ? 1.0f : 0.0f, dt * 5.0f);
	show.throttle = damp(show.throttle, clampf(p.throttle, -1.0f, 1.0f), 5.0f, dt);
	show.turn = uiTime;
}

void Game::burst(Ev type, const Vec3& at) {
	SimEvent e;
	e.type = type;
	e.pos = e.to = at;
	fx.event(e, world, view);
}

void Game::gather() {
	instances.clear();
	fx.jets.clear();
	if (stand && standJet) fx.jets.push_back({standAt + standRot.rotate({22.0f, -6.0f, 0.0f}), standRot.rotate({0.0f, 1.0f, 0.0f}), 0.6f, 1.0f});
	readGauges();
	const Vec3 eye = view.pos;
	const bool nose = rig.seated() && !demo && world.hasPlayer() && world.player().alive;
	auto flame = [&](const Vec3& at, const Quat& rot, float r, float glow, uint32_t key, bool rocket = false) {
		Instance f;
		f.model = ModelId::Flame;
		f.pos = at;
		f.rot = rot;
		f.scale = Vec3(kFlameRoom * r, r, r);
		f.glow = glow;
		f.flash = rocket ? 1.0f : 0.0f;
		f.key = key;
		instances.push_back(f);
		fx.jets.push_back({at, rot.forward() * -1.0f, r, saturate(0.45f * glow)});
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
		i.key = static_cast<uint32_t>(u.id + 1) * 64U;
		Quat jet = u.rot;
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
			Pose pose = me ? show : Pose();
			pose.stick = Vec3(clampf(stick.x, -1.0f, 1.0f), clampf(stick.y, -1.0f, 1.0f), clampf(stick.z, -1.0f, 1.0f));
			pose.turn = uiTime;
			pose.sweep = sweepAt(u.speed);
			if (!me) pose.gear = u.gear;
			if (!me) pose.throttle = clampf(u.throttle, -1.0f, 1.0f);
			jet = u.rot * axisAngle({0.0f, 1.0f, 0.0f}, info.vectoring * pose.stick.x);
			addAircraft(i, pose, !i.inside && dist * view.fov > info.radius * 24.0f);
			if (i.inside) continue;
		} else instances.push_back(i);
		if (!u.alive || info.nozzles.empty() || info.nozzleRadius <= 0.0f || dist > 3500.0f + info.radius * 20.0f) continue;
		const float flick = 0.96f + 0.08f * latticeHash(static_cast<int>(uiTime * 60.0f), u.id, 9);
		const float reheat = u.def().cls == UnitClass::Fighter ? saturate(me && stand && standRide ? 1.0f : u.throttle) * (info.reheat ? 1.0f : 0.08f) : (u.def().cls == UnitClass::Bomber ? 0.15f : 0.0f);
		const float idle = (me ? world.kit.grounded : u.gear > 0.5f) ? smoothstep(-0.7f, 0.1f, u.throttle) : 1.0f; // rolling, the engines hardly glow
		uint32_t part = 0;
		for (const Vec3& q : info.nozzles) flame(u.pos + u.rot.rotate(q), jet, info.nozzleRadius * (0.94f + 0.08f * reheat), (0.55f + 0.75f * reheat) * (0.2f + 0.8f * idle) * flick, i.key + std::min(++part, 19U));
	}
	for (const AirField& f : world.scenery.fields) { // aircraft parked at the base
		if (lengthSq(f.world({}) - eye) > 9.0e6f) continue;
		uint32_t number = 0;
		for (const AirField::Stand& s : f.stands) {
			const ModelInfo& info = modelInfo(s.id);
			Instance i;
			i.model = s.id;
			i.rot = yawRotation(s.yaw);
			i.pos = s.pos - Vec3(0.0f, 0.0f, info.ground);
			i.key = 0x50000000U + ++number * 64U;
			Pose pose;
			pose.gear = 1.0f;
			pose.throttle = -1.0f;
			const bool distant = distance(i.pos, eye) * view.fov > info.radius * 14.0f;
			addAircraft(i, pose, distant);
			if (!distant) continue;
			uint32_t part = 0;
			for (const ModelPart& p : info.parts) { // from afar the legs alone
				++part;
				Vec3 at;
				Quat turned;
				Instance leg = i;
				if (p.drive != Drive::Leg || !pose.place(p, at, turned, leg.scale)) continue;
				leg.model = p.model;
				leg.pos = i.pos + i.rot.rotate(at);
				leg.rot = i.rot * turned;
				leg.key = i.key + 20U + part;
				instances.push_back(leg);
			}
		}
	}
	for (const Mover& m : world.traffic.movers) { // others who leave the base
		const ModelInfo& info = modelInfo(m.model);
		const float dist = distance(m.pos, eye);
		if (m.gone || dist > info.radius * 1400.0f) continue;
		Instance i;
		i.model = m.model;
		i.pos = m.pos;
		i.rot = m.rot;
		i.key = 0x40000000U | (m.number % 4096U + 1U) * 64U;
		Pose pose;
		pose.gear = m.gear;
		pose.throttle = clampf(m.throttle, -1.0f, 1.0f);
		pose.turn = uiTime;
		pose.sweep = sweepAt(m.speed);
		pose.stick = Vec3(m.flying ? 0.1f : (m.running && m.nose > 0.01f ? 0.7f : 0.0f), clampf(m.bank * 0.3f, -1.0f, 1.0f), clampf(m.turn * 1.5f, -1.0f, 1.0f));
		addAircraft(i, pose, dist * view.fov > info.radius * 24.0f);
		if (info.nozzleRadius <= 0.0f || dist > 3500.0f + info.radius * 20.0f) continue;
		const float reheat = saturate(m.throttle) * (info.reheat ? 1.0f : 0.08f), idle = m.gear > 0.5f ? smoothstep(-0.7f, 0.1f, m.throttle) : 1.0f;
		uint32_t part = 0;
		for (const Vec3& q : info.nozzles) flame(m.pos + m.rot.rotate(q), m.rot, info.nozzleRadius * (0.94f + 0.08f * reheat), (0.55f + 0.75f * reheat) * (0.2f + 0.8f * idle), i.key + std::min(++part, 19U));
	}
	for (const Missile& m : world.missiles) {
		if (distance(m.pos, eye) > 1800.0f || m.kind == Ordnance::Shell) continue;
		Instance i;
		i.model = missileModel(m);
		i.pos = m.pos;
		i.rot = lookRotation(m.dir);
		i.key = 0x80000000U | (static_cast<uint32_t>(m.id) * 2U);
		instances.push_back(i);
		if (m.kind != Ordnance::Hammer && m.drop <= 0.0f) flame(m.pos - m.dir * 1.6f, i.rot, 0.24f, 1.3f, i.key + 1U, true);
	}
}

void Game::readGauges() {
	gauges = Gauges();
	if (!world.hasPlayer()) return;
	const Unit& p = world.player();
	const Vec3 f = p.forward(), r = p.rot.right(), up = p.rot.up();
	gauges.pitch = std::asin(clampf(f.z, -1.0f, 1.0f));
	gauges.roll = std::atan2(-r.z, up.z);
	const float yaw = std::atan2(f.y, f.x);
	gauges.heading = wrapPi(yaw + kPi * 0.5f); // north is -Y on the chart
	gauges.speed = p.speed * 3.6f;
	gauges.altitude = std::max(p.pos.z, 0.0f);
	gauges.power = saturate(p.throttle * 0.5f + 0.5f);
	gauges.gear = show.gear;
	gauges.hull = saturate(p.health());
	gauges.darts = static_cast<float>(world.kit.darts);
	gauges.reloading = world.kit.rail[0] > 0.0f && world.kit.rail[1] > 0.0f ? 1.0f : 0.0f;
	gauges.special = static_cast<float>(world.kit.special);
	gauges.flares = static_cast<float>(world.kit.flares);
	gauges.warning = world.kit.incoming > 0 ? 1.0f : 0.0f;
	gauges.doors = std::max(show.bay, show.side);
	gauges.load = p.load;
	gauges.away = distance(rig.view.pos, p.pos);
	constexpr float kRange = 6000.0f;
	const Vec2 ahead = dirFromAngle(yaw), right(-ahead.y, ahead.x);
	size_t n = 0;
	auto put = [&](const Vec3& at, const Vec3& way, float kind) {
		const Vec2 d((at.x - p.pos.x) / kRange, (at.y - p.pos.y) / kRange);
		if (n >= 8 || d.x * d.x + d.y * d.y > 1.0f) return;
		gauges.contacts[n++] = {d.x * right.x + d.y * right.y, d.x * ahead.x + d.y * ahead.y, kind, wrapPi(std::atan2(way.y, way.x) - yaw)};
	};
	if (const Unit* t = world.get(world.kit.target)) if (t->alive) put(t->pos, t->forward(), 3.0f);
	for (const Missile& m : world.missiles)
		if (m.target == world.playerId && m.team != Team::Lantern) put(m.pos, m.dir, 4.0f);
	for (const Unit& u : world.units)
		if (u.alive && !u.gone && u.id != world.playerId && u.id != world.kit.target && u.flying()) put(u.pos, u.forward(), u.team == Team::Lantern ? 2.0f : 1.0f);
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

// In the hangar the instruments run through a test.
void Game::tryGauges() {
	const float t = uiTime;
	gauges = Gauges();
	gauges.pitch = 0.16f * std::sin(t * 0.50f);
	gauges.roll = 0.55f * std::sin(t * 0.37f);
	gauges.heading = wrapPi(t * 0.12f);
	gauges.speed = 900.0f + 700.0f * std::sin(t * 0.30f);
	gauges.altitude = 3200.0f + 2600.0f * std::sin(t * 0.21f);
	gauges.power = 0.5f - 0.5f * std::cos(t * 0.35f);
	gauges.gear = 1.0f;
	gauges.hull = 1.0f;
	gauges.darts = static_cast<float>(airframe(hangarAt).darts);
	gauges.special = static_cast<float>(airframe(hangarAt).specialAmmo);
	gauges.flares = static_cast<float>(airframe(hangarAt).flares);
	gauges.load = 3.5f + 3.0f * std::sin(t * 0.44f);
	for (size_t i = 0; i < 4; ++i) {
		const float k = static_cast<float>(i), turn = t * (0.05f + 0.02f * k) + k * 1.9f, far = 0.35f + 0.14f * k;
		gauges.contacts[i] = {far * std::sin(turn), far * std::cos(turn), i == 0 ? 3.0f : (i == 3 ? 2.0f : 1.0f), turn + 1.6f};
	}
}

void Game::gatherHangar(float dt) {
	// The turntable moves by itself; dragging or the right stick turns it by hand.
	const MenuInput& in = controls.menu;
	if (in.click && in.pointer.x > ui.width * 0.42f && in.pointer.y > 150.0f && in.pointer.y < ui.height - 170.0f) dragging = true;
	if (!in.held) dragging = false;
	const float hand = dragging ? (in.pointer.x - drag.x) * 0.006f / std::max(dt, 0.004f) : controls.look.x * 1.8f;
	push = dragging || std::fabs(hand) > 0.02f ? clampf(hand, -5.0f, 5.0f) : damp(push, inspect == 0 ? 0.24f : 0.05f, 1.6f, dt);
	drag = in.pointer;
	spin += dt * push;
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
	const float fit = std::min(1.0f, 16.0f / info.radius); // a bomber fills the hall: everything about it is drawn smaller, as if the hall were larger
	craft.scale = Vec3(fit, fit, fit);
	craft.pos = Vec3(0.0f, 0.0f, -info.ground * fit); // on its wheels
	craft.rot = yawRotation(spin);
	Pose pose; // the pilot tries the controls, the ground crew the doors
	pose.stick = Vec3(0.55f * std::sin(uiTime * 0.9f), 0.8f * std::sin(uiTime * 0.63f), 0.7f * std::sin(uiTime * 0.41f));
	pose.gear = 1.0f;
	pose.throttle = 0.5f - 0.5f * std::cos(uiTime * 0.35f);
	pose.bay = smoothstep(0.25f, 0.55f, std::sin(uiTime * 0.30f));
	pose.side = smoothstep(0.25f, 0.55f, std::sin(uiTime * 0.30f - 0.7f));
	pose.sweep = smoothstep(-0.35f, 0.35f, std::sin(uiTime * 0.36f - 0.5f));
	addAircraft(craft, pose, false);
	tryGauges();
	// Six places to look from. The first stands still in the hall, the others turn with the aircraft.
	const float r = info.radius * 2.45f + 6.0f, z = -info.ground, tail = info.nozzles.empty() ? -info.radius : info.nozzles.front().x, nose = info.radius * 0.93f;
	Vec3 from(-r * 0.86f, -r * 0.42f, 4.2f), at(0.0f, 0.0f, 2.1f);
	float fov = 0.72f;
	switch (inspect) {
	case 1: from = Vec3(nose + 5.2f, 4.6f, 1.9f), at = Vec3(nose * 0.45f, 0.0f, z + 0.1f), fov = 0.66f; break;
	case 2: from = info.eye + Vec3(2.7f, 2.9f, z + 1.35f), at = info.eye + Vec3(-0.1f, 0.0f, z - 0.25f), fov = 0.60f; break;
	case kSeat: // where the pilot sits; without one, the camera in the nose
		if (a.model == ModelId::S70) from = info.eye + Vec3(1.5f, 1.3f, z + 0.35f), at = info.eye + Vec3(-0.3f, 0.0f, z), fov = 0.62f;
		else from = info.eye + Vec3(-0.05f, 0.0f, z + 0.02f), at = from + Vec3(0.78f, 0.0f, -0.40f), fov = 1.12f;
		break;
	case 4: from = Vec3(3.6f, 5.6f, 0.75f), at = Vec3(-0.6f, 0.2f, 1.35f), fov = 0.80f; break;
	case 5:
		if (info.nozzleRadius <= 0.0f && !info.nozzles.empty()) { // propellers are looked at from the front
			from = info.nozzles.front() + Vec3(16.0f, 6.0f, z + 1.5f), at = info.nozzles.front() + Vec3(5.0f, 2.5f, z + 0.3f), fov = 0.72f;
			break;
		}
		if (info.nozzles.size() == 2 && std::fabs(info.nozzles.front().y) > 3.0f && !info.reheat) { // slots on top of a wide wing are looked down at
			const Vec3 slot(info.nozzles.front().x, std::fabs(info.nozzles.front().y), info.nozzles.front().z);
			from = slot + Vec3(-6.6f, 3.4f, z + 2.9f), at = slot + Vec3(1.4f, -1.0f, z + 0.1f), fov = 0.70f;
			break;
		}
		from = Vec3(tail - 5.4f, 4.4f, z + 1.1f), at = Vec3(tail + 1.6f, 0.0f, z + 0.1f), fov = 0.66f; break;
	default: break;
	}
	from = from * fit;
	at = at * fit;
	if (inspect > 0) {
		from = craft.rot.rotate(from);
		at = craft.rot.rotate(at);
	}
	const bool cut = screenTime < 0.05f && inspect == 0;
	const float k = cut ? 1.0f : 1.0f - std::exp(-3.4f * dt);
	lens = lerp(lens, from, k);
	lensAt = lerp(lensAt, at, k);
	lensFov = lerpf(lensFov, fov, k);
	view.pos = lens + Vec3(0.05f * std::sin(uiTime * 0.31f), 0.05f * std::sin(uiTime * 0.23f), 0.04f * std::sin(uiTime * 0.41f)) * (inspect == kSeat ? 0.08f : 1.0f); // held by hand
	// Aim beside the aircraft, so that it sits to the right of the text.
	view.rot = lookRotation(lensAt - view.pos) * yawRotation(lensFov * -0.26f);
	view.fov = lensFov;
	view.aspect = ui.width / ui.height;
	fx.verts.clear();
	fx.lights.clear();
	fx.lights.push_back({Vec3(-16.0f, -11.0f, 10.5f), hexColor(0xFFE2BC), 44.0f, 1.1f});
	fx.lights.push_back({Vec3(12.0f, 11.0f, 10.5f), hexColor(0xFFE2BC), 44.0f, 1.0f});
	fx.lights.push_back({Vec3(36.0f, 0.0f, 6.0f), hexColor(0x9CC8E8), 52.0f, 1.3f});
	fx.lights.push_back({Vec3(-24.0f, 15.0f, 8.0f), hexColor(0xFFB56A), 34.0f, 0.8f});
	if (inPilotSeat()) fx.lights[3] = {craft.pos + craft.rot.rotate((info.eye + Vec3(0.02f, -0.22f, 0.10f)) * fit), hexColor(0xFFF0DC), 2.4f, 0.55f}; // a lamp by the head rest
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
