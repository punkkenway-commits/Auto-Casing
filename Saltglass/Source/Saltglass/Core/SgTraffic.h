// Other aircraft of the base: they leave the hangars, roll to the runway and take off, one after the other.
#pragma once

#include <vector>

#include "SgModels.h"

namespace sg {

class World;
struct AirField;

struct Mover {
	ModelId model = ModelId::None;
	uint32_t number = 0;
	std::vector<Vec3> way;    // middle line on the ground, up to the place where the take-off run begins
	std::vector<float> s;     // distance along it
	size_t at = 1;
	float done = 0.0f, hold = 0.0f; // distance rolled; place of the line before the runway
	float speed = 0.0f, gear = 1.0f, throttle = -0.5f, age = 0.0f;
	float nose = 0.0f, bank = 0.0f, yaw = 0.0f, turn = 0.0f;
	bool running = false, flying = false, gone = false;
	Vec3 pos;
	Quat rot;
};

class Traffic {
public:
	std::vector<Mover> movers;
	int departed = 0; // for tests

	void clear() { movers.clear(); departed = 0; next = 0.0f; count = 0; open = false; }
	// Work begins on a field whose aircraft take off towards `towards` (+1 or -1 along the runway).
	void begin(const World& w, float towards, bool queue);
	void step(const World& w, float dt);

private:
	bool open = false;
	float e = 1.0f, next = 0.0f;
	uint32_t count = 0;

	void add(const AirField& f, bool fromHangar);
	bool mayEnter(const World& w, const AirField& f, const Mover& m) const;
};

} // namespace sg
