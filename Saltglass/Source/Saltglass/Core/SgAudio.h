// All sound is synthesised: effects, engines, alarms, radio murmur and an original score that follows
// the fight. The game thread sends commands through a lock-free queue; render() runs on the audio thread.
#pragma once

#include <array>
#include <atomic>
#include <vector>

#include "SgMath.h"

namespace sg {

enum class Sfx : uint8_t {
	Move = 0, Pick, Back, Start,
	Gun, Dart, Lance, Bomb, Arc, Shell,
	Boom, BigBoom, HugeBoom, Hit, Hurt, Flare, Flak, Splash, Thunder,
	Locked, Evaded, Kill, Goal, RadioOn, Fail, Won,
	// Percussion used by the score
	Kick, Dum, Tek, Snare, Hat, Crash,
	Count
};

// Everything continuous, sent once per frame.
struct SoundState {
	float engine = 0.0f, boost = 0.0f, speed = 0.0f, strain = 0.0f; // 0..1, engine 0 = off
	float rain = 0.0f, storm = 0.0f;
	float missile = 0.0f; // 0 none, otherwise closeness 0..1
	float lock = 0.0f;    // 0 none, below 1 tracking, 1 locked
	bool gun = false, stall = false, pullUp = false, muffled = false;
	int voice = 0;        // Speaker currently talking
	int track = 0;        // 0 menus, 1 battle, 2 stealth, 3 duel, 4 finale
	float tension = 0.0f; // 0..1, how many layers of the score play
	float music = 0.7f, effects = 0.8f;
};

class Audio {
public:
	Audio();
	~Audio();
	Audio(const Audio&) = delete;
	Audio& operator=(const Audio&) = delete;

	// Builds the sound bank. Call once, before the first render.
	void prepare(int sampleRate);
	bool ready() const { return prepared.load(std::memory_order_acquire); }

	// Game thread
	void play(Sfx s, float gain = 1.0f, float pan = 0.0f, float pitch = 1.0f, float delay = 0.0f);
	void setState(const SoundState& s);

	// Audio thread: interleaved stereo, overwrites the buffer.
	void render(float* out, int frames);

private:
	struct Engine;
	struct Command {
		bool isState = false;
		Sfx sfx = Sfx::Move;
		float gain = 1.0f, pan = 0.0f, pitch = 1.0f, delay = 0.0f;
		SoundState state;
	};
	static constexpr uint32_t kQueue = 512;
	std::array<Command, kQueue> queue;
	std::atomic<uint32_t> head{0}, tail{0};
	std::atomic<bool> prepared{false};
	Engine* engine = nullptr;
	void push(const Command& c);
};

} // namespace sg
