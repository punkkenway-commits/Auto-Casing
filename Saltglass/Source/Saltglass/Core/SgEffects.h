// Smoke, fire, tracers, trails, lightning and weather. Everything becomes camera-facing quads in one
// buffer sorted back to front, so a renderer needs a single premultiplied-alpha draw call.
#pragma once

#include <vector>

#include "SgCamera.h"

namespace sg {

enum class Sprite : uint8_t { Puff = 0, Dot = 1, Ring = 2, Ribbon = 3, Streak = 4, Cloud = 5, Beam = 6, Heat = 7 };

// Four consecutive vertices make a quad: triangles 0-1-2 and 0-2-3.
struct FxVertex {
	Vec3 p;                 // relative to the camera position
	float u = 0.0f, v = 0.0f; // -1..1 across the sprite
	Color c;                // linear colour (may exceed 1) and coverage
	float shape = 0.0f;     // Sprite, plus a fraction used as a noise seed
	float add = 0.0f;       // 0 covers what is behind, 1 only adds light
};

struct FxLight {
	Vec3 pos;
	Color c;
	float radius = 100.0f, power = 0.0f;
};

// Hot gas leaving a nozzle.
struct FxJet {
	Vec3 pos, back;
	float radius = 0.5f, power = 0.0f;
};

class Effects {
public:
	static constexpr size_t kMaxHeat = 200;
	static constexpr size_t kMaxQuads = 7000;

	bool cloudSprites = true; // off when the renderer draws its own volumetric clouds
	bool softFlashes = false;
	float skyFlash = 0.0f;    // 0..1 lightning
	std::vector<FxVertex> verts;
	std::vector<FxLight> lights;
	// Air that bends light: quads like the others. Colour: r is how far it shifts what lies behind, in metres.
	std::vector<FxVertex> heat;
	std::vector<FxJet> jets; // filled by the game before build()

	void reset();
	void event(const SimEvent& e, const World& w, const CameraView& cam);
	void step(float dt, const World& w, const CameraView& cam);
	void build(const World& w, const CameraView& cam);

private:
	struct Particle {
		Vec3 pos, vel;
		Color c0, c1;
		float size0 = 1.0f, size1 = 1.0f, life = 1.0f, age = 0.0f, rot = 0.0f, spin = 0.0f, drag = 0.0f, fall = 0.0f, stretch = 0.0f, add = 0.0f, seed = 0.0f;
		Vec3 ray;          // half the length of a streak that does not follow its speed
		float shed = 0.0f; // size of the smoke that a burning piece leaves behind
		Sprite shape = Sprite::Puff;
	};
	struct TrailPoint { Vec3 p; float age, strength; };
	struct Trail {
		uint32_t key = 0;
		Color c;
		float life = 1.0f, w0 = 1.0f, w1 = 2.0f, add = 0.0f, gap = 10.0f;
		bool fed = false;
		std::vector<TrailPoint> pts;
	};
	struct Bolt {
		std::vector<Vec3> pts;
		float life = 0.2f, age = 0.0f, width = 1.0f;
		Color c;
	};
	struct Blaze { Vec3 pos; float size = 5.0f, life = 12.0f, age = 0.0f; }; // what goes on burning on the ground
	struct FlashLight { FxLight light; float life = 0.2f, age = 0.0f; };

	std::vector<Particle> parts;
	std::vector<Trail> trails;
	std::vector<Bolt> bolts;
	std::vector<FlashLight> flashes;
	std::vector<Blaze> blazes;
	Rng rng{77};
	float clock = 0.0f, smokeClock = 0.0f;
	Color shade; // light falling on smoke

	struct SortKey { float depth; uint32_t quad; };
	std::vector<FxVertex> raw;
	std::vector<SortKey> order;

	Particle& add(Sprite shape, const Vec3& pos, const Vec3& vel, float size0, float size1, float life, const Color& c0, const Color& c1, float additive = 0.0f);
	Trail& trail(uint32_t key, const Color& c, float life, float w0, float w1, float additive, float gap);
	void feed(Trail& t, const Vec3& p, float strength);
	void light(const Vec3& pos, const Color& c, float radius, float power, float life);
	void wreckage(const Vec3& pos, const Vec3& vel, float scale, int pieces, float speed);
	void explosion(const Vec3& pos, const Vec3& vel, float scale, float detail);
	void kindle(const SimEvent& e, const World& w, float size);
	void buildHeat(const CameraView& cam);
	void bolt(const Vec3& a, const Vec3& b, float jag, float width, float life, const Color& c, int forks);
	Color lit(const Color& c, float a) const { return {c.r * shade.r, c.g * shade.g, c.b * shade.b, a}; }

	void quad(const CameraView& cam, const Vec3& centre, const Vec3& sideU, const Vec3& sideV, const Color& c, float shape, float additive);
	void line(const CameraView& cam, const Vec3& a, const Vec3& b, float width, const Color& c, Sprite shape, float additive);
	void ribbon(const CameraView& cam, const Trail& t);
	void buildClouds(const World& w, const CameraView& cam);
	void buildWeather(const World& w, const CameraView& cam);
	void buildWind(const World& w, const CameraView& cam);
};

} // namespace sg
