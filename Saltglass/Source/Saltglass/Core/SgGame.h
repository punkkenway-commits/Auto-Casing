// The whole game behind one call. A front end feeds it raw input and a time step, then draws what it
// asks for: instances of models, one effects buffer, a 2D draw list and a description of the light.
#pragma once

#include <memory>

#include "SgAtmosphere.h"
#include "SgAudio.h"
#include "SgAutopilot.h"
#include "SgClipmap.h"
#include "SgEffects.h"
#include "SgHud.h"

namespace sg {

enum class Screen : uint8_t { Title, Prologue, Chart, Briefing, Hangar, Flying, Debrief, Ending, Credits };
enum class Panel : uint8_t { None, Main, Level, Restart, Pause, Failed, Options, Keys };

// One copy of a model in the world.
struct Instance {
	ModelId model = ModelId::None;
	Vec3 pos;
	Quat rot;
	Vec3 scale{1.0f, 1.0f, 1.0f};
	float glow = 1.0f;  // multiplies emissive paint
	float flash = 0.0f; // 0..1, struck a moment ago
	bool inside = false; // the cockpit around the camera: drawn last, on top of the world
	uint32_t key = 0;   // stays with the same object from frame to frame, for motion vectors
};

// What the instruments of the cockpit show. A renderer hands these numbers to the material of the displays.
struct Gauges {
	float pitch = 0.0f, roll = 0.0f, heading = 0.0f, speed = 0.0f; // radians, right wing down is positive; km/h
	float altitude = 0.0f, power = 0.0f, gear = 0.0f, hull = 1.0f; // metres, the rest 0..1
	float darts = 0.0f, special = 0.0f, flares = 0.0f, reloading = 0.0f;
	float warning = 0.0f, doors = 0.0f, load = 1.0f, away = 0.0f; // load: in g; away: from the camera to the aircraft, metres
	struct Contact { float right = 0.0f, ahead = 0.0f, kind = 0.0f, course = 0.0f; } contacts[8]; // place -1..1; 1 foe, 2 friend, 3 target, 4 missile
};

class Game {
public:
	Game();

	// ---- Called by the front end
	void start(const std::string& savedText);
	void update(float dt, const RawInput& raw, float aspect);
	bool inPilotSeat() const { return !outdoors && screen == Screen::Hangar && inspect == kSeat; } // the hangar shows the cockpit from inside
	void suspend() { if (screen == Screen::Flying && panel == Panel::None) openPanel(Panel::Pause); } // window lost focus
	std::string save() const { return camp.save(); }

	// ---- Read by the front end
	Audio audio;
	World world;
	Effects fx;
	DrawList ui;
	std::vector<Instance> instances;
	Environment light;             // sky, sun and fog for this frame
	const Atmosphere& sky() const { return outdoors ? outside : inside; } // the colour of that sky, and light from it
	const Clipmap& ground() { land.follow(world.scenery.terrain, world.scenery.terrain.serial(), view.pos); return land; } // the land around the camera
	CameraView view;
	bool stand = false;            // for pictures: the camera stays at `standAt`
	Vec3 standAt;
	Quat standRot;
	bool standJet = false;         // and an engine runs in front of it
	bool standRide = false;        // or it flies along: `standAt` counts from the player's nozzles, whose afterburners are lit
	void burst(Ev type, const Vec3& at); // for pictures: something blows up there
	Gauges gauges;
	bool showWorld = true;         // false: the UI covers the whole screen
	bool outdoors = true;          // false: indoors, without sky or terrain
	uint32_t sceneSerial = 0;      // changes whenever terrain and scenery must be rebuilt
	bool saveWanted = false;       // progress to store; the front end clears it
	bool canQuit = false, quitWanted = false;
	float displayHeight = 1080.0f; // height of the window in points, set by the front end; small screens get larger instruments
	bool wantsMouse() const { return screen == Screen::Flying && panel == Panel::None && camp.mouseFlight; }

	// ---- State, public for tests
	Campaign camp;
	Radio radio;
	Controls controls;
	CameraRig rig;
	HudState hud;
	std::unique_ptr<Mission> mission;
	Screen screen = Screen::Title;
	Panel panel = Panel::None;
	MissionId picked = MissionId::CastOff;
	bool autoFly = false;          // tests: the autopilot has the stick
	Autopilot pilot;

	void go(Screen s);             // fade out, switch, fade in
	void launch(MissionId id, int frame, int stage = 0, bool fromBase = false); // immediately, without menus
	bool canPick(MissionId id) const;
	int chartAt = 0; // the sortie marked on the chart

private:
	Atmosphere outside, inside;
	Clipmap land;
	// Transitions
	Screen nextScreen = Screen::Title;
	float fade = 1.0f, screenTime = 0.0f, uiTime = 0.0f;
	int switching = 0;             // counts down frames once the picture is black
	bool leaving = false, builds = false;

	// Menus
	Panel panelBack = Panel::None;
	int cursor = 0, hangarAt = 0;
	float panelTime = 0.0f, spin = 0.0f;
	int inspect = 0;               // which view of the aircraft the hangar shows
	Vec3 lens, lensAt;             // the camera there, and the place it looks at
	float lensFov = 0.72f, push = 0.0f; // how fast the visitor turns the table
	Vec2 drag;
	bool dragging = false;
	static constexpr int kInspections = 6, kSeat = 3;
	bool typedOut = false;

	// What the pilot's aircraft shows: wheels, doors and exhaust follow with a delay
	Pose show;
	float bayHold = 0.0f, sideHold = 0.0f;

	// Flight
	float hop = 0.0f, skipHeld = 0.0f; // from the base to the fight in a blink
	float slow = 0.0f, tension = 0.0f;
	uint32_t radioSerial = 0;
	int goalsDone = 0;
	size_t goalsSeen = 0;

	// Result of the last sortie
	struct Result { int force = 0, kills = 0, score = 0, retries = 0, best = 0; float time = 0.0f, hull = 0.0f; Ending ending = Ending::None; } result;

	// Demo flight behind the title
	bool demo = false;
	float demoWave = 0.0f;

	std::vector<std::vector<Vec2>> windLines;

	// SgGame.cpp
	void enterScreen(Screen s);
	void startDemo();
	void startMission(MissionId id, int frame, int stage, bool fromBase = false);
	void ground(float dt);
	void openPanel(Panel p);
	void advance(float dt, const PilotInput& in);
	void react(const SimEvent& e);
	void finishSortie();
	void gather();
	void readGauges();
	void tryGauges();
	void addAircraft(const Instance& whole, const Pose& pose, bool distant);
	void moveParts(float dt);
	ModelId missileModel(const Missile& m) const;
	void gatherHangar(float dt);
	void sound();
	void heard(Sfx s, const Vec3& at, float gain, float range, float pitch = 1.0f, bool late = false);

	// SgMenus.cpp
	struct Item { std::string text, value; bool enabled = true; };
	struct Pick { int chosen = -1, nudge = 0; };
	Pick list(const std::vector<Item>& items, float x, float y, float w, float step, float size, const Color& ink, const Color& mark);
	bool button(const std::string& text, float x, float y, float w, float h, const Color& ink, const Color& mark, bool primary);
	bool confirmed() const { return controls.menu.confirm && !busy(); }
	bool backed() const { return controls.menu.back && !busy(); }
	bool busy() const { return leaving || switching > 0; }
	void prompts(const std::string& ok, const std::string& back, const Color& c);
	void parchment();
	void drawScreen(float dt);
	void drawTitle();
	void drawPrologue();
	void drawChart();
	void drawBriefing();
	void sketch(MissionId id, float x, float y, float w, float h);
	void drawHangar();
	void drawDebrief();
	void drawEnding();
	void drawCredits();
	void drawPanel();
	void drawOptions(float x, float y);
	void drawKeys(float x, float y);
};

} // namespace sg
