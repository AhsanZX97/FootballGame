#pragma once

#include "CoreMinimal.h"
#include "Core/JustFootballSettings.h"

namespace CursorAim
{
	/**
	 * Where a cursor ray lands on the cage: the pitch, a wall, or the plane of a goal mouth.
	 * Pointing at the top corner of the goal aims at the top corner of the goal.
	 */
	FOOTBALLGAME_API FVector PointFromRay(const FVector& Origin, const FVector& Direction, const FArenaTuning& Arena);
}
