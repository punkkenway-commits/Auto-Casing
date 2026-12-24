#include "Unreal/SgMeshSection.h"

#include "ProceduralMeshComponent.h"
#include "Unreal/SgConvert.h"

void SgMeshSection::Fill(UProceduralMeshComponent& Component, const sg::MeshData& Mesh, const sg::Vec3& Origin, bool bInWorld)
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
		Positions.Add(SgConvert::Point(bInWorld ? Vertex.p - Origin : Vertex.p));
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
