#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SgDirector.generated.h"

class ASgPlayerController;
class FSgTour;
class SSgHud;
class UCameraComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UPrimitiveComponent;
class UProceduralMeshComponent;
class USgSynthComponent;
class USkyLightComponent;
class UVolumeTexture;
class UVolumetricCloudComponent;
class UTexture2D;

namespace sg
{
	class Game;
	enum class ModelId : uint16_t;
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
	static constexpr int32 GroundLevels = 8; // sg::Clipmap::kLevels
	static constexpr int32 SparkSections = 7;
	static constexpr int32 QuadsPerSection = 1000; // seven of these hold sg::Effects::kMaxQuads

	/** A model on show. It keeps its component from frame to frame, so that motion vectors stay right. */
	struct FSgCopy
	{
		UPrimitiveComponent* Mesh = nullptr; // a baked Static Mesh with its glass attached, or a procedural mesh with both
		UMaterialInstanceDynamic* Paint = nullptr;
		int32 Model = 0;
		uint32 SeenAt = 0;
		float Glow = 1.0f;
		float Flash = 0.0f;
		bool bScreens = false; // carries cockpit displays
	};

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY()
	TObjectPtr<UVolumetricCloudComponent> Billows; // single clouds, as real volumes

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
	TObjectPtr<UProceduralMeshComponent> HotAir;

	UPROPERTY()
	TObjectPtr<USgSynthComponent> Voice;

	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lamps;

	/** The ground: nested grids around the camera, from the finest to the coarsest. */
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Ground;

	/** What stands on the ground and never moves. */
	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Land;

	/** The map that running water left on the land. */
	UPROPERTY()
	TObjectPtr<UTexture2D> ReliefMap;

	/** The colours of the sky by direction, from the core's model of the air. */
	UPROPERTY()
	TObjectPtr<UTexture2D> SkyMap;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SkyPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CloudPaint;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BillowPaint; // none without its material
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WeatherPaint; // clouds from the OpenClouds plugin; none without it
	UPROPERTY()
	TObjectPtr<UVolumeTexture> CloudShape;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SeaPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SparkPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> HeatPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> LandPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GroundPaint;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SurfaceBase;

	/** The same with live displays, for the inside of a cockpit. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> CockpitBase;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FlameBase;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> GlassPaint;

	/** Holds on to everything the copies point at. */
	UPROPERTY()
	TArray<TObjectPtr<UObject>> Kept;

	TSharedPtr<sg::Game> Game;
	TSharedPtr<SSgHud> Hud;
#if !UE_BUILD_SHIPPING
	TSharedPtr<FSgTour> Tour;
#endif
	TMap<uint32, FSgCopy> Copies; // by sg::Instance::key
	TArray<FSgCopy> Spare;
	int32 SparkQuads[SparkSections] = {}; // quads last drawn in each section
	int32 LandPieces = 0;
	uint32 FrameSerial = 0;
	int32 GraphicsInUse = 0;
	uint32 SceneSerial = 0;
	uint32 GroundSerials[GroundLevels] = {};
	uint32 SkySerial = 0;
	FLinearColor FogAround = FLinearColor::Black;
	FLinearColor FogToSun = FLinearColor::Black;
	FVector LastEye = FVector::ZeroVector;
	bool bSeaInUse = false;
	bool bLandShown = true;
	bool bShowsWeather = false; // which clouds the volume draws

	void Prepare(UPrimitiveComponent& Mesh, bool bCastShadow) const;
	void LoadPaint();
	void ApplyMood(UMaterialInstanceDynamic& Paint) const;
	UMaterialInstanceDynamic* MakePaint(const TCHAR* Name, UProceduralMeshComponent* Mesh);
	void BuildDome();
	void BuildCloudDeck();
	/** Clouds and curtains of rain with the shapes of OpenClouds. */
	void ApplyWeather(const FLinearColor& Above, const FLinearColor& Beneath);
	void BuildLand();
	UProceduralMeshComponent& NextLandPiece();
	void ShowLand(bool bShow);
	FSgCopy& FindCopy(uint32 Key, int32 Model);
	UPrimitiveComponent* MakeModel(sg::ModelId Id);

	void ApplySky();
	void ApplyLight();
	void ApplyGround();
	void ApplyCamera(ASgPlayerController& Player, float Aspect, bool bCut);
	void ApplyGauges(UMaterialInstanceDynamic& Paint) const;
	void ApplyOptions();
	void ApplyCopies();
	void ApplySparks();
	void ApplyHeat();
	void ApplyLamps();
	void KeepProgress();
};
