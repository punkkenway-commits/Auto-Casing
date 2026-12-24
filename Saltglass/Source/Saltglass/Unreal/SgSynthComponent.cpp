#include "Unreal/SgSynthComponent.h"

#include "Core/SgGame.h"

USgSynthComponent::USgSynthComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NumChannels = 2;
	bAllowSpatialization = false;
	bIsUISound = true; // also heard in menus
	bAutoActivate = false;
}

void USgSynthComponent::Listen(const TSharedPtr<sg::Game>& InGame)
{
	Game = InGame;
	Start();
}

bool USgSynthComponent::Init(int32& SampleRate)
{
	if (!Game.IsValid())
	{
		return false;
	}
	if (!Game->audio.ready()) // the component may be started more than once
	{
		Game->audio.prepare(SampleRate);
	}
	return true;
}

int32 USgSynthComponent::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	// NumSamples counts both channels.
	if (Game.IsValid() && Game->audio.ready())
	{
		Game->audio.render(OutAudio, NumSamples / 2);
	}
	else
	{
		FMemory::Memzero(OutAudio, NumSamples * sizeof(float));
	}
	return NumSamples;
}
