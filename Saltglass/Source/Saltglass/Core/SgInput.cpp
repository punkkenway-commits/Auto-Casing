#include "SgInput.h"

namespace sg {

namespace {
float curve(float v) { // gentle around the centre, full at the edge
	const float a = std::fabs(v);
	if (a < 0.12f) return 0.0f;
	const float t = (a - 0.12f) / 0.88f;
	return signf(v) * t * (0.45f + 0.55f * t);
}
} // namespace

const char* Controls::name(HintId action, Device d) {
	const size_t k = static_cast<size_t>(d);
	switch (action) {
	case HintId::Steer: { static const char* n[] = {"MOUSE or ARROW KEYS", "LEFT STICK", "LEFT THUMB"}; return n[k]; }
	case HintId::Throttle: { static const char* n[] = {"W / S", "RT / LT", "FAST / SLOW"}; return n[k]; }
	case HintId::Target: { static const char* n[] = {"TAB", "Y", "TARGET"}; return n[k]; }
	case HintId::Dart: { static const char* n[] = {"E or RIGHT MOUSE", "B", "MISSILE"}; return n[k]; }
	case HintId::Gun: { static const char* n[] = {"SPACE or LEFT MOUSE", "A", "GUN"}; return n[k]; }
	case HintId::Special: { static const char* n[] = {"Q or MIDDLE MOUSE", "X", "SPECIAL"}; return n[k]; }
	case HintId::Flare: { static const char* n[] = {"R", "D-PAD DOWN", "FLARE"}; return n[k]; }
	case HintId::HighG: { static const char* n[] = {"W + S", "RT + LT", "FAST + SLOW"}; return n[k]; }
	case HintId::Taxi:
	case HintId::Again:
	case HintId::TakeOff: { static const char* n[] = {"HOLD W", "RT", "FAST"}; return n[k]; }
	case HintId::Turn: { static const char* n[] = {"A / D or MOUSE", "LEFT STICK", "LEFT THUMB"}; return n[k]; }
	case HintId::PullUp:
	case HintId::Land: { static const char* n[] = {"MOUSE or ARROW KEYS", "LEFT STICK", "LEFT THUMB"}; return n[k]; }
	case HintId::Wheels: { static const char* n[] = {"G", "LEFT STICK PRESS", "WAIT"}; return n[k]; }
	case HintId::Settle:
	case HintId::Brake: { static const char* n[] = {"HOLD S", "LT", "SLOW"}; return n[k]; }
	case HintId::None: break;
	}
	return "";
}

void Controls::update(const RawInput& raw, const Campaign& options, const Vec2& canvas, bool flying, float dt) {
	auto is = [&](Key k) { return raw.is(k); };
	auto hit = [&](Key k) { return raw.is(k) && !prev.is(k); };

	// Which device was used last?
	const float padMotion = std::fabs(raw.padLX) + std::fabs(raw.padLY) + std::fabs(raw.padRX) + std::fabs(raw.padRY) + raw.padLT + raw.padRT;
	bool padKey = false, deskKey = false;
	for (size_t i = 0; i < kKeyCount; ++i)
		if (raw.down[i]) (i >= static_cast<size_t>(Key::PadA) ? padKey : deskKey) = true;
	if (!raw.touches.empty()) device = Device::Touch;
	else if (padKey || padMotion > 0.5f) device = Device::Gamepad;
	else if (deskKey || std::fabs(raw.mouseDX) + std::fabs(raw.mouseDY) > 2.0f) device = Device::Keyboard;

	// ---- Menus
	menu = MenuInput();
	const bool dirs[4] = {is(Key::Up) || is(Key::W) || is(Key::PadUp) || raw.padLY > 0.6f, is(Key::Down) || is(Key::S) || is(Key::PadDown) || raw.padLY < -0.6f,
		is(Key::Left) || is(Key::A) || is(Key::PadLeft) || raw.padLX < -0.6f, is(Key::Right) || is(Key::D) || is(Key::PadRight) || raw.padLX > 0.6f};
	bool* outDirs[4] = {&menu.up, &menu.down, &menu.left, &menu.right};
	for (int i = 0; i < 4; ++i) {
		if (!dirs[i]) { repeat[i] = 0.0f; continue; }
		if (repeat[i] <= 0.0f) { *outDirs[i] = true; repeat[i] = repeat[i] < 0.0f ? 0.13f : 0.42f; }
		repeat[i] -= dt;
		if (repeat[i] <= 0.0f) repeat[i] = -1e-4f;
	}
	menu.confirm = hit(Key::Enter) || hit(Key::Space) || hit(Key::PadA);
	menu.back = hit(Key::Escape) || hit(Key::Backspace) || hit(Key::PadB);
	menu.pause = hit(Key::Escape) || hit(Key::P) || hit(Key::PadMenu);
	menu.pointer = Vec2(raw.pointer.x * canvas.x, raw.pointer.y * canvas.y);
	menu.moved = std::fabs(raw.mouseDX) + std::fabs(raw.mouseDY) > 0.5f;
	menu.click = hit(Key::MouseLeft);
	menu.held = is(Key::MouseLeft) || !raw.touches.empty();
	if (!raw.touches.empty()) {
		menu.pointer = Vec2(raw.touches[0].at.x * canvas.x, raw.touches[0].at.y * canvas.y);
		if (!touching) { menu.click = true; menu.moved = true; }
	}
	touching = !raw.touches.empty();
	menu.any = menu.confirm || menu.back || menu.click;
	for (size_t i = 0; i < kKeyCount; ++i) menu.any = menu.any || (raw.down[i] && !prev.down[i]);

	// ---- Flight
	pilot = PilotInput();
	look = Vec2(curve(raw.padRX), curve(raw.padRY));
	lookTarget = lookDown = false;
	cycleView = hit(Key::C) || hit(Key::PadView);
	swapView = hit(Key::B);
	wheels = hit(Key::G) || hit(Key::PadL3);
	skip = is(Key::Enter) || is(Key::PadRight);
	stickVisible = false;
	buttons.clear();
	if (flying) {
		float pitch = 0.0f, roll = 0.0f;
		const float inv = options.invertPitch ? -1.0f : 1.0f;
		// Arrow keys: up climbs, or dives when inverted.
		pitch += ((is(Key::Up) ? 1.0f : 0.0f) - (is(Key::Down) ? 1.0f : 0.0f)) * inv;
		roll += (is(Key::Right) ? 1.0f : 0.0f) - (is(Key::Left) ? 1.0f : 0.0f);
		pitch += curve(raw.padLY) * inv;
		roll += curve(raw.padLX);
		if (options.mouseFlight && device == Device::Keyboard) {
			stick = stick + Vec2(raw.mouseDX, raw.mouseDY) * (1.0f / 330.0f);
			const float l = length(stick);
			if (l > 1.0f) stick = stick * (1.0f / l);
			if (std::fabs(raw.mouseDX) + std::fabs(raw.mouseDY) < 0.5f) stick = stick * std::exp(-0.55f * dt); // drifts back slowly
			pitch += curve(-stick.y * 1.06f) * inv;
			roll += curve(stick.x * 1.06f);
			stickVisible = true;
		}
		pilot.yaw = (is(Key::D) || is(Key::PadRB) ? 1.0f : 0.0f) - (is(Key::A) || is(Key::PadLB) ? 1.0f : 0.0f);
		pilot.accelerate = std::max(is(Key::W) || is(Key::Shift) ? 1.0f : 0.0f, raw.padRT);
		pilot.brake = std::max(is(Key::S) ? 1.0f : 0.0f, raw.padLT);
		pilot.gun = is(Key::Space) || is(Key::MouseLeft) || is(Key::PadA);
		pilot.dart = is(Key::E) || is(Key::MouseRight) || is(Key::PadB);
		pilot.special = is(Key::Q) || is(Key::MouseMiddle) || is(Key::PadX);
		pilot.flare = is(Key::R) || is(Key::PadDown);
		pilot.nextTarget = is(Key::Tab) || is(Key::T) || is(Key::PadY);
		lookTarget = is(Key::F) || is(Key::V) || is(Key::PadUp) || is(Key::PadR3);
		lookDown = is(Key::X);
		look = Vec2(curve(raw.padRX), curve(raw.padRY));

		if (device == Device::Touch) {
			const float w = canvas.x, h = canvas.y;
			buttons = {{"GUN", {w - 130.0f, h - 130.0f}, 84.0f, false}, {"MISSILE", {w - 316.0f, h - 104.0f}, 68.0f, false}, {"SPECIAL", {w - 270.0f, h - 262.0f}, 58.0f, false},
				{onGround ? "SKIP" : "FLARE", {w - 118.0f, h - 300.0f}, 48.0f, false}, {"TARGET", {w - 462.0f, h - 92.0f}, 50.0f, false}, {"LOOK", {w - 424.0f, h - 214.0f}, 44.0f, false},
				{"FAST", {w - 78.0f, h - 424.0f}, 48.0f, false}, {"SLOW", {w - 196.0f, h - 404.0f}, 48.0f, false}, {"PAUSE", {66.0f, 236.0f}, 36.0f, false}, {"VIEW", {158.0f, 236.0f}, 36.0f, false}, {"COCKPIT", {250.0f, 236.0f}, 36.0f, false}, {"PANEL", {342.0f, 236.0f}, 36.0f, false}};
			bool steerAlive = false;
			for (const TouchPoint& t : raw.touches) {
				const Vec2 at(t.at.x * w, t.at.y * h);
				if (t.id == steerId) {
					steerAlive = true;
					Vec2 d = (at - touchOrigin) * (1.0f / 120.0f);
					if (length(d) > 1.0f) { touchOrigin = at - normalize(d) * 120.0f; d = normalize(d); }
					touchStick = d;
					continue;
				}
				bool used = false;
				for (TouchButton& b : buttons)
					if (length(at - b.at) < b.radius * 1.2f) { b.held = true; used = true; }
				if (!used && steerId < 0 && at.x < w * 0.45f) { steerId = t.id; steerAlive = true; touchOrigin = at; touchStick = Vec2(); }
			}
			if (!steerAlive) { steerId = -1; touchStick = Vec2(); }
			touchSteering = steerId >= 0;
			pitch += curve(-touchStick.y) * inv;
			roll += curve(touchStick.x);
			pilot.gun = pilot.gun || buttons[0].held;
			pilot.dart = pilot.dart || buttons[1].held;
			pilot.special = pilot.special || buttons[2].held;
			skip = skip || (onGround && buttons[3].held);
			pilot.flare = pilot.flare || buttons[3].held;
			pilot.nextTarget = pilot.nextTarget || buttons[4].held;
			lookTarget = lookTarget || buttons[5].held;
			lookDown = lookDown || buttons[11].held;
			if (buttons[6].held) pilot.accelerate = 1.0f;
			if (buttons[7].held) pilot.brake = 1.0f;
			menu.pause = menu.pause || (buttons[8].held && !pauseHeld);
			cycleView = cycleView || (buttons[9].held && !viewHeld);
			pauseHeld = buttons[8].held;
			viewHeld = buttons[9].held;
			swapView = swapView || (buttons[10].held && !swapHeld);
			swapHeld = buttons[10].held;
		}
		pilot.pitch = clampf(pitch, -1.0f, 1.0f);
		pilot.roll = clampf(roll, -1.0f, 1.0f);
	} else {
		steerId = -1;
		touchSteering = false;
	}
	prev = raw;
}

} // namespace sg
