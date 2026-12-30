#include "Unreal/SgDirector.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Core/SgGame.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "Engine/VolumeTexture.h"
#include "Engine/World.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "Math/SHMath.h"
#include "ProceduralMeshComponent.h"
#include "TextureResource.h"
#include "Unreal/SgCloudShape.h"
#include "Unreal/SgConvert.h"
#include "Unreal/SgMeshSection.h"
#include "Unreal/SgMeshShelf.h"
#include "Unreal/SgPlayerController.h"
#include "Unreal/SgSaveGame.h"
#include "Unreal/SgSynthComponent.h"
#include "Unreal/SgTour.h"
#include "Unreal/SSgHud.h"

DEFINE_LOG_CATEGORY_STATIC(LogSaltglass, Log, All);

namespace
{
	const TCHAR* const SaveSlot = TEXT("Saltglass");

	// A white wall facing the sun at power 1 reflects a brightness of 2.57, as in the browser preview.
	// Unreal divides by pi when light leaves a matt surface.
	constexpr float SunLux = 2.57f * UE_PI;

	constexpr double DomeSize = 4.0e7;        // half an edge of the box that carries the sky
	constexpr float FogEnds = 3.0e7f;         // nearer than the sky, farther than any land
	constexpr float FogForHaze = 20.8f;       // density at which fog hides 63 % at a distance of one metre

	TAutoConsoleVariable<int32> OpenCloudsWanted(TEXT("sg.OpenClouds"), 1, TEXT("1: clouds and rain with the shapes of the OpenClouds plugin. 0: the clouds the game had before."));

	const FName GlowName(TEXT("Glow"));
	const FName FlashName(TEXT("Flash"));
	const FName NightName(TEXT("Night"));

	static_assert(sg::Clipmap::kLevels == 8, "ASgDirector::GroundLevels says the same");

	/** A texture of plain numbers, smooth and without repeats. */
	UTexture2D* MakeTexture(int32 Width, int32 Height, EPixelFormat Format, const void* Pixels, SIZE_T Bytes)
	{
		UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, Format);
		if (!Texture)
		{
			return nullptr;
		}
		Texture->SRGB = false;
		Texture->Filter = TF_Bilinear;
		Texture->AddressX = TA_Clamp;
		Texture->AddressY = TA_Clamp;
		Texture->NeverStream = true;
		FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
		FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Pixels, Bytes);
		Mip.BulkData.Unlock();
		Texture->UpdateResource();
		return Texture;
	}

	/**
	 * The sky as the sky light wants it: a cube whose smaller and smaller pictures are what rougher and rougher surfaces
	 * mirror, and the light that arrives at a matt surface from every side.
	 */
	UTextureCube* MakeSkyCube(const sg::Atmosphere& Air, int32 Size, FSHVectorRGB3& OutLight, float& OutBrightness)
	{
		UTextureCube* Cube = UTextureCube::CreateTransient(Size, Size, PF_FloatRGBA);
		if (!Cube)
		{
			return nullptr;
		}
		Cube->SRGB = false;
		Cube->Filter = TF_Trilinear;
		Cube->NeverStream = true;
		const int32 Levels = FMath::CeilLogTwo(Size) + 1;
		double Sum = 0.0, Solid = 0.0;
		for (int32 Level = 0; Level < Levels; ++Level)
		{
			const int32 Edge = FMath::Max(Size >> Level, 1);
			if (Level > 0)
			{
				Cube->GetPlatformData()->Mips.Add(new FTexture2DMipMap(Edge, Edge, 1));
			}
			// The roughness that ReflectionEnvironmentShared.ush reads from this level.
			const float Rough = Level == 0 ? 0.0f : FMath::Min(FMath::Pow(2.0f, (1.0f - static_cast<float>(Levels - 2 - Level)) / 1.2f), 1.0f);
			const bool bMeasure = Edge == 32 || (Size < 32 && Level == 0);
			TArray<FFloat16Color> Pixels;
			Pixels.Reserve(Edge * Edge * 6);
			for (int32 Face = 0; Face < 6; ++Face)
			{
				for (int32 Row = 0; Row < Edge; ++Row)
				{
					for (int32 Column = 0; Column < Edge; ++Column)
					{
						const float U = (static_cast<float>(Column) + 0.5f) * 2.0f / static_cast<float>(Edge) - 1.0f;
						const float V = (static_cast<float>(Row) + 0.5f) * 2.0f / static_cast<float>(Edge) - 1.0f;
						const sg::Vec3 Sides[6] = { { 1.0f, -V, -U }, { -1.0f, -V, U }, { U, 1.0f, V }, { U, -1.0f, -V }, { U, -V, 1.0f }, { -U, -V, -1.0f } };
						const sg::Vec3 Way = sg::normalize(Sides[Face]);
						Pixels.Add(FFloat16Color(SgConvert::Colour(Air.look(Way, Rough))));
						if (bMeasure)
						{
							const FLinearColor Light = SgConvert::Colour(Air.look(Way));
							const float Weight = 4.0f / (static_cast<float>(Edge * Edge) * FMath::Pow(1.0f + U * U + V * V, 1.5f));
							const FSHVector3 Basis = FSHVector3::SHBasisFunction(SgConvert::Direction(Way));
							OutLight.R += Basis * (Light.R * Weight);
							OutLight.G += Basis * (Light.G * Weight);
							OutLight.B += Basis * (Light.B * Weight);
							Sum += static_cast<double>(Light.GetLuminance() * Weight);
							Solid += static_cast<double>(Weight);
						}
					}
				}
			}
			FTexture2DMipMap& Mip = Cube->GetPlatformData()->Mips[Level];
			const int64 Bytes = static_cast<int64>(Pixels.Num()) * static_cast<int64>(sizeof(FFloat16Color));
			Mip.BulkData.Lock(LOCK_READ_WRITE);
			FMemory::Memcpy(Mip.BulkData.Realloc(Bytes), Pixels.GetData(), Bytes);
			Mip.BulkData.Unlock();
		}
		OutBrightness = Solid > 0.0 ? static_cast<float>(Sum / Solid) : 1.0f;
		Cube->UpdateResource();
		return Cube;
	}
}

ASgDirector::ASgDirector()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Stage = CreateDefaultSubobject<USceneComponent>(TEXT("Stage"));
	Stage->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Stage);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Stage);
	Camera->bConstrainAspectRatio = false;
	FPostProcessSettings& Look = Camera->PostProcessSettings;
	Look.bOverride_AutoExposureMethod = true;
	Look.AutoExposureMethod = AEM_Manual;
	Look.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Look.AutoExposureApplyPhysicalCameraExposure = false;
	Look.bOverride_AutoExposureBias = true;
	Look.AutoExposureBias = 0.0f;
	Look.bOverride_BloomIntensity = true;
	Look.BloomIntensity = 0.55f;
	Look.bOverride_VignetteIntensity = true;
	Look.VignetteIntensity = 0.35f;
	Look.bOverride_LensFlareIntensity = true;
	Look.LensFlareIntensity = 0.0f;
	Look.bOverride_MotionBlurAmount = true;
	Look.MotionBlurAmount = 0.0f;
	Look.bOverride_ColorSaturation = true;
	Look.ColorSaturation = FVector4(1.08, 1.08, 1.08, 1.0);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Stage);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->DynamicShadowDistanceMovableLight = 400000.0f;
	Sun->DynamicShadowCascades = 4;
	Sun->CascadeDistributionExponent = 4.0f;
	Sun->bAtmosphereSunLight = true; // the fog and the clouds glow in the direction of this light
	Sun->bCastCloudShadows = true;
	Sun->CloudShadowExtent = 40.0f;
	// Shafts of light: bright sky smeared away from the sun, and gaps in the haze behind what stands in front of it.
	Sun->bEnableLightShaftBloom = true;
	Sun->BloomScale = 0.0f;
	Sun->bEnableLightShaftOcclusion = true;
	Sun->OcclusionMaskDarkness = 0.55f;
	Sun->OcclusionDepthRange = 6.0e6f; // everything but the sky casts them

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Stage);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = false;
	SkyLight->bLowerHemisphereIsBlack = false; // the sky given in ApplySky holds the ground too

	Billows = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Billows"));
	Billows->SetupAttachment(Stage);
	Billows->SetVisibility(false);
	Billows->TracingMaxDistance = 60.0f;
	Billows->Material.Reset(); // set in BuildPaints

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Stage);
	Fog->FogHeightFalloff = 0.001f; // half as dense ten kilometres up
	Fog->FogCutoffDistance = FogEnds;
	Fog->DirectionalInscatteringExponent = 5.0f;
	Fog->DirectionalInscatteringStartDistance = 0.0f;

	for (int32 Level = 0; Level < GroundLevels; ++Level)
	{
		UProceduralMeshComponent* Grid = CreateDefaultSubobject<UProceduralMeshComponent>(*FString::Printf(TEXT("Ground%d"), Level));
		Grid->SetupAttachment(Stage);
		Prepare(*Grid, true);
		Ground.Add(Grid);
	}

	Dome = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Dome"));
	Dome->SetupAttachment(Stage);
	Prepare(*Dome, false);

	CloudDeck = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CloudDeck"));
	CloudDeck->SetupAttachment(Stage);
	Prepare(*CloudDeck, false);

	Sea = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Sea"));
	Sea->SetupAttachment(Stage);
	Prepare(*Sea, false);

	Sparks = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Sparks"));
	Sparks->SetupAttachment(Stage);
	Prepare(*Sparks, false);
	Sparks->TranslucencySortPriority = 10; // over the cloud deck

	HotAir = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("HotAir"));
	HotAir->SetupAttachment(Stage);
	Prepare(*HotAir, false);
	HotAir->TranslucencySortPriority = 9;

	Voice = CreateDefaultSubobject<USgSynthComponent>(TEXT("Voice"));
	Voice->SetupAttachment(Stage);

	for (int32 Index = 0; Index < LampCount; ++Index)
	{
		UPointLightComponent* Lamp = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Lamp%d"), Index));
		Lamp->SetupAttachment(Stage);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->IntensityUnits = ELightUnits::Candelas;
		Lamp->Intensity = 0.0f;
		Lamp->SetCastShadows(false);
		Lamps.Add(Lamp);
	}
}

void ASgDirector::Prepare(UPrimitiveComponent& Mesh, bool bCastShadow) const
{
	Mesh.SetMobility(EComponentMobility::Movable);
	Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh.SetGenerateOverlapEvents(false);
	Mesh.SetCanEverAffectNavigation(false);
	Mesh.SetCastShadow(bCastShadow);
	Mesh.SetReceivesDecals(false);
}

void ASgDirector::BeginPlay()
{
	Super::BeginPlay();

	LoadPaint();
	BuildDome();
	BuildCloudDeck();

	Game = MakeShared<sg::Game>();
	Game->canQuit = true;
	std::string Progress;
	if (UGameplayStatics::DoesSaveGameExist(SaveSlot, 0))
	{
		if (const USgSaveGame* Saved = Cast<USgSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0)))
		{
			Progress = TCHAR_TO_UTF8(*Saved->Progress);
		}
	}
	Game->start(Progress);
	Voice->Listen(Game);
#if !UE_BUILD_SHIPPING
	Tour = FSgTour::FromCommandLine();
#endif

	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		SAssignNew(Hud, SSgHud, Game).Visibility(EVisibility::HitTestInvisible);
		Viewport->AddViewportWidgetContent(Hud.ToSharedRef(), 10);
	}

	// Tab, the arrow keys and the sticks belong to the game and must not move the focus between widgets.
	const TSharedRef<FNavigationConfig> NoNavigation = MakeShared<FNavigationConfig>();
	NoNavigation->bTabNavigation = false;
	NoNavigation->bKeyNavigation = false;
	NoNavigation->bAnalogNavigation = false;
	FSlateApplication::Get().SetNavigationConfig(NoNavigation);
}

void ASgDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->bDisableWorldRendering = false;
		if (Hud.IsValid())
		{
			Viewport->RemoveViewportWidgetContent(Hud.ToSharedRef());
		}
	}
	Hud.Reset();
	Voice->Stop();
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetNavigationConfig(MakeShared<FNavigationConfig>());
	}
	Super::EndPlay(EndPlayReason);
}

void ASgDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	ASgPlayerController* Player = Cast<ASgPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Game.IsValid() || !Viewport || !Player)
	{
		return;
	}
	if (Player->GetViewTarget() != this)
	{
		Player->SetViewTarget(this);
		AddTickPrerequisiteActor(Player); // keys first, then the game
	}

	FVector2D ViewSize(1920.0, 1080.0);
	Viewport->GetViewportSize(ViewSize);
	if (ViewSize.X < 2.0 || ViewSize.Y < 2.0)
	{
		return; // minimised
	}
	const float Aspect = static_cast<float>(ViewSize.X / ViewSize.Y);

	sg::RawInput Raw;
	Player->ReadInput(Raw, ViewSize);
#if PLATFORM_ANDROID || PLATFORM_IOS
	Game->displayHeight = 400.0f; // a phone held sideways needs larger instruments, however many pixels it has
#else
	Game->displayHeight = static_cast<float>(ViewSize.Y);
#endif
	bool bTouring = false;
#if !UE_BUILD_SHIPPING
	if (Tour.IsValid())
	{
		bTouring = true;
		if (!Tour->Step(*Game, Raw, DeltaSeconds))
		{
			Tour.Reset();
			UKismetSystemLibrary::QuitGame(this, Player, EQuitPreference::Quit, false);
			return;
		}
	}
#endif
	Game->update(DeltaSeconds, Raw, Aspect);
	if (!bTouring && !FSlateApplication::Get().IsActive())
	{
		Game->suspend();
	}
	Player->SetFlying(Game->screen == sg::Screen::Flying && Game->panel == sg::Panel::None);

	Viewport->bDisableWorldRendering = !Game->showWorld;
	bool bCut = false;
	if (SceneSerial != Game->sceneSerial)
	{
		SceneSerial = Game->sceneSerial;
		BuildLand();
		bCut = true;
	}
	ShowLand(Game->outdoors);
	if (Game->outdoors && Game->showWorld)
	{
		ApplyGround();
	}
	ApplySky();
	ApplyLight();
	ApplyCamera(*Player, Aspect, bCut);
	ApplyOptions();
	ApplyCopies();
	ApplySparks();
	ApplyHeat();
	ApplyLamps();

	if (Game->saveWanted)
	{
		Game->saveWanted = false;
		if (!bTouring)
		{
			KeepProgress();
		}
	}
	if (Game->quitWanted)
	{
		Game->quitWanted = false;
		UKismetSystemLibrary::QuitGame(this, Player, EQuitPreference::Quit, false);
	}
}

// ---- Materials ------------------------------------------------------------------------------------

void ASgDirector::LoadPaint()
{
	const auto Find = [](const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name));
	};
	SurfaceBase = Find(TEXT("M_SgSurface"));
	CockpitBase = Find(TEXT("M_SgCockpit"));
	FlameBase = Find(TEXT("M_SgFlame"));
	GlassPaint = Find(TEXT("M_SgGlass"));
	if (!SurfaceBase)
	{
		const FString Advice = TEXT("SALTGLASS: the materials are missing. In the editor choose Tools > Execute Python Script and run Content/Python/saltglass_materials.py, then play again.");
		UE_LOG(LogSaltglass, Warning, TEXT("%s"), *Advice);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 60.0f, FColor::Orange, Advice);
		}
		SurfaceBase = UMaterial::GetDefaultMaterial(MD_Surface);
	}
	LandPaint = UMaterialInstanceDynamic::Create(SurfaceBase, this);
	UMaterialInterface* const GroundBase = Find(TEXT("M_SgGround"));
	GroundPaint = UMaterialInstanceDynamic::Create(GroundBase ? GroundBase : SurfaceBase.Get(), this);
	for (UProceduralMeshComponent* Grid : Ground)
	{
		Grid->SetMaterial(0, GroundPaint);
	}
	SkyPaint = MakePaint(TEXT("M_SgSky"), Dome);
	CloudPaint = MakePaint(TEXT("M_SgClouds"), CloudDeck);
	if (UMaterialInterface* BillowBase = Find(TEXT("M_SgBillows")))
	{
		CloudShape = SgCloudShape::Make();
		BillowPaint = UMaterialInstanceDynamic::Create(BillowBase, this);
		BillowPaint->SetTextureParameterValue(TEXT("Shape3"), CloudShape);
		Billows->SetMaterial(BillowPaint);
	}
	if (UMaterialInterface* WeatherBase = Find(TEXT("M_SgOpenClouds")))
	{
		WeatherPaint = UMaterialInstanceDynamic::Create(WeatherBase, this);
	}
	SeaPaint = MakePaint(TEXT("M_SgWater"), Sea);
	SparkPaint = MakePaint(TEXT("M_SgEffects"), Sparks);
	HeatPaint = Find(TEXT("M_SgHeat")); // without it the air stays still
}

void ASgDirector::ApplyMood(UMaterialInstanceDynamic& Paint) const
{
	const sg::Environment& Env = Game->world.env;
	Paint.SetScalarParameterValue(NightName, Env.night);
	// What daylight brings into a room
	Paint.SetVectorParameterValue(TEXT("Daylight"), SgConvert::Colour(Env.horizon, 0.10f) + SgConvert::Colour(Env.sun, 0.05f * Env.sunPower));
}

UMaterialInstanceDynamic* ASgDirector::MakePaint(const TCHAR* Name, UProceduralMeshComponent* Mesh)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name));
	if (!Base)
	{
		// Without its material the sky or an effect would only hide the rest.
		Mesh->SetHiddenInGame(true);
		Base = UMaterial::GetDefaultMaterial(MD_Surface);
	}
	return UMaterialInstanceDynamic::Create(Base, this);
}

// ---- Geometry that stays --------------------------------------------------------------------------

void ASgDirector::BuildDome()
{
	// The sky is painted by direction, so a box around the camera is as good as a sphere.
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		const FVector Side((Corner & 1) ? 1.0 : -1.0, (Corner & 2) ? 1.0 : -1.0, (Corner & 4) ? 1.0 : -1.0);
		Positions.Add(Side * DomeSize);
		Normals.Add(-Side.GetSafeNormal());
	}
	const TArray<int32> Triangles =
	{
		0, 1, 3, 0, 3, 2,
		4, 6, 7, 4, 7, 5,
		0, 4, 5, 0, 5, 1,
		2, 3, 7, 2, 7, 6,
		0, 2, 6, 0, 6, 4,
		1, 5, 7, 1, 7, 3
	};
	const TArray<FVector2D> NoUVs;
	Dome->CreateMeshSection_LinearColor(0, Positions, Triangles, Normals, NoUVs, NoUVs, NoUVs, NoUVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
	Dome->SetMaterial(0, SkyPaint);
}

void ASgDirector::BuildCloudDeck()
{
	// Rings that widen towards the horizon. The material lifts them into waves.
	constexpr int32 Rings = 90;
	constexpr int32 Sides = 128;
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	for (int32 Ring = 0; Ring <= Rings; ++Ring)
	{
		const double T = static_cast<double>(Ring) / Rings;
		const double Radius = (30.0 + 1700.0 * T + 88000.0 * T * T * T * T) * SgConvert::UnitsPerMetre;
		for (int32 Side = 0; Side <= Sides; ++Side)
		{
			const double Angle = 2.0 * UE_DOUBLE_PI * Side / Sides;
			Positions.Add(FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.0));
			Normals.Add(FVector::UpVector);
		}
	}
	for (int32 Ring = 0; Ring < Rings; ++Ring)
	{
		for (int32 Side = 0; Side < Sides; ++Side)
		{
			const int32 A = Ring * (Sides + 1) + Side;
			const int32 B = A + Sides + 1;
			Triangles.Append({ A, B, A + 1, A + 1, B, B + 1 });
		}
	}
	const TArray<FVector2D> NoUVs;
	CloudDeck->CreateMeshSection_LinearColor(0, Positions, Triangles, Normals, NoUVs, NoUVs, NoUVs, NoUVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false, false);
	CloudDeck->SetMaterial(0, CloudPaint);
	CloudDeck->SetVisibility(false);
}

UProceduralMeshComponent& ASgDirector::NextLandPiece()
{
	if (LandPieces == Land.Num())
	{
		UProceduralMeshComponent* Piece = NewObject<UProceduralMeshComponent>(this);
		Piece->SetupAttachment(GetRootComponent());
		Prepare(*Piece, true);
		Piece->RegisterComponent();
		Land.Add(Piece);
	}
	return *Land[LandPieces++];
}

void ASgDirector::BuildLand()
{
	const sg::Scenery& Scenery = Game->world.scenery;
	LandPieces = 0;
	for (const sg::StaticChunk& Chunk : Scenery.chunks)
	{
		UProceduralMeshComponent& Piece = NextLandPiece();
		SgMeshSection::Fill(Piece, Chunk.mesh);
		Piece.SetWorldLocation(SgConvert::Point(Chunk.origin));
		Piece.SetCastShadow(Chunk.lies == sg::StaticChunk::Lies::Up);
		Piece.SetCullDistance(Chunk.seen * 100.0f); // zero: seen from anywhere
	}
	for (int32 Index = 0; Index < Land.Num(); ++Index)
	{
		if (Index < LandPieces)
		{
			Land[Index]->SetMaterial(0, LandPaint);
		}
		else
		{
			Land[Index]->ClearAllMeshSections();
		}
		Land[Index]->SetVisibility(Index < LandPieces);
	}

	Sea->ClearAllMeshSections();
	bSeaInUse = Scenery.terrain.hasWater();
	if (bSeaInUse)
	{
		sg::MeshData Surface;
		Scenery.terrain.buildWater(Surface);
		SgMeshSection::Fill(*Sea, Surface);
		Sea->SetMaterial(0, SeaPaint);
	}
	bLandShown = false; // ShowLand follows
	ShowLand(true);

	// What the ground is made of: four materials, and the map that running water left.
	const sg::GroundLayer* Strata = Scenery.terrain.layers();
	for (int32 Index = 0; Index < sg::kLayers; ++Index)
	{
		FLinearColor First = SgConvert::Colour(Strata[Index].a);
		FLinearColor Second = SgConvert::Colour(Strata[Index].b);
		First.A = Strata[Index].rough;
		Second.A = static_cast<float>(Strata[Index].style);
		GroundPaint->SetVectorParameterValue(*FString::Printf(TEXT("LayerA%d"), Index), First);
		GroundPaint->SetVectorParameterValue(*FString::Printf(TEXT("LayerB%d"), Index), Second);
	}
	GroundPaint->SetScalarParameterValue(TEXT("Shore"), Scenery.terrain.hasWater() ? Scenery.terrain.waterLevel() : -1.0e6f);
	if (const sg::Relief* Relief = Scenery.terrain.relief())
	{
		ReliefMap = MakeTexture(Relief->nx, Relief->ny, PF_R8G8B8A8, Relief->map.data(), Relief->map.size());
		const float Edge = 0.5f * Relief->cell; // texels stand on the points of the grid
		GroundPaint->SetVectorParameterValue(TEXT("ReliefBox"), FLinearColor(Relief->x0 - Edge, Relief->y0 - Edge, 1.0f / Relief->sizeX(), 1.0f / Relief->sizeY()));
	}
	else
	{
		constexpr uint8 Flat[4] = { 128, 128, 0, 128 };
		ReliefMap = MakeTexture(1, 1, PF_R8G8B8A8, Flat, sizeof(Flat));
		GroundPaint->SetVectorParameterValue(TEXT("ReliefBox"), FLinearColor(1.0e9f, 1.0e9f, 1.0f, 1.0f));
	}
	GroundPaint->SetTextureParameterValue(TEXT("Relief"), ReliefMap);

	ApplyMood(*LandPaint);
	for (const TPair<uint32, FSgCopy>& Pair : Copies)
	{
		ApplyMood(*Pair.Value.Paint);
	}
	for (const FSgCopy& Copy : Spare)
	{
		ApplyMood(*Copy.Paint);
	}
}

void ASgDirector::ShowLand(bool bShow)
{
	if (bLandShown == bShow)
	{
		return;
	}
	bLandShown = bShow;
	for (int32 Index = 0; Index < LandPieces; ++Index)
	{
		Land[Index]->SetVisibility(bShow);
	}
	for (UProceduralMeshComponent* Grid : Ground)
	{
		Grid->SetVisibility(bShow);
	}
	Sea->SetVisibility(bShow && bSeaInUse);
}

// ---- Every frame ----------------------------------------------------------------------------------

void ASgDirector::ApplyGround()
{
	// The core moves the grids with the camera and says which ones have changed.
	const sg::Clipmap& Nest = Game->ground();
	for (int32 Index = 0; Index < GroundLevels; ++Index)
	{
		const sg::Clipmap::Level& Level = Nest.level(Index);
		if (GroundSerials[Index] != Level.serial)
		{
			GroundSerials[Index] = Level.serial;
			SgMeshSection::FillGround(*Ground[Index], Level, Index == 0);
			Ground[Index]->SetMaterial(0, GroundPaint);
		}
	}
}

void ASgDirector::ApplySky()
{
	const sg::Atmosphere& Air = Game->sky();
	const uint32 Serial = Air.serial() * 2 + (Game->outdoors ? 3 : 2); // never zero
	if (SkySerial == Serial)
	{
		return;
	}
	SkySerial = Serial;

	// The table goes to the sky dome, and to the sky light, which lights the world with it.
	TArray<FFloat16Color> Pixels;
	Pixels.Reserve(static_cast<int32>(Air.table().size()));
	for (const sg::Color& Texel : Air.table())
	{
		Pixels.Add(FFloat16Color(SgConvert::Colour(Texel)));
	}
	SkyMap = MakeTexture(sg::Atmosphere::kWide, sg::Atmosphere::kTall * sg::Atmosphere::kSlices, PF_FloatRGBA, Pixels.GetData(), Pixels.Num() * sizeof(FFloat16Color));
	SkyPaint->SetTextureParameterValue(TEXT("SkyMap"), SkyMap);
	FSHVectorRGB3 Around;
	float Brightness = 1.0f;
	if (UTextureCube* Cube = MakeSkyCube(Air, SkyLight->CubemapResolution, Around, Brightness))
	{
		SkyLight->SetPreFilteredSky(Cube, Around, Brightness);
	}

	// Haze takes the colour of the sky just above the horizon, beside the sun and towards it.
	const sg::Environment& Env = Game->light;
	const sg::Vec3 ToSun = sg::normalize(sg::Vec3(Env.sunDir.x, Env.sunDir.y, 0.004f));
	const FLinearColor Beside = SgConvert::Colour(Air.look(sg::normalize(sg::Vec3(-Env.sunDir.y, Env.sunDir.x, 0.004f))));
	const FLinearColor Towards = SgConvert::Colour(Air.look(ToSun));
	FogAround = Game->outdoors ? Beside : SgConvert::Colour(Env.fog);
	FogToSun = Game->outdoors ? FLinearColor(FMath::Max(Towards.R - Beside.R, 0.0f), FMath::Max(Towards.G - Beside.G, 0.0f), FMath::Max(Towards.B - Beside.B, 0.0f)) : FLinearColor::Black;
	Sun->SetBloomThreshold(0.8f * Env.sunPower * FMath::Max3(Env.horizon.r, Env.horizon.g, Env.horizon.b));
}

void ASgDirector::ApplyLight()
{
	const sg::Environment& Env = Game->light;
	const float Flash = Game->fx.skyFlash;
	const float Eye = Game->view.pos.z;
	const bool bWeather = Game->outdoors && Env.cloudCover > 0.02f && WeatherPaint && GraphicsInUse != 3 && OpenCloudsWanted.GetValueOnGameThread() != 0;
	// Under a deck of real volumes the shadow of the clouds takes the light away instead.
	const float Overcast = Game->outdoors && !bWeather && Eye < Env.cloudBase ? 1.0f - 0.72f * sg::smoothstep(0.55f, 1.0f, Env.cloudCover) : 1.0f;

	Sun->SetWorldRotation((-SgConvert::Direction(Env.sunDir)).Rotation());
	Sun->SetLightColor(SgConvert::Colour(Env.sun));
	Sun->SetIntensity(SunLux * Env.sunPower * Overcast);

	SkyLight->SetIntensity(1.0f + 1.5f * Flash);

	Fog->SetFogDensity(FogForHaze / FMath::Max(Env.haze, 200.0f));
	Fog->SetFogInscatteringColor(FogAround);
	Fog->SetDirectionalInscatteringColor(FogToSun);

	Camera->PostProcessSettings.AutoExposureBias = FMath::Log2(FMath::Max(Env.exposure, 0.05f));

	// Whether the sun, the stars and the high clouds can be seen from here.
	const float Clear = 1.0f - (Eye < Env.cloudTop ? sg::smoothstep(0.88f, 1.0f, Env.cloudCover) : 0.0f);
	for (UMaterialInstanceDynamic* Paint : { SkyPaint.Get(), CloudPaint.Get(), SeaPaint.Get(), SparkPaint.Get() })
	{
		Paint->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(Env.sunDir.x, Env.sunDir.y, Env.sunDir.z, 0.0f));
		Paint->SetVectorParameterValue(TEXT("Sun"), SgConvert::Colour(Env.sun));
		Paint->SetVectorParameterValue(TEXT("Zenith"), SgConvert::Colour(Env.zenith));
		Paint->SetVectorParameterValue(TEXT("Horizon"), SgConvert::Colour(Env.horizon));
		Paint->SetVectorParameterValue(TEXT("Fog"), SgConvert::Colour(Env.fog));
		Paint->SetScalarParameterValue(TEXT("SunPower"), Env.sunPower);
		Paint->SetScalarParameterValue(TEXT("Storm"), Env.storm);
		Paint->SetScalarParameterValue(TEXT("Lightning"), Flash);
	}
	Sun->SetBloomScale(Game->outdoors ? 0.22f * Clear * (1.0f - Env.storm) : 0.0f);
	SkyPaint->SetScalarParameterValue(NightName, Env.night);
	SkyPaint->SetScalarParameterValue(TEXT("Clear"), Clear);
	SkyPaint->SetScalarParameterValue(TEXT("Outdoors"), Game->outdoors ? 1.0f : 0.0f);
	SeaPaint->SetVectorParameterValue(TEXT("Water"), SgConvert::Colour(Env.water));
	SparkPaint->SetScalarParameterValue(TEXT("Haze"), FMath::Max(Env.haze, 200.0f)); // these do their own fogging

	// A solid layer of cloud. A thinner cover is made of single clouds: volumes, or sprites at the LOW setting.
	const bool bDeck = Game->outdoors && Env.cloudCover > 0.93f && !bWeather;
	const bool bBillows = Game->outdoors && !bDeck && Env.cloudCover > 0.02f && BillowPaint && GraphicsInUse != 3 && !bWeather;
	Game->fx.cloudSprites = !bBillows && !bWeather;
	if (bShowsWeather != bWeather)
	{
		bShowsWeather = bWeather;
		Billows->SetMaterial(bWeather ? WeatherPaint : BillowPaint);
		Billows->SetViewSampleCountScale(bWeather ? 1.5f : 1.0f);
		Billows->SetShadowViewSampleCountScale(bWeather ? 0.6f : 1.0f);
		Billows->SetShadowTracingDistance(bWeather ? 4.0f : 15.0f);
	}
	Billows->SetVisibility(bBillows || bWeather);
	const FLinearColor Strike = FLinearColor(0.6f, 0.7f, 0.95f) * (0.6f * Flash);
	const FLinearColor Above = SgConvert::Colour(Game->sky().ambient(sg::Vec3(0.0f, 0.0f, 1.0f))) + Strike;
	const FLinearColor Beneath = SgConvert::Colour(Game->sky().ambient(sg::Vec3(0.0f, 0.0f, -1.0f))) + Strike;
	// A closed deck leaves the land as much light as it did when the deck was a sheet.
	const float Shade = bWeather ? FMath::Lerp(1.0f, 0.72f, sg::smoothstep(0.55f, 1.0f, Env.cloudCover)) : 1.0f;
	if (Sun->CloudShadowOnSurfaceStrength != Shade)
	{
		Sun->CloudShadowOnSurfaceStrength = Shade;
		Sun->MarkRenderStateDirty();
	}
	if (bWeather)
	{
		ApplyWeather(Above, Beneath);
	}
	if (bBillows)
	{
		Billows->SetLayerBottomAltitude(Env.cloudBase * 0.001f);
		Billows->SetLayerHeight(FMath::Max(Env.cloudTop - Env.cloudBase, 200.0f) * 0.001f);
		BillowPaint->SetVectorParameterValue(TEXT("Above"), Above);
		BillowPaint->SetVectorParameterValue(TEXT("Beneath"), Beneath);
		BillowPaint->SetScalarParameterValue(TEXT("Cover"), Env.cloudCover);
		BillowPaint->SetScalarParameterValue(TEXT("CloudBase"), Env.cloudBase);
		BillowPaint->SetScalarParameterValue(TEXT("CloudTop"), Env.cloudTop);
	}
	CloudDeck->SetVisibility(bDeck);
	if (bDeck)
	{
		const bool bBelow = Eye < (Env.cloudBase + Env.cloudTop) * 0.5f;
		CloudDeck->SetWorldLocation(SgConvert::Point(sg::Vec3(Game->view.pos.x, Game->view.pos.y, bBelow ? Env.cloudBase : Env.cloudTop)));
		CloudPaint->SetScalarParameterValue(TEXT("Below"), bBelow ? 1.0f : 0.0f);
		CloudPaint->SetScalarParameterValue(TEXT("Swell"), bBelow ? 260.0f : 520.0f);
		CloudPaint->SetScalarParameterValue(TEXT("Cover"), Env.cloudCover);
	}
}

void ASgDirector::ApplyWeather(const FLinearColor& Above, const FLinearColor& Beneath)
{
	// The names and the units are those of the plugin's shaders: kilometres, and offsets in repeats of its weather map.
	const sg::Environment& Env = Game->light;
	const float Base = Env.cloudBase * 0.001f;
	const float Deep = FMath::Max(Env.cloudTop - Env.cloudBase, 200.0f) * 0.001f;
	const float Closed = sg::smoothstep(0.55f, 0.97f, Env.cloudCover); // from heaps to a sheet
	const float Repeat = FMath::Lerp(22.0f, 17.0f, Closed);
	const float Wet = 0.18f * Env.rain;
	// The shapes close up sooner than the game's numbers say: leave gaps until the deck is meant to be shut.
	const float Cover = Env.cloudCover - 0.24f * sg::smoothstep(0.6f, 0.84f, Env.cloudCover) * (1.0f - sg::smoothstep(0.9f, 0.97f, Env.cloudCover));

	// With rain the volume reaches down to the sea.
	const float Bottom = Wet > 0.0f ? 0.045f : Base;
	const float Height = Base + Deep - Bottom;
	if (Billows->LayerBottomAltitude != Bottom)
	{
		Billows->SetLayerBottomAltitude(Bottom);
	}
	if (Billows->LayerHeight != Height)
	{
		Billows->SetLayerHeight(Height);
	}

	const double Seconds = GetWorld()->GetTimeSeconds();
	const double Kilometres = Seconds * 0.001;
	const FVector2D Wind(0.914, 0.406);
	const double Speed = 10.0 + 14.0 * Env.storm;
	const double Shift = FMath::Frac(0.37 * static_cast<double>(static_cast<int32>(Game->picked)) + 0.17); // another sky for every sortie
	const FLinearColor Drift(FMath::Frac(Wind.X * Speed * Kilometres / Repeat + Shift), FMath::Frac(Wind.Y * Speed * Kilometres / Repeat + Shift * 3.7), 0.0f, 0.0f);
	const FLinearColor Flow(FMath::Frac(Kilometres * 0.079 + Shift), FMath::Frac(Kilometres * 0.143), FMath::Frac(Kilometres * 0.154), 0.0f);
	// Thin layers hold as much water as the deeper ones that the shapes were made for.
	const float Dense = FMath::Clamp(2.0f / Deep, 1.0f, 3.0f);

	WeatherPaint->SetVectorParameterValue(TEXT("Above"), Above);
	WeatherPaint->SetVectorParameterValue(TEXT("Beneath"), Beneath);
	WeatherPaint->SetVectorParameterValue(TEXT("OcDeck"), FLinearColor(Base, Deep, Repeat, Cover));
	WeatherPaint->SetVectorParameterValue(TEXT("OcOptics"), FLinearColor(1.4f * Dense, FMath::Lerp(0.97f, 0.80f, Closed), FMath::Lerp(0.0f, 0.09f, Closed), 0.0f));
	WeatherPaint->SetVectorParameterValue(TEXT("OcDrift"), Drift);
	WeatherPaint->SetVectorParameterValue(TEXT("OcFlow"), Flow);
	WeatherPaint->SetVectorParameterValue(TEXT("OcForm"), FLinearColor(0.0f, 0.0f, 0.7f, 0.0f));
	WeatherPaint->SetVectorParameterValue(TEXT("OcWind"), FLinearColor(Wind.X, Wind.Y, 0.0f, 0.0f));
	WeatherPaint->SetVectorParameterValue(TEXT("OcPrecip"), FLinearColor(Wet, 0.0f, 0.0f, 0.0f));
}

void ASgDirector::ApplyCamera(ASgPlayerController& Player, float Aspect, bool bCut)
{
	const sg::CameraView& View = Game->view;
	const FVector Eye = SgConvert::Point(View.pos);
	Camera->SetWorldLocationAndRotation(Eye, SgConvert::Rotation(View.rot));
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.0f * FMath::Atan(FMath::Tan(View.fov * 0.5f) * Aspect)));
	Dome->SetWorldLocation(Eye);

	// After a jump the last frames say nothing about this one.
	constexpr double Jump = 15000.0;
	if ((bCut || FVector::DistSquared(Eye, LastEye) > Jump * Jump) && Player.PlayerCameraManager)
	{
		Player.PlayerCameraManager->SetGameCameraCutThisFrame();
	}
	LastEye = Eye;
}

UPrimitiveComponent* ASgDirector::MakeModel(sg::ModelId Id)
{
	const sg::MeshData& Shape = sg::modelMesh(Id);
	const bool bCastShadow = Id != sg::ModelId::Flame;
	UMaterialInterface* const Glass = GlassPaint ? GlassPaint.Get() : SurfaceBase.Get();
	if (UStaticMesh* Baked = USgMeshShelf::Find(Id))
	{
		UStaticMeshComponent* Solid = NewObject<UStaticMeshComponent>(this);
		Solid->SetupAttachment(GetRootComponent());
		Prepare(*Solid, bCastShadow);
		Solid->SetStaticMesh(Baked);
		Solid->RegisterComponent();
		if (Shape.solid > 0 && Shape.solid < Shape.indices.size())
		{
			// Nanite cannot draw see-through surfaces, so the glass stays a mesh of its own.
			UProceduralMeshComponent* Panes = NewObject<UProceduralMeshComponent>(this);
			Panes->SetupAttachment(Solid);
			Prepare(*Panes, bCastShadow);
			Panes->RegisterComponent();
			SgMeshSection::FillGlass(*Panes, Shape);
			Panes->SetMaterial(0, Glass);
			Kept.Add(Panes);
		}
		return Solid;
	}

	UProceduralMeshComponent* Whole = NewObject<UProceduralMeshComponent>(this);
	Whole->SetupAttachment(GetRootComponent());
	Prepare(*Whole, bCastShadow);
	Whole->RegisterComponent();
	if (SgMeshSection::Fill(*Whole, Shape))
	{
		Whole->SetMaterial(1, Glass);
	}
	return Whole;
}

ASgDirector::FSgCopy& ASgDirector::FindCopy(uint32 Key, int32 Model)
{
	if (FSgCopy* Found = Copies.Find(Key))
	{
		if (Found->Model == Model)
		{
			return *Found;
		}
		Found->Mesh->SetVisibility(false, /*bPropagateToChildren*/ true);
		Spare.Add(*Found);
		Copies.Remove(Key);
	}

	FSgCopy Copy;
	const int32 Free = Spare.IndexOfByPredicate([Model](const FSgCopy& Other) { return Other.Model == Model; });
	if (Free != INDEX_NONE)
	{
		Copy = Spare[Free];
		Spare.RemoveAtSwap(Free);
	}
	else
	{
		const sg::ModelId Id = static_cast<sg::ModelId>(Model);
		const bool bFlame = Id == sg::ModelId::Flame;
		Copy.Model = Model;
		Copy.Mesh = MakeModel(Id);
		const sg::MeshData& Shape = sg::modelMesh(Id);
		for (const sg::MeshVertex& Vertex : Shape.verts)
		{
			if (CockpitBase && static_cast<int32>(Vertex.detail + 0.5f) == static_cast<int32>(sg::Detail::Screen))
			{
				Copy.bScreens = true;
				break;
			}
		}
		if (bFlame && !FlameBase)
		{
			Copy.Mesh->SetHiddenInGame(true);
		}
		Copy.Paint = UMaterialInstanceDynamic::Create(bFlame && FlameBase ? FlameBase : (Copy.bScreens ? CockpitBase : SurfaceBase), this);
		ApplyMood(*Copy.Paint);
		Copy.Mesh->SetMaterial(0, Copy.Paint);
		Kept.Add(Copy.Mesh);
		Kept.Add(Copy.Paint);
	}
	Copy.Mesh->SetVisibility(true, /*bPropagateToChildren*/ true);
	return Copies.Add(Key, Copy);
}

void ASgDirector::ApplyGauges(UMaterialInstanceDynamic& Paint) const
{
	// Sixteen numbers about the flight, then eight aircraft or missiles around it: what the displays show.
	const sg::Gauges& Now = Game->gauges;
	const FLinearColor Rows[] =
	{
		FLinearColor(Now.pitch, Now.roll, Now.heading, Now.speed),
		FLinearColor(Now.altitude, Now.power, Now.gear, Now.hull),
		FLinearColor(Now.darts, Now.special, Now.flares, Now.reloading),
		FLinearColor(Now.warning, Now.doors, Now.load, 0.0f)
	};
	static const FName RowNames[] = { TEXT("Gauge0"), TEXT("Gauge1"), TEXT("Gauge2"), TEXT("Gauge3") };
	for (int32 Row = 0; Row < 4; ++Row)
	{
		Paint.SetVectorParameterValue(RowNames[Row], Rows[Row]);
	}
	static const FName ContactNames[] = { TEXT("Contact0"), TEXT("Contact1"), TEXT("Contact2"), TEXT("Contact3"), TEXT("Contact4"), TEXT("Contact5"), TEXT("Contact6"), TEXT("Contact7") };
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const sg::Gauges::Contact& Seen = Now.contacts[Index];
		Paint.SetVectorParameterValue(ContactNames[Index], FLinearColor(Seen.right, Seen.ahead, Seen.kind, Seen.course));
	}
}

void ASgDirector::ApplyOptions()
{
	Camera->PostProcessSettings.MotionBlurAmount = Game->camp.motionBlur && Game->outdoors ? 0.35f : 0.0f;
	if (GraphicsInUse == Game->camp.graphics)
	{
		return;
	}
	GraphicsInUse = Game->camp.graphics;

	// Light that bounces between surfaces, and reflections of what is off the screen. Too much work at the LOW setting.
	const bool bLumen = GraphicsInUse != 3;
	FPostProcessSettings& Look = Camera->PostProcessSettings;
	Look.bOverride_DynamicGlobalIlluminationMethod = true;
	Look.DynamicGlobalIlluminationMethod = bLumen ? EDynamicGlobalIlluminationMethod::Lumen : EDynamicGlobalIlluminationMethod::None;
	Look.bOverride_ReflectionMethod = true;
	Look.ReflectionMethod = bLumen ? EReflectionMethod::Lumen : EReflectionMethod::ScreenSpace;

	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (Settings && GraphicsInUse > 0) // left alone while the choice is automatic
	{
		Settings->SetOverallScalabilityLevel(4 - GraphicsInUse); // 3 is Epic, 1 is Medium
		Settings->ApplyNonResolutionSettings();
	}
}

void ASgDirector::ApplyCopies()
{
	++FrameSerial;
	if (Game->showWorld)
	{
		for (const sg::Instance& Instance : Game->instances)
		{
			FSgCopy& Copy = FindCopy(Instance.key, static_cast<int32>(Instance.model));
			Copy.SeenAt = FrameSerial;
			Copy.Mesh->SetWorldTransform(FTransform(SgConvert::Rotation(Instance.rot), SgConvert::Point(Instance.pos), SgConvert::Direction(Instance.scale)));
			if (Copy.Glow != Instance.glow)
			{
				Copy.Glow = Instance.glow;
				Copy.Paint->SetScalarParameterValue(GlowName, Copy.Glow);
			}
			if (Copy.Flash != Instance.flash)
			{
				Copy.Flash = Instance.flash;
				Copy.Paint->SetScalarParameterValue(FlashName, Copy.Flash);
			}
			if (Copy.bScreens)
			{
				ApplyGauges(*Copy.Paint);
			}
		}
	}
	for (TMap<uint32, FSgCopy>::TIterator It = Copies.CreateIterator(); It; ++It)
	{
		if (It.Value().SeenAt != FrameSerial)
		{
			It.Value().Mesh->SetVisibility(false, /*bPropagateToChildren*/ true);
			Spare.Add(It.Value());
			It.RemoveCurrent();
		}
	}
}

void ASgDirector::ApplyHeat()
{
	const std::vector<sg::FxVertex>& Verts = Game->fx.heat;
	constexpr int32 Quads = static_cast<int32>(sg::Effects::kMaxHeat);
	const int32 Used = Game->showWorld && HeatPaint && GraphicsInUse != 3 ? FMath::Min(static_cast<int32>(Verts.size()), Quads * 4) : 0;
	HotAir->SetVisibility(Used > 0);
	if (Used == 0)
	{
		return;
	}
	HotAir->SetWorldLocation(SgConvert::Point(Game->view.pos));
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UV0;
	TArray<FVector2D> UV1;
	TArray<FVector2D> UV2;
	TArray<FVector2D> UV3;
	TArray<FLinearColor> Colours;
	Positions.SetNumZeroed(Quads * 4);
	Normals.Init(FVector::UpVector, Quads * 4);
	UV0.SetNumZeroed(Quads * 4);
	UV1.SetNumZeroed(Quads * 4);
	UV2.SetNumZeroed(Quads * 4);
	UV3.SetNumZeroed(Quads * 4);
	Colours.Init(FLinearColor::White, Quads * 4);
	for (int32 Index = 0; Index < Used; ++Index)
	{
		const sg::FxVertex& Vertex = Verts[static_cast<size_t>(Index)];
		Positions[Index] = SgConvert::Point(Vertex.p);
		UV0[Index] = FVector2D(Vertex.u, Vertex.v);
		UV1[Index] = FVector2D(Vertex.c.r, Vertex.c.g);
		UV2[Index] = FVector2D(Vertex.c.b, Vertex.c.a);
		UV3[Index] = FVector2D(Vertex.shape, Vertex.add);
	}
	if (HotAir->GetProcMeshSection(0) == nullptr)
	{
		TArray<int32> Triangles;
		for (int32 Quad = 0; Quad < Quads; ++Quad)
		{
			const int32 A = Quad * 4;
			Triangles.Append({ A, A + 1, A + 2, A, A + 2, A + 3 });
		}
		HotAir->CreateMeshSection_LinearColor(0, Positions, Triangles, Normals, UV0, UV1, UV2, UV3, Colours, TArray<FProcMeshTangent>(), false, false);
		HotAir->SetMaterial(0, HeatPaint);
	}
	else
	{
		HotAir->UpdateMeshSection_LinearColor(0, Positions, Normals, UV0, UV1, UV2, UV3, Colours, TArray<FProcMeshTangent>(), false);
	}
}

void ASgDirector::ApplySparks()
{
	// The quads arrive sorted from back to front, with positions relative to the camera.
	const std::vector<sg::FxVertex>& Verts = Game->fx.verts;
	const int32 Quads = Game->showWorld ? FMath::Min(static_cast<int32>(Verts.size() / 4), SparkSections * QuadsPerSection) : 0;
	Sparks->SetWorldLocation(SgConvert::Point(Game->view.pos));

	constexpr int32 Corners = QuadsPerSection * 4;
	for (int32 Section = 0; Section < SparkSections; ++Section)
	{
		const int32 First = Section * QuadsPerSection;
		const int32 Num = FMath::Clamp(Quads - First, 0, QuadsPerSection);
		const bool bNew = Sparks->GetProcMeshSection(Section) == nullptr;
		if (Num == 0)
		{
			if (!bNew && SparkQuads[Section] > 0)
			{
				Sparks->SetMeshSectionVisible(Section, false);
				SparkQuads[Section] = 0;
			}
			continue;
		}

		// Sections keep their size; unused quads collapse to a point.
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FVector2D> UV0;
		TArray<FVector2D> UV1;
		TArray<FVector2D> UV2;
		TArray<FVector2D> UV3;
		TArray<FLinearColor> Colours;
		Positions.SetNumZeroed(Corners);
		Normals.Init(FVector::UpVector, Corners);
		UV0.SetNumZeroed(Corners);
		UV1.SetNumZeroed(Corners);
		UV2.SetNumZeroed(Corners);
		UV3.SetNumZeroed(Corners);
		Colours.Init(FLinearColor::White, Corners);
		for (int32 Index = 0; Index < Num * 4; ++Index)
		{
			const sg::FxVertex& Vertex = Verts[static_cast<size_t>(First * 4 + Index)];
			Positions[Index] = SgConvert::Point(Vertex.p);
			UV0[Index] = FVector2D(Vertex.u, Vertex.v);
			UV1[Index] = FVector2D(Vertex.c.r, Vertex.c.g);
			UV2[Index] = FVector2D(Vertex.c.b, Vertex.c.a);
			UV3[Index] = FVector2D(Vertex.shape, Vertex.add);
		}

		if (bNew)
		{
			TArray<int32> Triangles;
			Triangles.Reserve(QuadsPerSection * 6);
			for (int32 Quad = 0; Quad < QuadsPerSection; ++Quad)
			{
				const int32 A = Quad * 4;
				Triangles.Append({ A, A + 1, A + 2, A, A + 2, A + 3 });
			}
			Sparks->CreateMeshSection_LinearColor(Section, Positions, Triangles, Normals, UV0, UV1, UV2, UV3, Colours, TArray<FProcMeshTangent>(), false, false);
			Sparks->SetMaterial(Section, SparkPaint);
		}
		else
		{
			Sparks->UpdateMeshSection_LinearColor(Section, Positions, Normals, UV0, UV1, UV2, UV3, Colours, TArray<FProcMeshTangent>(), false);
			if (SparkQuads[Section] == 0)
			{
				Sparks->SetMeshSectionVisible(Section, true);
			}
		}
		SparkQuads[Section] = Num;
	}
}

void ASgDirector::ApplyLamps()
{
	const std::vector<sg::FxLight>& Lights = Game->fx.lights;
	for (int32 Index = 0; Index < LampCount; ++Index)
	{
		UPointLightComponent* Lamp = Lamps[Index];
		if (!Game->showWorld || Index >= static_cast<int32>(Lights.size()))
		{
			Lamp->SetVisibility(false);
			continue;
		}
		const sg::FxLight& Light = Lights[static_cast<size_t>(Index)];
		Lamp->SetVisibility(true);
		Lamp->SetWorldLocation(SgConvert::Point(Light.pos));
		Lamp->SetLightColor(SgConvert::Colour(Light.c));
		// Flashes and flares outdoors fall off gently, as in the preview: an inverse square would burn out what is beside them.
		const bool bOutdoors = Game->outdoors;
		Lamp->SetUseInverseSquaredFalloff(!bOutdoors);
		Lamp->SetLightFalloffExponent(8.0f);
		Lamp->SetIntensity(bOutdoors ? 5.0f * Light.power : 0.28f * Light.power * Light.radius * Light.radius);
		Lamp->SetCastShadows(!Game->outdoors); // the lamps of the hangar
		Lamp->SetAttenuationRadius(Light.radius * (bOutdoors ? 1.5f : 3.0f) * static_cast<float>(SgConvert::UnitsPerMetre));
	}
}

void ASgDirector::KeepProgress()
{
	USgSaveGame* Save = Cast<USgSaveGame>(UGameplayStatics::CreateSaveGameObject(USgSaveGame::StaticClass()));
	if (!Save)
	{
		return;
	}
	Save->Progress = UTF8_TO_TCHAR(Game->save().c_str());
	if (!UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0))
	{
		UE_LOG(LogSaltglass, Warning, TEXT("Progress could not be saved."));
	}
}
