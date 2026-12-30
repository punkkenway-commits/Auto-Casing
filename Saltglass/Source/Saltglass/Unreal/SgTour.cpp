#include "Unreal/SgTour.h"

#if !UE_BUILD_SHIPPING

#include "Core/SgGame.h"
#include "Engine/Engine.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogSgTour, Log, All);

namespace
{
	struct FSgStop
	{
		const TCHAR* Name;
		int32 Sortie;       // -1: the hangar
		int32 Frame;        // aircraft
		const TCHAR* Taps;  // keys pressed one after the other: C next view, B cockpit
		float Wait;         // seconds before measuring
		bool bLookDown;     // keeps X pressed: the instruments
		float From[5] = {}; // a camera that stands still: place in metres, yaw, pitch
		float Bang[4] = {}; // an explosion: how long before the picture, then its place
		bool bJet = false;  // an engine runs in front of the camera: hot air
		bool bRide = false; // the camera flies beside the lit engines; `From` counts from them
	};

	// The way out from the base and the way home, seconds after the start
	struct FSgRoll { const TCHAR* Name; bool bHome; };
	const FSgRoll Rolls[] = { { TEXT("base_taxi"), false }, { TEXT("base_hold"), false }, { TEXT("base_roll"), false }, { TEXT("base_climb"), false }, { TEXT("base_night"), false }, { TEXT("base_final"), true }, { TEXT("base_down"), true } };

	const FSgStop Stops[] =
	{
		{ TEXT("hangar_f22"), -1, 3, TEXT(""), 8.0f, false },
		{ TEXT("hangar_f22_nose"), -1, 3, TEXT("C"), 5.0f, false },
		{ TEXT("hangar_f22_seat"), -1, 3, TEXT("CCC"), 6.0f, false },
		{ TEXT("hangar_su34_engines"), -1, 13, TEXT("CCCCC"), 6.0f, false },
		{ TEXT("hangar_b2"), -1, 11, TEXT(""), 6.0f, false },
		{ TEXT("fly1_chase"), 0, 3, TEXT(""), 14.0f, false },
		{ TEXT("fly1_cockpit"), 0, 3, TEXT("B"), 10.0f, false },
		{ TEXT("fly1_panel"), 0, 6, TEXT("B"), 10.0f, true },
		{ TEXT("fly2_chase"), 1, 5, TEXT(""), 14.0f, false },
		{ TEXT("fly3_chase"), 2, 12, TEXT(""), 14.0f, false },
		{ TEXT("fly4_chase"), 3, 0, TEXT(""), 14.0f, false },
		{ TEXT("fly5_chase"), 4, 1, TEXT(""), 14.0f, false },
		{ TEXT("fly6_chase"), 5, 4, TEXT(""), 14.0f, false },
		{ TEXT("fly7_chase"), 6, 2, TEXT(""), 14.0f, false },
		{ TEXT("fly8_chase"), 7, 10, TEXT(""), 14.0f, false },
		{ TEXT("fly9_chase"), 8, 13, TEXT(""), 14.0f, false },
		{ TEXT("fly10_chase"), 9, 18, TEXT(""), 14.0f, false },
		{ TEXT("fly11_chase"), 10, 14, TEXT(""), 14.0f, false },
		{ TEXT("fly12_chase"), 11, 20, TEXT(""), 14.0f, false },
		{ TEXT("fly13_chase"), 12, 23, TEXT(""), 14.0f, false },
		{ TEXT("look_overview"), -1, -1, TEXT(""), 8.0f, false },
		{ TEXT("look_nose"), -1, -1, TEXT("C"), 5.0f, false },
		{ TEXT("look_cockpit"), -1, -1, TEXT("CC"), 5.0f, false },
		{ TEXT("look_seat"), -1, -1, TEXT("CCC"), 6.0f, false },
		{ TEXT("look_underside"), -1, -1, TEXT("CCCC"), 6.0f, false },
		{ TEXT("look_engines"), -1, -1, TEXT("CCCCC"), 6.0f, false },
		{ TEXT("place_base1"), 0, 3, TEXT(""), 5.0f, false, { 4200.0f, 2350.0f, 330.0f, 0.35f, -0.28f } },
		{ TEXT("place_base3"), 2, 3, TEXT(""), 5.0f, false, { 4440.0f, 5235.0f, 16.0f, 0.65f, -0.10f } },
		{ TEXT("place_tower"), 2, 3, TEXT(""), 5.0f, false, { 3850.0f, 5230.0f, 30.0f, 0.55f, -0.08f } },
		{ TEXT("place_runway"), 2, 3, TEXT(""), 5.0f, false, { 3330.0f, 5100.0f, 26.0f, 0.0f, -0.12f } },
		{ TEXT("place_heat"), 2, 3, TEXT(""), 5.0f, false, { 3330.0f, 5100.0f, 26.0f, 0.0f, -0.12f }, {}, true },
		{ TEXT("place_city1"), 0, 3, TEXT(""), 5.0f, false, { 150.0f, 820.0f, 120.0f, 1.3f, -0.35f } },
		{ TEXT("place_city6"), 5, 3, TEXT(""), 5.0f, false, { -300.0f, 1500.0f, 170.0f, 1.2f, -0.25f } },
		{ TEXT("place_blast"), 2, 3, TEXT(""), 5.0f, false, { 4300.0f, 4700.0f, 28.0f, 0.75f, 0.08f }, { 0.5f, 4460.0f, 4860.0f, 3.0f } },
		{ TEXT("place_fire"), 2, 3, TEXT(""), 8.0f, false, { 4300.0f, 4700.0f, 28.0f, 0.75f, 0.12f }, { 9.0f, 4460.0f, 4860.0f, 3.0f } },
		{ TEXT("place_yard10"), 9, 20, TEXT(""), 5.0f, false, { 6960.0f, 1000.0f, 32.0f, 0.75f, -0.10f } },
		{ TEXT("place_ferry12"), 11, 20, TEXT(""), 5.0f, false, { -1900.0f, -700.0f, 70.0f, 0.42f, -0.05f } },
		{ TEXT("place_dike13"), 12, 23, TEXT(""), 5.0f, false, { 3150.0f, 1500.0f, 95.0f, 2.35f, -0.12f } },
		{ TEXT("base_taxi"), 2, 5, TEXT(""), 9.0f, false },
		{ TEXT("base_hold"), 2, 5, TEXT(""), 27.0f, false, { 5800.0f, 5140.0f, 9.0f, 2.6f, -0.10f } },
		{ TEXT("base_roll"), 2, 5, TEXT("CCC"), 42.0f, false },
		{ TEXT("base_climb"), 2, 5, TEXT(""), 48.0f, false },
		{ TEXT("base_night"), 7, 5, TEXT(""), 9.0f, false },
		{ TEXT("base_final"), 2, 5, TEXT(""), 72.0f, false },
		{ TEXT("base_down"), 2, 5, TEXT(""), 85.0f, false },
		{ TEXT("base_stand"), 2, 5, TEXT(""), 4.0f, false, { 4488.0f, 5324.0f, 2.6f, -1.0f, -0.05f } },
		{ TEXT("base_crew"), 2, 5, TEXT(""), 4.0f, false, { 4480.0f, 5292.0f, 3.0f, 0.75f, -0.05f } },
		{ TEXT("base_hangar"), 2, 5, TEXT(""), 4.0f, false, { 4412.0f, 5410.0f, 6.0f, 1.75f, -0.03f } },
		{ TEXT("base_apron"), 0, 1, TEXT(""), 4.0f, false, { 5282.0f, 2890.0f, 32.0f, 0.9f, -0.12f } },
		{ TEXT("look_flight"), 3, -1, TEXT("B"), 10.0f, false },
		{ TEXT("look_burner"), 2, -1, TEXT(""), 6.0f, false, { -8.0f, 5.5f, 1.8f, -0.80f, -0.17f }, {}, false, true },
		{ TEXT("look_burnside"), 2, -1, TEXT(""), 6.0f, false, { -3.5f, 9.0f, 1.0f, -1.5708f, -0.10f }, {}, false, true },
		{ TEXT("look_burnnight"), 7, -1, TEXT(""), 6.0f, false, { -8.0f, 5.5f, 1.8f, -0.80f, -0.17f }, {}, false, true },
	};

	constexpr float MeasureFor = 3.0f;
	constexpr float TapEvery = 0.5f;
	constexpr float FirstTap = 1.5f;
}

TSharedPtr<FSgTour> FSgTour::FromCommandLine()
{
	FString Wanted;
	if (!FParse::Value(FCommandLine::Get(), TEXT("SgTour="), Wanted) && !FParse::Param(FCommandLine::Get(), TEXT("SgTour")))
	{
		return nullptr;
	}
	TSharedPtr<FSgTour> Tour = MakeShared<FSgTour>();
	Tour->Filter = Wanted;
	if (Wanted.StartsWith(TEXT("look")) && Wanted.Len() > 4)
	{
		Tour->Looked = FMath::Clamp(FCString::Atoi(*Wanted + 4), 0, sg::kAirframeCount - 1);
		Tour->Filter = TEXT("look");
	}
	return Tour;
}

bool FSgTour::Next(sg::Game& Game)
{
	do
	{
		++Stop;
	}
	while (Stop < UE_ARRAY_COUNT(Stops) && ((Stops[Stop].Frame < 0 && Looked < 0) || (!Filter.IsEmpty() && !FString(Stops[Stop].Name).Contains(Filter))));
	if (Stop >= UE_ARRAY_COUNT(Stops))
	{
		return false;
	}
	const FSgStop& Here = Stops[Stop];
	Time = 0.0f;
	Spent = 0.0;
	Longest = 0.0f;
	Frames = 0;
	bShot = false;
	bBang = false;
	Game.stand = Here.From[2] > 0.0f;
	Game.standRide = Here.bRide;
	Game.standJet = Here.bJet;
	Game.standAt = sg::Vec3(Here.From[0], Here.From[1], Here.From[2]);
	Game.standRot = sg::bodyRotation(Here.From[4], 0.0f, Here.From[3]);
	Game.rig.change(sg::ViewMode::Chase);
	if (Here.Sortie < 0)
	{
		Game.autoFly = false;
		Game.camp.frame = Here.Frame < 0 ? Looked : Here.Frame;
		Game.go(sg::Screen::Hangar);
	}
	else
	{
		Game.autoFly = true;
		const FSgRoll* Roll = nullptr;
		for (const FSgRoll& Each : Rolls)
		{
			if (FCString::Strcmp(Each.Name, Here.Name) == 0)
			{
				Roll = &Each;
			}
		}
		Game.launch(static_cast<sg::MissionId>(Here.Sortie), Here.Frame < 0 ? Looked : Here.Frame, 0, Roll && !Roll->bHome);
		Game.world.playerImmortal = true;
		Game.world.kit.assisted = true; // whatever the person at the computer has chosen: the autopilot flies this way
		if (Roll && Roll->bHome)
		{
			Game.mission->homeward = true;
			Game.mission->finish();
		}
	}
	return true;
}

bool FSgTour::Step(sg::Game& Game, sg::RawInput& Raw, float DeltaSeconds)
{
	if (Stop < 0)
	{
		if (GEngine)
		{
			GEngine->Exec(nullptr, TEXT("t.MaxFPS 0"));
			GEngine->Exec(nullptr, TEXT("r.VSync 0"));
		}
		if (!Next(Game))
		{
			return false;
		}
	}
	const FSgStop& Here = Stops[Stop];
	Time += FMath::Min(DeltaSeconds, 0.1f); // building a landscape is not time spent there

	// Nothing the person at the computer does may disturb the round.
	Raw = sg::RawInput();
	const int32 Tap = FMath::FloorToInt((Time - FirstTap) / TapEvery);
	if (Time >= FirstTap && Tap < FCString::Strlen(Here.Taps) && FMath::Fmod(Time - FirstTap, TapEvery) < 0.15f)
	{
		Raw.down[static_cast<size_t>(Here.Taps[Tap] == TEXT('B') ? sg::Key::B : sg::Key::C)] = true;
	}
	Raw.down[static_cast<size_t>(sg::Key::X)] = Here.bLookDown && Time > FirstTap + 2.0f;

	if (!bBang && Here.Bang[0] > 0.0f && Time > Here.Wait + MeasureFor - Here.Bang[0])
	{
		bBang = true;
		Game.burst(sg::Ev::BigBoom, sg::Vec3(Here.Bang[1], Here.Bang[2], Here.Bang[3]));
	}
	if (Time > Here.Wait && Time <= Here.Wait + MeasureFor)
	{
		Spent += DeltaSeconds;
		Longest = FMath::Max(Longest, DeltaSeconds);
		++Frames;
	}
	else if (Time > Here.Wait + MeasureFor && !bShot)
	{
		bShot = true;
		const double Mean = Spent / FMath::Max(Frames, 1);
		UE_LOG(LogSgTour, Display, TEXT("TOUR %s: %.1f fps, %.2f ms on average, %.2f ms at worst"), Here.Name, 1.0 / FMath::Max(Mean, 1.0e-6), Mean * 1000.0, Longest * 1000.0f);
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Tour") / Here.Name) + TEXT(".png"), true, false);
	}
	else if (Time > Here.Wait + MeasureFor + 1.0f)
	{
		return Next(Game);
	}
	return true;
}

#endif
