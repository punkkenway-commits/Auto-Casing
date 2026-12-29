#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

namespace sg
{
	class Game;
	struct RawInput;
}

/**
 * A round through the game without a person: hangar, sorties flown by the autopilot, cockpit.
 * It saves a picture of every stop to Saved/Tour, writes the frame time to the log, and ends the game.
 *   UnrealEditor Saltglass.uproject -game -SgTour          all stops
 *   UnrealEditor Saltglass.uproject -game -SgTour=hangar   the stops whose name contains "hangar"
 *   UnrealEditor Saltglass.uproject -game -SgTour=place    air bases, cities and explosions from a camera that stands still
 *   UnrealEditor Saltglass.uproject -game -SgTour=base     taxi, take-off and landing
 *   UnrealEditor Saltglass.uproject -game -SgTour=look5    one aircraft (here number 5) from every place in the hangar
 */
class FSgTour
{
public:
	/** Null unless the command line asks for the tour. */
	static TSharedPtr<FSgTour> FromCommandLine();

	/** Presses keys and moves on. False once the last picture has been taken. */
	bool Step(sg::Game& Game, sg::RawInput& Raw, float DeltaSeconds);

private:
	FString Filter;
	int32 Stop = -1;
	int32 Looked = -1; // the aircraft of a "look" round
	float Time = 0.0f;
	double Spent = 0.0;
	float Longest = 0.0f;
	int32 Frames = 0;
	bool bShot = false;
	bool bBang = false;

	bool Next(sg::Game& Game);
};

#endif
