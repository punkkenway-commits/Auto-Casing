#include "SgCamera.h"

#include "SgNoise.h"

namespace sg {

namespace {
const Vec3 kUp(0.0f, 0.0f, 1.0f);

Vec3 ease(const Vec3& cur, const Vec3& target, float lambda, float dt) { return lerp(cur, target, 1.0f - std::exp(-lambda * dt)); }

float modelLength(const World& w) { return modelInfo(w.player().def().model == ModelId::None ? ModelId::F16C : airframe(w.kit.frame).model).radius; }

// Assisted flight banks steeply for ordinary turns, so the horizon only follows part of the way.
Quat cameraFrame(const World& w) {
	const Unit& p = w.player();
	if (!w.kit.assisted) return p.rot;
	const Vec3 f = p.forward();
	const Quat level = lookRotation(f);
	return slerp(level, p.rot, 0.42f);
}
} // namespace

void CameraRig::snap(const World& w) {
	if (!w.hasPlayer()) return;
	lag = cameraFrame(w);
	look = 0.0f;
	glide = 0.0f;
	gliding = false;
	outside = ViewMode::Chase;
	sway = head = Vec3();
	surge = 0.0f;
	lastSpeed = w.player().speed;
	shotTime = 0.0f;
	trauma = 0.0f;
	zoom = 0.0f;
	follow(w, 0.0f, -1, Vec2());
}

void CameraRig::change(ViewMode m) {
	if (m == mode) return;
	mode = m;
	if (m != ViewMode::Nose) outside = m;
	shotTime = 0.0f;
	glideLength = glide = m == ViewMode::Flyby ? 0.0f : 0.55f; // a camera that stands still is a cut
	gliding = glide > 0.0f;
}

void CameraRig::applyShake(float dt) {
	clock += dt;
	if (shakeOn && trauma > 0.001f) {
		const float k = trauma * trauma * 0.035f, t = clock * 21.0f;
		view.rot = normalize(view.rot * bodyRotation(noise2(t, 0.5f, 5) * k, noise2(t, 7.5f, 6) * k * 1.4f, noise2(t, 3.5f, 7) * k));
	}
	trauma = std::max(0.0f, trauma - dt * 1.5f);
}

void CameraRig::keepAboveGround(const World& w) {
	const float g = w.scenery.terrain.surface(view.pos.x, view.pos.y) + 3.0f;
	if (view.pos.z < g) view.pos.z = g;
}

void CameraRig::follow(const World& w, float dt, int lookTarget, const Vec2& glance, bool down) {
	if (!w.hasPlayer()) return;
	const Unit& p = w.player();
	const AirframeSpec& a = w.spec();
	const float size = modelLength(w), k = saturate((p.speed - a.cruise) / std::max(a.top - a.cruise, 1.0f));
	const Quat frame = cameraFrame(w);
	lag = dt > 0.0f ? slerp(lag, frame, 1.0f - std::exp(-(p.highG ? 4.2f : 6.5f) * dt)) : frame;
	zoom = damp(zoom, k, 2.5f, dt);

	// Everything hangs a little behind: the camera drifts out of a turn, the head sinks under load.
	const Vec3 rate(clampf(p.pitchRate, -1.5f, 1.5f), clampf(p.rollRate, -4.0f, 4.0f), clampf(p.yawRate, -1.0f, 1.0f));
	sway = ease(sway, Vec3(0.0f, -rate.z * 0.55f - rate.y * 0.030f, -rate.x * 0.34f), 3.2f, dt);
	head = ease(head, Vec3(0.0f, -rate.z * 0.050f - rate.y * 0.010f, -rate.x * 0.040f), 5.0f, dt);
	if (dt > 0.0f) surge = damp(surge, clampf((p.speed - lastSpeed) / dt / 60.0f, -1.0f, 1.0f), 2.5f, dt);
	lastSpeed = p.speed;
	if (gliding) { // where the last view was, seen from the aircraft
		gliding = false;
		glideFrom = p.rot.unrotate(view.pos - p.pos);
		glideRot = normalize(Quat(-p.rot.x, -p.rot.y, -p.rot.z, p.rot.w) * view.rot);
		glideFov = view.fov;
	}

	const Unit* target = w.get(mode == ViewMode::Track && lookTarget < 0 ? w.kit.target : lookTarget);
	const bool looking = target && !target->gone;
	look = damp(look, looking ? 1.0f : 0.0f, 7.0f, dt);

	Quat base = lag;
	if (std::fabs(glance.x) + std::fabs(glance.y) > 0.02f) base = normalize(base * yawRotation(glance.x * 2.6f) * bodyRotation(glance.y * 1.0f, 0.0f, 0.0f));
	if (looking) lookRot = lookRotation(normalize(target->aim() - p.pos, base.forward()), lerp(kUp, base.up(), 0.35f));
	const Quat aimRot = look > 0.001f ? slerp(base, lookRot, smooth01(look)) : base;

	if (mode == ViewMode::Nose) {
		view.pos = p.pos + p.rot.rotate(modelInfo(airframe(w.kit.frame).model).eye + head + Vec3(-0.02f - 0.03f * surge, 0.0f, 0.004f * std::sin(clock * 1.7f))); // where the head would be
		// The pilot looks into the turn, and up along it when pulling hard.
		const Quat lean = yawRotation(clampf(rate.y * 0.035f + rate.z * 0.10f, -0.10f, 0.10f)) * bodyRotation(clampf(rate.x * 0.05f, -0.03f, 0.05f), clampf(rate.y * -0.012f, -0.04f, 0.04f), 0.0f);
		headRot = dt > 0.0f ? slerp(headRot, lean, 1.0f - std::exp(-4.0f * dt)) : lean;
		view.rot = normalize((look > 0.001f || std::fabs(glance.x) + std::fabs(glance.y) > 0.02f ? aimRot : p.rot) * headRot);
		lowered = damp(lowered, down ? 1.0f : 0.0f, 9.0f, dt); // eyes down to the instruments
		// Eyes a little below the line of flight, so that the top of the panel is in the picture; straight along it while looking elsewhere.
		const float rest = 0.15f * (1.0f - smooth01(look)) * (1.0f - saturate((std::fabs(glance.x) + std::fabs(glance.y)) * 3.0f));
		view.rot = normalize(view.rot * bodyRotation(-lerpf(rest, 0.60f, lowered), 0.0f, 0.0f));
		view.fov = lerpf(1.18f, 1.28f, zoom);
	} else if (mode == ViewMode::Wing) { // alongside; the look-around stick walks round the aircraft
		const Quat around = lag * yawRotation(glance.x * 2.8f);
		view.pos = p.pos + around.rotate(Vec3(size * 0.75f, size * 1.75f, size * (0.42f + glance.y * 1.2f))) + lag.rotate(sway) * (size * 0.4f);
		view.rot = lookRotation(p.pos + lag.rotate(Vec3(size * 0.10f, 0.0f, 0.0f)) - view.pos, lerp(kUp, lag.up(), 0.6f));
		view.fov = 0.92f;
	} else if (mode == ViewMode::Flyby) { // waits beside the path ahead, zooms after the aircraft, then moves on
		shotTime -= dt;
		const float gone = dot(p.pos - shotPos, p.forward());
		if (shotTime <= 0.0f || gone > 480.0f || distance(p.pos, shotPos) > 1400.0f) {
			shot = 1 - (shot & 1);
			shotTime = 7.0f;
			shotPos = p.pos + p.vel * 1.2f + p.rot.right() * (shot ? 34.0f : -40.0f) + Vec3(0.0f, 0.0f, shot ? 9.0f : -10.0f);
		}
		view.pos = shotPos;
		view.rot = lookRotation(p.pos - view.pos);
		view.fov = clampf(2.0f * std::atan(size * 1.5f / std::max(distance(p.pos, view.pos), 1.0f)), 0.12f, 0.95f); // the aircraft keeps its size
	} else if (mode == ViewMode::Track) { // the aircraft in front, its target beyond it
		const Vec3 aim = target && !target->gone ? normalize(target->aim() - p.pos, p.forward()) : p.forward();
		const Quat to = lookRotation(aim, lerp(kUp, lag.up(), 0.25f));
		trackRot = dt > 0.0f ? slerp(trackRot, to, 1.0f - std::exp(-5.0f * dt)) : to;
		view.pos = p.pos + trackRot.rotate(Vec3(-size * 2.5f, size * 0.55f, size * 0.60f));
		view.rot = lookRotation(p.pos + trackRot.rotate(Vec3(size * 9.0f, 0.0f, size * 0.3f)) - view.pos, trackRot.up());
		view.fov = 0.90f;
	} else {
		const float dist = size * (mode == ViewMode::Far ? 3.6f : 2.15f) + zoom * size * 0.35f - (p.highG ? size * 0.25f : 0.0f) + surge * size * 0.30f;
		view.pos = p.pos + aimRot.rotate(Vec3(-dist, 0.0f, dist * 0.235f) + sway * (size * 0.42f));
		// Look past the aircraft so that it sits low in the frame and the gunsight stays clear.
		const Vec3 ahead = p.pos + aimRot.forward() * (size * 14.0f) + aimRot.up() * (size * 0.8f);
		view.rot = lookRotation(ahead - view.pos, aimRot.up());
		view.fov = lerpf(0.96f, 1.16f, zoom);
	}
	if (glide > 0.0f) {
		glide = std::max(0.0f, glide - dt);
		const float t = smooth01(glide / glideLength);
		view.pos = lerp(view.pos, p.pos + p.rot.rotate(glideFrom), t);
		view.rot = slerp(view.rot, normalize(p.rot * glideRot), t);
		view.fov = lerpf(view.fov, glideFov, t);
	}
	if (intro > 0.0f) { // start in front of the aircraft and swing round behind it
		intro = std::max(0.0f, intro - dt);
		const float t = smooth01(intro / introLength);
		const float yaw = t * 2.6f;
		const Vec3 around = p.rot.rotate(yawRotation(yaw).rotate(Vec3(-size * lerpf(2.15f, 1.7f, t), 0.0f, size * lerpf(0.5f, 0.25f, t))));
		view.pos = lerp(view.pos, p.pos + around, saturate(t * 3.0f));
		view.rot = slerp(view.rot, lookRotation(p.pos - view.pos), saturate(t * 3.0f));
	}
	if (mode != ViewMode::Nose) keepAboveGround(w);
	applyShake(dt);
}

void CameraRig::orbit(const Vec3& centre, float radius, float height, float dt, float speed) {
	orbitAngle += speed * dt;
	view.pos = centre + Vec3(std::cos(orbitAngle) * radius, std::sin(orbitAngle) * radius, height);
	view.rot = lookRotation(centre - view.pos);
	view.fov = 0.8f;
	applyShake(dt);
}

void CameraRig::showreel(const World& w, float dt) {
	if (!w.hasPlayer()) return;
	const Unit& p = w.player();
	const float size = modelLength(w);
	shotTime -= dt;
	if (shotTime <= 0.0f) {
		shot = (shot + 1) % 4;
		shotTime = shot == 1 ? 6.5f : 9.0f;
		shotPos = p.pos + p.forward() * 620.0f + p.rot.right() * 46.0f + Vec3(0.0f, 0.0f, 8.0f);
		lag = p.rot;
	}
	lag = slerp(lag, p.rot, 1.0f - std::exp(-3.0f * dt));
	switch (shot) {
	case 0: // off the wing
		view.pos = p.pos + lag.rotate(Vec3(size * 0.6f, size * 1.9f, size * 0.35f));
		view.rot = lookRotation(p.pos + lag.rotate(Vec3(-size * 0.2f, 0.0f, 0.0f)) - view.pos, lerp(kUp, lag.up(), 0.5f));
		view.fov = 0.85f;
		break;
	case 1: // let it fly past
		view.pos = shotPos;
		view.rot = lookRotation(p.pos - view.pos);
		view.fov = lerpf(0.9f, 0.16f, saturate((distance(p.pos, view.pos) - 60.0f) / 900.0f));
		break;
	case 2: // low behind
		view.pos = p.pos + lag.rotate(Vec3(-size * 2.0f, -size * 0.7f, -size * 0.15f));
		view.rot = lookRotation(p.pos + p.forward() * size * 3.0f - view.pos, lag.up());
		view.fov = 1.0f;
		break;
	default: // ahead, looking back
		view.pos = p.pos + lag.rotate(Vec3(size * 2.4f, -size * 0.9f, size * 0.5f));
		view.rot = lookRotation(p.pos - view.pos, lerp(kUp, lag.up(), 0.4f));
		view.fov = 0.8f;
		break;
	}
	keepAboveGround(w);
	applyShake(dt);
}

} // namespace sg
