#include "Unreal/SgMeshSection.h"

#include "ProceduralMeshComponent.h"
#include "Unreal/SgConvert.h"

void SgMeshSection::Fill(UProceduralMeshComponent& Component, const sg::MeshData& Mesh)
{
	const int32 VertexCount = static_cast<int32>(Mesh.verts.size());

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UV0;
	TArray<FVector2D> UV1;
	TArray<FLinearColor> Colours;
	TArray<int32> Triangles;
	Positions.Reserve(VertexCount);
	Normals.Reserve(VertexCount);
	UV0.Reserve(VertexCount);
	UV1.Reserve(VertexCount);
	Colours.Reserve(VertexCount);
	Triangles.Reserve(static_cast<int32>(Mesh.indices.size()));

	for (const sg::MeshVertex& Vertex : Mesh.verts)
	{
		Positions.Add(SgConvert::Point(Vertex.p));
		Normals.Add(SgConvert::Direction(Vertex.n));
		UV0.Add(FVector2D(Vertex.metal, Vertex.rough));
		UV1.Add(FVector2D(Vertex.emissive, Vertex.detail));
		Colours.Add(FLinearColor(
			FMath::Sqrt(FMath::Max(Vertex.c.r, 0.0f)),
			FMath::Sqrt(FMath::Max(Vertex.c.g, 0.0f)),
			FMath::Sqrt(FMath::Max(Vertex.c.b, 0.0f)),
			Vertex.c.a));
	}
	for (const uint32 Index : Mesh.indices)
	{
		Triangles.Add(static_cast<int32>(Index));
	}

	const TArray<FVector2D> NoUVs;
	Component.CreateMeshSection_LinearColor(0, Positions, Triangles, Normals, UV0, UV1, NoUVs, NoUVs, Colours, TArray<FProcMeshTangent>(), /*bCreateCollision*/ false, /*bSRGBConversion*/ false);
}

void SgMeshSection::FillGround(UProceduralMeshComponent& Component, const sg::Clipmap::Level& Level, bool bFinest)
{
	const int32 VertexCount = static_cast<int32>(Level.verts.size());
	const FVector Centre = SgConvert::Point(Level.centre());

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FLinearColor> Weights;
	Positions.Reserve(VertexCount);
	Normals.Reserve(VertexCount);
	Weights.Reserve(VertexCount);
	for (const sg::LandVertex& Vertex : Level.verts)
	{
		Positions.Add(Centre + SgConvert::Point(Vertex.p));
		Normals.Add(SgConvert::Direction(Vertex.n));
		Weights.Add(FLinearColor(Vertex.mix.w[0], Vertex.mix.w[1], Vertex.mix.w[2], Vertex.mix.w[3]));
	}

	const TArray<FVector2D> NoUVs;
	const TArray<FProcMeshTangent> NoTangents;
	if (Component.GetProcMeshSection(0))
	{
		Component.UpdateMeshSection_LinearColor(0, Positions, Normals, NoUVs, NoUVs, NoUVs, NoUVs, Weights, NoTangents, /*bSRGBConversion*/ false);
		return;
	}
	const std::vector<uint32>& Indices = sg::Clipmap::indices(bFinest);
	TArray<int32> Triangles;
	Triangles.Reserve(static_cast<int32>(Indices.size()));
	for (const uint32 Index : Indices)
	{
		Triangles.Add(static_cast<int32>(Index));
	}
	Component.CreateMeshSection_LinearColor(0, Positions, Triangles, Normals, NoUVs, NoUVs, NoUVs, NoUVs, Weights, NoTangents, /*bCreateCollision*/ false, /*bSRGBConversion*/ false);
}
