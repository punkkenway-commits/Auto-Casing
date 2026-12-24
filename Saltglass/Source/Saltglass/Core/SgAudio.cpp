#include "SgAudio.h"

namespace sg {

namespace {

constexpr float kBankRate = 44100.0f;

struct NoiseGen {
	uint32_t s = 0x1234567U;
	float next() {
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		return static_cast<float>(static_cast<int32_t>(s)) * (1.0f / 2147483648.0f);
	}
};

// State-variable filter, stable up to a quarter of the sample rate.
struct Svf {
	float lo = 0.0f, band = 0.0f;
	void run(float in, float cutoff, float rate, float q) {
		const float f = 2.0f * std::sin(kPi * clampf(cutoff / rate, 0.0002f, 0.24f));
		for (int i = 0; i < 2; ++i) {
			lo += f * 0.5f * band;
			const float hi = in - lo - q * band;
			band += f * 0.5f * hi;
		}
	}
};

struct OnePole {
	float z = 0.0f;
	float low(float in, float k) { z += (in - z) * k; return z; }
};
float poleFor(float cutoff, float rate) { return 1.0f - std::exp(-kTau * cutoff / rate); }

float softClip(float v) { return v / (1.0f + std::fabs(v)); }
float limiter(float v) { // straight through up to 0.6, then bends towards 1
	const float a = std::fabs(v);
	return a <= 0.6f ? v : signf(v) * (0.6f + 0.4f * std::tanh((a - 0.6f) / 0.4f));
}

// ---- Sound bank --------------------------------------------------------------------------------

struct Maker {
	std::vector<float> buf;
	NoiseGen rnd;
	explicit Maker(float seconds, uint32_t seed) : buf(static_cast<size_t>(seconds * kBankRate), 0.0f) { rnd.s = hash32(seed) | 1U; }
	float len() const { return static_cast<float>(buf.size()) / kBankRate; }

	template <typename Fn> void mix(Fn&& fn) {
		for (size_t i = 0; i < buf.size(); ++i) buf[i] += fn(static_cast<float>(i) / kBankRate);
	}
	// Filtered noise whose cutoff slides from c0 to c1.
	void hiss(float amp, float attack, float decay, float c0, float c1, float sweep, float q = 1.0f, bool band = false, float start = 0.0f) {
		Svf f;
		mix([&](float t) {
			t -= start;
			const float n = rnd.next();
			if (t < 0.0f) return 0.0f;
			f.run(n, c1 + (c0 - c1) * std::exp(-t / sweep), kBankRate, q);
			return (band ? f.band : f.lo) * amp * (1.0f - std::exp(-t / attack)) * std::exp(-t / decay);
		});
	}
	void tone(float amp, float f0, float f1, float sweep, float attack, float decay, float start = 0.0f, float fm = 0.0f, float ratio = 1.41f) {
		float ph = 0.0f, mp = 0.0f;
		mix([&](float t) {
			t -= start;
			if (t < 0.0f) return 0.0f;
			const float f = f1 + (f0 - f1) * std::exp(-t / sweep);
			ph += f / kBankRate;
			mp += f * ratio / kBankRate;
			return std::sin(kTau * ph + fm * std::exp(-t / (decay * 0.6f)) * std::sin(kTau * mp)) * amp * (1.0f - std::exp(-t / attack)) * std::exp(-t / decay);
		});
	}
	void crackle(float amp, float rate, float decay, float cutoff) {
		Svf f;
		float hold = 0.0f;
		mix([&](float t) {
			if (rnd.next() * 0.5f + 0.5f < rate / kBankRate) hold = rnd.next();
			hold *= 0.93f;
			f.run(hold, cutoff, kBankRate, 0.8f);
			return f.lo * amp * std::exp(-t / decay);
		});
	}
	void drive(float k) { for (float& v : buf) v = std::tanh(v * k); }
	void finish(float peak) {
		float m = 1e-6f;
		for (const float v : buf) m = std::max(m, std::fabs(v));
		const size_t fade = std::min(buf.size() / 4, static_cast<size_t>(0.02f * kBankRate));
		for (size_t i = 0; i < buf.size(); ++i) {
			float g = peak / m;
			if (buf.size() - i < fade) g *= static_cast<float>(buf.size() - i) / static_cast<float>(fade);
			buf[i] *= g;
		}
	}
};

std::vector<float> makeSound(Sfx s) {
	const uint32_t seed = 40U + static_cast<uint32_t>(s);
	auto done = [](Maker& m, float peak) { m.finish(peak); return m.buf; };
	switch (s) {
	case Sfx::Move: { Maker m(0.07f, seed); m.tone(1.0f, 1900.0f, 1500.0f, 0.01f, 0.001f, 0.012f); m.hiss(0.3f, 0.001f, 0.006f, 5000.0f, 3000.0f, 0.02f); return done(m, 0.22f); }
	case Sfx::Pick: { Maker m(0.5f, seed); m.tone(1.0f, 880.0f, 880.0f, 1.0f, 0.002f, 0.10f, 0.0f, 1.4f, 2.76f); m.tone(0.8f, 1318.5f, 1318.5f, 1.0f, 0.002f, 0.13f, 0.06f, 1.2f, 2.76f); return done(m, 0.32f); }
	case Sfx::Back: { Maker m(0.3f, seed); m.tone(1.0f, 660.0f, 440.0f, 0.05f, 0.002f, 0.07f, 0.0f, 0.8f, 2.0f); return done(m, 0.28f); }
	case Sfx::Start: {
		Maker m(2.2f, seed);
		const float notes[4] = {293.7f, 440.0f, 587.3f, 880.0f};
		for (int i = 0; i < 4; ++i) m.tone(0.7f, notes[i], notes[i], 1.0f, 0.004f, 0.55f, 0.09f * static_cast<float>(i), 1.6f, 2.76f);
		m.hiss(0.5f, 0.35f, 0.5f, 400.0f, 5200.0f, 0.5f, 0.6f, true);
		return done(m, 0.5f);
	}
	case Sfx::Gun: { Maker m(0.16f, seed); m.hiss(1.0f, 0.0008f, 0.022f, 5200.0f, 900.0f, 0.02f); m.tone(0.9f, 190.0f, 90.0f, 0.02f, 0.001f, 0.03f); m.drive(1.6f); return done(m, 0.55f); }
	case Sfx::Dart: {
		Maker m(1.5f, seed);
		m.tone(0.8f, 210.0f, 70.0f, 0.03f, 0.001f, 0.05f);
		m.hiss(1.0f, 0.02f, 0.42f, 5200.0f, 700.0f, 0.35f, 0.7f, true);
		m.hiss(0.7f, 0.01f, 0.30f, 900.0f, 240.0f, 0.3f);
		m.drive(1.4f);
		return done(m, 0.6f);
	}
	case Sfx::Lance: {
		Maker m(2.0f, seed);
		m.tone(1.0f, 150.0f, 42.0f, 0.05f, 0.001f, 0.16f);
		m.hiss(1.0f, 0.004f, 0.55f, 7000.0f, 500.0f, 0.3f, 0.6f, true);
		m.hiss(0.8f, 0.01f, 0.5f, 700.0f, 160.0f, 0.4f);
		m.drive(1.8f);
		return done(m, 0.68f);
	}
	case Sfx::Bomb: { Maker m(1.0f, seed); m.tone(0.9f, 170.0f, 95.0f, 0.02f, 0.001f, 0.06f, 0.0f, 1.8f, 3.1f); m.tone(0.35f, 1150.0f, 640.0f, 0.8f, 0.12f, 0.6f); m.hiss(0.3f, 0.05f, 0.4f, 1800.0f, 900.0f, 0.5f, 0.6f, true); return done(m, 0.5f); }
	case Sfx::Arc: {
		Maker m(1.1f, seed);
		float ph = 0.0f;
		m.mix([&](float t) {
			ph += (118.0f + 40.0f * std::sin(t * 47.0f)) / kBankRate;
			const float buzz = (fractf(ph) * 2.0f - 1.0f) * (0.6f + 0.4f * m.rnd.next());
			return buzz * std::exp(-t / 0.16f) * 0.8f;
		});
		m.crackle(6.0f, 900.0f, 0.3f, 7000.0f);
		m.hiss(1.0f, 0.001f, 0.05f, 9000.0f, 2000.0f, 0.05f);
		m.drive(1.8f);
		return done(m, 0.62f);
	}
	case Sfx::Shell: { Maker m(1.5f, seed); m.tone(1.2f, 120.0f, 34.0f, 0.06f, 0.001f, 0.30f); m.hiss(1.0f, 0.001f, 0.25f, 2600.0f, 180.0f, 0.10f); m.drive(2.2f); return done(m, 0.75f); }
	case Sfx::Boom:
	case Sfx::BigBoom:
	case Sfx::HugeBoom: {
		const float k = s == Sfx::Boom ? 1.0f : (s == Sfx::BigBoom ? 1.8f : 3.4f);
		Maker m(1.7f * k, seed);
		m.tone(1.3f, 130.0f / std::sqrt(k), 30.0f, 0.07f * k, 0.001f, 0.32f * k);
		m.hiss(1.3f, 0.002f, 0.30f * k, 4200.0f, 150.0f, 0.13f * k);
		m.hiss(0.6f, 0.05f * k, 0.5f * k, 500.0f, 90.0f, 0.5f * k);
		m.crackle(3.0f, 160.0f, 0.5f * k, 2600.0f);
		if (s == Sfx::HugeBoom)
			for (int i = 1; i < 6; ++i) m.hiss(0.9f, 0.004f, 0.5f, 2600.0f, 120.0f, 0.2f, 1.0f, false, 0.32f * static_cast<float>(i) + 0.1f * m.rnd.next());
		m.drive(2.0f);
		return done(m, s == Sfx::Boom ? 0.72f : (s == Sfx::BigBoom ? 0.85f : 0.95f));
	}
	case Sfx::Hit: { Maker m(0.12f, seed); m.tone(1.0f, 2350.0f, 2100.0f, 0.02f, 0.0005f, 0.018f, 0.0f, 2.2f, 1.53f); m.hiss(0.6f, 0.0005f, 0.01f, 8000.0f, 4000.0f, 0.02f); return done(m, 0.34f); }
	case Sfx::Hurt: {
		Maker m(0.9f, seed);
		const float partials[5] = {174.0f, 283.0f, 431.0f, 607.0f, 911.0f};
		for (int i = 0; i < 5; ++i) m.tone(0.8f / (1.0f + 0.5f * static_cast<float>(i)), partials[i], partials[i] * 0.98f, 0.2f, 0.0008f, 0.22f / (1.0f + 0.4f * static_cast<float>(i)));
		m.hiss(1.2f, 0.0008f, 0.07f, 3600.0f, 300.0f, 0.05f);
		m.tone(1.1f, 95.0f, 45.0f, 0.05f, 0.001f, 0.14f);
		m.drive(1.8f);
		return done(m, 0.72f);
	}
	case Sfx::Flare: { Maker m(1.2f, seed); m.hiss(0.8f, 0.004f, 0.35f, 9000.0f, 3000.0f, 0.4f, 0.8f, true); m.crackle(4.0f, 260.0f, 0.5f, 6000.0f); for (int i = 0; i < 4; ++i) m.tone(0.7f, 260.0f, 120.0f, 0.02f, 0.001f, 0.035f, 0.07f * static_cast<float>(i)); return done(m, 0.5f); }
	case Sfx::Flak: { Maker m(0.8f, seed); m.tone(1.1f, 115.0f, 50.0f, 0.04f, 0.001f, 0.11f); m.hiss(1.0f, 0.001f, 0.13f, 1500.0f, 220.0f, 0.06f); m.drive(1.6f); return done(m, 0.6f); }
	case Sfx::Splash: { Maker m(1.1f, seed); m.hiss(1.0f, 0.03f, 0.28f, 3200.0f, 700.0f, 0.3f, 0.7f, true); m.hiss(0.5f, 0.02f, 0.4f, 500.0f, 200.0f, 0.2f); return done(m, 0.45f); }
	case Sfx::Thunder: {
		Maker m(5.0f, seed);
		m.hiss(0.9f, 0.002f, 0.16f, 6000.0f, 600.0f, 0.08f);
		OnePole slow;
		Svf f;
		m.mix([&](float t) {
			const float wob = slow.low(std::fabs(m.rnd.next()), 0.0006f) * 2.0f;
			f.run(m.rnd.next(), 90.0f + 240.0f * std::exp(-t / 0.8f), kBankRate, 0.7f);
			return f.lo * (0.4f + wob) * 3.0f * (1.0f - std::exp(-t / 0.05f)) * std::exp(-t / 1.4f);
		});
		m.drive(1.6f);
		return done(m, 0.8f);
	}
	case Sfx::Locked: { Maker m(0.22f, seed); m.tone(1.0f, 1568.0f, 1568.0f, 1.0f, 0.002f, 0.05f); m.tone(1.0f, 2093.0f, 2093.0f, 1.0f, 0.002f, 0.06f, 0.05f); return done(m, 0.26f); }
	case Sfx::Evaded: { Maker m(0.6f, seed); m.tone(1.0f, 1400.0f, 700.0f, 0.16f, 0.01f, 0.13f); m.hiss(0.7f, 0.02f, 0.16f, 5000.0f, 1200.0f, 0.15f, 0.7f, true); return done(m, 0.32f); }
	case Sfx::Kill: { Maker m(0.9f, seed); m.tone(0.9f, 587.3f, 587.3f, 1.0f, 0.002f, 0.20f, 0.0f, 1.8f, 2.76f); m.tone(0.8f, 880.0f, 880.0f, 1.0f, 0.002f, 0.24f, 0.07f, 1.5f, 2.76f); return done(m, 0.38f); }
	case Sfx::Goal: {
		Maker m(1.9f, seed);
		const float notes[4] = {440.0f, 587.3f, 523.3f, 659.3f};
		for (int i = 0; i < 4; ++i) m.tone(0.8f, notes[i], notes[i], 1.0f, 0.003f, i == 3 ? 0.6f : 0.22f, 0.13f * static_cast<float>(i), 1.5f, 2.76f);
		return done(m, 0.42f);
	}
	case Sfx::RadioOn: { Maker m(0.16f, seed); m.hiss(1.0f, 0.001f, 0.03f, 2400.0f, 1700.0f, 0.05f, 0.4f, true); m.tone(0.35f, 1180.0f, 1180.0f, 1.0f, 0.001f, 0.03f, 0.02f); return done(m, 0.22f); }
	case Sfx::Fail: {
		Maker m(3.0f, seed);
		const float notes[3] = {293.7f, 277.2f, 220.0f};
		for (int i = 0; i < 3; ++i) { m.tone(0.8f, notes[i], notes[i], 1.0f, 0.02f, 0.7f, 0.42f * static_cast<float>(i), 1.0f, 2.0f); m.tone(0.6f, notes[i] * 0.5f, notes[i] * 0.5f, 1.0f, 0.02f, 0.8f, 0.42f * static_cast<float>(i)); }
		return done(m, 0.5f);
	}
	case Sfx::Won: {
		Maker m(3.6f, seed);
		const float notes[6] = {293.7f, 440.0f, 587.3f, 659.3f, 740.0f, 880.0f};
		for (int i = 0; i < 6; ++i) m.tone(0.7f, notes[i], notes[i], 1.0f, 0.004f, i > 3 ? 1.1f : 0.4f, 0.16f * static_cast<float>(i), 1.5f, 2.76f);
		m.tone(0.6f, 146.8f, 146.8f, 1.0f, 0.05f, 1.4f);
		return done(m, 0.5f);
	}
	case Sfx::Kick: { Maker m(0.45f, seed); m.tone(1.0f, 150.0f, 46.0f, 0.03f, 0.001f, 0.13f); m.hiss(0.25f, 0.0005f, 0.006f, 6000.0f, 2000.0f, 0.01f); m.drive(1.5f); return done(m, 0.8f); }
	case Sfx::Dum: { Maker m(0.6f, seed); m.tone(1.0f, 118.0f, 84.0f, 0.05f, 0.001f, 0.17f, 0.0f, 0.5f, 1.59f); m.hiss(0.25f, 0.001f, 0.03f, 1500.0f, 500.0f, 0.03f); return done(m, 0.7f); }
	case Sfx::Tek: { Maker m(0.22f, seed); m.tone(0.6f, 610.0f, 540.0f, 0.02f, 0.0006f, 0.035f, 0.0f, 1.2f, 1.59f); m.hiss(1.0f, 0.0006f, 0.03f, 6500.0f, 2600.0f, 0.03f, 0.6f, true); return done(m, 0.5f); }
	case Sfx::Snare: { Maker m(0.4f, seed); m.tone(0.5f, 230.0f, 180.0f, 0.02f, 0.001f, 0.06f); m.hiss(1.0f, 0.0008f, 0.09f, 7000.0f, 3000.0f, 0.06f, 0.6f, true); m.drive(1.3f); return done(m, 0.6f); }
	case Sfx::Hat: { Maker m(0.09f, seed); m.hiss(1.0f, 0.0005f, 0.018f, 10000.0f, 9000.0f, 0.1f, 0.5f, true); return done(m, 0.32f); }
	case Sfx::Crash: { Maker m(2.6f, seed); m.hiss(1.0f, 0.002f, 0.7f, 9500.0f, 5000.0f, 0.8f, 0.6f, true); m.tone(0.12f, 3170.0f, 3170.0f, 1.0f, 0.002f, 0.5f, 0.0f, 3.0f, 1.71f); return done(m, 0.42f); }
	case Sfx::Count: break;
	}
	return std::vector<float>(64, 0.0f);
}

// ---- Score ---------------------------------------------------------------------------------------
// Everything below is written for this game. Pitches are scale degrees; 7 is one octave up.

constexpr int kRest = -99;
struct Tune { int8_t bar, step, degree, length; };

struct Track {
	float bpm;
	int root;               // MIDI note of degree 0
	int scale[7];
	int chords[8];          // one per bar
	int pluck[2][16];       // chord tones, alternating bars
	const char* bass;       // 16 steps: r root, f fifth, o octave, . rest
	const char* kick;
	const char* dum;
	const char* tek;
	const char* snare;
	const char* hat;
	const Tune* tune;
	int tuneNotes;
	float padCut, swell;
	bool brass;             // lead played by brass instead of the reed flute
};

// "Nine years of unpaid sky" - the theme of the Perennial.
const Tune kTheme[] = {
	{0, 0, 4, 6}, {0, 6, 5, 2}, {0, 8, 4, 4}, {0, 12, 2, 4}, {1, 0, 3, 8}, {1, 8, 2, 4}, {1, 12, 3, 4}, {2, 0, 4, 10}, {2, 10, 7, 6}, {3, 0, 6, 8}, {3, 8, 4, 8},
	{4, 0, 7, 6}, {4, 6, 8, 2}, {4, 8, 9, 8}, {5, 0, 8, 4}, {5, 4, 7, 4}, {5, 8, 5, 8}, {6, 0, 7, 6}, {6, 6, 5, 2}, {6, 8, 4, 4}, {6, 12, 3, 4}, {7, 0, 4, 14},
};
const Tune kBattle[] = {
	{0, 0, 4, 3}, {0, 3, 4, 3}, {0, 6, 7, 6}, {0, 12, 6, 2}, {0, 14, 7, 2}, {1, 0, 8, 6}, {1, 6, 7, 2}, {1, 8, 4, 8}, {2, 0, 5, 3}, {2, 3, 5, 3}, {2, 6, 9, 6}, {2, 12, 8, 4}, {3, 0, 6, 8}, {3, 8, 8, 8},
	{4, 0, 9, 3}, {4, 3, 8, 3}, {4, 6, 7, 6}, {4, 12, 4, 4}, {5, 0, 6, 6}, {5, 6, 4, 2}, {5, 8, 9, 8}, {6, 0, 10, 4}, {6, 4, 9, 4}, {6, 8, 7, 4}, {6, 12, 5, 4}, {7, 0, 8, 6}, {7, 6, 7, 2}, {7, 8, 8, 8},
};
const Tune kStealth[] = {
	{1, 8, 7, 3}, {1, 11, 8, 2}, {1, 13, 7, 3}, {3, 8, 4, 3}, {3, 11, 5, 2}, {3, 13, 4, 3}, {5, 4, 9, 4}, {5, 8, 8, 4}, {5, 12, 7, 4}, {7, 0, 5, 6}, {7, 6, 4, 2}, {7, 8, 2, 8},
};
const Tune kDuel[] = {
	{0, 0, 7, 1}, {0, 1, 8, 1}, {0, 2, 9, 2}, {0, 4, 8, 2}, {0, 6, 7, 4}, {0, 10, 5, 2}, {0, 12, 4, 4}, {1, 0, 5, 1}, {1, 1, 7, 1}, {1, 2, 8, 6}, {1, 8, 7, 2}, {1, 10, 5, 2}, {1, 12, 4, 4},
	{2, 0, 9, 1}, {2, 1, 10, 1}, {2, 2, 11, 4}, {2, 6, 10, 2}, {2, 8, 9, 4}, {2, 12, 8, 4}, {3, 0, 7, 12}, {4, 0, 11, 2}, {4, 2, 10, 2}, {4, 4, 9, 2}, {4, 6, 8, 2}, {4, 8, 9, 4}, {4, 12, 7, 4},
	{5, 0, 8, 3}, {5, 3, 7, 3}, {5, 6, 5, 2}, {5, 8, 4, 8}, {6, 0, 7, 2}, {6, 2, 8, 2}, {6, 4, 9, 4}, {6, 8, 11, 4}, {6, 12, 12, 4}, {7, 0, 11, 14},
};

const Track kTracks[5] = {
	// Menus: the theme over slow strings
	{74.0f, 50, {0, 2, 3, 5, 7, 8, 10}, {0, 5, 2, 6, 0, 3, 5, 4},
		{{0, kRest, 2, kRest, 4, kRest, 3, kRest, 5, kRest, 3, kRest, 2, kRest, 1, kRest}, {0, kRest, 1, kRest, 3, kRest, 4, kRest, 2, kRest, kRest, kRest, 1, kRest, 2, kRest}},
		"r...............", "................", "d.......d.......", "......t.......t.", "................", "................", kTheme, static_cast<int>(sizeof(kTheme) / sizeof(Tune)), 950.0f, 1.0f, false},
	// Battle
	{138.0f, 50, {0, 2, 3, 5, 7, 8, 10}, {0, 0, 5, 6, 0, 2, 3, 4},
		{{0, 2, 1, 2, 3, 2, 1, 2, 0, 2, 1, 2, 4, 3, 2, 1}, {0, 2, 1, 2, 3, 2, 1, 2, 5, 4, 3, 2, 4, 3, 2, 1}},
		"r.rr.rr.r.rr.rof", "x...x...x...x...", "d.....d...d.....", "..t.t...t...t.tt", "....x.......x..x", "x.xxx.xxx.xxx.xx", kBattle, static_cast<int>(sizeof(kBattle) / sizeof(Tune)), 1500.0f, 0.8f, false},
	// Stealth: a drone with a low string figure
	{112.0f, 50, {0, 1, 4, 5, 7, 8, 10}, {0, 0, 1, 0, 0, 3, 1, 0},
		{{0, kRest, kRest, 1, kRest, kRest, 0, kRest, 2, kRest, kRest, 1, kRest, 0, kRest, kRest}, {0, kRest, kRest, 1, kRest, kRest, 3, kRest, 2, kRest, 1, kRest, 0, kRest, kRest, kRest}},
		"r.....r.r.....f.", "x.......x.......", "d.....d.d.......", "...t......t.t...", "............x...", "..x...x...x...x.", kStealth, static_cast<int>(sizeof(kStealth) / sizeof(Tune)), 620.0f, 0.9f, false},
	// Duel
	{152.0f, 50, {0, 1, 4, 5, 7, 8, 10}, {0, 1, 0, 6, 0, 3, 1, 0},
		{{0, 1, 2, 3, 2, 1, 0, 2, 3, 2, 4, 3, 2, 1, 2, 1}, {0, 1, 2, 3, 4, 3, 2, 1, 5, 4, 3, 2, 3, 2, 1, 0}},
		"rrorrrorrrorrfof", "x..x..x.x..x..x.", "d..d..d...d.d...", ".t..t..t.t.t..tt", "....x.......x.x.", "xxxxxxxxxxxxxxxx", kDuel, static_cast<int>(sizeof(kDuel) / sizeof(Tune)), 1800.0f, 0.7f, true},
	// Finale: the theme again, in the major
	{104.0f, 50, {0, 2, 4, 5, 7, 9, 11}, {0, 4, 5, 3, 0, 2, 3, 4},
		{{0, 2, 4, 5, 4, 2, 3, 2, 0, 2, 4, 5, 7, 5, 4, 2}, {0, 2, 3, 5, 4, 2, 3, 2, 0, 2, 4, 5, 4, 3, 2, 1}},
		"r..rr..rr..rr.of", "x.....x.x.....x.", "d.....d...d...d.", "..t.t..tt..tt.tt", "....x.......x...", "x.x.x.x.x.x.x.xx", kTheme, static_cast<int>(sizeof(kTheme) / sizeof(Tune)), 1700.0f, 1.0f, true},
};

enum class Inst : uint8_t { Pad, Bass, String, Flute, Brass };

float midiHz(float n) { return 440.0f * std::exp2((n - 69.0f) / 12.0f); }

float blep(float t, float dt) { // rounds off the step of a sawtooth
	if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
	if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
	return 0.0f;
}
float sawStep(float& ph, float inc) {
	ph += inc;
	if (ph >= 1.0f) ph -= 1.0f;
	return 2.0f * ph - 1.0f - blep(ph, inc);
}

struct Synth {
	bool on = false;
	Inst inst = Inst::Pad;
	float ph[3] = {}, inc = 0.0f, gain = 0.0f, pan = 0.0f, env = 0.0f, lp1 = 0.0f, lp2 = 0.0f, cut = 1.0f, age = 0.0f, hold = 0.0f;
	float line[1200] = {}; // plucked string
	int lineLen = 0, linePos = 0;
};

struct Shot { // a playing sample
	bool on = false, musical = false;
	int sound = 0;
	float at = 0.0f, step = 1.0f, left = 0.0f, right = 0.0f, wait = 0.0f;
};

} // namespace

// ---- Mixer ---------------------------------------------------------------------------------------

struct Audio::Engine {
	float rate = 48000.0f;
	std::vector<std::vector<float>> bank;
	Shot shots[48];
	Synth synths[34];
	SoundState st;
	NoiseGen noise;

	// Smoothed state
	float engineLevel = 0.0f, boostLevel = 0.0f, speedLevel = 0.0f, strainLevel = 0.0f, rainLevel = 0.0f, stormLevel = 0.0f, gunLevel = 0.0f, musicLevel = 0.0f, effectsLevel = 0.0f, tension = 0.0f, duck = 1.0f, muffle = 0.0f;
	Svf engineLow, engineBand, boostLow, windBand, rainBand, stormBand, gunLow, voiceA, voiceB, voiceOut;
	OnePole masterL, masterR;
	float enginePh = 0.0f, enginePh2 = 0.0f, gunPh = 0.0f, gunEnv = 0.0f, alarmPh = 0.0f, alarmTone = 0.0f, lockPh = 0.0f, lockTone = 0.0f, stallPh = 0.0f, whoopPh = 0.0f, whoopTone = 0.0f, stormPh = 0.0f;
	float voicePh = 0.0f, syllable = 0.0f, syllableLen = 0.12f, f1 = 500.0f, f2 = 1500.0f, voiceEnv = 0.0f, voicePitch = 1.0f;
	bool voiced = false;

	// Sequencer
	int track = 0, bar = 0, step = 0, loop = 0;
	double samplesToStep = 0.0;
	float trackFade = 0.0f;

	// Echo and reverb
	std::vector<float> echoL, echoR;
	size_t echoPos = 0;
	std::vector<float> verb[4];
	size_t verbPos[4] = {};
	OnePole verbDamp[4];

	void init(int sampleRate) {
		rate = static_cast<float>(sampleRate);
		bank.clear();
		for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) bank.push_back(makeSound(static_cast<Sfx>(i)));
		echoL.assign(static_cast<size_t>(rate), 0.0f);
		echoR.assign(static_cast<size_t>(rate), 0.0f);
		const float ms[4] = {37.1f, 43.7f, 51.3f, 61.9f};
		for (int i = 0; i < 4; ++i) verb[i].assign(static_cast<size_t>(ms[i] * 0.001f * rate), 0.0f);
	}

	void start(Sfx s, float gain, float pan, float pitch, float delay, bool musical) {
		Shot* slot = nullptr;
		for (Shot& v : shots)
			if (!v.on) { slot = &v; break; }
		if (!slot) { // steal the voice closest to its end
			float best = -1.0f;
			for (Shot& v : shots) {
				const float k = v.at / static_cast<float>(bank[static_cast<size_t>(v.sound)].size());
				if (k > best) { best = k; slot = &v; }
			}
		}
		slot->on = true;
		slot->musical = musical;
		slot->sound = static_cast<int>(s);
		slot->at = 0.0f;
		slot->step = pitch * kBankRate / rate;
		slot->wait = delay * rate;
		const float a = (clampf(pan, -1.0f, 1.0f) + 1.0f) * kPi * 0.25f;
		slot->left = gain * std::cos(a) * 1.3f;
		slot->right = gain * std::sin(a) * 1.3f;
	}

	void note(Inst inst, float midi, float seconds, float gain, float pan, float cut) {
		Synth* slot = nullptr;
		for (Synth& v : synths)
			if (!v.on) { slot = &v; break; }
		if (!slot) {
			slot = &synths[0];
			for (Synth& v : synths)
				if (v.age - v.hold > slot->age - slot->hold) slot = &v;
		}
		Synth& v = *slot;
		v.on = true;
		v.inst = inst;
		v.inc = midiHz(midi) / rate;
		v.gain = gain;
		v.pan = pan;
		v.env = 0.0f;
		v.lp1 = v.lp2 = 0.0f;
		v.cut = cut;
		v.age = 0.0f;
		v.hold = seconds;
		for (float& p : v.ph) p = noise.next() * 0.5f + 0.5f;
		if (inst == Inst::String) {
			v.lineLen = std::max(8, std::min(1199, static_cast<int>(1.0f / v.inc)));
			v.linePos = 0;
			OnePole soft;
			for (int i = 0; i < v.lineLen; ++i) v.line[i] = soft.low(noise.next(), clampf(cut, 0.1f, 1.0f));
		}
	}

	static float degree(const Track& t, int d) {
		const int oct = d >= 0 ? d / 7 : -((6 - d) / 7);
		return static_cast<float>(t.root + t.scale[d - oct * 7] + 12 * oct);
	}

	void sequence() {
		const Track& t = kTracks[track];
		const float stepLen = 60.0f / t.bpm / 4.0f;
		const int chord = t.chords[bar];
		const float tn = track == 0 ? 0.35f : tension;
		const bool fill = bar == 7 && step >= 8;
		if (step == 0) { // strings hold the chord
			const float len = stepLen * 16.0f * 0.98f, g = 0.055f * t.swell;
			const int tones[4] = {chord, chord + 2, chord + 4, chord + (bar % 2 ? 6 : 8)};
			for (int i = 0; i < 4; ++i) note(Inst::Pad, degree(t, tones[i]) + (i == 0 ? 0.0f : 12.0f), len, g, (static_cast<float>(i) - 1.5f) * 0.45f, t.padCut * (0.8f + 0.7f * tn));
			if (bar == 0 && loop > 0 && tn > 0.35f && track != 0) start(Sfx::Crash, 0.30f, 0.15f, 1.0f, 0.0f, true);
		}
		if (tn > 0.12f && t.bass[step] != '.') {
			const float n = degree(t, chord) - 12.0f + (t.bass[step] == 'f' ? 7.0f : (t.bass[step] == 'o' ? 12.0f : 0.0f));
			note(Inst::Bass, n, track == 0 ? stepLen * 14.0f : stepLen * 0.9f, track == 0 ? 0.10f : 0.17f, 0.0f, 420.0f + 700.0f * tn);
		}
		const int pk = t.pluck[bar % 2][step];
		if (pk != kRest && (tn > 0.25f || step % 2 == 0)) {
			const int chordTone[8] = {0, 2, 4, 7, 9, 11, 14, 16};
			const float accent = step % 4 == 0 ? 1.0f : 0.72f;
			note(Inst::String, degree(t, chord + chordTone[pk]) + (track == 2 ? 0.0f : 12.0f), stepLen * 3.0f, 0.20f * accent, step % 2 ? 0.45f : -0.35f, 0.35f + 0.4f * tn);
		}
		if (tn > 0.45f || (track == 0 && loop % 2 == 1) || (track == 4 && tn > 0.2f)) {
			const bool resting = track != 0 && tn < 0.75f && loop % 2 == 1; // leave room now and then
			for (int i = 0; i < t.tuneNotes && !resting; ++i)
				if (t.tune[i].bar == bar && t.tune[i].step == step) note(t.brass ? Inst::Brass : Inst::Flute, degree(t, t.tune[i].degree) + 12.0f, stepLen * static_cast<float>(t.tune[i].length) * 0.96f, t.brass ? 0.085f : 0.12f, 0.1f, 1.0f);
		}
		const float human = 1.0f + noise.next() * 0.08f;
		if (tn > 0.2f && t.kick[step] == 'x') start(Sfx::Kick, 0.42f, 0.0f, 1.0f, 0.0f, true);
		if (tn > 0.15f && t.dum[step] == 'd') start(Sfx::Dum, (track == 0 ? 0.20f : 0.34f) * human, -0.25f, 1.0f, 0.0f, true);
		if (tn > 0.28f && t.tek[step] == 't') start(Sfx::Tek, (track == 0 ? 0.10f : 0.20f) * human, 0.35f, 1.0f + noise.next() * 0.03f, 0.0f, true);
		if (tn > 0.5f && (t.snare[step] == 'x' || fill)) start(Sfx::Snare, (fill ? 0.16f + 0.02f * static_cast<float>(step - 8) : 0.26f) * human, 0.05f, 1.0f, 0.0f, true);
		if (tn > 0.4f && t.hat[step] == 'x') start(Sfx::Hat, (step % 4 == 2 ? 0.20f : 0.12f) * human, -0.4f, 1.0f, 0.0f, true);
		if (++step == 16) {
			step = 0;
			if (++bar == 8) { bar = 0; ++loop; }
		}
	}

	float synth(Synth& v) {
		const float dt = 1.0f / rate;
		v.age += dt;
		const bool held = v.age < v.hold;
		switch (v.inst) {
		case Inst::Pad: {
			v.env += ((held ? 1.0f : 0.0f) - v.env) * dt * (held ? 2.4f : 1.6f);
			if (!held && v.env < 0.002f) v.on = false;
			const float s = sawStep(v.ph[0], v.inc * 1.0016f) + sawStep(v.ph[1], v.inc * 0.9985f) + 0.6f * sawStep(v.ph[2], v.inc * 0.5f);
			const float k = clampf(kTau * v.cut * (0.55f + 0.45f * v.env) / rate, 0.0f, 0.6f);
			v.lp1 += (s - v.lp1) * k;
			v.lp2 += (v.lp1 - v.lp2) * k;
			return v.lp2 * v.env * v.gain;
		}
		case Inst::Bass: {
			v.env = held ? std::min(1.0f, v.env + dt * 260.0f) : v.env - dt * 14.0f;
			if (v.env <= 0.0f) { v.on = false; return 0.0f; }
			const float s = sawStep(v.ph[0], v.inc) + std::sin(kTau * v.ph[0]) * 1.1f;
			const float k = clampf(kTau * (120.0f + v.cut * std::exp(-v.age * 9.0f)) / rate, 0.0f, 0.6f);
			v.lp1 += (s - v.lp1) * k;
			v.lp2 += (v.lp1 - v.lp2) * k;
			return v.lp2 * v.env * v.gain;
		}
		case Inst::String: { // Karplus-Strong
			const int next = v.linePos + 1 == v.lineLen ? 0 : v.linePos + 1;
			const float o = v.line[v.linePos];
			v.line[v.linePos] = (o + v.line[next]) * 0.5f * 0.9965f;
			v.linePos = next;
			if (v.age > 2.2f) v.on = false;
			return o * v.gain * (v.age > 2.0f ? (2.2f - v.age) * 5.0f : 1.0f);
		}
		case Inst::Flute: {
			v.env += ((held ? 1.0f : 0.0f) - v.env) * dt * (held ? 18.0f : 9.0f);
			if (!held && v.env < 0.003f) v.on = false;
			const float vib = std::sin(kTau * 5.2f * v.age) * 0.006f * saturate(v.age * 2.5f - 0.4f);
			v.ph[0] = fractf(v.ph[0] + v.inc * (1.0f + vib));
			const float a = kTau * v.ph[0];
			v.lp1 += (noise.next() - v.lp1) * 0.25f;
			return (std::sin(a) + 0.32f * std::sin(a * 2.0f) + 0.14f * std::sin(a * 3.0f) + v.lp1 * 0.30f) * v.env * v.gain;
		}
		case Inst::Brass: {
			v.env += ((held ? 1.0f : 0.0f) - v.env) * dt * (held ? 24.0f : 12.0f);
			if (!held && v.env < 0.003f) v.on = false;
			const float vib = std::sin(kTau * 5.0f * v.age) * 0.004f * saturate(v.age * 2.0f - 0.3f);
			const float s = sawStep(v.ph[0], v.inc * (1.002f + vib)) + sawStep(v.ph[1], v.inc * (0.998f + vib)) + 0.7f * sawStep(v.ph[2], v.inc * 0.5f);
			const float k = clampf(kTau * (300.0f + 3000.0f * v.env * std::exp(-v.age * 0.9f)) / rate, 0.0f, 0.6f);
			v.lp1 += (s - v.lp1) * k;
			v.lp2 += (v.lp1 - v.lp2) * k;
			return v.lp2 * v.env * v.gain;
		}
		}
		return 0.0f;
	}

	float loops(float dt) { // engine, wind, gun, alarms and radio murmur, all mono
		float out = 0.0f;
		const float n = noise.next(), n2 = noise.next();
		if (engineLevel > 0.001f) {
			const float f = 46.0f + 62.0f * engineLevel;
			const float hum = sawStep(enginePh, f * dt) * 0.5f + sawStep(enginePh2, f * 1.507f * dt) * 0.35f;
			engineLow.run(hum + n * 1.2f, 130.0f + 520.0f * engineLevel, rate, 0.9f);
			engineBand.run(n2, 1500.0f + 1900.0f * engineLevel, rate, 0.5f); // turbine whine
			out += engineLow.lo * 0.17f + engineBand.band * 0.018f * engineLevel;
			boostLow.run(n * (0.8f + 0.2f * std::sin(enginePh * kTau)), 420.0f, rate, 0.9f);
			out += softClip(boostLow.lo * 2.4f) * 0.24f * boostLevel;
		}
		windBand.run(n2, 320.0f + 1500.0f * speedLevel, rate, 0.8f);
		out += windBand.band * (0.11f * speedLevel + 0.13f * strainLevel);
		if (rainLevel > 0.001f) { rainBand.run(n, 3800.0f, rate, 0.9f); out += rainBand.band * 0.10f * rainLevel; }
		if (stormLevel > 0.001f) {
			stormPh = fractf(stormPh + dt * 0.13f);
			stormBand.run(n, 210.0f + 130.0f * std::sin(kTau * stormPh), rate, 0.28f);
			out += stormBand.band * 0.22f * stormLevel;
		}
		// Cannon: a pulse train of short cracks
		if (st.gun || gunEnv > 0.001f) {
			gunPh += dt * 24.0f;
			if (gunPh >= 1.0f) { gunPh -= 1.0f; if (st.gun) gunEnv = 1.0f; }
			gunEnv *= std::exp(-dt * 46.0f);
			gunLow.run(n, 700.0f + 3400.0f * gunEnv, rate, 0.9f);
			out += softClip((gunLow.lo * 1.6f + std::sin(kTau * gunPh * 4.0f) * 0.8f) * gunEnv * 1.8f) * 0.30f;
		}
		if (st.missile > 0.0f) {
			const float r = lerpf(3.2f, 13.0f, st.missile * st.missile);
			alarmPh = fractf(alarmPh + dt * r);
			alarmTone = fractf(alarmTone + dt * (alarmPh < 0.5f ? 1245.0f : 988.0f));
			const float gate = smoothstep(0.0f, 0.04f, alarmPh) * (1.0f - smoothstep(0.40f, 0.46f, alarmPh)) + smoothstep(0.5f, 0.54f, alarmPh) * (1.0f - smoothstep(0.90f, 0.96f, alarmPh));
			out += softClip(std::sin(kTau * alarmTone) * 1.6f) * gate * 0.13f;
		}
		if (st.lock > 0.0f) {
			const bool full = st.lock >= 1.0f;
			lockPh = fractf(lockPh + dt * (full ? 14.0f : 4.0f + 5.0f * st.lock));
			lockTone = fractf(lockTone + dt * (full ? 1568.0f : 1046.5f));
			out += std::sin(kTau * lockTone) * (full ? 0.035f * (0.7f + 0.3f * std::sin(kTau * lockPh)) : (lockPh < 0.3f ? 0.030f * std::sin(kPi * lockPh / 0.3f) : 0.0f));
		}
		if (st.stall) {
			stallPh = fractf(stallPh + dt * 330.0f);
			out += (stallPh < 0.5f ? 0.05f : -0.05f) * (std::sin(kTau * 5.0f * whoopPh) > 0.0f ? 1.0f : 0.0f);
		}
		if (st.pullUp || st.stall) {
			whoopPh = fractf(whoopPh + dt * 2.2f);
			whoopTone = fractf(whoopTone + dt * lerpf(420.0f, 980.0f, whoopPh));
			if (st.pullUp) out += std::sin(kTau * whoopTone) * std::sin(kPi * whoopPh) * 0.16f;
		}
		if (st.voice > 0 || voiceEnv > 0.001f) { // a wordless voice through a narrow radio channel
			static const float pitch[9] = {150.0f, 196.0f, 175.0f, 122.0f, 158.0f, 104.0f, 208.0f, 132.0f, 126.0f};
			syllable += dt;
			if (syllable > syllableLen) {
				syllable = 0.0f;
				voiced = st.voice > 0 && noise.next() > -0.72f;
				syllableLen = 0.10f + 0.07f * (noise.next() * 0.5f + 0.5f);
				f1 = 320.0f + 420.0f * (noise.next() * 0.5f + 0.5f);
				f2 = 950.0f + 1250.0f * (noise.next() * 0.5f + 0.5f);
				voicePitch = 1.0f + noise.next() * 0.09f;
			}
			voiceEnv = lerpf(voiceEnv, voiced ? std::sin(kPi * saturate(syllable / syllableLen)) : 0.0f, dt * 90.0f);
			const float p = pitch[std::max(0, std::min(st.voice, 8))] * voicePitch;
			const float src = sawStep(voicePh, p * dt) + n * 0.12f;
			voiceA.run(src, f1, rate, 0.18f);
			voiceB.run(src, f2, rate, 0.16f);
			voiceOut.run(softClip((voiceA.band + voiceB.band * 0.8f) * 1.6f), 1700.0f, rate, 0.9f);
			out += voiceOut.band * voiceEnv * 0.085f + (st.voice > 0 ? n * 0.0035f : 0.0f);
		}
		return out;
	}

	void render(float* out, int frames) {
		const float dt = 1.0f / rate, k = 1.0f - std::exp(-static_cast<float>(frames) / rate * 9.0f), slow = 1.0f - std::exp(-static_cast<float>(frames) / rate * 0.9f);
		auto glide = [&](float& v, float to) { v += (to - v) * k; };
		glide(engineLevel, st.engine);
		glide(boostLevel, st.boost);
		glide(speedLevel, st.speed);
		glide(strainLevel, st.strain);
		glide(rainLevel, st.rain);
		glide(stormLevel, st.storm);
		glide(duck, st.voice > 0 ? 0.62f : 1.0f);
		glide(muffle, st.muffled ? 1.0f : 0.0f);
		tension += (st.tension - tension) * slow;
		const float music0 = musicLevel, effects0 = effectsLevel;
		glide(musicLevel, st.music * st.music);
		glide(effectsLevel, st.effects * st.effects);
		const float pole = poleFor(lerpf(16000.0f, 900.0f, muffle), rate);
		const Track& tr = kTracks[track];
		const size_t echoLen = std::min(echoL.size() - 1, static_cast<size_t>(60.0f / tr.bpm * 0.75f * rate)); // dotted eighth
		const double perStep = 60.0 / static_cast<double>(tr.bpm) / 4.0 * static_cast<double>(rate);

		for (int i = 0; i < frames; ++i) {
			const float t = static_cast<float>(i) / static_cast<float>(frames);
			// Score
			if (st.track != track) {
				trackFade -= dt * 1.3f;
				if (trackFade <= 0.0f) {
					trackFade = 0.0f;
					track = std::max(0, std::min(st.track, 4));
					bar = step = loop = 0;
					samplesToStep = 0.0;
					for (Synth& v : synths) v.on = false;
				}
			} else trackFade = std::min(1.0f, trackFade + dt * 0.8f);
			samplesToStep -= 1.0;
			if (samplesToStep <= 0.0) { sequence(); samplesToStep += perStep; }
			float ml = 0.0f, mr = 0.0f, send = 0.0f, verbIn = 0.0f;
			for (Synth& v : synths) {
				if (!v.on) continue;
				const float s = synth(v);
				ml += s * (1.0f - v.pan * 0.7f);
				mr += s * (1.0f + v.pan * 0.7f);
				if (v.inst == Inst::String) send += s;
				verbIn += s * (v.inst == Inst::Bass ? 0.05f : 0.45f);
			}
			// Samples
			float el = 0.0f, er = 0.0f;
			for (Shot& v : shots) {
				if (!v.on) continue;
				if (v.wait > 0.0f) { v.wait -= 1.0f; continue; }
				const std::vector<float>& b = bank[static_cast<size_t>(v.sound)];
				const size_t at = static_cast<size_t>(v.at);
				if (at + 1 >= b.size()) { v.on = false; continue; }
				const float s = lerpf(b[at], b[at + 1], v.at - static_cast<float>(at));
				v.at += v.step;
				if (v.musical) { ml += s * v.left; mr += s * v.right; verbIn += s * 0.10f * (v.left + v.right); }
				else { el += s * v.left; er += s * v.right; }
			}
			// Echo on the plucked strings, reverb on everything musical
			const size_t rd = (echoPos + echoL.size() - echoLen) % echoL.size();
			const float dl = echoL[rd], dr = echoR[rd];
			echoL[echoPos] = send * 0.5f + dr * 0.38f;
			echoR[echoPos] = dl * 0.55f;
			echoPos = echoPos + 1 == echoL.size() ? 0 : echoPos + 1;
			ml += dl * 0.55f;
			mr += dr * 0.75f;
			float tap[4];
			for (int j = 0; j < 4; ++j) tap[j] = verbDamp[j].low(verb[j][verbPos[j]], 0.42f);
			const float sum = (tap[0] + tap[1] + tap[2] + tap[3]) * 0.5f;
			for (int j = 0; j < 4; ++j) {
				verb[j][verbPos[j]] = verbIn * 0.5f + (tap[j] - sum) * 0.84f;
				verbPos[j] = verbPos[j] + 1 == verb[j].size() ? 0 : verbPos[j] + 1;
			}
			ml += (tap[0] + tap[2]) * 0.55f;
			mr += (tap[1] + tap[3]) * 0.55f;

			const float mg = lerpf(music0, musicLevel, t) * duck * smooth01(trackFade) * 0.95f, eg = lerpf(effects0, effectsLevel, t);
			const float mono = loops(dt);
			const float l = masterL.low(ml * mg + (el + mono) * eg, pole), r = masterR.low(mr * mg + (er + mono) * eg, pole);
			out[i * 2] = limiter(l);
			out[i * 2 + 1] = limiter(r);
		}
	}
};

// ---- Interface -----------------------------------------------------------------------------------

Audio::Audio() : engine(new Engine()) {}
Audio::~Audio() { delete engine; }

void Audio::prepare(int sampleRate) {
	if (ready()) return;
	engine->init(sampleRate);
	prepared.store(true, std::memory_order_release);
}

void Audio::push(const Command& c) {
	const uint32_t h = head.load(std::memory_order_relaxed), t = tail.load(std::memory_order_acquire);
	if (!ready() || h - t >= kQueue) return; // nobody is listening yet, or the listener is stuck
	queue[h % kQueue] = c;
	head.store(h + 1, std::memory_order_release);
}

void Audio::play(Sfx s, float gain, float pan, float pitch, float delay) {
	if (gain < 0.01f) return;
	Command c;
	c.sfx = s;
	c.gain = gain;
	c.pan = pan;
	c.pitch = pitch;
	c.delay = delay;
	push(c);
}

void Audio::setState(const SoundState& s) {
	Command c;
	c.isState = true;
	c.state = s;
	push(c);
}

void Audio::render(float* out, int frames) {
	if (!ready()) {
		for (int i = 0; i < frames * 2; ++i) out[i] = 0.0f;
		return;
	}
	uint32_t t = tail.load(std::memory_order_relaxed);
	const uint32_t h = head.load(std::memory_order_acquire);
	const bool stale = h - t > 240U; // the stream was paused: do not play a backlog of effects
	for (; t != h; ++t) {
		const Command& c = queue[t % kQueue];
		if (c.isState) engine->st = c.state;
		else if (!stale) engine->start(c.sfx, c.gain, c.pan, c.pitch, c.delay, false);
	}
	tail.store(t, std::memory_order_release);
	engine->render(out, frames);
}

} // namespace sg
