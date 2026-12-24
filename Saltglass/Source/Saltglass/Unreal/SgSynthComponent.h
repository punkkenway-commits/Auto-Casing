#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "SgSynthComponent.generated.h"

namespace sg
{
	class Game;
}

/** Plays the sound the core synthesises: engines, weapons, radio and music. */
UCLASS()
class USgSynthComponent : public USynthComponent
{
	GENERATED_BODY()

public:
	USgSynthComponent(const FObjectInitializer& ObjectInitializer);

	/** The game is shared, because the audio thread may still ask for sound while the level closes. */
	void Listen(const TSharedPtr<sg::Game>& InGame);

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	TSharedPtr<sg::Game> Game;
};
