#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "SgSaveGame.generated.h"

/** Progress and options, as the line of text the core writes and reads. */
UCLASS()
class USgSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString Progress;
};
