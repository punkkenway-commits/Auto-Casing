// Mission scripting and campaign progress.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "SgStory.h"
#include "SgWorld.h"

namespace sg {

enum class Route : uint8_t { None = 0, Glass, Ribs };
enum class RoakeFate : uint8_t { Unknown = 0, Spared, Killed };

// Everything that is saved between sessions.
struct Campaign {
	int next = 0;                        // MissionId to fly next; kMissionCount when finished
	Route route = Route::None;
	RoakeFate roake = RoakeFate::Unknown;
	int best[kMissionCount] = {};        // Beaufort force, 0 = not flown
	uint32_t endings = 0;                // Ending bits seen
	int frame = 0;                       // last airframe used
	// Options
	int difficulty = 1;
	bool assisted = true, invertPitch = false, mouseFlight = true, shake = true, softFlashes = false;
	int music = 7, effects = 8;          // 0..10
	int graphics = 0;                    // 0 picks by itself, 1 high, 2 medium, 3 low
	bool motionBlur = true;

	void newGame();
	bool flown(MissionId id) const { return best[static_cast<size_t>(id)] > 0; }
	// Applies the result of a mission and moves the story on.
	void complete(MissionId id, int force);
	std::string save() const;
	bool load(const std::string& text);
};

struct Objective {
	std::string text;
	bool done = false;
};
struct Marker {
	Vec3 pos;
	std::string label;
	bool choice = false;
};
struct Gauge {
	std::string label;
	float value = 0.0f; // 0..1
	bool warn = false;
};
enum class HintId : uint8_t { None, Steer, Throttle, Target, Dart, Gun, Special, Flare, HighG, Taxi, Turn, TakeOff, PullUp, Wheels, Land, Brake, Again, Settle };

class Mission {
public:
	enum class Result : uint8_t { Running, Won, Lost };
	enum class Phase : uint8_t { Sortie, Departure, Return }; // the fight, the way there from the base, the way back

	static std::unique_ptr<Mission> create(MissionId which);
	virtual ~Mission() = default;

	// Starts the sortie at a stage. The landscape is only built when asked for.
	// Call once per object: scripts keep unit ids, so every new attempt needs a new object (see retry).
	void begin(MissionId mid, World& world, Radio& r, Campaign& c, int frame, int stageIndex, bool rebuildScene, bool fromBase = false);
	void update(float dt);
	// A new attempt from the last checkpoint, or from the start, in the same landscape.
	std::unique_ptr<Mission> retry(bool fromStart = false) const;
	std::unique_ptr<Mission> sortie() const; // the fight itself, once `arrived`
	HintId showing() const; // the hint that fits right now
	void finish() { radio->clear(); endTime = 0.01f; } // for tests: as if the fight were won
	void skip();                             // over the taxiing, or over the landing

	MissionId id = MissionId::CastOff;
	Result result = Result::Running;
	std::string lostReason;
	int stage = 0, checkpoint = 0;
	float stageTime = 0.0f, missionTime = 0.0f, outside = 0.0f;
	std::vector<Objective> goals;
	std::vector<Marker> markers;
	std::vector<Gauge> gauges;
	HintId hint = HintId::None;
	std::string banner;     // short centred notice
	float bannerTime = 0.0f;
	bool radarJam = false;
	float ceiling = 0.0f;   // radar ceiling in metres, 0 = none
	float exposure = 0.0f;
	Ending ending = Ending::None;
	int music = 1;
	bool flagChoice = false; // a decision is being offered right now
	int carryScore = 0, carryKills = 0; // totals saved at the last checkpoint
	int retries = 0;
	Phase phase = Phase::Sortie;
	bool homeward = false; // began on a base, so it ends there too
	bool arrived = false, landed = false;
	bool onFinal = false;  // in front of the runway
	struct Guide { Vec3 point; float speed = 0.0f; } guide; // where to go next while not fighting
	int memo = 0; // anything a script needs to remember across a retry

protected:
	World* w = nullptr;
	Radio* radio = nullptr;
	Campaign* camp = nullptr;
	int liner = -1, samar = -1, tinder = -1;
	float endTime = -1.0f, failTime = -1.0f;

	virtual void scene() = 0;       // terrain and props, built once
	virtual void setting() {}       // light and weather, applied on every start
	virtual void arrive(int s) = 0; // puts the player and friends in place when starting at stage s
	virtual void enter(int s) = 0;  // spawns what stage s needs
	virtual void tick(float dt) = 0;
	virtual void on(const SimEvent&) {}

	void go(int s, bool saveHere);
	void win(float delay = 4.0f) { if (endTime < 0.0f) endTime = delay; }
	void lose(const std::string& why);
	void notice(const std::string& text, float seconds = 3.5f) { banner = text; bannerTime = seconds; }
	void goal(const std::string& text) { goals.push_back({text, false}); }
	void finishGoal() { if (!goals.empty()) goals.back().done = true; }
	void setGoal(const std::string& text) { if (!goals.empty()) goals.back().text = text; }

	void startPlayer(const Vec3& pos, float yaw);
	void lanterns();
	int spawnLiner(const Vec3& pos, float yaw);
	std::vector<int> flight(TypeId type, int count, const Vec3& centre, float yaw, float spacing = 160.0f, bool objective = false);
	int alive(const std::vector<int>& ids) const;
	bool after(float t) const { return stageTime >= t && stageTime - lastDt < t; }
	void linerGauge(const char* label = "PERENNIAL");
	float lastDt = 0.0f;

private: // SgField.cpp
	struct Crumb { Vec3 pos; Quat rot; float s; };
	struct Follower { int id; float s, gap, side; size_t at; };
	std::vector<Crumb> trail;
	std::vector<Follower> followers;
	std::vector<Vec3> way;
	size_t wayAt = 0;
	Vec3 run, farEnd, area;
	bool airborne = false, wheelsDown = false;
	bool leaveFrom();
	float outwards(const Vec3& to) const;
	bool turnHome();
	void follow(float dt);
	void groundWork(float dt);

protected:
	int frameIndex = 0;
};

// Beaufort force 1..12 for a finished sortie.
int rateSortie(const Mission& m, const World& w);
const char* forceName(int force);

} // namespace sg
