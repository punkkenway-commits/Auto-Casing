#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SgGameMode.generated.h"

/** Turns any level into SALTGLASS: it only adds the director, which does the rest. */
UCLASS()
class ASgGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASgGameMode();

	virtual void BeginPlay() override;

	/** There is no pawn: the aircraft lives in the core. */
	virtual void RestartPlayer(AController* NewPlayer) override;
};
