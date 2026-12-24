// Copies the meshes the core generates into procedural mesh components.
#pragma once

#include "CoreMinimal.h"
#include "Core/SgMesh.h"

class UProceduralMeshComponent;

namespace SgMeshSection
{
	/**
	 * Fills section 0. The materials (Content/Python/saltglass_materials.py) expect these channels:
	 *   Vertex colour  square root of the linear base colour, and coverage
	 *   UV0            metal, roughness
	 *   UV1            strength of the glow, kind of surface detail (sg::Detail)
	 * Procedural meshes keep texture coordinates in half precision, so positions do not belong there:
	 * the materials work out where a pattern goes from the pixel itself.
	 *
	 * @param Origin	Where the component stands, in metres.
	 * @param bInWorld	The vertices hold world positions rather than positions relative to Origin.
	 */
	void Fill(UProceduralMeshComponent& Component, const sg::MeshData& Mesh, const sg::Vec3& Origin, bool bInWorld);
}
