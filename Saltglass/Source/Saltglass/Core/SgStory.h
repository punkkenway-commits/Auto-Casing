// Who is speaking, what each sortie is about, and how the story ends.
#pragma once

#include <string>
#include <vector>

#include "SgMath.h"

namespace sg {

enum class Speaker : uint8_t { None = 0, Almanac, Samar, Tinder, Captain, Roake, Comptroller, Authority, Hada, Count };
struct SpeakerInfo {
	const char* name;
	const char* role;
	uint32_t color; // sRGB
};
const SpeakerInfo& speaker(Speaker s);

struct RadioLine {
	Speaker who = Speaker::None;
	std::string text;
	float wait = 0.0f; // silence before the line
};

// Lines play one after another; chatter only fills silence.
class Radio {
public:
	void clear() { queue.clear(); showing = false; shown = 0.0f; hold = 0.0f; gap = 0.0f; }
	void say(Speaker who, const std::string& text, float wait = 0.25f) { queue.push_back({who, text, wait}); }
	void chatter(Speaker who, const std::string& text) { if (quiet() && chatterCool <= 0.0f) { say(who, text); chatterCool = 9.0f; } }
	void update(float dt);
	bool quiet() const { return !showing && queue.empty(); }
	bool speaking() const { return showing; }
	const RadioLine& line() const { return cur; }
	float age() const { return shown; }
	float remaining() const { return hold - shown; }
	uint32_t serial() const { return count; } // increases with every new line

private:
	std::vector<RadioLine> queue;
	RadioLine cur;
	bool showing = false;
	float shown = 0.0f, hold = 0.0f, gap = 0.0f, chatterCool = 0.0f;
	uint32_t count = 0;
};

enum class MissionId : uint8_t { CastOff = 0, ExactChange, MirrorRoad, LowCeiling, CollectorNine, NightAudit, HardCurrency, Shamal, TheEye, OldIron, SpeedLimit, LastFerry, LongDike, Count };
constexpr int kMissionCount = static_cast<int>(MissionId::Count);
constexpr int kStoryCount = static_cast<int>(MissionId::TheEye) + 1; // the rest are open jobs: flown at any time, outside the story

struct MissionInfo {
	const char* title;
	const char* place;
	const char* when;
	const char* briefing;
	const char* goals; // one per line
	const char* reward;
	int suggested;     // airframe index
	Vec2 chart;        // position on the wind chart, 0..1
	int music;
	float parTime;
	int parScore;
};
const MissionInfo& missionInfo(MissionId id);

enum class Ending : uint8_t { None = 0, FarShore, OpenSky, FirstRain };
struct EndingInfo {
	const char* title;
	const char* text;
};
const EndingInfo& endingInfo(Ending e);

const char* prologueText();

} // namespace sg
