#pragma once

#include "CoreMinimal.h"
#include "Core/SgModels.h"
#include "Engine/AssetUserData.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SgMeshShelf.generated.h"

class UStaticMesh;

/** Travels with a baked mesh and says which generated shape it was made from. */
UCLASS()
class USgMeshMark : public UAssetUserData
{
	GENERATED_BODY()

public:
	UPROPERTY()
	uint32 Fingerprint = 0;
};

/**
 * Keeps the models as Static Mesh assets, because Nanite and the distance fields of Lumen can only be prepared in the editor.
 * Content/Python/saltglass_meshes.py fills the shelf. The game works without it: whatever is missing is generated on the spot.
 */
UCLASS()
class USgMeshShelf : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The opaque part of a model as an asset, or null if there is none or, in the editor, if it is out of date. */
	static UStaticMesh* Find(sg::ModelId Id);

	/** True if any asset is missing or was made from an older shape. Always false in a packaged game. */
	UFUNCTION(BlueprintCallable, Category = "Saltglass")
	static bool IsOutdated();

	/** Makes the assets that are missing or out of date and saves them. Returns how many it made, or -1 if something failed. */
	UFUNCTION(BlueprintCallable, Category = "Saltglass")
	static int32 Bake();
};
