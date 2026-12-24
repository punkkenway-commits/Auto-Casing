#include "Unreal/SgGameMode.h"

#include "Engine/World.h"
#include "Unreal/SgDirector.h"
#include "Unreal/SgPlayerController.h"

ASgGameMode::ASgGameMode()
{
	PlayerControllerClass = ASgPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	SpectatorClass = nullptr;
	HUDClass = nullptr;
}

void ASgGameMode::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->SpawnActor<ASgDirector>();
}

void ASgGameMode::RestartPlayer(AController* NewPlayer)
{
}
