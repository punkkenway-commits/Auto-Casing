#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SgDirector.generated.h"

class ASgPlayerController;
class SSgHud;
class UCameraComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;
class USgSynthComponent;
class USkyLightComponent;

namespace sg
{
	class Game;
}

/**
 * The one actor of the game. It owns the engine-free core, passes it input and time every frame, and shows
 * what the core asks for: light and sky, land, models, effects, the camera, the instruments and the sound.
 */
UCLASS(NotPlaceable, Transient)
class ASgDirector : public AActor
{
	GENERATED_BODY()

public:
	ASgDirector();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	static constexpr int32 LampCount = 4;
	static constexpr int32 SparkSections = 7;
	static constexpr int32 QuadsPerSection = 1000; // seven of these hold sg::Effects::kMaxQuads

	/** A model on show. It keeps its component from frame to frame, so that motion vectors stay right. */
	struct FSgCopy
	{
		UProceduralMeshComponent* Mesh = nullptr;
		UMaterialInstanceDynamic* Paint = nullptr;
		int32 Model = 0;
		uint32 SeenAt = 0;
		float Glow = 1.0f;
		float Flash = 0.0f;
	};

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Dome;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> CloudDeck;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Sea;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Sparks;

	UPROPERTY()
	TObjectPtr<USgSynthComponent> Voice;

	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lamps;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Land;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SkyPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CloudPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SeaPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SparkPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> LandPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SurfaceBase;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FlameBase;

	/** Holds on to everything the copies point at. */
	UPROPERTY()
	TArray<TObjectPtr<UObject>> Kept;

	TSharedPtr<sg::Game> Game;
	TSharedPtr<SSgHud> Hud;
	TMap<uint32, FSgCopy> Copies; // by sg::Instance::key
	TArray<FSgCopy> Spare;
	int32 SparkQuads[SparkSections] = {}; // quads last drawn in each section
	int32 LandPieces = 0;
	uint32 FrameSerial = 0;
	uint32 SceneSerial = 0;
	FVector LastEye = FVector::ZeroVector;
	bool bSeaInUse = false;
	bool bLandShown = true;

	void Prepare(UProceduralMeshComponent& Mesh, bool bCastShadow) const;
	void LoadPaint();
	UMaterialInstanceDynamic* MakePaint(const TCHAR* Name, UProceduralMeshComponent* Mesh);
	void BuildDome();
	void BuildCloudDeck();
	void BuildLand();
	UProceduralMeshComponent& NextLandPiece();
	void ShowLand(bool bShow);
	FSgCopy& FindCopy(uint32 Key, int32 Model);

	void ApplyLight();
	void ApplyCamera(ASgPlayerController& Player, float Aspect, bool bCut);
	void ApplyCopies();
	void ApplySparks();
	void ApplyLamps();
	void KeepProgress();
};
