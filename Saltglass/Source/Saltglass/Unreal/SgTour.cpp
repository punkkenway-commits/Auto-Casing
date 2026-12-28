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
	};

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
		{ TEXT("look_overview"), -1, -1, TEXT(""), 8.0f, false },
		{ TEXT("look_nose"), -1, -1, TEXT("C"), 5.0f, false },
		{ TEXT("look_cockpit"), -1, -1, TEXT("CC"), 5.0f, false },
		{ TEXT("look_seat"), -1, -1, TEXT("CCC"), 6.0f, false },
		{ TEXT("look_underside"), -1, -1, TEXT("CCCC"), 6.0f, false },
		{ TEXT("look_engines"), -1, -1, TEXT("CCCCC"), 6.0f, false },
		{ TEXT("look_flight"), 3, -1, TEXT("B"), 10.0f, false },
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
		Game.launch(static_cast<sg::MissionId>(Here.Sortie), Here.Frame < 0 ? Looked : Here.Frame);
		Game.world.playerImmortal = true;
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
