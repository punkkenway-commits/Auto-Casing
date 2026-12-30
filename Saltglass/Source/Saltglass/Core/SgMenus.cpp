// Every screen outside the cockpit. Immediate mode: each function reads the input and draws.
#include "SgAircraft.h"
#include "SgGame.h"

#include <cstdio>

#include "SgNoise.h"

namespace sg {

using namespace ink;

namespace {

const Color paper = hexColor(0xE9DEC6), paperDark = hexColor(0xD6C7A6), pen = hexColor(0x1B2C34), penSoft = hexColor(0x5C6A66), red = hexColor(0xB8402A), gold = hexColor(0xB9771F), sea = hexColor(0x3E8A83);
const Vec2 kStorm(0.905f, 0.50f);

std::vector<std::string> split(const char* text) {
	std::vector<std::string> out(1);
	for (const char* p = text; *p; ++p) {
		if (*p == '\n') out.emplace_back();
		else out.back() += *p;
	}
	return out;
}
std::string clock(float seconds) {
	char b[16];
	std::snprintf(b, sizeof b, "%d:%02d", static_cast<int>(seconds) / 60, static_cast<int>(seconds) % 60);
	return b;
}

// Wind over the chart: a steady drift from the west that winds into the storm.
Vec2 windAt(const Vec2& p) {
	Vec2 v(1.0f, 0.35f * std::sin(p.x * 6.0f + p.y * 4.0f) + 0.5f * noise2(p.x * 3.5f, p.y * 3.5f, 31));
	const Vec2 d((p.x - kStorm.x) * 1.78f, p.y - kStorm.y);
	const float r = std::max(length(d), 0.02f), k = std::exp(-r * r * 9.0f) * 4.2f;
	v = v * (1.0f - 0.75f * std::exp(-r * r * 12.0f)) + Vec2(-d.y / r, d.x / r) * k - d * (k * 1.1f / r * 0.35f);
	return normalize(v);
}

void starShape(DrawList& d, const Vec2& c, const std::vector<Vec2>& rim, const Color& col) {
	for (size_t i = 0; i < rim.size(); ++i) d.tri(c, rim[i], rim[(i + 1) % rim.size()], col);
}

} // namespace

// ---- Building blocks -----------------------------------------------------------------------------

Game::Pick Game::list(const std::vector<Item>& items, float x, float y, float w, float step, float size, const Color& ink, const Color& mark) {
	Pick r;
	const MenuInput& in = controls.menu;
	const int n = static_cast<int>(items.size());
	const bool live = !busy() && panelTime > 0.0f; // not on the frame that opened the panel
	auto move = [&](int dir) {
		int at = cursor;
		for (int i = 0; i < n; ++i) {
			at = (at + dir + n) % n;
			if (items[static_cast<size_t>(at)].enabled) break;
		}
		if (at != cursor) audio.play(Sfx::Move, 0.7f);
		cursor = at;
	};
	if (live && in.up) move(-1);
	if (live && in.down) move(1);
	cursor = std::max(0, std::min(cursor, n - 1));
	if (!items[static_cast<size_t>(cursor)].enabled) move(1);
	bool clicked = false;
	for (int i = 0; i < n && live; ++i) {
		const float cy = y + step * static_cast<float>(i);
		if (!items[static_cast<size_t>(i)].enabled || in.pointer.x < x - 20.0f || in.pointer.x > x + w || std::fabs(in.pointer.y - cy) > step * 0.5f) continue;
		if (in.moved && cursor != i) { cursor = i; audio.play(Sfx::Move, 0.5f); }
		if (in.click) { cursor = i; clicked = true; }
	}
	const bool value = !items[static_cast<size_t>(cursor)].value.empty();
	if (live && value) {
		r.nudge = in.right ? 1 : (in.left ? -1 : 0);
		if (clicked) r.nudge = in.pointer.x < x + w - 150.0f && in.pointer.x > x + w - 330.0f ? -1 : 1;
		else if (in.confirm) r.nudge = 1;
		if (r.nudge) audio.play(Sfx::Pick, 0.6f);
	} else if (live && (in.confirm || clicked)) {
		r.chosen = cursor;
		audio.play(Sfx::Pick, 0.8f);
	}
	for (int i = 0; i < n; ++i) {
		const Item& it = items[static_cast<size_t>(i)];
		const float cy = y + step * static_cast<float>(i);
		const bool on = i == cursor;
		const Color c = !it.enabled ? ink.alpha(0.28f) : (on ? mark : ink.alpha(0.82f));
		if (on) {
			ui.rect(x - 22.0f, cy - size * 0.62f, 5.0f, size * 1.24f, mark);
			ui.line({x - 22.0f, cy + step * 0.5f - 1.0f}, {x + w * saturate(panelTime * 5.0f), cy + step * 0.5f - 1.0f}, mark.alpha(0.35f), 1.4f);
		}
		ui.text(x, cy, it.text, Font::DataBold, size, c);
		if (!it.value.empty()) {
			ui.text(x + w - 160.0f, cy, it.value, Font::Data, size, c, Align::Center);
			if (on) {
				const float a = x + w - 300.0f, b = x + w - 20.0f;
				ui.poly({{a, cy}, {a + 11.0f, cy - 8.0f}, {a + 11.0f, cy + 8.0f}}, mark);
				ui.poly({{b, cy}, {b - 11.0f, cy + 8.0f}, {b - 11.0f, cy - 8.0f}}, mark);
			}
		}
	}
	return r;
}

bool Game::button(const std::string& text, float x, float y, float w, float h, const Color& ink, const Color& mark, bool primary) {
	const MenuInput& in = controls.menu;
	const float slack = controls.device == Device::Touch ? 22.0f : 0.0f; // fingers are wider than arrows
	const bool over = in.pointer.x >= x - slack && in.pointer.x <= x + w + slack && in.pointer.y >= y - slack && in.pointer.y <= y + h + slack && controls.device != Device::Gamepad;
	const float pulse = primary ? 0.88f + 0.12f * std::sin(uiTime * 3.4f) : 1.0f;
	if (primary) ui.rect(x, y, w, h, mark.alpha(pulse));
	else ui.rect(x, y, w, h, ink.alpha(over ? 0.16f : 0.05f));
	ui.rectLines(x, y, w, h, primary ? mark : ink.alpha(over ? 0.9f : 0.45f), over ? 2.6f : 1.6f);
	ui.text(x + w * 0.5f, y + h * 0.5f, text, Font::DataBold, h * 0.36f, primary ? paper : ink, Align::Center);
	return over && in.click && !busy();
}

void Game::prompts(const std::string& ok, const std::string& back, const Color& c) {
	if (controls.device == Device::Touch) return;
	const bool pad = controls.device == Device::Gamepad;
	std::string s;
	if (!ok.empty()) s += std::string(pad ? "A  " : "ENTER  ") + ok;
	if (!back.empty()) s += (s.empty() ? "" : "        ") + std::string(pad ? "B  " : "ESC  ") + back;
	ui.text(ui.width - 70.0f, ui.height - 52.0f, s, Font::Data, 19.0f, c.alpha(0.65f), Align::Right);
}

void Game::parchment() {
	const float w = ui.width, h = ui.height;
	ui.rect(0.0f, 0.0f, w, h, paper);
	// Stains, a worn border and a ruled grid
	for (int i = 0; i < 9; ++i) ui.disc({latticeHash(i, 1, 71) * w, latticeHash(i, 2, 71) * h}, 120.0f + 260.0f * latticeHash(i, 3, 71), paperDark.alpha(0.10f), 40);
	for (float x = std::fmod(w * 0.5f, 90.0f); x < w; x += 90.0f) ui.line({x, 0.0f}, {x, h}, pen.alpha(0.045f), 1.0f);
	for (float y = std::fmod(h * 0.5f, 90.0f); y < h; y += 90.0f) ui.line({0.0f, y}, {w, y}, pen.alpha(0.045f), 1.0f);
	ui.rectLines(26.0f, 26.0f, w - 52.0f, h - 52.0f, pen.alpha(0.55f), 2.0f);
	ui.rectLines(34.0f, 34.0f, w - 68.0f, h - 68.0f, pen.alpha(0.25f), 1.0f);
	for (int i = 0; i < 4; ++i) {
		const Vec2 c(i % 2 ? w - 30.0f : 30.0f, i / 2 ? h - 30.0f : 30.0f);
		ui.disc(c, 9.0f, pen.alpha(0.8f), 4);
	}
}

void Game::drawScreen(float) {
	if (panel != Panel::None && panel != Panel::Main && screen != Screen::Flying && screen != Screen::Title) panel = Panel::None;
	switch (screen) {
	case Screen::Title: drawTitle(); break;
	case Screen::Prologue: drawPrologue(); break;
	case Screen::Chart: drawChart(); break;
	case Screen::Briefing: drawBriefing(); break;
	case Screen::Hangar: drawHangar(); break;
	case Screen::Flying:
		if (panel == Panel::None) drawHud(ui, world, mission.get(), radio, view, controls, camp, hud);
		break;
	case Screen::Debrief: drawDebrief(); break;
	case Screen::Ending: drawEnding(); break;
	case Screen::Credits: drawCredits(); break;
	}
	if (panel != Panel::None) drawPanel();
}

// ---- Title ---------------------------------------------------------------------------------------

void Game::drawTitle() {
	const float w = ui.width, h = ui.height, x = w * 0.075f;
	const float in = smooth01(screenTime * 0.7f - 0.2f);
	// Shade the side that carries the text.
	ui.fade(0.0f, 0.0f, w * 0.72f, h, Color(0.004f, 0.012f, 0.016f, 0.62f), FadeTo::Right);
	const float ty = panel == Panel::None ? h * 0.42f : h * 0.24f;
	const std::string name = "SALTGLASS";
	label(ui, x, ty, name, Font::Title, 148.0f, ivory.alpha(in));
	ui.line({x + 6.0f, ty + 92.0f}, {x + 6.0f + 640.0f * in, ty + 92.0f}, saffron.alpha(in), 3.0f);
	label(ui, x + 6.0f, ty + 128.0f, "The wind is not for sale.", Font::Body, 32.0f, ivory.alpha(0.9f * in));
	if (panel == Panel::None) {
		const float a = 0.45f + 0.4f * std::sin(uiTime * 2.6f);
		label(ui, x + 6.0f, h * 0.74f, controls.device == Device::Touch ? "Tap to begin" : "Press any key", Font::Data, 28.0f, saffron.alpha(a * in));
		if (controls.menu.any && screenTime > 0.6f && !busy()) { openPanel(Panel::Main); audio.play(Sfx::Pick, 0.8f); }
	}
}

// ---- Overlays ------------------------------------------------------------------------------------

void Game::drawPanel() {
	const float w = ui.width, h = ui.height, x = w * 0.075f + 26.0f;
	const bool title = screen == Screen::Title;
	const bool back = backed() && panelTime > 0.0f;
	if (!title) {
		ui.rect(0.0f, 0.0f, w, h, Color(0.004f, 0.010f, 0.014f, 0.62f * saturate(panelTime * 6.0f)));
	}
	switch (panel) {
	case Panel::Main: {
		const bool begun = camp.next > 0 || camp.flown(MissionId::CastOff);
		std::vector<Item> items = {{begun ? "CONTINUE" : "BEGIN", ""}, {"NEW VOYAGE", "", begun}, {"OPTIONS", ""}, {"CONTROLS", ""}, {"CREDITS", ""}};
		if (canQuit) items.push_back({"QUIT", ""});
		const Pick p = list(items, x, h * 0.47f, 460.0f, 66.0f, 34.0f, ivory, saffron);
		if (p.chosen == 0) { if (begun) go(Screen::Chart); else openPanel(Panel::Level); }
		if (p.chosen == 1) openPanel(Panel::Restart);
		if (p.chosen == 2) openPanel(Panel::Options);
		if (p.chosen == 3) openPanel(Panel::Keys);
		if (p.chosen == 4) go(Screen::Credits);
		if (p.chosen == 5) quitWanted = true;
		if (back) { panel = Panel::None; screenTime = 1.0f; audio.play(Sfx::Back, 0.7f); }
		break;
	}
	case Panel::Level: {
		if (panelTime < 0.02f) cursor = camp.difficulty;
		label(ui, x, h * 0.45f, "How hard does the wind blow?", Font::Body, 32.0f, ivory);
		const Pick p = list({{"BREEZE", ""}, {"GALE", ""}, {"STORM", ""}}, x, h * 0.54f, 460.0f, 66.0f, 34.0f, ivory, saffron);
		static const char* about[3] = {"For the story and the view. The aircraft pulls out of dives by itself.", "The intended journey.", "Collectors aim well, and they come in pairs."};
		label(ui, x, h * 0.54f + 230.0f, about[cursor], Font::Body, 25.0f, ivory.alpha(0.8f));
		if (p.chosen >= 0) {
			camp.difficulty = p.chosen;
			camp.newGame();
			saveWanted = true;
			go(Screen::Prologue);
		}
		if (back) { openPanel(Panel::Main); audio.play(Sfx::Back, 0.7f); }
		break;
	}
	case Panel::Restart: {
		label(ui, x, h * 0.45f, "Start the story again from Port Cinder?", Font::Body, 32.0f, ivory);
		label(ui, x, h * 0.45f + 42.0f, "Aircraft and best results are kept.", Font::Body, 25.0f, ivory.alpha(0.75f));
		const Pick p = list({{"KEEP FLYING", ""}, {"START AGAIN", ""}}, x, h * 0.58f, 460.0f, 66.0f, 34.0f, ivory, saffron);
		if (p.chosen == 0 || back) openPanel(Panel::Main);
		if (p.chosen == 1) openPanel(Panel::Level);
		break;
	}
	case Panel::Pause: {
		label(ui, x, h * 0.20f, "HOLDING", Font::Title, 84.0f, ivory);
		label(ui, x + 4.0f, h * 0.20f + 62.0f, std::string(missionInfo(mission->id).title) + ", " + missionInfo(mission->id).place, Font::Body, 28.0f, saffron);
		const Pick p = list({{"RESUME", ""}, {"LAST CHECKPOINT", ""}, {"START SORTIE AGAIN", ""}, {"OPTIONS", ""}, {"CONTROLS", ""}, {"RETURN TO CHART", ""}}, x, h * 0.38f, 520.0f, 66.0f, 32.0f, ivory, saffron);
		const bool resume = p.chosen == 0 || (panelTime > 0.0f && (controls.menu.pause || back));
		if (resume) { panel = Panel::None; controls.centre(); }
		if (p.chosen == 1 || p.chosen == 2) {
			mission = mission->retry(p.chosen == 2);
			fx.reset();
			hud = HudState();
			rig.snap(world);
			panel = Panel::None;
		}
		if (p.chosen == 3) openPanel(Panel::Options);
		if (p.chosen == 4) openPanel(Panel::Keys);
		if (p.chosen == 5) go(Screen::Chart);
		// The orders, for anyone who forgot them
		float y = h * 0.38f;
		for (const Objective& g : mission->goals) {
			label(ui, w - 90.0f, y, g.text, Font::Body, 28.0f, g.done ? teal.alpha(0.6f) : ivory, Align::Right);
			y += 44.0f;
		}
		break;
	}
	case Panel::Failed: {
		label(ui, x, h * 0.26f, "THE WIND TOOK YOU", Font::Title, 80.0f, ivory);
		label(ui, x + 4.0f, h * 0.26f + 64.0f, mission->lostReason, Font::Body, 32.0f, vermilion);
		const Pick p = list({{"TRY AGAIN", ""}, {"START SORTIE AGAIN", ""}, {"RETURN TO CHART", ""}}, x, h * 0.50f, 520.0f, 70.0f, 34.0f, ivory, saffron);
		if (p.chosen == 0 || p.chosen == 1) {
			mission = mission->retry(p.chosen == 1);
			fx.reset();
			hud = HudState();
			rig.snap(world);
			controls.centre();
			panel = Panel::None;
			slow = 0.0f;
		}
		if (p.chosen == 2) go(Screen::Chart);
		if (camp.difficulty > 0 && mission->retries >= 2) label(ui, x, h * 0.50f + 236.0f, "The wind can be made gentler in OPTIONS.", Font::Body, 24.0f, ivory.alpha(0.6f));
		break;
	}
	case Panel::Options:
		if (!title) label(ui, x, h * 0.13f, "OPTIONS", Font::Title, 64.0f, ivory);
		drawOptions(x, title ? h * 0.44f : h * 0.24f);
		if (back || controls.menu.pause) { const Panel to = panelBack; openPanel(to); audio.play(Sfx::Back, 0.7f); saveWanted = true; }
		break;
	case Panel::Keys:
		if (!title) label(ui, x, h * 0.11f, "CONTROLS", Font::Title, 64.0f, ivory);
		drawKeys(x, title ? h * 0.42f : h * 0.20f);
		if (back || controls.menu.confirm || (controls.menu.click && panelTime > 0.0f)) { const Panel to = panelBack; openPanel(to); audio.play(Sfx::Back, 0.7f); }
		break;
	case Panel::None: break;
	}
	prompts(panel == Panel::Keys ? "" : "Select", "Back", ivory);
}

void Game::drawOptions(float x, float y) {
	auto onOff = [](bool b) { return std::string(b ? "ON" : "OFF"); };
	static const char* quality[] = {"AUTOMATIC", "HIGH", "MEDIUM", "LOW"};
	const std::vector<Item> items = {
		{"WIND", difficulty(camp.difficulty).name}, {"FLIGHT", camp.assisted ? "ASSISTED" : "DIRECT"}, {"MOUSE STEERS", onOff(camp.mouseFlight)}, {"INVERT PITCH", onOff(camp.invertPitch)},
		{"CAMERA SHAKE", onOff(camp.shake)}, {"SOFT FLASHES", onOff(camp.softFlashes)}, {"MUSIC", std::to_string(camp.music)}, {"EFFECTS", std::to_string(camp.effects)},
		{"GRAPHICS", quality[camp.graphics]}, {"MOTION BLUR", onOff(camp.motionBlur)}, {"DONE", ""}};
	const float row = 50.0f;
	const Pick p = list(items, x, y, 640.0f, row, 27.0f, ivory, saffron);
	if (p.nudge) {
		auto step = [&](int& v, int hi) { v = std::max(0, std::min(v + p.nudge, hi)); };
		switch (cursor) {
		case 0: camp.difficulty = (camp.difficulty + p.nudge + 3) % 3; world.level = camp.difficulty; break;
		case 1: camp.assisted = !camp.assisted; world.kit.assisted = camp.assisted; break;
		case 2: camp.mouseFlight = !camp.mouseFlight; break;
		case 3: camp.invertPitch = !camp.invertPitch; break;
		case 4: camp.shake = !camp.shake; rig.shakeOn = camp.shake; break;
		case 5: camp.softFlashes = !camp.softFlashes; break;
		case 6: step(camp.music, 10); break;
		case 7: step(camp.effects, 10); break;
		case 8: camp.graphics = (camp.graphics + p.nudge + 4) % 4; break;
		case 9: camp.motionBlur = !camp.motionBlur; break;
		default: break;
		}
	}
	static const char* help[] = {"How dangerous the Authority is. Can be changed at any time.", "Assisted levels the wings and banks for you. Direct gives full control of roll and pitch.", "The mouse acts as a control stick. Turn it off to fly with the arrow keys.", "Pull back to climb, as in a real cockpit.",
		"Shakes the view when something hits hard.", "Dims lightning and explosions.", "", "", "Clouds, reflections and soft shadows. Automatic follows the speed of your machine.", "Streaks when the view turns fast.", ""};
	label(ui, x, y + row * static_cast<float>(items.size()) + 6.0f, help[cursor], Font::Body, 24.0f, ivory.alpha(0.75f));
	if (p.chosen == 10) { const Panel to = panelBack; openPanel(to); saveWanted = true; }
}

void Game::drawKeys(float x, float y) {
	struct Row { const char *what, *keys, *pad; };
	static const Row rows[] = {
		{"Steer", "Mouse, or arrow keys", "Left stick"}, {"Faster / slower", "W / S", "RT / LT"}, {"Hard turn", "W and S together", "RT and LT together"}, {"Rudder", "A / D", "LB / RB"},
		{"Gun", "Left mouse, or Space", "A"}, {"Missile", "Right mouse, or E", "B"}, {"Special weapon", "Middle mouse, or Q", "X"}, {"Flares", "R", "D-pad down"},
		{"Next target", "Tab", "Y"}, {"Look at target", "Hold F", "Hold D-pad up"}, {"Look around", "", "Right stick"}, {"Next view", "C", "View"}, {"Cockpit in / out", "B", ""}, {"See the instruments", "Hold X", "Right stick"}, {"Landing gear", "G", "L3"}, {"Skip taxi / landing", "Hold Enter", "Hold D-pad right"}, {"Pause", "Esc, or P", "Menu"},
	};
	const float step = screen == Screen::Title ? 34.0f : 40.0f, size = 23.0f;
	label(ui, x + 330.0f, y, "KEYBOARD AND MOUSE", Font::DataBold, 20.0f, saffron);
	label(ui, x + 740.0f, y, "GAMEPAD", Font::DataBold, 20.0f, saffron);
	float yy = y + step;
	for (const Row& r : rows) {
		label(ui, x, yy, r.what, Font::Body, size, ivory);
		label(ui, x + 330.0f, yy, r.keys, Font::Data, size - 2.0f, ivory.alpha(0.8f));
		label(ui, x + 740.0f, yy, r.pad, Font::Data, size - 2.0f, ivory.alpha(0.8f));
		yy += step;
	}
}

// ---- Story screens -------------------------------------------------------------------------------

void Game::drawPrologue() {
	const float w = ui.width, h = ui.height, x = std::max(120.0f, w * 0.5f - 640.0f);
	parchment();
	// A lantern swinging over the page
	const float sw = std::sin(uiTime * 0.9f) * 0.12f;
	const Vec2 hook(w - 300.0f, 34.0f), lampAt = hook + Vec2(std::sin(sw), std::cos(sw)) * 300.0f;
	for (int i = 0; i < 7; ++i) ui.disc(lampAt, 60.0f + 46.0f * static_cast<float>(i), hexColor(0xFFC569).alpha(0.075f), 40);
	ui.line(hook, lampAt - Vec2(0.0f, 52.0f), pen, 2.4f);
	ui.poly({lampAt + Vec2(-20.0f, -38.0f), lampAt + Vec2(20.0f, -38.0f), lampAt + Vec2(30.0f, 38.0f), lampAt + Vec2(-30.0f, 38.0f)}, hexColor(0xFFD489));
	ui.polyline({lampAt + Vec2(-20.0f, -38.0f), lampAt + Vec2(20.0f, -38.0f), lampAt + Vec2(30.0f, 38.0f), lampAt + Vec2(-30.0f, 38.0f)}, pen, 4.0f, true);
	ui.line(lampAt + Vec2(0.0f, -38.0f), lampAt + Vec2(0.0f, 38.0f), pen, 2.4f);
	ui.arc(lampAt - Vec2(0.0f, 38.0f), 16.0f, -kPi, 0.0f, pen, 4.0f);

	const int shown = typedOut ? 100000 : static_cast<int>(std::max(0.0f, screenTime - 0.5f) * 46.0f);
	int left = shown;
	float y = h * 0.17f;
	bool all = true;
	for (const std::string& para : split(prologueText())) {
		if (left > 0) y += ui.paragraph(x, y, 960.0f, para, Font::Body, 33.0f, pen, 1.42f, left) + 26.0f;
		left -= static_cast<int>(para.size());
		all = left > 0;
	}
	const bool next = button(all ? "TO THE CHART" : "SKIP", w - 390.0f, h - 150.0f, 300.0f, 62.0f, pen, red, all);
	if (next || confirmed() || backed()) {
		if (!all && !next) typedOut = true;
		else { go(Screen::Chart); audio.play(Sfx::Pick, 0.8f); }
	}
}

void Game::drawChart() {
	const float w = ui.width, h = ui.height;
	parchment();
	auto at = [&](const Vec2& p) { return Vec2(lerpf(90.0f, w - 90.0f, p.x), lerpf(110.0f, h - 190.0f, p.y)); };

	// Lands: hatched shapes with an inked edge
	struct Land { Vec2 c; float r, squash; uint32_t seed; bool flat; };
	static const Land lands[] = {{{0.02f, 0.80f}, 0.15f, 1.5f, 3, false}, {{0.30f, 0.45f}, 0.075f, 1.9f, 8, false}, {{0.50f, 0.80f}, 0.13f, 0.55f, 15, true}, {{0.47f, 0.17f}, 0.15f, 0.62f, 21, false}, {{0.62f, 0.45f}, 0.035f, 1.0f, 33, false}, {{0.66f, 0.55f}, 0.024f, 1.0f, 35, false}, {{0.595f, 0.56f}, 0.018f, 1.0f, 36, false}, {{0.77f, 0.76f}, 0.03f, 0.8f, 40, false}, {{1.02f, 0.18f}, 0.10f, 1.3f, 51, false}, {{1.02f, 0.86f}, 0.09f, 1.2f, 52, false}};
	for (const Land& l : lands) {
		std::vector<Vec2> rim;
		const Vec2 c = at(l.c);
		for (int i = 0; i < 44; ++i) {
			const Vec2 d = dirFromAngle(kTau * static_cast<float>(i) / 44.0f);
			const float r = l.r * w * (0.72f + 0.42f * noise2(d.x * 1.7f + 5.0f, d.y * 1.7f, l.seed) + 0.14f * noise2(d.x * 6.0f, d.y * 6.0f, l.seed + 1));
			rim.push_back(c + Vec2(d.x * r, d.y * r * l.squash));
		}
		starShape(ui, c, rim, l.flat ? hexColor(0xF7F1E2) : paperDark.alpha(0.75f));
		ui.polyline(rim, pen.alpha(0.55f), 2.0f, true);
		if (!l.flat)
			for (size_t i = 0; i < rim.size(); i += 2) ui.line(rim[i], lerp(rim[i], c, 0.09f), pen.alpha(0.35f), 1.4f);
	}
	// Wind
	if (windLines.empty()) {
		for (int j = 0; j < 9; ++j)
			for (int i = 0; i < 13; ++i) {
				Vec2 p((static_cast<float>(i) + latticeHash(i, j, 81)) / 13.0f, (static_cast<float>(j) + latticeHash(i, j, 82)) / 9.0f);
				std::vector<Vec2> ln;
				for (int k = 0; k < 34; ++k) {
					ln.push_back(p);
					const Vec2 v = windAt(p);
					p = p + Vec2(v.x / 1.78f, v.y) * 0.0085f;
				}
				windLines.push_back(ln);
			}
	}
	for (size_t i = 0; i < windLines.size(); ++i) {
		std::vector<Vec2> pts;
		for (const Vec2& p : windLines[i]) pts.push_back(at(p));
		ui.polyline(pts, pen.alpha(0.13f), 1.3f);
		const float run = fractf(uiTime * 0.16f + latticeHash(static_cast<int>(i), 5, 83)) * static_cast<float>(pts.size() - 6);
		const size_t k = static_cast<size_t>(run);
		ui.polyline({pts[k], pts[k + 1], pts[k + 2], pts[k + 3], pts[k + 4]}, pen.alpha(0.42f * std::sin(kPi * run / static_cast<float>(pts.size() - 6))), 2.2f);
	}
	// The storm
	const Vec2 st = at(kStorm);
	for (int arm = 0; arm < 5; ++arm) {
		std::vector<Vec2> s;
		for (int i = 0; i <= 30; ++i) {
			const float t = static_cast<float>(i) / 30.0f, a = kTau * static_cast<float>(arm) / 5.0f + t * 3.6f - uiTime * 0.12f;
			s.push_back(st + dirFromAngle(a) * (h * (0.045f + 0.20f * t)));
		}
		ui.polyline(s, pen.alpha(0.55f), 3.0f);
	}
	ui.circle(st, h * 0.045f, pen.alpha(0.7f), 3.0f);
	ui.text(st.x, st.y - h * 0.275f, "SHAMAL", Font::Title, 30.0f, pen.alpha(0.8f), Align::Center);

	// Choose a sortie
	const MenuInput& in = controls.menu;
	const Vec2 arrow(static_cast<float>(in.right) - static_cast<float>(in.left), static_cast<float>(in.down) - static_cast<float>(in.up));
	if (!busy() && length(arrow) > 0.0f) { // the closest sortie in that direction
		const Vec2 from = at(missionInfo(static_cast<MissionId>(chartAt)).chart);
		int best = -1;
		float bestScore = 1e9f;
		for (int i = 0; i < kMissionCount; ++i) {
			if (i == chartAt || !canPick(static_cast<MissionId>(i))) continue;
			const Vec2 d = at(missionInfo(static_cast<MissionId>(i)).chart) - from;
			const float along = dot(d, normalize(arrow)), off = length(d - normalize(arrow) * along);
			if (along > 20.0f && along + off * 1.8f < bestScore) { bestScore = along + off * 1.8f; best = i; }
		}
		if (best >= 0) { chartAt = best; screenTime = std::max(screenTime, 1.0f); audio.play(Sfx::Move, 0.8f); }
	}
	bool chosen = confirmed();
	static const int links[][2] = {{0, 1}, {1, 2}, {1, 3}, {2, 4}, {3, 4}, {4, 5}, {4, 6}, {5, 7}, {6, 7}, {7, 8}};
	for (const auto& l : links) {
		const Vec2 a = at(missionInfo(static_cast<MissionId>(l[0])).chart), b = at(missionInfo(static_cast<MissionId>(l[1])).chart);
		const bool been = camp.flown(static_cast<MissionId>(l[0])) && camp.flown(static_cast<MissionId>(l[1]));
		const bool open = camp.flown(static_cast<MissionId>(l[0])) && canPick(static_cast<MissionId>(l[1]));
		const Vec2 dir = normalize(b - a);
		if (been) ui.line(a + dir * 26.0f, b - dir * 26.0f, red.alpha(0.85f), 4.0f);
		else if (open) ui.dashedLine(a + dir * 26.0f, b - dir * 26.0f, red, 4.0f, 16.0f, 12.0f, -uiTime * 40.0f + 100000.0f);
		else ui.dashedLine(a + dir * 26.0f, b - dir * 26.0f, pen.alpha(0.22f), 2.0f, 5.0f, 9.0f);
	}
	for (int i = 0; i < kMissionCount; ++i) {
		const MissionId id = static_cast<MissionId>(i);
		const Vec2 p = at(missionInfo(id).chart);
		const bool job = i >= kStoryCount, can = canPick(id), on = i == chartAt, isNext = can && !camp.flown(id) && !job; // jobs are drawn as squares and never insist
		if (can && !busy() && length(in.pointer - p) < 46.0f) {
			if (in.moved && !on) { chartAt = i; audio.play(Sfx::Move, 0.6f); }
			if (in.click) { if (on) chosen = true; else { chartAt = i; audio.play(Sfx::Move, 0.8f); } }
		}
		if (!can) { ui.circle(p, 9.0f, pen.alpha(0.35f), 2.0f); continue; }
		if (job) {
			const Color c = camp.flown(id) ? pen : hexColor(0x1E7A78);
			for (const float r : {23.0f, 14.0f}) ui.poly({p + Vec2(0.0f, -r), p + Vec2(r, 0.0f), p + Vec2(0.0f, r), p + Vec2(-r, 0.0f)}, r > 20.0f ? paper : c);
			ui.polyline({p + Vec2(0.0f, -23.0f), p + Vec2(23.0f, 0.0f), p + Vec2(0.0f, 23.0f), p + Vec2(-23.0f, 0.0f)}, c, 2.6f, true);
		} else {
			ui.disc(p, 21.0f, paper, 28);
			ui.disc(p, 15.0f, isNext ? red : pen, 24);
			ui.circle(p, 21.0f, isNext ? red : pen, 2.6f);
		}
		if (isNext) ui.circle(p, 21.0f + 20.0f * fractf(uiTime * 0.7f), red.alpha(1.0f - fractf(uiTime * 0.7f)), 2.6f);
		if (on)
			for (int k = 0; k < 4; ++k) {
				const Vec2 d = dirFromAngle(kPi * 0.25f + kPi * 0.5f * static_cast<float>(k) + uiTime * 0.4f), sd(-d.y, d.x);
				ui.poly({p + d * 30.0f, p + d * 46.0f + sd * 7.0f, p + d * 46.0f - sd * 7.0f}, red);
			}
		const bool above = i == 3 || i == 1 || i == 6;
		ui.text(p.x, p.y + (above ? -48.0f : 52.0f), missionInfo(id).title, Font::DataBold, 21.0f, on ? red : pen, Align::Center, Halo::Light);
	}

	// The selected sortie, along the bottom
	const MissionId sel = static_cast<MissionId>(chartAt);
	const MissionInfo& info = missionInfo(sel);
	const float by = h - 168.0f;
	ui.rect(40.0f, by, w - 80.0f, 128.0f, pen);
	ui.text(84.0f, by + 46.0f, info.title, Font::Title, 46.0f, paper);
	ui.text(86.0f, by + 90.0f, std::string(info.place) + "   " + info.when, Font::Data, 24.0f, hexColor(0xFFC569));
	const int best = camp.best[static_cast<size_t>(chartAt)];
	const float mid = w * 0.45f;
	if (best > 0) {
		ui.text(mid, by + 42.0f, "Best: force " + std::to_string(best), Font::DataBold, 24.0f, paper);
		ui.text(mid, by + 78.0f, forceName(best), Font::Body, 24.0f, paper.alpha(0.75f));
	} else {
		ui.paragraph(mid, by + 30.0f, w * 0.27f, sel == MissionId::MirrorRoad || sel == MissionId::LowCeiling ? "The road divides here. Only one of the two can be flown." : info.reward, Font::Body, 24.0f, paper.alpha(0.85f), 1.35f);
	}
	const bool press = button("BRIEFING", w - 390.0f, by + 32.0f, 300.0f, 64.0f, paper, red, true);
	ui.text(70.0f, 78.0f, camp.next >= kStoryCount ? "WIND CHART   Every road is open" : "WIND CHART", Font::DataBold, 24.0f, pen.alpha(0.75f));
	ui.text(w - 70.0f, 78.0f, controls.device == Device::Touch ? "" : (controls.device == Device::Gamepad ? "A  Select        B  Title" : "ENTER  Select        ESC  Title"), Font::Data, 19.0f, pen.alpha(0.65f), Align::Right);
	if ((chosen || press) && canPick(sel) && !busy()) {
		if (chartAt < kStoryCount && camp.next < kStoryCount && !camp.flown(sel)) { // taking one side of the fork
			camp.next = chartAt;
			if (sel == MissionId::MirrorRoad) camp.route = Route::Glass;
			if (sel == MissionId::LowCeiling) camp.route = Route::Ribs;
		}
		picked = sel;
		go(Screen::Briefing);
		audio.play(Sfx::Pick, 0.8f);
	}
	if (backed() || (controls.device == Device::Touch && button("TITLE", w - 250.0f, 50.0f, 170.0f, 54.0f, pen, red, false))) { go(Screen::Title); audio.play(Sfx::Back, 0.7f); }
}

// Pen drawings for the briefings, 0..1 across the frame.
void Game::sketch(MissionId id, float x, float y, float w, float h) {
	auto at = [&](float u, float v) { return Vec2(x + u * w, y + v * h); };
	const Color line = pen.alpha(0.8f), faint = pen.alpha(0.3f);
	const float t = uiTime;
	auto cross = [&](float u, float v, float s = 13.0f) {
		const Vec2 p = at(u, v);
		ui.circle(p, s, red, 2.6f);
		ui.line(p - Vec2(s * 1.6f, 0.0f), p - Vec2(s * 0.5f, 0.0f), red, 2.6f);
		ui.line(p + Vec2(s * 0.5f, 0.0f), p + Vec2(s * 1.6f, 0.0f), red, 2.6f);
		ui.line(p - Vec2(0.0f, s * 1.6f), p - Vec2(0.0f, s * 0.5f), red, 2.6f);
		ui.line(p + Vec2(0.0f, s * 0.5f), p + Vec2(0.0f, s * 1.6f), red, 2.6f);
	};
	auto liner = [&](float u, float v, float s) {
		const Vec2 c = at(u, v) + Vec2(0.0f, std::sin(t * 0.8f) * 3.0f);
		std::vector<Vec2> o;
		for (int i = 0; i < 36; ++i) {
			const Vec2 d = dirFromAngle(kTau * static_cast<float>(i) / 36.0f);
			o.push_back(c + Vec2(d.x * s, d.y * s * 0.23f * (1.0f - 0.25f * d.x)));
		}
		ui.poly(o, hexColor(0xF7F1E2));
		ui.polyline(o, line, 2.6f, true);
		ui.polyline({c + Vec2(-s * 0.72f, -s * 0.12f), c + Vec2(-s * 1.02f, -s * 0.34f), c + Vec2(-s * 0.96f, -s * 0.04f)}, line, 2.4f);
		ui.polyline({c + Vec2(-s * 0.72f, s * 0.12f), c + Vec2(-s * 1.02f, s * 0.34f), c + Vec2(-s * 0.96f, s * 0.04f)}, line, 2.4f);
		ui.rectLines(c.x - s * 0.35f, c.y + s * 0.22f, s * 0.75f, s * 0.09f, line, 2.2f);
		for (int i = 0; i < 9; ++i) ui.disc({c.x - s * 0.30f + s * 0.08f * static_cast<float>(i), c.y + s * 0.265f}, 2.6f, gold, 8);
	};
	auto kite = [&](float u, float v, float s, float a, const Color& c) {
		const Vec2 p = at(u, v), f = dirFromAngle(a), r(-f.y, f.x);
		ui.poly({p + f * s, p - f * s * 0.7f + r * s * 0.8f, p - f * s * 0.35f}, c);
		ui.poly({p + f * s, p - f * s * 0.35f, p - f * s * 0.7f - r * s * 0.8f}, c.fade(0.75f));
	};
	auto tower = [&](float u, float v, float s) {
		const Vec2 b = at(u, v);
		ui.polyline({b + Vec2(-s * 0.16f, 0.0f), b + Vec2(-s * 0.05f, -s), b + Vec2(s * 0.05f, -s), b + Vec2(s * 0.16f, 0.0f)}, line, 2.4f);
		for (int i = 1; i < 5; ++i) {
			const float k = static_cast<float>(i) / 5.0f, hw = s * lerpf(0.16f, 0.05f, k);
			ui.line(b + Vec2(-hw, -s * k), b + Vec2(hw, -s * k), faint, 1.8f);
		}
	};
	auto ship = [&](float u, float v, float s) {
		const Vec2 p = at(u, v) + Vec2(0.0f, std::sin(t * 1.1f + u * 9.0f) * 2.0f);
		ui.polyline({p + Vec2(-s, -s * 0.16f), p + Vec2(s * 1.1f, -s * 0.2f), p + Vec2(s * 0.85f, s * 0.1f), p + Vec2(-s * 0.9f, s * 0.1f)}, line, 2.4f, true);
		ui.polyline({p + Vec2(-s * 0.35f, -s * 0.16f), p + Vec2(-s * 0.3f, -s * 0.45f), p + Vec2(s * 0.2f, -s * 0.45f), p + Vec2(s * 0.3f, -s * 0.18f)}, line, 2.2f);
	};
	auto waves = [&](float v) {
		for (int k = 0; k < 3; ++k) {
			std::vector<Vec2> s;
			for (int i = 0; i <= 40; ++i) s.push_back(at(static_cast<float>(i) / 40.0f, v + 0.05f * static_cast<float>(k)) + Vec2(0.0f, std::sin(static_cast<float>(i) * 0.9f + t + static_cast<float>(k)) * 3.5f));
			ui.polyline(s, sea.alpha(0.55f - 0.13f * static_cast<float>(k)), 2.0f);
		}
	};
	ui.rect(x, y, w, h, hexColor(0xF3EAD6));
	switch (id) {
	case MissionId::CastOff:
		waves(0.82f);
		liner(0.52f, 0.36f, w * 0.24f);
		for (int i = 0; i < 4; ++i) {
			const float u = 0.22f + 0.19f * static_cast<float>(i);
			tower(u, 0.80f, h * 0.26f);
			ui.line(at(u, 0.80f) - Vec2(0.0f, h * 0.26f), at(0.36f + 0.10f * static_cast<float>(i), 0.44f), faint, 2.0f);
			cross(u, 0.56f, 10.0f);
		}
		for (int i = 0; i < 5; ++i) kite(0.12f + 0.07f * static_cast<float>(i), 0.14f + 0.04f * static_cast<float>(i % 2), 11.0f, 0.3f, red);
		break;
	case MissionId::ExactChange:
		ui.polyline({at(0.0f, 0.80f), at(0.13f, 0.60f), at(0.20f, 0.66f), at(0.33f, 0.40f), at(0.46f, 0.72f), at(0.58f, 0.50f), at(0.70f, 0.70f), at(0.84f, 0.44f), at(1.0f, 0.74f)}, line, 3.0f);
		tower(0.13f, 0.60f, h * 0.16f); tower(0.33f, 0.40f, h * 0.16f); tower(0.84f, 0.44f, h * 0.16f);
		cross(0.13f, 0.44f); cross(0.33f, 0.24f); cross(0.84f, 0.28f);
		ui.polyline({at(0.57f, 0.50f), at(0.585f, 0.10f), at(0.595f, 0.10f), at(0.61f, 0.50f)}, line, 2.6f);
		for (int i = 0; i < 3; ++i) ui.arc(at(0.59f, 0.12f), 20.0f + 16.0f * static_cast<float>(i) + 8.0f * fractf(t * 0.5f), -2.6f, -0.5f, faint, 2.0f);
		liner(0.24f, 0.86f, w * 0.12f);
		break;
	case MissionId::MirrorRoad:
		ui.line(at(0.0f, 0.60f), at(1.0f, 0.60f), line, 2.4f);
		liner(0.24f, 0.30f, w * 0.17f);
		for (int i = 0; i < 6; ++i) ui.rectLines(x + w * (0.44f + 0.075f * static_cast<float>(i)), y + h * 0.545f, w * 0.066f, h * 0.05f, line, 2.2f);
		for (int i = 0; i < 2; ++i) {
			const Vec2 b = at(0.55f + 0.225f * static_cast<float>(i), 0.545f);
			ui.line(b, b + Vec2(-w * 0.07f, -h * 0.13f), line, 5.0f);
			cross(0.55f + 0.225f * static_cast<float>(i), 0.50f);
		}
		for (int i = 0; i < 7; ++i) ui.line(at(0.05f + 0.13f * static_cast<float>(i), 0.68f + 0.03f * static_cast<float>(i % 3)), at(0.13f + 0.13f * static_cast<float>(i), 0.68f + 0.03f * static_cast<float>(i % 3)), faint, 1.8f);
		for (int i = 0; i < 3; ++i) kite(0.64f + 0.1f * static_cast<float>(i), 0.20f + 0.03f * static_cast<float>(i % 2), 15.0f, kPi, red);
		break;
	case MissionId::LowCeiling: {
		std::vector<Vec2> a, b, m;
		for (int i = 0; i <= 40; ++i) {
			const float u = static_cast<float>(i) / 40.0f, v = 0.56f + 0.15f * std::sin(u * 9.0f) + 0.06f * std::sin(u * 21.0f);
			a.push_back(at(u, v - 0.09f));
			b.push_back(at(u, v + 0.09f));
			m.push_back(at(u, v));
		}
		ui.polyline(a, line, 3.0f);
		ui.polyline(b, line, 3.0f);
		ui.polyline(m, sea.alpha(0.7f), 2.4f);
		for (size_t i = 0; i < a.size(); i += 2) { ui.line(a[i], a[i] - Vec2(0.0f, 16.0f), faint, 1.6f); ui.line(b[i], b[i] + Vec2(0.0f, 16.0f), faint, 1.6f); }
		cross(0.28f, 0.66f); cross(0.55f, 0.42f); cross(0.82f, 0.72f);
		ui.dashedLine(at(0.0f, 0.20f), at(1.0f, 0.20f), red, 2.6f, 14.0f, 9.0f);
		ui.text(x + 18.0f, y + h * 0.20f - 18.0f, "RADAR CEILING  520 m", Font::DataBold, 17.0f, red);
		const float u = fractf(t * 0.06f);
		const size_t k = std::min(static_cast<size_t>(u * 40.0f), m.size() - 2);
		const Vec2 p = m[k], d = normalize(m[k + 1] - m[k]);
		kite((p.x - x) / w, (p.y - y) / h, 13.0f, std::atan2(d.y, d.x), pen);
		break;
	}
	case MissionId::CollectorNine: {
		waves(0.84f);
		liner(0.30f, 0.62f, w * 0.17f);
		std::vector<Vec2> a, b;
		for (int i = 0; i <= 34; ++i) {
			const float s = static_cast<float>(i) / 34.0f;
			a.push_back(at(0.36f + 0.5f * s, 0.32f + 0.15f * std::sin(s * 9.0f)));
			b.push_back(at(0.36f + 0.5f * s, 0.32f - 0.15f * std::sin(s * 9.0f)));
		}
		ui.polyline(a, pen.alpha(0.45f), 2.4f);
		ui.polyline(b, red.alpha(0.6f), 2.4f);
		kite(0.88f, 0.31f, 20.0f, 0.4f, pen);
		kite(0.88f, 0.34f, 20.0f, -0.4f, red);
		cross(0.88f, 0.34f, 26.0f);
		break;
	}
	case MissionId::NightAudit:
		waves(0.80f);
		for (int i = 0; i < 3; ++i) {
			const float u = 0.30f + 0.20f * static_cast<float>(i);
			ui.rectLines(x + w * (u - 0.035f), y + h * 0.26f, w * 0.07f, h * 0.52f, line, 2.6f);
			for (int k = 1; k < 8; ++k) ui.line(at(u - 0.035f, 0.26f + 0.065f * static_cast<float>(k)), at(u + 0.035f, 0.26f + 0.065f * static_cast<float>(k)), faint, 1.6f);
			cross(u, 0.40f);
		}
		for (int i = 0; i < 2; ++i) {
			const Vec2 b = at(0.12f + 0.76f * static_cast<float>(i), 0.78f);
			const float a = -1.1f - (i ? 0.9f : 0.0f) + 0.3f * std::sin(t * 0.7f + static_cast<float>(i) * 2.0f);
			ui.tri(b, b + dirFromAngle(a - 0.07f) * (h * 0.66f), b + dirFromAngle(a + 0.07f) * (h * 0.66f), gold.alpha(0.22f));
			ui.disc(b, 9.0f, gold, 14);
		}
		break;
	case MissionId::HardCurrency:
		waves(0.30f); waves(0.55f); waves(0.80f);
		ship(0.50f, 0.52f, w * 0.13f);
		ui.text(x + w * 0.50f, y + h * 0.60f, "TANKER", Font::DataBold, 17.0f, sea, Align::Center);
		ship(0.24f, 0.34f, w * 0.085f); ship(0.76f, 0.38f, w * 0.085f);
		cross(0.24f, 0.31f); cross(0.76f, 0.35f);
		for (int i = 0; i < 4; ++i) { const float u = 0.14f + 0.24f * static_cast<float>(i), v = i % 2 ? 0.80f : 0.72f; ship(u, v, w * 0.045f); cross(u, v - 0.02f, 9.0f); }
		break;
	case MissionId::Shamal: {
		for (int i = 0; i < 9; ++i) {
			std::vector<Vec2> s;
			for (int k = 0; k <= 24; ++k) { const float q = static_cast<float>(k) / 24.0f; s.push_back(at(0.80f + 0.20f * std::sin(q * 7.0f + static_cast<float>(i) * 0.5f + t * 0.3f) * 0.4f + 0.02f * static_cast<float>(i), q)); }
			ui.polyline(s, pen.alpha(0.24f), 2.2f);
		}
		liner(0.64f, 0.28f, w * 0.13f);
		const Vec2 c = at(0.30f, 0.60f);
		ui.poly({c + Vec2(-w * 0.24f, -h * 0.05f), c + Vec2(w * 0.22f, -h * 0.08f), c + Vec2(w * 0.26f, 0.0f), c + Vec2(w * 0.20f, h * 0.09f), c + Vec2(-w * 0.24f, h * 0.07f)}, pen.alpha(0.85f));
		for (int i = 0; i < 4; ++i) cross(0.10f + 0.115f * static_cast<float>(i), i % 2 ? 0.70f : 0.50f, 12.0f);
		ui.disc(c, 13.0f, red, 20);
		break;
	}
	case MissionId::TheEye: {
		const Vec2 c = at(0.5f, 0.5f);
		for (int arm = 0; arm < 9; ++arm) {
			std::vector<Vec2> s;
			for (int i = 0; i <= 20; ++i) {
				const float q = static_cast<float>(i) / 20.0f, a = kTau * static_cast<float>(arm) / 9.0f + q * 1.9f - t * 0.1f;
				s.push_back(c + Vec2(std::cos(a) * w, std::sin(a) * h) * (0.30f + 0.16f * q));
			}
			ui.polyline(s, pen.alpha(0.4f), 2.6f);
		}
		for (int i = 0; i < 4; ++i) {
			const float a = kPi * 0.25f + kPi * 0.5f * static_cast<float>(i);
			tower(0.5f + 0.19f * std::cos(a), 0.56f + 0.19f * std::sin(a), h * 0.13f);
		}
		liner(0.46f, 0.50f, w * 0.08f);
		ui.dashedLine(at(0.60f, 0.50f), at(0.98f, 0.50f), red, 3.4f, 15.0f, 10.0f, 100000.0f - t * 40.0f);
		ui.text(x + w * 0.97f, y + h * 0.45f, "THE GAP", Font::DataBold, 18.0f, red, Align::Right);
		break;
	}
	case MissionId::OldIron:
		ui.line(at(0.0f, 0.80f), at(1.0f, 0.80f), line, 2.4f);
		for (int r = 0; r < 3; ++r)
			for (int i = 0; i < 6; ++i) kite(0.12f + 0.075f * static_cast<float>(i) + 0.02f * static_cast<float>(r), 0.56f + 0.09f * static_cast<float>(r), 11.0f, -kPi * 0.5f, (r * 4 + i) % 5 == 0 ? faint : pen.alpha(0.7f));
		for (int i = 0; i < 3; ++i) { ui.rectLines(x + w * (0.68f + 0.08f * static_cast<float>(i)), y + h * 0.66f, w * 0.055f, h * 0.10f, line, 2.4f); cross(0.707f + 0.08f * static_cast<float>(i), 0.70f, 10.0f); }
		for (int i = 0; i < 3; ++i) kite(0.50f + 0.13f * static_cast<float>(i), 0.26f + 0.05f * static_cast<float>(i % 2), 17.0f, kPi, red);
		kite(0.12f, 0.30f, 20.0f, 0.0f, pen);
		break;
	case MissionId::SpeedLimit: {
		std::vector<Vec2> peaks;
		for (int i = 0; i <= 12; ++i) peaks.push_back(at(static_cast<float>(i) / 12.0f, (i % 2 ? 0.62f : 0.84f) + 0.05f * std::sin(static_cast<float>(i) * 2.3f)));
		ui.polyline(peaks, line, 2.8f);
		for (int i = 0; i < 3; ++i) {
			const float v = 0.20f + 0.11f * static_cast<float>(i), u = 1.1f - 1.2f * fractf(t * 0.22f + 0.21f * static_cast<float>(i));
			ui.line(at(std::min(u + 0.03f, 1.0f), v), at(std::min(u + 0.30f, 1.0f), v), faint, 2.4f);
			if (u > 0.02f && u < 0.98f) kite(u, v, 18.0f, kPi, red);
		}
		kite(0.16f, 0.46f, 20.0f, -0.5f, pen);
		tower(0.88f, 0.70f, h * 0.24f);
		break;
	}
	case MissionId::LastFerry:
		waves(0.60f); waves(0.82f);
		for (int i = 0; i < 3; ++i) ship(0.18f + 0.19f * static_cast<float>(i), 0.62f + 0.05f * static_cast<float>(i % 2), w * 0.062f);
		for (int i = 0; i < 2; ++i) { ship(0.82f, 0.50f + 0.26f * static_cast<float>(i), w * 0.05f); cross(0.82f, 0.48f + 0.26f * static_cast<float>(i), 11.0f); }
		ui.dashedLine(at(0.64f, 0.66f), at(0.98f, 0.66f), pen, 2.8f, 14.0f, 10.0f, 100000.0f - t * 30.0f);
		for (int i = 0; i < 3; ++i) kite(0.70f + 0.10f * static_cast<float>(i), 0.22f + 0.04f * static_cast<float>(i % 2), 16.0f, 2.8f, red);
		break;
	case MissionId::LongDike:
		ui.poly({at(0.36f, 0.78f), at(0.40f, 0.56f), at(0.43f, 0.56f), at(0.47f, 0.78f)}, pen.alpha(0.75f));
		ui.line(at(0.0f, 0.78f), at(1.0f, 0.78f), line, 2.4f);
		for (int i = 0; i < 5; ++i) { // houses behind it
			const float u = 0.05f + 0.06f * static_cast<float>(i), top = 0.66f - 0.03f * static_cast<float>(i % 2);
			ui.polyline({at(u, 0.78f), at(u, top), at(u + 0.021f, top - 0.06f), at(u + 0.042f, top), at(u + 0.042f, 0.78f)}, line, 2.2f);
		}
		for (int i = 0; i < 5; ++i) { ui.rectLines(x + w * (0.58f + 0.08f * static_cast<float>(i)), y + h * 0.72f, w * 0.05f, h * 0.055f, line, 2.4f); if (i % 2 == 0) cross(0.605f + 0.08f * static_cast<float>(i), 0.70f, 10.0f); }
		for (int i = 0; i < 12; ++i) { const float u = fractf(0.083f * static_cast<float>(i) + t * 0.05f), v = 0.10f + 0.035f * static_cast<float>((i * 5) % 7); ui.line(at(u, v), at(std::max(u - 0.012f, 0.0f), v + 0.07f), sea.alpha(0.5f), 2.0f); }
		kite(0.34f, 0.32f, 19.0f, 0.35f, pen);
		break;
	case MissionId::Count: break;
	}
	ui.rectLines(x, y, w, h, pen, 2.4f);
	ui.rectLines(x - 8.0f, y - 8.0f, w + 16.0f, h + 16.0f, pen.alpha(0.35f), 1.2f);
}

void Game::drawBriefing() {
	const MissionInfo& info = missionInfo(picked);
	const float w = ui.width, h = ui.height, x = 110.0f;
	parchment();
	const float sw = std::min(860.0f, w * 0.46f), sh = sw * 0.60f, sx = w - sw - 110.0f, col = sx - x - 80.0f;
	ui.text(x, 128.0f, info.title, Font::Title, 82.0f, pen);
	ui.text(x + 4.0f, 194.0f, std::string(info.place) + "   " + info.when, Font::Data, 28.0f, red);
	sketch(picked, sx, 100.0f, sw, sh);

	emblem(ui, {x + 38.0f, 282.0f}, 36.0f, Speaker::Almanac, teal, uiTime);
	ui.text(x + 92.0f, 272.0f, "ALMANAC", Font::DataBold, 21.0f, sea);
	ui.text(x + 92.0f, 298.0f, "Weather reader, liner Perennial", Font::Body, 20.0f, penSoft);
	const int total = static_cast<int>(std::string(info.briefing).size());
	const int shown = typedOut ? 100000 : static_cast<int>(std::max(0.0f, screenTime - 0.3f) * 60.0f);
	const float used = ui.paragraph(x, 344.0f, col, info.briefing, Font::Body, 29.0f, pen, 1.45f, shown);

	float y = std::max(100.0f + sh + 50.0f, 344.0f + used + 30.0f);
	if (h - y < 300.0f) y = h - 300.0f;
	const float gx = sx;
	ui.text(gx, y, "ORDERS", Font::DataBold, 21.0f, red);
	float gy = y + 40.0f;
	for (const std::string& g : split(info.goals)) {
		ui.circle({gx + 9.0f, gy}, 7.0f, pen, 2.2f);
		ui.text(gx + 32.0f, gy, g, Font::Body, 27.0f, pen);
		gy += 40.0f;
	}
	if (info.reward[0]) ui.text(gx, gy + 12.0f, info.reward, Font::DataBold, 22.0f, gold);
	const float ly = std::max(344.0f + used + 40.0f, h - 260.0f);
	const int sug = info.suggested;
	ui.text(x, ly, "SUGGESTED AIRCRAFT", Font::DataBold, 21.0f, red);
	ui.text(x, ly + 36.0f, std::string(airframe(sug).name) + ", " + airframe(sug).role, Font::Body, 27.0f, pen);

	const bool back = button("CHART", x, h - 136.0f, 200.0f, 62.0f, pen, red, false) || backed();
	const bool next = button("HANGAR", w - 410.0f, h - 136.0f, 300.0f, 62.0f, pen, red, true) || confirmed();
	if (back) { go(Screen::Chart); audio.play(Sfx::Back, 0.7f); }
	else if (next) {
		if (shown < total && controls.menu.confirm && !typedOut) typedOut = true;
		else {
			if (!camp.flown(picked)) camp.frame = sug;
			go(Screen::Hangar);
			audio.play(Sfx::Pick, 0.8f);
		}
	}
}

void Game::drawHangar() {
	const float w = ui.width, h = ui.height, x = 110.0f;
	const AirframeSpec& a = airframe(hangarAt);
	ui.fade(0.0f, 0.0f, w * 0.56f, h, Color(0.003f, 0.008f, 0.011f, 0.86f), FadeTo::Right);
	ui.fade(0.0f, h - 210.0f, w, 210.0f, Color(0.003f, 0.008f, 0.011f, 0.70f), FadeTo::Up);
	ui.fade(0.0f, 0.0f, w, 170.0f, Color(0.003f, 0.008f, 0.011f, 0.62f), FadeTo::Down);
	const float in = smooth01(saturate(screenTime * 3.0f)), slide = (1.0f - in) * -26.0f; // the text follows the aircraft in
	const auto rule = [&](float y, const char* title) {
		ui.line({x, y}, {x + 560.0f * in, y}, ivory.alpha(0.28f), 1.4f);
		ui.rect(x, y - 1.6f, 34.0f, 3.2f, saffron);
		label(ui, x, y + 19.0f, title, Font::DataBold, 16.0f, ivory.alpha(0.62f));
	};
	label(ui, x + 4.0f, 44.0f, "HANGAR DECK", Font::DataBold, 18.0f, saffron);
	label(ui, x + 560.0f, 44.0f, std::to_string(hangarAt + 1) + " / " + std::to_string(kAirframeCount), Font::Data, 18.0f, ivory.alpha(0.7f), Align::Right);
	label(ui, x + slide, 118.0f, a.name, Font::Title, 104.0f, ivory.alpha(in));
	label(ui, x + 4.0f + slide, 190.0f, a.role, Font::Data, 27.0f, saffron.alpha(in));
	ui.paragraph(x, 226.0f, 560.0f, a.blurb, Font::Body, 25.0f, ivory.alpha(0.88f * in), 1.40f);
	struct Bar { const char* name; int v; };
	const Bar bars[4] = {{"SPEED", a.barSpeed}, {"AGILITY", a.barAgility}, {"ARMOUR", a.barArmour}, {"STRIKE", a.barStrike}};
	float y = 432.0f;
	rule(y - 24.0f, "PERFORMANCE");
	y += 30.0f;
	for (const Bar& b : bars) {
		label(ui, x, y, b.name, Font::Data, 20.0f, ivory.alpha(0.8f));
		for (int i = 0; i < 10; ++i) {
			const float left = x + 140.0f + 37.0f * static_cast<float>(i);
			const bool on = i < b.v && saturate(screenTime * 14.0f - static_cast<float>(i)) > 0.0f;
			ui.poly({{left, y + 7.0f}, {left + 5.0f, y - 8.0f}, {left + 34.0f, y - 8.0f}, {left + 29.0f, y + 7.0f}}, on ? lerp(saffron, ivory, 0.03f * static_cast<float>(i)).alpha(0.95f) : ivory.alpha(0.12f));
		}
		label(ui, x + 560.0f, y, std::to_string(b.v), Font::DataBold, 20.0f, ivory, Align::Right);
		y += 34.0f;
	}
	y += 12.0f;
	rule(y, "ARMAMENT");
	const std::string stores[3][2] = {{std::to_string(a.darts), a.shortName}, {std::to_string(a.specialAmmo), a.heavyName}, {std::to_string(a.flares), "FLARES"}};
	for (int i = 0; i < 3; ++i) { // three cards: how many, and of what
		const float left = x + 190.0f * static_cast<float>(i), top = y + 38.0f;
		ui.rect(left, top, 180.0f, 78.0f, Color(0.02f, 0.05f, 0.06f, 0.55f));
		ui.rect(left, top, 3.0f, 78.0f, i == 1 ? teal : ivory.alpha(0.5f));
		label(ui, left + 16.0f, top + 28.0f, stores[i][0], Font::DataBold, 32.0f, i == 1 ? teal : ivory);
		label(ui, left + 16.0f, top + 60.0f, stores[i][1], Font::Data, DrawList::textWidth(stores[i][1], Font::Data, 18.0f) > 156.0f ? 14.0f : 18.0f, ivory.alpha(0.85f));
	}
	ui.paragraph(x, y + 126.0f, 560.0f, specialHint(a.special), Font::Body, 23.0f, ivory.alpha(0.8f), 1.32f);

	const AircraftFacts real = aircraftFacts(a.model);
	const auto metres = [](float v) { const int k = static_cast<int>(v * 100.0f + 0.5f); return std::to_string(k / 100) + (k % 100 < 10 ? ".0" : ".") + std::to_string(k % 100) + " m"; };
	y += 212.0f;
	rule(y, real.estimated ? "DIMENSIONS, ABOUT" : "DIMENSIONS");
	const std::string sizes[4][2] = {{"LONG", metres(real.length)}, {"SPAN", metres(real.span)}, {"HIGH", metres(real.height)}, {"TOP SPEED", std::to_string(static_cast<int>(a.top * 3.6f)) + " km/h"}};
	for (int i = 0; i < 4; ++i) {
		label(ui, x + 142.0f * static_cast<float>(i), y + 48.0f, sizes[i][1], Font::DataBold, 21.0f, ivory);
		label(ui, x + 142.0f * static_cast<float>(i), y + 72.0f, sizes[i][0], Font::Data, 14.0f, ivory.alpha(0.6f));
	}

	// Where to look from
	static const char* places[kInspections] = {"OVERVIEW", "NOSE", "COCKPIT", "PILOT SEAT", "UNDERSIDE", "ENGINES"};
	const float cw = 142.0f, vx = w - 70.0f - cw * static_cast<float>(kInspections);
	if (controls.cycleView && !busy()) { inspect = (inspect + 1) % kInspections; audio.play(Sfx::Move, 0.8f); }
	for (int i = 0; i < kInspections; ++i) {
		const float left = vx + cw * static_cast<float>(i);
		const MenuInput& m = controls.menu;
		const bool over = m.pointer.x >= left && m.pointer.x < left + cw && m.pointer.y >= 40.0f && m.pointer.y <= 90.0f && controls.device != Device::Gamepad, on = i == inspect;
		label(ui, left + cw * 0.5f, 62.0f, places[i], Font::DataBold, 17.0f, on ? saffron : ivory.alpha(over ? 1.0f : 0.7f), Align::Center);
		ui.rect(left + 6.0f, 82.0f, cw - 12.0f, on ? 3.2f : 1.4f, on ? saffron : ivory.alpha(0.3f));
		if (over && m.click && !on) { inspect = i; audio.play(Sfx::Move, 0.8f); }
	}
	if (controls.device != Device::Touch) label(ui, w - 76.0f, 112.0f, controls.device == Device::Gamepad ? "VIEW  look closer        RIGHT STICK  turn" : "C  look closer        DRAG  turn", Font::Data, 17.0f, ivory.alpha(0.6f), Align::Right);

	// Choose
	const float cy = h - 104.0f, cx = std::min(w * 0.62f, w - 700.0f); // clear of the launch button on narrow screens
	int dir = controls.menu.right ? 1 : (controls.menu.left ? -1 : 0);
	const float step = std::min(36.0f, 440.0f / static_cast<float>(kAirframeCount - 1)); // all of them fit between the two arrows
	for (int i = 0; i < kAirframeCount; ++i) {
		const Vec2 p(cx - 32.0f + (static_cast<float>(i) - 0.5f * static_cast<float>(kAirframeCount - 1)) * step, cy);
		const bool on = i == hangarAt;
		ui.disc(p, on ? step * 0.34f : step * 0.22f, on ? saffron : ivory.alpha(0.75f), 20);
		if (on) ui.circle(p, step * 0.48f, saffron, 2.2f);
		if (controls.menu.click && std::fabs(controls.menu.pointer.x - p.x) < step * 0.5f && std::fabs(controls.menu.pointer.y - p.y) < 34.0f && !on) { hangarAt = i; screenTime = 0.0f; audio.play(Sfx::Move, 0.9f); }
	}
	if (button("<", cx - 350.0f, cy - 32.0f, 64.0f, 64.0f, ivory, saffron, false)) dir = -1;
	if (button(">", cx + 222.0f, cy - 32.0f, 64.0f, 64.0f, ivory, saffron, false)) dir = 1;
	if (dir != 0 && !busy()) {
		hangarAt = (hangarAt + dir + kAirframeCount) % kAirframeCount;
		screenTime = 0.0f;
		audio.play(Sfx::Move, 0.9f);
	}
	const bool back = button("BRIEFING", x, h - 136.0f, 220.0f, 62.0f, ivory, saffron, false) || backed();
	const bool fly = button("LAUNCH", w - 370.0f, h - 136.0f, 260.0f, 62.0f, ivory, red, true) || confirmed();
	if (back) { go(Screen::Briefing); audio.play(Sfx::Back, 0.7f); }
	else if (fly && !busy()) {
		camp.frame = hangarAt;
		go(Screen::Flying);
		audio.play(Sfx::Start, 0.9f);
	}
}

void Game::drawDebrief() {
	const float w = ui.width, h = ui.height;
	const MissionInfo& info = missionInfo(picked);
	parchment();
	ui.text(110.0f, 128.0f, info.title, Font::Title, 82.0f, pen);
	ui.text(114.0f, 194.0f, "Sortie complete", Font::Body, 32.0f, red);
	// The Beaufort dial
	const Vec2 c(w * 0.68f, h * 0.60f);
	const float r = std::min(h * 0.40f, w * 0.25f), a0 = kPi * 1.06f, a1 = kPi * 1.94f;
	const float t = smooth01((screenTime - 0.6f) / 1.6f), needle = lerpf(0.0f, static_cast<float>(result.force), t) + 0.12f * std::sin(uiTime * 7.0f) * t * (1.0f - smoothstep(2.0f, 5.0f, screenTime));
	for (int i = 0; i < 12; ++i) {
		const float b0 = lerpf(a0, a1, static_cast<float>(i) / 12.0f), b1 = lerpf(a0, a1, static_cast<float>(i + 1) / 12.0f);
		const Color k = lerp(sea, red, static_cast<float>(i) / 11.0f);
		ui.band(c, r * 0.86f, r, b0 + 0.008f, b1 - 0.008f, static_cast<float>(i) < needle ? k : k.alpha(0.18f));
		const Vec2 d = dirFromAngle((b0 + b1) * 0.5f);
		ui.text(c.x + d.x * r * 1.09f, c.y + d.y * r * 1.09f, std::to_string(i + 1), Font::DataBold, 23.0f, pen.alpha(static_cast<float>(i) < needle ? 1.0f : 0.4f), Align::Center);
	}
	const Vec2 nd = dirFromAngle(lerpf(a0, a1, clampf(needle - 0.5f, 0.0f, 12.0f) / 12.0f)), ns(-nd.y, nd.x);
	ui.poly({c + nd * (r * 0.82f), c + ns * 9.0f, c - nd * 34.0f, c - ns * 9.0f}, pen);
	ui.disc(c, 17.0f, pen, 24);
	ui.disc(c, 6.0f, gold, 14);
	if (t > 0.98f) {
		ui.text(c.x, c.y + 74.0f, "FORCE " + std::to_string(result.force), Font::Title, 62.0f, pen, Align::Center);
		ui.text(c.x, c.y + 126.0f, forceName(result.force), Font::Body, 34.0f, red, Align::Center);
		if (result.force > result.best && result.best > 0) ui.text(c.x, c.y + 168.0f, "A new best", Font::DataBold, 23.0f, gold, Align::Center);
	}
	struct Row { const char* k; std::string v; };
	const Row rows[] = {{"Time", clock(result.time)}, {"Aircraft and targets", std::to_string(result.kills)}, {"Score", std::to_string(result.score)}, {"Hull left", std::to_string(static_cast<int>(result.hull * 100.0f)) + " %"}, {"Attempts", std::to_string(result.retries + 1)}};
	float y = 300.0f;
	for (size_t i = 0; i < 5; ++i) {
		const float a = saturate(screenTime * 3.0f - 0.6f * static_cast<float>(i));
		ui.text(114.0f, y, rows[i].k, Font::Body, 30.0f, pen.alpha(0.75f * a));
		ui.text(660.0f, y, rows[i].v, Font::DataBold, 32.0f, pen.alpha(a), Align::Right);
		ui.line({114.0f, y + 28.0f}, {660.0f, y + 28.0f}, pen.alpha(0.2f * a), 1.4f);
		y += 64.0f;
	}
	if (button("CONTINUE", w - 390.0f, h - 136.0f, 300.0f, 62.0f, pen, red, true) || (confirmed() && screenTime > 0.8f)) {
		if (screenTime < 2.4f) screenTime = 2.4f;
		else { go(result.ending != Ending::None ? Screen::Ending : Screen::Chart); audio.play(Sfx::Pick, 0.8f); }
	}
}

void Game::drawEnding() {
	const EndingInfo& e = endingInfo(result.ending);
	const float w = ui.width, h = ui.height, hz = h * 0.40f;
	const bool rain = result.ending != Ending::FarShore;
	// Dawn over the far shore, or rain over the salt
	for (int i = 0; i < 24; ++i) {
		const float t = static_cast<float>(i) / 23.0f;
		ui.rect(0.0f, hz * t - 1.0f, w, hz / 23.0f + 2.0f, rain ? lerp(hexColor(0x1D3440), hexColor(0x7FA39F), t) : lerp(hexColor(0x274657), hexColor(0xF0B67E), t * t));
	}
	const Vec2 sun(w * 0.70f, hz - 46.0f);
	for (int i = 0; i < 6; ++i) ui.disc(sun, 52.0f + 34.0f * static_cast<float>(i), hexColor(rain ? 0xD9E5DC : 0xFFE0A8).alpha(i == 0 ? 0.9f : 0.09f), 48);
	std::vector<Vec2> hills = {{0.0f, hz}};
	for (int i = 0; i <= 50; ++i) hills.push_back({w * static_cast<float>(i) / 50.0f, hz - 12.0f - 46.0f * std::fabs(noise2(static_cast<float>(i) * 0.16f, 1.0f, 91))});
	for (size_t i = 1; i + 1 < hills.size(); ++i) ui.poly({{hills[i].x, hz}, hills[i], hills[i + 1], {hills[i + 1].x, hz}}, hexColor(0x16262E));
	const Vec2 s(w * lerpf(0.30f, 0.44f, saturate(screenTime / 40.0f)), hz - (result.ending == Ending::OpenSky ? 34.0f : 128.0f + 5.0f * std::sin(uiTime * 0.6f)));
	std::vector<Vec2> hull;
	for (int i = 0; i < 40; ++i) { const Vec2 d = dirFromAngle(kTau * static_cast<float>(i) / 40.0f); hull.push_back(s + Vec2(d.x * 170.0f, d.y * 36.0f * (1.0f - 0.25f * d.x))); }
	ui.poly({s + Vec2(-120.0f, -14.0f), s + Vec2(-182.0f, -58.0f), s + Vec2(-164.0f, 0.0f)}, hexColor(0x0E1A20));
	ui.poly({s + Vec2(-120.0f, 14.0f), s + Vec2(-182.0f, 58.0f), s + Vec2(-164.0f, 0.0f)}, hexColor(0x0E1A20));
	ui.poly(hull, hexColor(0x0E1A20));
	for (int i = 0; i < 14; ++i) ui.disc(s + Vec2(-90.0f + 15.0f * static_cast<float>(i), 26.0f - 0.02f * static_cast<float>((i - 6) * (i - 6))), 2.8f, saffron.alpha(0.6f + 0.4f * std::sin(uiTime * 2.0f + static_cast<float>(i))), 8);
	if (rain)
		for (int i = 0; i < 120; ++i) {
			const float x = latticeHash(i, 1, 95) * w, y = fractf(latticeHash(i, 2, 95) + uiTime * (0.9f + 0.4f * latticeHash(i, 3, 95))) * hz;
			ui.line({x, y}, {x - 3.0f, std::min(y + 20.0f, hz)}, ivory.alpha(0.20f), 1.4f);
		}
	ui.rect(0.0f, hz, w, h - hz, night);
	ui.line({0.0f, hz}, {w, hz}, saffron.alpha(0.6f), 2.0f);

	const float x = std::max(120.0f, w * 0.5f - 620.0f), tw = std::min(1240.0f, w - 240.0f);
	ui.text(x, hz + 82.0f, e.title, Font::Title, 74.0f, ivory);
	int left = typedOut ? 100000 : static_cast<int>(std::max(0.0f, screenTime - 1.0f) * 38.0f);
	bool all = true;
	float y = hz + 146.0f;
	for (const std::string& para : split(e.text)) {
		if (left > 0) y += ui.paragraph(x, y, tw, para, Font::Body, 28.0f, ivory.alpha(0.92f), 1.4f, left) + 14.0f;
		left -= static_cast<int>(para.size());
		all = left > 0;
	}
	if ((confirmed() || controls.menu.click) && screenTime > 1.0f && !busy()) {
		if (!all) typedOut = true;
		else { go(Screen::Credits); audio.play(Sfx::Pick, 0.8f); }
	}
	if (all) ui.text(w - 70.0f, h - 52.0f, controls.device == Device::Touch ? "Tap to continue" : (controls.device == Device::Gamepad ? "A  Continue" : "ENTER  Continue"), Font::Data, 20.0f, ivory.alpha(0.65f), Align::Right);
}

void Game::drawCredits() {
	const float w = ui.width, h = ui.height;
	parchment();
	struct Line { const char* a; const char* b; };
	static const Line lines[] = {{"SALTGLASS", ""}, {"", "An original flight game"}, {"", ""}, {"STORY AND WORLD", "The Perennial, Lantern Flight and the Corridor Authority were invented for this game."},
		{"", ""}, {"AIRCRAFT, SHIPS AND LANDSCAPES", "Built from code when the game starts. None of them depicts a real aircraft."}, {"", ""}, {"MUSIC AND SOUND", "Written for this game and synthesised while you play."}, {"", ""},
		{"TYPE", "B612, Alegreya Sans and Marcellus, under the SIL Open Font License"}, {"", ""}, {"THANK YOU FOR FLYING", ""}};
	float y = h * 0.92f - screenTime * 46.0f;
	const float stop = h * 0.13f;
	const float shift = std::max(0.0f, stop - y);
	y += shift;
	for (const Line& l : lines) {
		const bool big = &l == &lines[0];
		if (l.a[0]) { ui.text(w * 0.5f, y, l.a, big ? Font::Title : Font::DataBold, big ? 100.0f : 24.0f, big ? pen : red, Align::Center); y += big ? 84.0f : 40.0f; }
		if (l.b[0]) { ui.text(w * 0.5f, y, l.b, Font::Body, 29.0f, pen, Align::Center); y += 40.0f; }
		if (!l.a[0] && !l.b[0]) y += 34.0f;
	}
	int seen = 0;
	for (uint32_t e = camp.endings; e; e >>= 1) seen += static_cast<int>(e & 1U);
	if (seen > 0) ui.text(w * 0.5f, h - 104.0f, "Endings found: " + std::to_string(seen) + " of 3", Font::DataBold, 24.0f, gold, Align::Center);
	prompts("Title", "", pen);
	if ((confirmed() || backed() || controls.menu.click) && screenTime > 0.6f && !busy()) { go(Screen::Title); audio.play(Sfx::Back, 0.7f); }
}

} // namespace sg
