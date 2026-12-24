// A simple computer pilot. It flies the title-screen demo and plays every mission in the tests.
#pragma once

#include "SgWorld.h"

namespace sg {

class Autopilot {
public:
	bool holdFire = false;     // fly, but never shoot
	bool hasGoal = false;      // fly to `goal` instead of fighting
	bool lowLevel = false;     // creep along a valley: slow, and only look a short way ahead
	Vec3 goal;
	float maxAltitude = 9000.0f;

	PilotInput fly(const World& w, float dt);

private:
	float breakTime = 0.0f, dartWait = 0.0f, specialWait = 0.0f, stuckTime = 0.0f;
	Vec3 breakDir;
	int lastTarget = -1;
	bool flip = false;
};

} // namespace sg
