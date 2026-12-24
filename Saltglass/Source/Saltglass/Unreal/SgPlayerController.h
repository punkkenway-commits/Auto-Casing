#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SgPlayerController.generated.h"

namespace sg
{
	struct RawInput;
}

/** Reports what is pressed. The bindings are in Core/SgInput.cpp, so that every platform behaves the same. */
UCLASS()
class ASgPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASgPlayerController();

	void ReadInput(sg::RawInput& Raw, const FVector2D& ViewSize);

	/** In flight the mouse steers and its pointer is hidden; menus show it. */
	void SetFlying(bool bNowFlying);

private:
	FVector2D Pointer = FVector2D(0.5, 0.5);
	bool bFlying = false;
	bool bModeChosen = false;
};
