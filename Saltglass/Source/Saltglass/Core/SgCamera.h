// The view, and the rig that follows the player.
#pragma once

#include "SgWorld.h"

namespace sg {

struct CameraView {
	Vec3 pos;
	Quat rot;
	float fov = 1.0f;    // vertical, radians
	float aspect = 1.78f;

	// Position on screen: x right and y down, both -1..1 at the edges. False when behind the camera.
	bool project(const Vec3& p, Vec2& at, float* depth = nullptr) const {
		const Vec3 v = rot.unrotate(p - pos);
		const float t = std::tan(fov * 0.5f), d = std::max(std::fabs(v.x), 0.01f);
		at = Vec2(v.y / (d * t * aspect), -v.z / (d * t));
		if (depth) *depth = v.x;
		return v.x > 0.5f;
	}
};

// Chase and Far follow behind, Nose is the pilot's own view, Wing flies alongside, Flyby waits ahead and lets
// the aircraft pass, Track looks over the aircraft at its target.
enum class ViewMode : uint8_t { Chase = 0, Far, Nose, Wing, Flyby, Track, Count };

class CameraRig {
public:
	CameraView view;
	ViewMode mode = ViewMode::Chase;
	bool shakeOn = true;

	void change(ViewMode m);                       // glides over to another view
	void swap() { change(mode == ViewMode::Nose ? outside : ViewMode::Nose); } // into the cockpit, or back out
	bool seated() const { return mode == ViewMode::Nose && glide <= 0.0f && intro <= 0.0f; } // the eye is in the pilot's place
	bool atInstruments() const { return mode == ViewMode::Nose && lowered > 0.4f; }
	void snap(const World& w);                     // jump straight behind the player
	void swingIn(float seconds) { intro = introLength = seconds; }
	void shake(float amount) { trauma = std::min(1.0f, trauma + amount); }
	// lookTarget: unit to keep in view, or -1. glance: extra look-around angles (yaw right, pitch up).
	void follow(const World& w, float dt, int lookTarget, const Vec2& glance, bool down = false);
	// Slow orbit around a point, for wrecks and finished sorties.
	void orbit(const Vec3& centre, float radius, float height, float dt, float speed = 0.12f);
	// Title screen: a sequence of outside views of the player's aircraft.
	void showreel(const World& w, float dt);

private:
	Quat lag;
	float trauma = 0.0f, clock = 0.0f, look = 0.0f, intro = 0.0f, introLength = 1.0f, orbitAngle = 0.0f, shotTime = 0.0f, zoom = 0.0f;
	int shot = 0;
	ViewMode outside = ViewMode::Chase;
	float glide = 0.0f, glideLength = 1.0f; // seconds left of the change from one view to the next
	Vec3 glideFrom;                         // relative to the aircraft and its heading
	Quat glideRot;
	float glideFov = 1.0f;
	bool gliding = false;
	Quat headRot, trackRot;
	float lowered = 0.0f;                   // 1: the pilot looks down at the instruments
	Vec3 sway, head;                        // the camera and the pilot's head swing behind the movement of the aircraft
	float surge = 0.0f, lastSpeed = 0.0f;
	Quat lookRot;
	Vec3 shotPos;
	void applyShake(float dt);
	void keepAboveGround(const World& w);
};

} // namespace sg
