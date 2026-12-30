#include "SgEffects.h"

#include "SgNoise.h"

namespace sg {

namespace {
const Vec3 kUp(0.0f, 0.0f, 1.0f);
const Color kFire(1.0f, 0.50f, 0.16f), kHot(1.0f, 0.86f, 0.62f), kFriend = hexColor(0xFFC566), kEnemy = hexColor(0xFF5A3C), kArc = hexColor(0x9FD8FF);

constexpr float kContrail = 3400.0f; // metres; the air above is cold enough

Color bright(const Color& c, float k, float a) { return {c.r * k, c.g * k, c.b * k, a}; }

Vec3 pointAlong(const std::vector<Vec3>& pts, float s, Vec3& dir) {
	for (size_t i = 0; i + 1 < pts.size(); ++i) {
		const float l = distance(pts[i], pts[i + 1]);
		if (s <= l || i + 2 == pts.size()) {
			dir = normalize(pts[i + 1] - pts[i]);
			return pts[i] + dir * std::min(s, l);
		}
		s -= l;
	}
	return pts.empty() ? Vec3() : pts.front();
}
} // namespace

void Effects::reset() {
	parts.clear();
	trails.clear();
	bolts.clear();
	flashes.clear();
	lights.clear();
	verts.clear();
	heat.clear();
	jets.clear();
	blazes.clear();
	skyFlash = 0.0f;
}

Effects::Particle& Effects::add(Sprite shape, const Vec3& pos, const Vec3& vel, float size0, float size1, float life, const Color& c0, const Color& c1, float additive) {
	if (parts.size() > 3200) parts.erase(parts.begin(), parts.begin() + 200);
	Particle p;
	p.shape = shape;
	p.pos = pos;
	p.vel = vel;
	p.size0 = size0;
	p.size1 = size1;
	p.life = life;
	p.c0 = c0;
	p.c1 = c1;
	p.add = additive;
	p.rot = rng.range(0.0f, kTau);
	p.spin = rng.range(-0.6f, 0.6f);
	p.seed = rng.unit() * 0.98f;
	parts.push_back(p);
	return parts.back();
}

Effects::Trail& Effects::trail(uint32_t key, const Color& c, float life, float w0, float w1, float additive, float gap) {
	for (Trail& t : trails)
		if (t.key == key) return t;
	Trail t;
	t.key = key;
	t.c = c;
	t.life = life;
	t.w0 = w0;
	t.w1 = w1;
	t.add = additive;
	t.gap = gap;
	trails.push_back(t);
	return trails.back();
}

void Effects::feed(Trail& t, const Vec3& p, float strength) {
	t.fed = true;
	if (t.pts.size() >= 2 && distance(t.pts[t.pts.size() - 2].p, p) < t.gap) { // slide the head until it is away enough from the last fixed point
		t.pts.back().p = p;
		t.pts.back().strength = strength;
		t.pts.back().age = 0.0f;
		return;
	}
	t.pts.push_back({p, 0.0f, strength});
	if (t.pts.size() == 1) t.pts.push_back({p, 0.0f, strength});
}

void Effects::light(const Vec3& pos, const Color& c, float radius, float power, float life) {
	FlashLight f;
	f.light = {pos, c, radius, power * (softFlashes ? 0.4f : 1.0f)};
	f.life = life;
	if (flashes.size() > 24) flashes.erase(flashes.begin());
	flashes.push_back(f);
}

void Effects::bolt(const Vec3& a, const Vec3& b, float jag, float width, float life, const Color& c, int forks) {
	Bolt bl;
	bl.life = life;
	bl.width = width;
	bl.c = c;
	const int n = 14;
	for (int i = 0; i <= n; ++i) {
		const float t = static_cast<float>(i) / static_cast<float>(n);
		bl.pts.push_back(lerp(a, b, t) + rng.inSphere() * (jag * std::sin(t * kPi)));
	}
	for (int f = 0; f < forks; ++f) {
		const size_t at = static_cast<size_t>(rng.irange(3, n - 3));
		const Vec3 from = bl.pts[at];
		const float len = distance(a, b) * rng.range(0.12f, 0.3f);
		bolt(from, from + normalize(b - a + rng.inSphere() * distance(a, b) * 0.9f) * len, jag * 0.4f, width * 0.5f, life * 0.7f, c, 0);
	}
	if (bolts.size() < 60) bolts.push_back(bl);
}

// Burning pieces fly out in arcs, each drawing a line of smoke.
void Effects::wreckage(const Vec3& pos, const Vec3& vel, float s, int pieces, float speed) {
	for (int i = 0; i < pieces; ++i) {
		Particle& p = add(Sprite::Streak, pos, vel + (rng.inSphere() + Vec3(0.0f, 0.0f, 0.25f)) * (speed * rng.range(0.5f, 1.0f)), 0.30f * s, 0.14f * s, rng.range(1.1f, 2.4f), bright(kFire, 5.0f, 1.0f), bright(hexColor(0x6B1E08), 0.8f, 0.6f), 0.6f);
		p.fall = 17.0f;
		p.drag = 0.55f;
		p.stretch = 0.020f;
		p.shed = rng.range(0.7f, 1.3f) * s;
	}
}

void Effects::explosion(const Vec3& pos, const Vec3& vel, float s, float detail) {
	const float flash = softFlashes ? 0.35f : 1.0f;
	add(Sprite::Dot, pos, vel, 16.0f * s, 26.0f * s, 0.14f, bright(kHot, 7.0f * flash, 1.0f), bright(kFire, 1.0f, 0.0f), 1.0f);
	light(pos, kFire, 260.0f * s, 3.0f, 0.5f);
	const int fire = static_cast<int>(20.0f * detail), smoke = static_cast<int>(17.0f * detail), sparks = static_cast<int>(28.0f * detail);
	add(Sprite::Heat, pos, vel * 0.4f, 9.0f * s, 42.0f * s, 1.3f, Color(0.030f, 0.0f, 0.0f, 1.0f), Color(0.0f, 0.0f, 0.0f, 0.0f));
	add(Sprite::Dot, pos, vel * 0.5f, 34.0f * s, 52.0f * s, 0.42f, bright(kFire, 0.9f * flash, 0.55f), bright(kFire, 0.2f, 0.0f), 1.0f); // the glow in the air around it
	add(Sprite::Ring, pos, vel * 0.6f, 5.0f * s, 46.0f * s, 0.26f, bright(kHot, 0.9f * flash, 0.42f), bright(kHot, 0.3f, 0.0f), 0.9f); // the shock running outwards
	wreckage(pos, vel * 0.8f, std::sqrt(s), static_cast<int>((s > 0.8f ? 7.0f : 3.0f) * detail), 62.0f * std::sqrt(s));
	for (int i = 0; i < static_cast<int>(10.0f * detail); ++i) { // what goes on burning after the flash rolls upwards
		const Vec3 d = rng.inSphere();
		Particle& p = add(Sprite::Puff, pos + d * (4.0f * s), vel * 0.4f + d * (9.0f * s) + Vec3(0.0f, 0.0f, 5.0f * s), 5.0f * s, rng.range(11.0f, 16.0f) * s, rng.range(1.0f, 2.3f), bright(kFire, rng.range(2.0f, 3.6f), 0.95f), lit(hexColor(0x2A2624), 0.0f), 0.30f);
		p.drag = 1.6f;
		p.age = -rng.range(0.05f, 0.3f);
	}
	for (int i = 0; i < smoke; ++i) {
		const Vec3 d = rng.inSphere();
		Particle& p = add(Sprite::Puff, pos + d * (3.0f * s), vel * 0.35f + d * (15.0f * s), 7.0f * s, rng.range(18.0f, 34.0f) * s, rng.range(2.8f, 6.8f), lit(hexColor(0x3B3632), 0.88f), lit(hexColor(0x8E8A84), 0.0f));
		p.drag = 1.4f;
		p.fall = -3.0f;
		p.age = -rng.range(0.05f, 0.2f); // appears behind the fire
	}
	for (int i = 0; i < fire; ++i) {
		const Vec3 d = rng.inSphere();
		Particle& p = add(Sprite::Puff, pos + d * (2.0f * s), vel * 0.5f + d * (26.0f * s), 5.0f * s, rng.range(10.0f, 17.0f) * s, rng.range(0.35f, 0.85f), bright(kFire, rng.range(2.6f, 5.0f), 0.95f), bright(hexColor(0x6B1E08), 0.7f, 0.0f), 0.55f);
		p.drag = 2.2f;
	}
	for (int i = 0; i < sparks; ++i) {
		Particle& p = add(Sprite::Streak, pos, vel * 0.7f + rng.inSphere() * (120.0f * std::sqrt(s)), 0.35f * std::sqrt(s), 0.12f, rng.range(0.4f, 1.1f), bright(kHot, 6.0f, 1.0f), bright(kFire, 2.0f, 0.0f), 1.0f);
		p.fall = 26.0f;
		p.stretch = 0.045f;
		p.drag = 0.6f;
	}
}

// Something was destroyed on the ground or on a ship: it goes on burning below a column of smoke.
void Effects::kindle(const SimEvent& e, const World& w, float size) {
	const Unit* a = w.get(e.a);
	const bool rests = a && !a->flying();
	const Terrain& land = w.scenery.terrain;
	if (!rests && (e.pos.z - w.scenery.obstacle(e.pos.x, e.pos.y) > 12.0f || (land.hasWater() && land.height(e.pos.x, e.pos.y) < land.waterLevel()))) return;
	for (const Blaze& b : blazes)
		if (distance(b.pos, e.pos) < b.size * 3.0f) return;
	if (blazes.size() >= 10) blazes.erase(blazes.begin());
	Blaze b;
	b.pos = e.pos;
	b.size = size;
	b.life = rng.range(14.0f, 22.0f);
	blazes.push_back(b);
	for (int i = 0; i < 14; ++i) { // dust driven outwards along the ground
		const Vec2 out = dirFromAngle(kTau * static_cast<float>(i) / 14.0f);
		add(Sprite::Puff, e.pos + Vec3(out.x, out.y, 0.1f) * size, Vec3(out.x, out.y, 0.08f) * (size * 7.0f), size * 0.7f, size * 3.0f, rng.range(1.4f, 2.8f), lit(hexColor(0xA8998A), 0.50f), lit(hexColor(0xB7A58D), 0.0f)).drag = 1.9f;
	}
}

void Effects::event(const SimEvent& e, const World& w, const CameraView& cam) {
	const float dist = distance(e.pos, cam.pos), detail = dist < 2500.0f ? 1.0f : (dist < 7000.0f ? 0.6f : 0.3f);
	const Unit* a = w.get(e.a);
	const Vec3 vel = a && !a->alive ? a->vel : Vec3();
	switch (e.type) {
	case Ev::GunShot:
		if (dist < 1500.0f) {
			const Vec3 v = a ? a->vel : Vec3(), way = normalize(e.to, a ? a->forward() : Vec3(1.0f, 0.0f, 0.0f));
			add(Sprite::Dot, e.pos, v, 0.8f, 1.5f, 0.05f, bright(kHot, 6.0f, 1.0f), bright(kFire, 2.0f, 0.0f), 1.0f);
			for (int i = 0; i < 3; ++i) { // tongues of flame in front of the barrels
				Particle& p = add(Sprite::Streak, e.pos + way * 2.6f, v + (way + rng.inSphere() * 0.22f) * 8.0f, rng.range(0.16f, 0.34f), 0.10f, 0.045f, bright(kHot, 7.0f, 1.0f), bright(kFire, 3.0f, 0.0f), 1.0f);
				p.ray = way * rng.range(1.4f, 3.0f);
			}
			if (dist < 300.0f && rng.chance(0.5f)) add(Sprite::Puff, e.pos, v * 0.93f + rng.inSphere() * 2.0f, 0.35f, 1.6f, 0.30f, lit(hexColor(0xCFC9C0), 0.20f), lit(hexColor(0xCFC9C0), 0.0f));
		}
		if (e.a == w.playerId) light(e.pos, kHot, 24.0f, 0.8f, 0.05f);
		break;
	case Ev::MissileShot:
		for (int i = 0; i < 5; ++i) {
			Particle& p = add(Sprite::Puff, e.pos, (a ? a->vel * 0.8f : Vec3()) + rng.inSphere() * 9.0f, 1.0f, 5.0f, rng.range(0.5f, 0.9f), lit(hexColor(0xE6E2DA), 0.5f), lit(hexColor(0xE6E2DA), 0.0f));
			p.drag = 1.6f;
		}
		break;
	case Ev::Ignite: // the motor lights: a flash, then the first thick smoke
		add(Sprite::Dot, e.pos, vel, 2.6f, 4.4f, 0.10f, bright(kHot, 6.0f, 1.0f), bright(kFire, 1.5f, 0.0f), 1.0f);
		light(e.pos, kHot, 46.0f, 1.2f, 0.16f);
		for (int i = 0; i < 6 && dist < 3000.0f; ++i) {
			Particle& p = add(Sprite::Puff, e.pos + rng.inSphere(), (a ? a->vel * 0.75f : Vec3()) + rng.inSphere() * 7.0f, 0.8f, 4.2f, rng.range(0.7f, 1.3f), lit(hexColor(0xF1EDE4), 0.55f), lit(hexColor(0xF1EDE4), 0.0f));
			p.drag = 1.8f;
		}
		break;
	case Ev::ShellShot:
		add(Sprite::Dot, e.pos, Vec3(), 7.0f, 11.0f, 0.09f, bright(kHot, 5.0f, 1.0f), bright(kFire, 1.0f, 0.0f), 1.0f);
		break;
	case Ev::Boom:
		explosion(e.pos, vel, e.value > 0.0f ? 0.75f * e.value + 0.2f : 1.15f, detail);
		kindle(e, w, 5.0f);
		break;
	case Ev::BigBoom:
		explosion(e.pos, vel * 0.5f, e.value > 0.0f ? 1.6f : 2.3f, detail);
		add(Sprite::Ring, e.pos, Vec3(), 12.0f, 130.0f, 0.5f, bright(kHot, 1.0f, 0.24f), bright(kFire, 0.5f, 0.0f), 1.0f);
		wreckage(e.pos, vel * 0.5f, 1.6f, static_cast<int>(12.0f * detail), 95.0f);
		kindle(e, w, 11.0f);
		break;
	case Ev::HugeBoom:
		for (int i = 0; i < 7; ++i) explosion(e.pos + mul(rng.inSphere(), Vec3(150.0f, 150.0f, 40.0f)), Vec3(0.0f, 0.0f, 20.0f), rng.range(4.0f, 8.0f), detail);
		add(Sprite::Ring, e.pos, Vec3(), 60.0f, 1100.0f, 1.6f, bright(kHot, 1.6f, 0.6f), bright(kFire, 0.4f, 0.0f), 1.0f);
		if (!softFlashes) skyFlash = 1.0f;
		break;
	case Ev::Hit:
		for (int i = 0; i < 4 && dist < 4000.0f; ++i) {
			Particle& p = add(Sprite::Streak, e.pos + rng.inSphere() * 3.0f, (a ? a->vel : Vec3()) + rng.inSphere() * 70.0f, 0.3f, 0.1f, rng.range(0.15f, 0.35f), bright(kHot, 6.0f, 1.0f), bright(kFire, 2.0f, 0.0f), 1.0f);
			p.stretch = 0.012f;
		}
		if (dist < 2500.0f) { // paint and dust knocked off the skin
			add(Sprite::Dot, e.pos, a ? a->vel : Vec3(), 1.2f, 2.2f, 0.07f, bright(kHot, 5.0f, 1.0f), bright(kFire, 1.5f, 0.0f), 1.0f);
			for (int i = 0; i < 2; ++i) add(Sprite::Puff, e.pos + rng.inSphere() * 1.5f, (a ? a->vel * 0.8f : Vec3()) + rng.inSphere() * 12.0f, 0.7f, 3.4f, rng.range(0.35f, 0.7f), lit(hexColor(0x6B655E), 0.55f), lit(hexColor(0x8E8A84), 0.0f)).drag = 1.5f;
		}
		break;
	case Ev::Flare:
		for (int i = 0; i < 7; ++i) {
			Particle& p = add(Sprite::Dot, e.pos, (a ? a->vel * 0.55f : Vec3()) + rng.inSphere() * 55.0f + Vec3(0.0f, 0.0f, -12.0f), 2.4f, 1.4f, rng.range(1.4f, 2.4f), bright(kHot, 8.0f, 1.0f), bright(kFire, 3.0f, 0.0f), 1.0f);
			p.drag = 1.1f;
			p.fall = 14.0f;
			add(Sprite::Puff, e.pos + rng.inSphere() * 6.0f, (a ? a->vel * 0.4f : Vec3()) + rng.inSphere() * 24.0f, 3.0f, 16.0f, rng.range(1.0f, 2.0f), lit(hexColor(0xE6E2DA), 0.45f), lit(hexColor(0xE6E2DA), 0.0f)).drag = 1.3f;
		}
		light(e.pos, kHot, 220.0f, 1.6f, 0.9f);
		break;
	case Ev::FlakBurst: {
		add(Sprite::Dot, e.pos, Vec3(), 9.0f, 14.0f, 0.10f, bright(kFire, 5.0f, 1.0f), bright(kFire, 1.0f, 0.0f), 1.0f);
		const int n = dist < 3000.0f ? 4 : 2;
		for (int i = 0; i < n; ++i) add(Sprite::Puff, e.pos + rng.inSphere() * 5.0f, rng.inSphere() * 7.0f, 6.0f, rng.range(14.0f, 22.0f), rng.range(1.6f, 3.0f), lit(hexColor(0x35322F), 0.72f), lit(hexColor(0x55514C), 0.0f)).drag = 1.2f;
		break;
	}
	case Ev::Splash: {
		const float s = e.value > 0.0f ? 1.0f + e.value * 0.8f : 0.5f;
		for (int i = 0; i < (e.value > 0.0f ? 10 : 2); ++i) {
			Particle& p = add(Sprite::Puff, e.pos + Vec3(rng.bipolar(), rng.bipolar(), 0.0f) * (2.0f * s), Vec3(rng.bipolar() * 7.0f * s, rng.bipolar() * 7.0f * s, rng.range(14.0f, 34.0f) * std::sqrt(s)), 2.0f * s, 8.0f * s, rng.range(0.6f, 1.5f), lit(hexColor(0xEFF5F5), 0.75f), lit(hexColor(0xEFF5F5), 0.0f));
			p.fall = 26.0f;
		}
		if (e.value > 0.0f) { // a column of water, and the ring that runs away from it
			for (int i = 0; i < 6; ++i) add(Sprite::Puff, e.pos, Vec3(rng.bipolar() * 2.5f, rng.bipolar() * 2.5f, rng.range(22.0f, 46.0f) * std::sqrt(s)), 2.6f * s, 5.0f * s, rng.range(1.0f, 1.9f), lit(hexColor(0xF4F9F9), 0.8f), lit(hexColor(0xF4F9F9), 0.0f)).fall = 30.0f;
			for (int i = 0; i < 12; ++i) {
				const Vec2 out = dirFromAngle(kTau * static_cast<float>(i) / 12.0f);
				add(Sprite::Puff, e.pos + Vec3(out.x, out.y, 0.0f) * (3.0f * s), Vec3(out.x, out.y, 0.05f) * (15.0f * s), 1.8f * s, 5.5f * s, rng.range(0.8f, 1.4f), lit(hexColor(0xEFF5F5), 0.5f), lit(hexColor(0xEFF5F5), 0.0f)).drag = 1.7f;
			}
		}
		break;
	}
	case Ev::Touchdown: { // smoke off the tyres
		for (int i = 0; i < 16; ++i) {
			const float side = i % 2 ? 2.4f : -2.4f;
			const Vec3 v = w.hasPlayer() ? w.player().vel : Vec3(), across(-v.y / std::max(length(v), 1.0f), v.x / std::max(length(v), 1.0f), 0.0f);
			Particle& p = add(Sprite::Puff, e.pos + across * side + v * (0.004f * static_cast<float>(i)), v * rng.range(0.10f, 0.35f) + Vec3(rng.bipolar() * 2.0f, rng.bipolar() * 2.0f, rng.range(0.6f, 2.4f)), 0.8f, rng.range(3.5f, 6.5f), rng.range(0.8f, 1.7f), lit(hexColor(0xC9CBCC), 0.45f), lit(hexColor(0xC9CBCC), 0.0f));
			p.drag = 1.6f;
		}
		break;
	}
	case Ev::Dirt: {
		const float s = e.value > 0.0f ? 1.0f + e.value * 0.8f : 0.6f;
		for (int i = 0; i < (e.value > 0.0f ? 9 : 2); ++i) {
			Particle& p = add(Sprite::Puff, e.pos, Vec3(rng.bipolar() * 9.0f * s, rng.bipolar() * 9.0f * s, rng.range(8.0f, 24.0f) * std::sqrt(s)), 2.0f * s, 11.0f * s, rng.range(0.7f, 1.8f), lit(hexColor(0xB7A58D), 0.7f), lit(hexColor(0xB7A58D), 0.0f));
			p.fall = 12.0f;
			p.drag = 0.8f;
		}
		if (e.value > 0.0f) { // clods thrown up, dust rolling outwards
			for (int i = 0; i < 9; ++i) {
				Particle& p = add(Sprite::Streak, e.pos, Vec3(rng.bipolar() * 26.0f, rng.bipolar() * 26.0f, rng.range(16.0f, 44.0f)) * std::sqrt(s), 0.32f * s, 0.2f * s, rng.range(1.0f, 2.0f), lit(hexColor(0x4A3B2C), 1.0f), lit(hexColor(0x4A3B2C), 0.6f));
				p.fall = 28.0f;
				p.stretch = 0.03f;
			}
			for (int i = 0; i < 12; ++i) {
				const Vec2 out = dirFromAngle(kTau * static_cast<float>(i) / 12.0f + 0.2f);
				add(Sprite::Puff, e.pos + Vec3(out.x, out.y, 0.2f) * (3.0f * s), Vec3(out.x, out.y, 0.10f) * (18.0f * s), 2.2f * s, 9.0f * s, rng.range(1.2f, 2.4f), lit(hexColor(0xB7A58D), 0.45f), lit(hexColor(0xB7A58D), 0.0f)).drag = 1.6f;
			}
		} else if (dist < 1500.0f) add(Sprite::Dot, e.pos, Vec3(), 0.8f, 1.4f, 0.06f, bright(kHot, 4.0f, 1.0f), bright(kFire, 1.0f, 0.0f), 1.0f);
		break;
	}
	case Ev::Thunder:
		bolt(e.pos, e.to, 260.0f, 16.0f, 0.30f, bright(kArc, 7.0f, 1.0f), 5);
		skyFlash = std::max(skyFlash, saturate(e.value) * (softFlashes ? 0.25f : 0.9f));
		break;
	default: break;
	}
}

void Effects::step(float dt, const World& w, const CameraView& cam) {
	clock += dt;
	smokeClock += dt;
	skyFlash = std::max(0.0f, skyFlash - dt * 3.2f);
	const Environment& env = w.env;
	const Color amb = lerp(env.zenith, env.horizon, 0.6f);
	const float sun = 0.75f * env.sunPower;
	shade = Color(amb.r * 0.62f + env.sun.r * sun, amb.g * 0.62f + env.sun.g * sun, amb.b * 0.62f + env.sun.b * sun);
	const bool puffTime = smokeClock > 0.045f;
	if (puffTime) smokeClock = 0.0f;

	if (puffTime && w.hasPlayer() && w.player().alive && w.kit.grounded && w.kit.bump && w.player().speed > 6.0f) { // dust behind the wheels
		const Unit& p = w.player();
		const float fast = saturate(p.speed / 70.0f);
		for (float s : {-2.2f, 2.2f}) {
			Particle& d = add(Sprite::Puff, p.pos + p.rot.rotate({-1.5f, s, -w.stance() + 0.3f}), p.vel * 0.25f + Vec3(rng.bipolar() * 2.0f, rng.bipolar() * 2.0f, rng.range(1.0f, 3.5f)), 0.7f, 3.0f + 5.0f * fast, rng.range(1.2f, 2.6f), lit(hexColor(0xB7A58D), 0.18f + 0.32f * fast), lit(hexColor(0xB7A58D), 0.0f));
			d.drag = 1.4f;
		}
	}
	for (Trail& t : trails) t.fed = false;
	for (const Unit& u : w.units) {
		if (u.gone) continue;
		const float dist = distance(u.pos, cam.pos);
		if (dist > 9000.0f) continue;
		const bool aircraft = u.flying();
		if (u.alive && aircraft && dist < 4200.0f) {
			// Lantern pilots carry lamps on their wingtips; collectors carry red ones. Hard turns draw them out.
			const ModelInfo& info = modelInfo(u.id == w.playerId ? w.spec().model : u.def().model);
			std::vector<Vec3> tips = info.wingtips;
			for (const ModelPart& part : info.parts) // the tips of swing wings move
				if (part.drive == Drive::Sweep)
					for (Vec3& tip : tips)
						if (tip.y * part.hinge.y > 0.0f) tip = part.hinge + axisAngle(part.axis, part.swing * sweepAt(u.speed)).rotate(tip - part.hinge);
			const float pull = u.id == w.playerId ? saturate((u.load - 2.2f) / 3.5f) : saturate(length(u.turnVel) * 1.7f);
			const float strength = 0.10f + 0.90f * pull;
			const Color c = u.team == Team::Lantern ? bright(kFriend, 1.2f, 0.42f) : bright(kEnemy, 1.6f, 0.55f);
			for (size_t i = 0; i < tips.size() && i < 2; ++i) feed(trail(static_cast<uint32_t>(u.id) * 8U + static_cast<uint32_t>(i), c, 0.70f, 0.07f, 0.20f, 1.0f, 7.0f), u.pos + u.rot.rotate(tips[i]), strength);
			if (pull > 0.55f && u.id == w.playerId && puffTime) // vapour over the wing
				for (int i = 0; i < 2; ++i) {
					const Vec3 at = u.pos + u.rot.rotate(Vec3(-1.0f, rng.bipolar() * 3.4f, 0.7f));
					add(Sprite::Puff, at, u.vel * 0.82f, 1.4f, 3.6f, 0.22f, lit(hexColor(0xFFFFFF), 0.22f * pull), lit(hexColor(0xFFFFFF), 0.0f));
				}
		}
		if (u.alive && aircraft && dist < 7000.0f) { // in cold air high up the exhaust freezes into a trail
			const float cold = smoothstep(kContrail, kContrail + 500.0f, u.pos.z);
			const std::vector<Vec3>& pipes = modelInfo(u.id == w.playerId ? w.spec().model : u.def().model).nozzles;
			for (size_t i = 0; cold > 0.0f && i < pipes.size() && i < 4; ++i) {
				const Vec3 at = u.pos + u.rot.rotate(pipes[i]) - u.forward() * 16.0f; // the gas has to cool first
				feed(trail(0x20000000U + static_cast<uint32_t>(u.id) * 8U + static_cast<uint32_t>(i), lit(hexColor(0xFFFFFF), 0.42f), 7.0f, 0.45f, 5.5f, 0.0f, 46.0f), at, cold);
			}
		}
		const bool pilot = u.id == w.playerId;
		const float hurt = u.alive ? (pilot || u.def().hp > 70.0f ? saturate((pilot ? 0.45f : 0.5f) - u.health()) * 2.0f : 0.0f) : 1.0f;
		if (hurt <= 0.0f || u.type == TypeId::Ledger) continue;
		if (aircraft && dist < 7000.0f) feed(trail(0x30000000U + static_cast<uint32_t>(u.id), lit(hexColor(0x2B2826), 0.80f), 3.2f, 0.9f, 9.0f, 0.0f, 22.0f), u.aim() - u.forward() * (u.def().radius * 0.5f), 0.35f + 0.65f * hurt); // at this speed single puffs would lie far apart
		if (!puffTime) continue;
		const float size = clampf(u.def().radius * 0.42f + (u.def().vertical ? 4.0f : 0.0f), 1.6f, 16.0f);
		const Vec3 at = u.aim() + (aircraft ? u.forward() * -3.0f : rng.inSphere() * u.def().radius * 0.6f);
		if (rng.chance(0.35f + 0.65f * hurt)) {
			Particle& p = add(Sprite::Puff, at, u.vel * 0.25f + rng.inSphere() * 3.0f + Vec3(0.0f, 0.0f, aircraft ? 0.0f : 9.0f), size, size * rng.range(3.2f, 5.0f), rng.range(1.2f, 2.6f), lit(hexColor(0x3A3633), 0.25f + 0.5f * hurt), lit(hexColor(0x6B6660), 0.0f));
			p.drag = 0.7f;
			p.fall = -2.0f;
		}
		if (!u.alive || hurt > (pilot ? 0.5f : 0.75f)) {
			Particle& p = add(Sprite::Puff, at, u.vel * 0.55f + rng.inSphere() * 5.0f, size * 0.9f, size * 1.9f, rng.range(0.2f, 0.45f), bright(kFire, 3.4f, 0.9f), bright(hexColor(0x6B1E08), 0.8f, 0.0f), 0.6f);
			p.drag = 1.0f;
		}
	}
	for (size_t i = 0; i < blazes.size(); ++i) {
		blazes[i].age += dt;
		const Blaze b = blazes[i];
		if (!puffTime || distance(b.pos, cam.pos) > 9000.0f) continue;
		const float k = 1.0f - smoothstep(0.55f, 1.0f, b.age / b.life);
		if (rng.chance(0.75f * k)) add(Sprite::Puff, b.pos + Vec3(rng.bipolar(), rng.bipolar(), 0.2f) * (b.size * 0.8f), Vec3(rng.bipolar() * 2.0f, rng.bipolar() * 2.0f, rng.range(6.0f, 13.0f)), b.size * 0.8f, b.size * rng.range(0.3f, 0.9f), rng.range(0.5f, 1.0f), bright(kFire, rng.range(2.0f, 3.8f), 0.9f), bright(hexColor(0x6B1E08), 0.8f, 0.0f), 0.55f);
		if (rng.chance(0.42f * k)) { // the column leans with the wind
			Particle& p = add(Sprite::Puff, b.pos + Vec3(rng.bipolar(), rng.bipolar(), 1.2f) * (b.size * 0.6f), Vec3(5.0f, 2.0f, rng.range(10.0f, 17.0f)), b.size * 0.9f, b.size * rng.range(4.5f, 7.0f), rng.range(4.5f, 8.0f), lit(hexColor(0x2E2A27), 0.72f * k), lit(hexColor(0x6B6660), 0.0f));
			p.drag = 0.10f;
		}
		if (rng.chance(0.10f)) add(Sprite::Heat, b.pos + Vec3(0.0f, 0.0f, b.size * 1.5f), Vec3(0.0f, 0.0f, 7.0f), b.size, b.size * 2.4f, 1.6f, Color(0.022f * k, 0.0f, 0.0f, 1.0f), Color(0.0f, 0.0f, 0.0f, 0.0f));
		if (b.age > 0.5f && b.age < 5.0f && rng.chance(0.022f)) explosion(b.pos + Vec3(rng.bipolar(), rng.bipolar(), 0.4f) * b.size, Vec3(), b.size * 0.09f, 0.45f); // fuel and ammunition
	}
	blazes.erase(std::remove_if(blazes.begin(), blazes.end(), [](const Blaze& b) { return b.age >= b.life; }), blazes.end());
	for (const Missile& m : w.missiles) {
		if (m.kind == Ordnance::Shell || m.drop > 0.0f || distance(m.pos, cam.pos) > 9000.0f) continue;
		const bool ours = m.team == Team::Lantern, bomb = m.kind == Ordnance::Hammer;
		const Color c = ours ? lit(hexColor(0xF1EDE4), 0.62f) : lit(hexColor(0xF0B9A6), 0.72f);
		Trail& t = trail(0x40000000U + static_cast<uint32_t>(m.id), c, bomb ? 0.5f : (m.kind == Ordnance::Lance ? 5.2f : 4.0f), bomb ? 0.4f : 0.55f, bomb ? 0.8f : 5.6f, 0.0f, 26.0f);
		feed(t, m.pos - m.dir * 2.0f, 1.0f);
	}
	for (Trail& t : trails) {
		for (TrailPoint& p : t.pts) p.age += dt;
		size_t dead = 0;
		while (dead < t.pts.size() && t.pts[dead].age > t.life) ++dead;
		if (dead > 0) t.pts.erase(t.pts.begin(), t.pts.begin() + static_cast<std::ptrdiff_t>(dead));
	}
	trails.erase(std::remove_if(trails.begin(), trails.end(), [](const Trail& t) { return t.pts.size() < 2 && !t.fed; }), trails.end());

	if (puffTime) { // smoke behind burning pieces; adding may move the others, so count first
		const size_t n = parts.size();
		for (size_t i = 0; i < n && i < parts.size() && parts.size() < 2600; ++i) {
			const Particle p = parts[i];
			if (p.shed <= 0.0f || p.age < 0.0f) continue;
			add(Sprite::Puff, p.pos, p.vel * 0.12f, p.shed * 0.7f, p.shed * 3.2f, rng.range(0.7f, 1.4f), lit(hexColor(0x3A3633), 0.55f * (1.0f - p.age / p.life)), lit(hexColor(0x6B6660), 0.0f));
		}
	}
	for (Particle& p : parts) {
		p.age += dt;
		p.vel.z -= p.fall * dt;
		if (p.drag > 0.0f) p.vel *= std::exp(-p.drag * dt);
		p.pos += p.vel * dt;
		p.rot += p.spin * dt;
	}
	parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Particle& p) { return p.age >= p.life; }), parts.end());
	for (Bolt& b : bolts) {
		b.age += dt;
		for (size_t i = 1; i + 1 < b.pts.size(); ++i) b.pts[i] += rng.inSphere() * (b.width * 0.35f);
	}
	bolts.erase(std::remove_if(bolts.begin(), bolts.end(), [](const Bolt& b) { return b.age >= b.life; }), bolts.end());
	for (FlashLight& f : flashes) f.age += dt;
	flashes.erase(std::remove_if(flashes.begin(), flashes.end(), [](const FlashLight& f) { return f.age >= f.life; }), flashes.end());
}

// ---- Geometry ----------------------------------------------------------------------------------

void Effects::quad(const CameraView& cam, const Vec3& centre, const Vec3& su, const Vec3& sv, const Color& c, float shape, float additive) {
	const Vec3 rel = centre - cam.pos;
	const float depth = dot(rel, cam.rot.forward());
	if (depth < -length(su) - length(sv) || c.a < 0.003f) return;
	static const float U[4] = {-1.0f, 1.0f, 1.0f, -1.0f}, V[4] = {-1.0f, -1.0f, 1.0f, 1.0f};
	order.push_back({depth, static_cast<uint32_t>(raw.size() / 4)});
	for (int i = 0; i < 4; ++i) {
		FxVertex q;
		q.p = rel + su * U[i] + sv * V[i];
		q.u = U[i];
		q.v = V[i];
		q.c = c;
		q.shape = shape;
		q.add = additive;
		raw.push_back(q);
	}
}

void Effects::line(const CameraView& cam, const Vec3& a, const Vec3& b, float width, const Color& c, Sprite shape, float additive) {
	const Vec3 mid = (a + b) * 0.5f, half = (b - a) * 0.5f;
	const Vec3 side = normalize(cross(half, mid - cam.pos), cam.rot.up());
	quad(cam, mid, half, side * width, c, static_cast<float>(shape), additive);
}

// One continuous strip: neighbours share their edges, so no seams show however wide the trail grows.
void Effects::ribbon(const CameraView& cam, const Trail& t) {
	const size_t n = t.pts.size();
	Vec3 left, right;
	Color tint;
	float depth = 0.0f;
	for (size_t i = 0; i < n; ++i) {
		const TrailPoint& q = t.pts[i];
		const Vec3 rel = q.p - cam.pos, along = t.pts[std::min(i + 1, n - 1)].p - t.pts[i > 0 ? i - 1 : 0].p;
		const float dist = length(rel), k = saturate(q.age / t.life), z = dot(rel, cam.rot.forward());
		const Vec3 side = normalize(cross(along, rel), cam.rot.up()) * std::max(lerpf(t.w0, t.w1, std::sqrt(k)), dist * 0.0007f);
		Color c = t.c;
		c.a *= (1.0f - k) * q.strength * smoothstep(5.0f, 36.0f, dist); // thins out past the lens
		const Vec3 l = rel - side, r = rel + side;
		if (i > 0 && std::max(z, depth) > 0.0f && std::max(c.a, tint.a) > 0.003f) {
			order.push_back({(z + depth) * 0.5f, static_cast<uint32_t>(raw.size() / 4)});
			const Vec3 corner[4] = {left, l, r, right};
			const float v[4] = {-1.0f, -1.0f, 1.0f, 1.0f};
			for (int e = 0; e < 4; ++e) {
				FxVertex x;
				x.p = corner[e];
				x.u = e == 1 || e == 2 ? 1.0f : -1.0f;
				x.v = v[e];
				x.c = e == 1 || e == 2 ? c : tint;
				x.shape = static_cast<float>(Sprite::Ribbon);
				x.add = t.add;
				raw.push_back(x);
			}
		}
		left = l;
		right = r;
		tint = c;
		depth = z;
	}
}

void Effects::buildClouds(const World& w, const CameraView& cam) {
	const Environment& env = w.env;
	if (env.cloudCover < 0.02f) return;
	constexpr float kCell = 2700.0f;
	const int reach = 6;
	const int cx = static_cast<int>(std::floor(cam.pos.x / kCell)), cy = static_cast<int>(std::floor(cam.pos.y / kCell));
	const bool deck = env.cloudCover > 0.93f; // a solid layer is drawn by the renderer; only add tufts on top of it
	const float cover = deck ? 0.5f : env.cloudCover;
	const Color top = lerp(env.horizon, Color(env.sun.r, env.sun.g, env.sun.b), 0.55f), base = lerp(env.zenith, env.horizon, 0.62f);
	const float glow = 0.35f + 0.85f * env.sunPower;
	for (int j = -reach; j <= reach; ++j)
		for (int i = -reach; i <= reach; ++i) {
			const int gx = cx + i, gy = cy + j;
			if (latticeHash(gx, gy, 901) > cover) continue;
			const float big = 0.6f + 0.9f * latticeHash(gx, gy, 902);
			const float z0 = deck ? env.cloudTop - 60.0f : lerpf(env.cloudBase, env.cloudTop, 0.3f * latticeHash(gx, gy, 903));
			const Vec3 at((static_cast<float>(gx) + 0.15f + 0.7f * latticeHash(gx, gy, 904)) * kCell + clock * 7.0f, (static_cast<float>(gy) + 0.15f + 0.7f * latticeHash(gx, gy, 905)) * kCell, z0);
			const float away = distance(at, cam.pos);
			if (away > kCell * static_cast<float>(reach) || dot(at - cam.pos, cam.rot.forward()) < -1500.0f) continue;
			const int n = away > 9000.0f ? 4 : 7;
			for (int k = 0; k < n; ++k) {
				const float h1 = latticeHash(gx * 31 + k, gy, 906), h2 = latticeHash(gx, gy * 17 + k, 907), h3 = latticeHash(gx + k, gy - k * 7, 908);
				const float size = (260.0f + 330.0f * h3) * big * (deck ? 0.8f : 1.0f);
				const Vec3 p = at + Vec3((h1 - 0.5f) * 1500.0f * big, (h2 - 0.5f) * 1500.0f * big, h3 * 260.0f * big * (deck ? 0.3f : 1.0f));
				const float d = distance(p, cam.pos);
				const float a = 0.80f * smoothstep(120.0f, 1100.0f, d) * (1.0f - smoothstep(12000.0f, 16000.0f, d));
				if (a < 0.01f) continue;
				const float hz = saturate(d / env.haze * 0.8f);
				Color c = lerp(base, top, 0.35f + 0.5f * h3);
				c = lerp(Color(c.r * glow, c.g * glow, c.b * glow), env.fog, hz);
				c.a = a;
				quad(cam, p, cam.rot.right() * size, cam.rot.up() * (size * 0.62f), c, static_cast<float>(Sprite::Cloud) + h1 * 0.98f, 0.0f);
			}
		}
}

void Effects::buildWeather(const World& w, const CameraView& cam) {
	const Environment& env = w.env;
	const Vec3 camVel = w.hasPlayer() && w.player().alive ? w.player().vel : Vec3();
	auto wrapAround = [&](int i, uint32_t seed, float box, const Vec3& drift) {
		const Vec3 h(latticeHash(i, 1, seed) * box, latticeHash(i, 2, seed) * box, latticeHash(i, 3, seed) * box);
		const Vec3 p = h + drift - cam.pos;
		auto fold = [box](float v) { v = std::fmod(v, box); return (v < 0.0f ? v + box : v) - box * 0.5f; };
		return cam.pos + Vec3(fold(p.x), fold(p.y), fold(p.z)) + cam.rot.forward() * (box * 0.32f);
	};
	if (env.rain > 0.02f) {
		const Vec3 fall(6.0f, 0.0f, -34.0f);
		const int n = static_cast<int>(420.0f * env.rain);
		const Vec3 rel = fall - camVel;
		const Vec3 streak = normalize(rel) * clampf(length(rel) * 0.016f, 0.8f, 6.0f);
		for (int i = 0; i < n; ++i) {
			const Vec3 p = wrapAround(i, 51, 90.0f, fall * std::fmod(clock, 60.0f));
			line(cam, p, p + streak, 0.022f, lit(hexColor(0xCFE0EA), 0.34f), Sprite::Streak, 0.35f);
		}
	}
	const float speed = length(camVel);
	if (speed > 60.0f) { // dust in the air gives a sense of speed
		const Vec3 streak = camVel * -0.018f;
		const float a = 0.30f * saturate((speed - 60.0f) / 350.0f);
		for (int i = 0; i < 90; ++i) {
			const Vec3 p = wrapAround(i, 52, 160.0f, Vec3());
			if (distance(p, cam.pos) > 7.0f) line(cam, p, p + streak, 0.045f, bright(env.horizon, 1.1f, a), Sprite::Streak, 0.7f);
		}
	}
}

void Effects::buildWind(const World& w, const CameraView& cam) {
	for (const WindRoad& road : w.windRoads) {
		float total = 0.0f;
		for (size_t i = 0; i + 1 < road.pts.size(); ++i) total += distance(road.pts[i], road.pts[i + 1]);
		const float gap = 420.0f, dash = 150.0f;
		const int threads = 14, along = static_cast<int>(total / gap);
		for (int t = 0; t < threads; ++t)
			for (int i = 0; i < along; ++i) {
				const float s = std::fmod(static_cast<float>(i) * gap + latticeHash(t, 0, 61) * gap + clock * 330.0f, total);
				Vec3 dir;
				const Vec3 c0 = pointAlong(road.pts, s, dir);
				const float d = distance(c0, cam.pos);
				if (d > 7500.0f) continue;
				const Vec3 side = normalize(cross(kUp, dir)), up = cross(dir, side);
				const float ang = kTau * static_cast<float>(t) / static_cast<float>(threads) + s * 0.0011f, r = road.radius * (0.55f + 0.45f * latticeHash(t, i % 5, 62));
				const Vec3 off = side * (std::cos(ang) * r) + up * (std::sin(ang) * r);
				const float a = 0.55f * smoothstep(40.0f, 400.0f, d) * (1.0f - smoothstep(5000.0f, 7500.0f, d));
				line(cam, c0 + off - dir * dash * 0.5f, c0 + off + dir * dash * 0.5f, std::max(1.1f, d * 0.0011f), bright(hexColor(0x9CE8DC), 1.2f, a), Sprite::Streak, 0.8f);
			}
	}
}

void Effects::buildHeat(const CameraView& cam) {
	heat.clear();
	auto put = [&](const Vec3& at, const Vec3& su, const Vec3& sv, float shift, float cover, float seed) {
		const Vec3 rel = at - cam.pos;
		if (heat.size() >= kMaxHeat * 4 || dot(rel, cam.rot.forward()) < 1.5f) return;
		const float u[4] = {-1.0f, 1.0f, 1.0f, -1.0f}, v[4] = {-1.0f, -1.0f, 1.0f, 1.0f};
		for (int k = 0; k < 4; ++k) {
			FxVertex x;
			x.p = rel + su * u[k] + sv * v[k];
			x.u = u[k];
			x.v = v[k];
			x.c = Color(shift, 0.0f, 0.0f, cover);
			x.shape = static_cast<float>(Sprite::Heat) + seed;
			heat.push_back(x);
		}
	};
	for (const FxJet& j : jets) {
		const float d = distance(j.pos, cam.pos);
		if (d > 900.0f || j.power <= 0.02f) continue;
		const Vec3 look = normalize(j.pos - cam.pos), flat = j.back - look * dot(j.back, look);
		const Vec3 along = length(flat) > 0.05f ? normalize(flat) : cam.rot.right(), side = normalize(cross(along, look));
		constexpr int n = 6;
		for (int k = 0; k < n; ++k) { // the plume widens and cools
			const float f = static_cast<float>(k), half = j.radius * (1.5f + 0.75f * f);
			put(j.pos + j.back * (j.radius * (2.2f + 3.4f * f)), along * (half * 1.3f), side * half, 0.085f * j.power * j.radius * (1.0f - f / (static_cast<float>(n) + 1.0f)), 1.0f - smoothstep(500.0f, 900.0f, d), 0.13f * f);
		}
	}
	for (const Particle& p : parts) {
		if (p.shape != Sprite::Heat || p.age < 0.0f) continue;
		const float t = saturate(p.age / p.life), size = lerpf(p.size0, p.size1, 1.0f - (1.0f - t) * (1.0f - t));
		put(p.pos, cam.rot.right() * size, cam.rot.up() * size, lerpf(p.c0.r, p.c1.r, t) * size, smoothstep(0.6f, 1.6f, distance(p.pos, cam.pos) / size), p.seed);
	}
}

void Effects::build(const World& w, const CameraView& cam) {
	raw.clear();
	order.clear();
	if (cloudSprites) buildClouds(w, cam);
	buildWind(w, cam);
	buildWeather(w, cam);

	const Vec3 right = cam.rot.right(), up = cam.rot.up();
	for (const Particle& p : parts) {
		if (p.age < 0.0f || p.shape == Sprite::Heat) continue;
		const float t = saturate(p.age / p.life), grow = 1.0f - (1.0f - t) * (1.0f - t);
		const float size = lerpf(p.size0, p.size1, grow);
		Color c = lerp(p.c0, p.c1, t);
		const float away = distance(p.pos, cam.pos);
		if (p.shape != Sprite::Streak) c.a *= smoothstep(1.0f, p.shape == Sprite::Dot ? 6.0f : 2.6f, away / std::max(size, 0.5f)); // fire and smoke open up before they reach the lens
		else c.a *= p.stretch > 0.0f ? smoothstep(8.0f, 30.0f, away) : smoothstep(1.5f, 9.0f, away);
		const float thin = std::max(away * 0.005f, 0.012f); // sparks beside the lens stay sparks
		if (p.stretch > 0.0f) {
			const float width = std::max(std::min(size, thin), away * 0.0008f);
			line(cam, p.pos - p.vel * p.stretch, p.pos, width, c, Sprite::Streak, p.add);
			continue;
		}
		if (p.shape == Sprite::Streak) {
			line(cam, p.pos - p.ray, p.pos + p.ray, std::min(size, thin), c, Sprite::Streak, p.add);
			continue;
		}
		const float cs = std::cos(p.rot), sn = std::sin(p.rot);
		quad(cam, p.pos, (right * cs + up * sn) * size, (up * cs - right * sn) * size, c, static_cast<float>(p.shape) + p.seed, p.add);
	}
	for (const Trail& t : trails) ribbon(cam, t);
	for (const Unit& u : w.units) { // a glint of exhaust makes distant aircraft easier to find
		if (!u.alive || !u.flying() || u.id == w.playerId) continue;
		const float d = distance(u.pos, cam.pos), k = smoothstep(350.0f, 1200.0f, d) * (1.0f - smoothstep(9000.0f, 14000.0f, d));
		if (k <= 0.0f) continue;
		const float s = clampf(d * 0.0016f, 0.6f, 12.0f);
		quad(cam, u.pos - u.forward() * (u.def().radius * 0.7f), right * s, up * s, bright(u.team == Team::Lantern ? kFriend : kEnemy, 1.5f, 0.85f * k), static_cast<float>(Sprite::Dot), 1.0f);
	}
	for (const Bullet& b : w.bullets) {
		const float d = distance(b.pos, cam.pos);
		if (d > 6000.0f) continue;
		// The nearest point of the streak: rounds that pass beside the lens must not fill the picture.
		const Vec3 tail = b.vel * -0.022f, to = cam.pos - b.pos;
		const float near = distance(tail * saturate(dot(to, tail) / std::max(dot(tail, tail), 1e-3f)), to);
		line(cam, b.pos + tail, b.pos, clampf(near * 0.012f, std::max(0.05f, d * 0.0011f), std::max(0.20f, d * 0.0011f)), bright(b.team == Team::Lantern ? kFriend : kEnemy, 5.0f, smoothstep(1.5f, 14.0f, near)), Sprite::Streak, 1.0f);
	}
	for (const Missile& m : w.missiles) {
		const float d = distance(m.pos, cam.pos);
		const Color c = m.team == Team::Lantern ? kHot : kEnemy;
		if (m.kind == Ordnance::Shell) line(cam, m.pos - m.dir * 26.0f, m.pos, std::max(0.6f, d * 0.0013f), bright(kEnemy, 4.0f, 1.0f), Sprite::Streak, 1.0f);
		else if (m.kind != Ordnance::Hammer && m.drop <= 0.0f) {
			const float s = std::max(1.5f, d * 0.0030f);
			line(cam, m.pos - m.dir * (7.0f + d * 0.012f), m.pos - m.dir, std::max(0.22f, d * 0.0011f), bright(c, 5.0f, 1.0f), Sprite::Streak, 1.0f);
			quad(cam, m.pos - m.dir * 1.6f, right * s, up * s, bright(c, 1.7f, 0.8f), static_cast<float>(Sprite::Dot), 1.0f);
		}
	}
	for (const Bolt& b : bolts) {
		const float k = 1.0f - b.age / b.life;
		for (size_t i = 0; i + 1 < b.pts.size(); ++i) {
			const float width = std::max(b.width, distance(b.pts[i], cam.pos) * 0.0009f);
			line(cam, b.pts[i], b.pts[i + 1], width * 3.5f, Color(b.c.r * 0.25f, b.c.g * 0.25f, b.c.b * 0.25f, k), Sprite::Ribbon, 1.0f);
			line(cam, b.pts[i], b.pts[i + 1], width, b.c.alpha(k), Sprite::Ribbon, 1.0f);
		}
	}
	for (const Unit& u : w.units) { // searchlights sweep the water
		if (!u.alive || u.type != TypeId::Searchlight) continue;
		const float yaw = u.spin * 0.45f + static_cast<float>(u.id) * 1.7f, climb = 0.28f + 0.12f * std::sin(u.spin * 0.7f + static_cast<float>(u.id));
		const Vec3 dir(std::cos(yaw) * std::cos(climb), std::sin(yaw) * std::cos(climb), std::sin(climb)), from = u.pos + Vec3(0.0f, 0.0f, 19.0f);
		const Vec3 mid = from + dir * 650.0f, side = normalize(cross(dir, mid - cam.pos));
		quad(cam, mid, dir * 650.0f, side * 74.0f, bright(hexColor(0xFFF1CF), 1.0f, 0.42f), static_cast<float>(Sprite::Beam), 1.0f);
	}

	buildHeat(cam);

	// Keep the nearest quads when over budget, then draw away to near.
	std::sort(order.begin(), order.end(), [](const SortKey& a, const SortKey& b) { return a.depth > b.depth; });
	const size_t skip = order.size() > kMaxQuads ? order.size() - kMaxQuads : 0;
	verts.resize((order.size() - skip) * 4);
	for (size_t i = skip; i < order.size(); ++i)
		for (size_t k = 0; k < 4; ++k) verts[(i - skip) * 4 + k] = raw[static_cast<size_t>(order[i].quad) * 4 + k];

	// The brightest few lights nearest to the camera.
	lights.clear();
	for (const FlashLight& f : flashes) {
		FxLight l = f.light;
		l.power *= 1.0f - f.age / f.life;
		lights.push_back(l);
	}
	for (const Missile& m : w.missiles)
		if (m.kind != Ordnance::Shell && m.kind != Ordnance::Hammer && m.drop <= 0.0f && distance(m.pos, cam.pos) < 900.0f) lights.push_back({m.pos, m.team == Team::Lantern ? kHot : kEnemy, 60.0f, 0.8f});
	for (const FxJet& j : jets) // afterburners light the tail, the runway and whoever flies behind
		if (j.power > 0.35f && distance(j.pos, cam.pos) < 500.0f) lights.push_back({j.pos + j.back * (j.radius * 3.0f), hexColor(0xFF9A5A), 16.0f + 20.0f * j.radius, 2.2f * (j.power - 0.33f)});
	std::sort(lights.begin(), lights.end(), [&](const FxLight& a, const FxLight& b) { return a.power * a.radius / (distance(a.pos, cam.pos) + 50.0f) > b.power * b.radius / (distance(b.pos, cam.pos) + 50.0f); });
	if (lights.size() > 4) lights.resize(4);
}

} // namespace sg
