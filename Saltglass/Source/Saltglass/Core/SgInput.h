// Turns raw keys, sticks, mouse and touches into flight and menu commands. Unreal and the browser only
// report what is pressed; the bindings live here so that both behave the same.
#pragma once

#include <string>
#include <vector>

#include "SgMission.h"

namespace sg {

enum class Key : uint8_t {
	Up = 0, Down, Left, Right, W, A, S, D, Q, E, R, F, C, V, X, Z, T, P, G, B, Space, Shift, Tab, Enter, Escape, Backspace,
	MouseLeft, MouseRight, MouseMiddle,
	PadA, PadB, PadX, PadY, PadLB, PadRB, PadMenu, PadView, PadL3, PadR3, PadUp, PadDown, PadLeft, PadRight,
	Count
};
constexpr size_t kKeyCount = static_cast<size_t>(Key::Count);

enum class Device : uint8_t { Keyboard = 0, Gamepad, Touch };

struct TouchPoint {
	int id = 0;
	Vec2 at; // 0..1 across the screen, y down
};

struct RawInput {
	bool down[kKeyCount] = {};
	float padLX = 0.0f, padLY = 0.0f, padRX = 0.0f, padRY = 0.0f, padLT = 0.0f, padRT = 0.0f; // sticks: right and up positive
	float mouseDX = 0.0f, mouseDY = 0.0f; // movement since the last frame in pixels, y down
	Vec2 pointer{0.5f, 0.5f};             // 0..1 across the screen, y down
	std::vector<TouchPoint> touches;
	bool is(Key k) const { return down[static_cast<size_t>(k)]; }
};

struct MenuInput {
	bool up = false, down = false, left = false, right = false; // with auto-repeat
	bool confirm = false, back = false, pause = false, any = false;
	bool click = false, held = false, moved = false;
	Vec2 pointer;                                               // in canvas units
};

struct TouchButton {
	const char* label;
	Vec2 at;
	float radius;
	bool held;
};

class Controls {
public:
	Device device = Device::Keyboard;
	PilotInput pilot;
	MenuInput menu;
	Vec2 look;               // look around, -1..1
	bool lookTarget = false; // held
	bool lookDown = false;   // held: at the instruments, from the pilot's seat
	bool cycleView = false;  // pressed this frame
	bool swapView = false;   // pressed this frame: into the cockpit, or out of it
	bool skip = false;       // held: over the taxiing or the landing
	bool onGround = false;   // set by the game while that is offered
	bool wheels = false;     // pressed this frame: landing gear up or down
	Vec2 stick;              // mouse stick, for the HUD
	bool stickVisible = false;
	Vec2 touchOrigin, touchStick;
	bool touchSteering = false;
	std::vector<TouchButton> buttons; // on-screen buttons while touch is in use

	// canvas: size of the UI in canvas units. flying: mouse steers and touches hit the flight buttons.
	void update(const RawInput& raw, const Campaign& options, const Vec2& canvas, bool flying, float dt);
	void centre() { stick = Vec2(); }
	// Names the control for the device in use, for hints and the controls page.
	static const char* name(HintId action, Device d);

private:
	RawInput prev;
	float repeat[4] = {};
	int steerId = -1;
	bool touching = false, pauseHeld = false, viewHeld = false, swapHeld = false;
};

} // namespace sg
