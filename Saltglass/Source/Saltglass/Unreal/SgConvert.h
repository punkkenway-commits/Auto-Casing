// The core counts in metres and plain floats, Unreal in centimetres. The axes are the same.
#pragma once

#include "CoreMinimal.h"
#include "Core/SgMath.h"

namespace SgConvert
{
	inline constexpr double UnitsPerMetre = 100.0;

	inline FVector Point(const sg::Vec3& Value)
	{
		return FVector(Value.x, Value.y, Value.z) * UnitsPerMetre;
	}

	inline FVector Direction(const sg::Vec3& Value)
	{
		return FVector(Value.x, Value.y, Value.z);
	}

	inline FQuat Rotation(const sg::Quat& Value)
	{
		return FQuat(Value.x, Value.y, Value.z, Value.w);
	}

	inline FLinearColor Colour(const sg::Color& Value, float Strength = 1.0f)
	{
		return FLinearColor(Value.r * Strength, Value.g * Strength, Value.b * Strength, Value.a);
	}
}
