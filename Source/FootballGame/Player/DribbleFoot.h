#pragma once

#include "CoreMinimal.h"
#include "Core/JustFootballSettings.h"

/** The ball is carried on one foot, so it can be seen past the body and cut from side to side. */
namespace DribbleFoot
{
	constexpr double Left = -1.0;
	constexpr double Right = 1.0;

	/** The foot nearest the cursor. A cursor roughly dead ahead leaves the ball where it is. */
	FOOTBALLGAME_API double Choose(double Current, const FVector& Direction, const FVector& ToAim);

	/** The foot to strike with: whichever is nearer the ball, or Current when it is dead ahead. */
	FOOTBALLGAME_API double ForStrike(double Current, const FVector& Facing, const FVector& ToBall);

	/** Where the ball sits while a player at Feet runs along Direction. */
	FOOTBALLGAME_API FVector CarrySpot(const FVector& Feet, const FVector& Direction, double Foot, const FFootballerTuning& Tuning);
}
