#include "Unreal/SgCloudShape.h"

#include "Async/ParallelFor.h"
#include "Engine/VolumeTexture.h"

namespace
{
	constexpr int32 Edge = 64;
	constexpr int32 Total = Edge * Edge * Edge;

	float Chance(int32 X, int32 Y, int32 Z, int32 Seed)
	{
		uint32 Hash = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + static_cast<uint32>(Z) * 2147483647u + static_cast<uint32>(Seed) * 1442695041u;
		Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
		return static_cast<float>(Hash ^ (Hash >> 16)) / 4294967296.0f;
	}

	/** One minus the distance to the nearest of many points, one in each of Count x Count x Count cells. */
	TArray<float> Cells(int32 Count, int32 Seed)
	{
		TArray<float> Out;
		Out.SetNumUninitialized(Total);
		ParallelFor(Edge, [&Out, Count, Seed](int32 Z)
		{
			const float Scale = static_cast<float>(Count) / static_cast<float>(Edge);
			for (int32 Y = 0; Y < Edge; ++Y)
			{
				for (int32 X = 0; X < Edge; ++X)
				{
					const FVector3f At(static_cast<float>(X) * Scale, static_cast<float>(Y) * Scale, static_cast<float>(Z) * Scale);
					const FIntVector Cell(FMath::FloorToInt32(At.X), FMath::FloorToInt32(At.Y), FMath::FloorToInt32(At.Z));
					float Best = 9.0f;
					for (int32 Near = 0; Near < 27; ++Near)
					{
						const FIntVector Next = Cell + FIntVector(Near % 3 - 1, Near / 3 % 3 - 1, Near / 9 - 1);
						const int32 I = (Next.X + Count) % Count, J = (Next.Y + Count) % Count, K = (Next.Z + Count) % Count;
						const FVector3f Point(static_cast<float>(Next.X) + Chance(I, J, K, Seed), static_cast<float>(Next.Y) + Chance(I, J, K, Seed + 1), static_cast<float>(Next.Z) + Chance(I, J, K, Seed + 2));
						Best = FMath::Min(Best, FVector3f::DistSquared(Point, At));
					}
					Out[(Z * Edge + Y) * Edge + X] = 1.0f - FMath::Min(FMath::Sqrt(Best), 1.0f);
				}
			}
		});
		return Out;
	}

	/** Random values at the corners of Count x Count x Count cells, blended in between. */
	float Smooth(int32 X, int32 Y, int32 Z, int32 Count)
	{
		const float Scale = static_cast<float>(Count) / static_cast<float>(Edge);
		const FVector3f At(static_cast<float>(X) * Scale, static_cast<float>(Y) * Scale, static_cast<float>(Z) * Scale);
		const int32 I = FMath::FloorToInt32(At.X), J = FMath::FloorToInt32(At.Y), K = FMath::FloorToInt32(At.Z);
		const float U = FMath::SmoothStep(0.0f, 1.0f, At.X - static_cast<float>(I)), V = FMath::SmoothStep(0.0f, 1.0f, At.Y - static_cast<float>(J)), W = FMath::SmoothStep(0.0f, 1.0f, At.Z - static_cast<float>(K));
		auto Row = [I, J, K, U, Count](int32 B, int32 C)
		{
			return FMath::Lerp(Chance(I, (J + B) % Count, (K + C) % Count, 90 + Count), Chance((I + 1) % Count, (J + B) % Count, (K + C) % Count, 90 + Count), U);
		};
		return FMath::Lerp(FMath::Lerp(Row(0, 0), Row(1, 0), V), FMath::Lerp(Row(0, 1), Row(1, 1), V), W);
	}
}

UVolumeTexture* SgCloudShape::Make()
{
	UVolumeTexture* Texture = UVolumeTexture::CreateTransient(Edge, Edge, Edge, PF_B8G8R8A8);
	if (!Texture)
	{
		return nullptr;
	}
	Texture->SRGB = false;
	Texture->Filter = TF_Bilinear;
	Texture->NeverStream = true;

	const TArray<float> Big = Cells(4, 1), Middle = Cells(8, 11), Fine = Cells(16, 21);
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(Total);
	ParallelFor(Edge, [&Pixels, &Big, &Middle, &Fine](int32 Z)
	{
		auto Byte = [](float Value) { return static_cast<uint8>(FMath::Clamp(Value * 255.0f, 0.0f, 255.0f)); };
		for (int32 Y = 0; Y < Edge; ++Y)
		{
			for (int32 X = 0; X < Edge; ++X)
			{
				const int32 At = (Z * Edge + Y) * Edge + X;
				const float Drift = Smooth(X, Y, Z, 4) * 0.55f + Smooth(X, Y, Z, 8) * 0.30f + Smooth(X, Y, Z, 16) * 0.15f;
				Pixels[At] = FColor(Byte(0.10f + 0.55f * (Big[At] * 0.65f + Middle[At] * 0.35f) + 0.62f * Drift), Byte(1.25f * Big[At]), Byte(1.25f * Middle[At]), Byte(1.25f * Fine[At]));
			}
		}
	});
	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Pixels.GetData(), static_cast<SIZE_T>(Total) * sizeof(FColor));
	Mip.BulkData.Unlock();
	Texture->UpdateResource();
	return Texture;
}
