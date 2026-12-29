// The in-flight display: a brass astrolabe laid over the sky.
#pragma once

#include "SgCamera.h"
#include "SgDraw.h"
#include "SgInput.h"

namespace sg {

namespace ink {
extern const Color ivory, saffron, teal, vermilion, night, dim;
}

// Text with a soft dark edge so that it reads against any sky.
void label(DrawList& d, float x, float y, const std::string& s, Font font, float size, const Color& c, Align align = Align::Left);
// A small emblem for each voice on the radio.
void emblem(DrawList& d, const Vec2& at, float r, Speaker who, const Color& c, float now);

struct HudState {
	float time = 0.0f;
	// Short messages under the gunsight.
	std::string feed;
	Color feedColor;
	float feedTime = 0.0f;
	float hitTime = 0.0f;      // a shot of ours just landed
	Vec3 hurtFrom;             // where the last damage came from
	float hurtTime = 0.0f;
	float titleTime = 0.0f;    // mission title card
	float skip = 0.0f;         // how long the wish to skip has been held, 0..1
	bool instruments = false;  // the pilot looks down at the panel: no scales in front of it
	bool seated = false;       // the eye is in the pilot's place: the flight data stand on the glass of the head-up display
	void step(float dt);
	void message(const std::string& s, const Color& c, float seconds = 1.8f) { feed = s; feedColor = c; feedTime = seconds; }
};

void drawHud(DrawList& d, const World& w, const Mission* m, const Radio& radio, const CameraView& cam, const Controls& controls, const Campaign& options, const HudState& state);
void drawRadio(DrawList& d, const Radio& radio, float x, float y, float now);

} // namespace sg
