// Copies the meshes the core generates into procedural mesh components.
#pragma once

#include "CoreMinimal.h"
#include "Core/SgClipmap.h"
#include "Core/SgMesh.h"

class UProceduralMeshComponent;

namespace SgMeshSection
{
	/**
	 * Fills section 0, and section 1 with the glass if there is any: then the answer is true. The materials (Content/Python/saltglass_materials.py) expect these channels:
	 *   Vertex colour  square root of the linear base colour, and coverage
	 *   UV0            metal, roughness
	 *   UV1            strength of the glow, kind of surface detail (sg::Detail)
	 * Procedural meshes keep texture coordinates in half precision, so positions do not belong there:
	 * the materials work out where a pattern goes from the pixel itself.
	 */
	bool Fill(UProceduralMeshComponent& Component, const sg::MeshData& Mesh);

	/** Fills section 0 with the glass alone, for models whose opaque part is a Static Mesh. False if there is none. */
	bool FillGlass(UProceduralMeshComponent& Component, const sg::MeshData& Mesh);

	/**
	 * Fills section 0 with one level of the ground. The vertex colour holds the weights of the four layers.
	 * The vertices keep world positions, so the component stays at the origin and motion vectors stay right.
	 */
	void FillGround(UProceduralMeshComponent& Component, const sg::Clipmap::Level& Level, bool bFinest);
}
