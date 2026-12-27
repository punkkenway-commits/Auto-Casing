#include "Unreal/SgMeshShelf.h"

#include "Engine/StaticMesh.h"

#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/Crc.h"
#include "Misc/EngineVersionComparison.h"
#include "Misc/PackageName.h"
#include "Misc/ScopedSlowTask.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "Unreal/SgConvert.h"

DEFINE_LOG_CATEGORY_STATIC(LogSaltglassMeshes, Log, All);
#endif

namespace
{
	/** Asset name of a model. The moving parts of an aircraft are numbered after it. */
	FString NameOf(sg::ModelId Id)
	{
		const int32 Extra = static_cast<int32>(Id) - static_cast<int32>(sg::ModelId::Count);
		if (Extra < 0)
		{
			return FString::Printf(TEXT("SM_%s"), ANSI_TO_TCHAR(sg::modelName(Id)));
		}
		const sg::ModelId Craft = static_cast<sg::ModelId>(static_cast<int32>(sg::ModelId::F16C) + Extra / (sg::kPartsEach + 1));
		return FString::Printf(TEXT("SM_%s_%02d"), ANSI_TO_TCHAR(sg::modelName(Craft)), Extra % (sg::kPartsEach + 1));
	}

	UStaticMesh* Load(sg::ModelId Id)
	{
		const FString Name = NameOf(Id);
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Meshes/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

#if WITH_EDITOR
	/** Raise this when the way of baking changes, so that every asset is made again. */
	constexpr uint32 Edition = 1;

	FString PackageOf(sg::ModelId Id)
	{
		return FString(TEXT("/Game/Meshes/")) + NameOf(Id);
	}

	size_t SolidCount(const sg::MeshData& Mesh)
	{
		return Mesh.solid > 0 ? static_cast<size_t>(Mesh.solid) : Mesh.indices.size();
	}

	uint32 FingerprintOf(const sg::MeshData& Mesh)
	{
		static_assert(sizeof(sg::MeshVertex) == 14 * sizeof(float), "the checksum must not read gaps between members");
		const uint32 Solid = static_cast<uint32>(SolidCount(Mesh));
		uint32 Sum = FCrc::MemCrc32(&Solid, sizeof(Solid), Edition);
		Sum = FCrc::MemCrc32(Mesh.verts.data(), static_cast<int32>(Mesh.verts.size() * sizeof(sg::MeshVertex)), Sum);
		return FCrc::MemCrc32(Mesh.indices.data(), static_cast<int32>(Mesh.indices.size() * sizeof(uint32)), Sum);
	}

	bool IsCurrent(UStaticMesh* Asset, const sg::MeshData& Mesh)
	{
		const USgMeshMark* Mark = Asset ? Cast<USgMeshMark>(Asset->GetAssetUserDataOfClass(USgMeshMark::StaticClass())) : nullptr;
		return Mark && Mark->Fingerprint == FingerprintOf(Mesh);
	}

	/** Every model with an opaque part, with the moving parts and the light versions of the aircraft. */
	TArray<sg::ModelId> Everything()
	{
		TArray<sg::ModelId> All;
		const auto Offer = [&All](sg::ModelId Id)
		{
			// The flame is see-through, which Nanite cannot draw.
			if (Id != sg::ModelId::None && Id != sg::ModelId::Flame && !sg::modelMesh(Id).empty())
			{
				All.Add(Id);
			}
		};
		for (int32 Index = 1; Index < static_cast<int32>(sg::ModelId::Count); ++Index)
		{
			const sg::ModelId Id = static_cast<sg::ModelId>(Index);
			Offer(Id);
			const sg::ModelInfo& Info = sg::modelInfo(Id);
			for (const sg::ModelPart& Part : Info.parts)
			{
				Offer(Part.model);
			}
			Offer(Info.distant);
		}
		return All;
	}

	/** Copies the opaque triangles, with the same channels as SgMeshSection::Fill. */
	void Describe(const sg::MeshData& Mesh, FMeshDescription& Out)
	{
		FStaticMeshAttributes Attributes(Out);
		Attributes.Register();
		TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector4f> Colours = Attributes.GetVertexInstanceColors();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
		UVs.SetNumChannels(2);

		const FPolygonGroupID Group = Out.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = FName(TEXT("Surface"));

		const size_t Solid = SolidCount(Mesh);
		Out.ReserveNewVertices(static_cast<int32>(Mesh.verts.size()));
		Out.ReserveNewVertexInstances(static_cast<int32>(Mesh.verts.size()));
		Out.ReserveNewTriangles(static_cast<int32>(Solid / 3));

		TArray<FVertexInstanceID> Made;
		Made.Init(FVertexInstanceID(INDEX_NONE), static_cast<int32>(Mesh.verts.size()));
		const auto Corner = [&](uint32 Index)
		{
			FVertexInstanceID& Place = Made[static_cast<int32>(Index)];
			if (Place.GetValue() == INDEX_NONE)
			{
				const sg::MeshVertex& Vertex = Mesh.verts[Index];
				const FVertexID At = Out.CreateVertex();
				Positions[At] = FVector3f(SgConvert::Point(Vertex.p));
				Place = Out.CreateVertexInstance(At);

				const FVector3f Normal(SgConvert::Direction(Vertex.n));
				Normals[Place] = Normal;
				// The materials do not use tangents, but the engine wants some that are at right angles to the normal.
				const FVector3f Aside = FMath::Abs(Normal.Z) < 0.9f ? FVector3f(0.0f, 0.0f, 1.0f) : FVector3f(1.0f, 0.0f, 0.0f);
				Tangents[Place] = FVector3f::CrossProduct(Aside, Normal).GetSafeNormal();
				Signs[Place] = 1.0f;

				// The materials expect the square root of the colour in the stored bytes. The mesh builder turns linear
				// colours into sRGB on their way to the bytes, so the opposite conversion comes first.
				const FColor Bytes = FLinearColor(
					FMath::Sqrt(FMath::Max(Vertex.c.r, 0.0f)),
					FMath::Sqrt(FMath::Max(Vertex.c.g, 0.0f)),
					FMath::Sqrt(FMath::Max(Vertex.c.b, 0.0f)),
					Vertex.c.a).ToFColor(/*bSRGB*/ false);
				const FLinearColor Linear(Bytes);
				Colours[Place] = FVector4f(Linear.R, Linear.G, Linear.B, Linear.A);
				UVs.Set(Place, 0, FVector2f(Vertex.metal, Vertex.rough));
				UVs.Set(Place, 1, FVector2f(Vertex.emissive, Vertex.detail));
			}
			return Place;
		};
		for (size_t At = 0; At + 2 < Solid; At += 3)
		{
			const uint32 A = Mesh.indices[At];
			const uint32 B = Mesh.indices[At + 1];
			const uint32 C = Mesh.indices[At + 2];
			if (A != B && B != C && C != A)
			{
				const FVertexInstanceID Corners[3] = { Corner(A), Corner(B), Corner(C) };
				Out.CreateTriangle(Group, Corners);
			}
		}
	}

	/** Makes or refreshes one asset and starts its build, which runs in the background. */
	UStaticMesh* Make(sg::ModelId Id, UMaterialInterface* Material)
	{
		const sg::MeshData& Shape = sg::modelMesh(Id);
		UStaticMesh* Asset = Load(Id);
		const bool bNew = Asset == nullptr;
		if (bNew)
		{
			UPackage* Package = CreatePackage(*PackageOf(Id));
			Asset = NewObject<UStaticMesh>(Package, FName(*NameOf(Id)), RF_Public | RF_Standalone);
			Asset->InitResources();
			Asset->SetLightingGuid();
		}
		Asset->SetNumSourceModels(1);

		FMeshBuildSettings& Settings = Asset->GetSourceModel(0).BuildSettings;
		Settings.bRecomputeNormals = false;
		Settings.bRecomputeTangents = false;
		Settings.bRemoveDegenerates = true;
		Settings.bGenerateLightmapUVs = false;
		Settings.bUseHighPrecisionTangentBasis = true;
		Settings.bUseFullPrecisionUVs = true; // they carry numbers for the materials

		FMeshDescription* Description = Asset->CreateMeshDescription(0);
		if (!Description)
		{
			return nullptr;
		}
		Describe(Shape, *Description);
		Asset->CommitMeshDescription(0);

		const FName Slot(TEXT("Surface"));
		Asset->SetStaticMaterials({ FStaticMaterial(Material, Slot, Slot) });

#if UE_VERSION_OLDER_THAN(5, 7, 0)
		FMeshNaniteSettings& Nanite = Asset->NaniteSettings;
#else
		FMeshNaniteSettings Nanite = Asset->GetNaniteSettings();
#endif
		Nanite.bEnabled = true;
		Nanite.PositionPrecision = 6; // steps of 1/64 cm: hatches lie only millimetres above the skin
#if !UE_VERSION_OLDER_THAN(5, 7, 0)
		Asset->SetNaniteSettings(Nanite);
#endif

		// The core does all collision itself.
		Asset->CreateBodySetup();
		if (UBodySetup* Body = Asset->GetBodySetup())
		{
			Body->bNeverNeedsCookedCollisionData = true;
		}

		Asset->RemoveUserDataOfClass(USgMeshMark::StaticClass());
		USgMeshMark* Mark = NewObject<USgMeshMark>(Asset);
		Mark->Fingerprint = FingerprintOf(Shape);
		Asset->AddAssetUserData(Mark);

		Asset->Build(/*bInSilent*/ true);
		Asset->MarkPackageDirty();
		if (bNew)
		{
			FAssetRegistryModule::AssetCreated(Asset);
		}
		return Asset;
	}

	bool Save(UStaticMesh& Asset)
	{
		UPackage* Package = Asset.GetPackage();
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Arguments;
		Arguments.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, &Asset, *File, Arguments);
	}
#endif
}

UStaticMesh* USgMeshShelf::Find(sg::ModelId Id)
{
	if (Id == sg::ModelId::None || Id == sg::ModelId::Flame)
	{
		return nullptr;
	}
	UStaticMesh* Asset = Load(Id);
#if WITH_EDITOR
	// While models are being worked on, an old asset must not hide the new shape.
	if (Asset && !IsCurrent(Asset, sg::modelMesh(Id)))
	{
		return nullptr;
	}
#endif
	return Asset;
}

bool USgMeshShelf::IsOutdated()
{
#if WITH_EDITOR
	for (const sg::ModelId Id : Everything())
	{
		if (!IsCurrent(Load(Id), sg::modelMesh(Id)))
		{
			return true;
		}
	}
#endif
	return false;
}

int32 USgMeshShelf::Bake()
{
#if WITH_EDITOR
	UMaterialInterface* const Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SgSurface.M_SgSurface"));
	TArray<sg::ModelId> Wanted;
	for (const sg::ModelId Id : Everything())
	{
		if (!IsCurrent(Load(Id), sg::modelMesh(Id)))
		{
			Wanted.Add(Id);
		}
	}

	// The engine builds several meshes at once. They are saved in groups, so that stopping half-way loses little.
	constexpr int32 GroupSize = 16;
	FScopedSlowTask Work(static_cast<float>(Wanted.Num()), NSLOCTEXT("Saltglass", "Bake", "SALTGLASS: preparing the models for Nanite"));
	Work.MakeDialog(/*bShowCancelButton*/ true);
	int32 Done = 0;
	bool bFailed = false;
	for (int32 First = 0; First < Wanted.Num() && !Work.ShouldCancel(); First += GroupSize)
	{
		const int32 End = FMath::Min(First + GroupSize, Wanted.Num());
		TArray<UStaticMesh*> Group;
		for (int32 Index = First; Index < End; ++Index)
		{
			if (UStaticMesh* Asset = Make(Wanted[Index], Surface))
			{
				Group.Add(Asset);
			}
			else
			{
				bFailed = true;
				UE_LOG(LogSaltglassMeshes, Error, TEXT("Could not describe %s"), *NameOf(Wanted[Index]));
			}
		}
		FAssetCompilingManager::Get().FinishAllCompilation();
		for (UStaticMesh* Asset : Group)
		{
			if (Save(*Asset))
			{
				++Done;
			}
			else
			{
				bFailed = true;
				UE_LOG(LogSaltglassMeshes, Error, TEXT("Could not save %s"), *Asset->GetName());
			}
		}
		Work.EnterProgressFrame(static_cast<float>(End - First));
	}
	UE_LOG(LogSaltglassMeshes, Log, TEXT("Baked %d of %d models"), Done, Wanted.Num());
	return bFailed ? -1 : Done;
#else
	return 0;
#endif
}
