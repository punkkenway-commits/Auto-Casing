// The inside of the clouds: a small block of noise that repeats in all three directions.
#pragma once

#include "CoreMinimal.h"

class UVolumeTexture;

namespace SgCloudShape
{
	/** Billows in the first channel, finer and finer cells in the others. Takes a moment, so it is made once. */
	UVolumeTexture* Make();
}
