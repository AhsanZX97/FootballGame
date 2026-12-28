#pragma once

#include "CoreMinimal.h"
#include "AI/FootballBrain.h"

/** Where and when somebody could first meet the ball. */
struct FIntercept
{
	FVector Point = FVector::ZeroVector;
	double Time = 0.0;

	/** How fast it is along the ground by then. */
	double Pace = 0.0;
};

using FIntercepts = TArray<FIntercept, TInlineAllocator<8>>;

namespace BallRace
{
	/** Ball height somebody is happy to play at. */
	inline constexpr double PlayableHeight = 130.0;

	/**
	 * The first moment that each player, running flat out, could meet the ball at a playable height. It looks as far
	 * ahead as Horizon, which is also the time of somebody who cannot get there.
	 */
	FOOTBALLGAME_API FIntercepts Run(TConstArrayView<const FBrainPlayer*> Players, const FBrainView& View, const FFootballerTuning& Tuning, double Slice = 0.1, double Horizon = 2.5);
}

/**
 * Whose ball it is about to be, going by who gets to it first rather than by who touched it last. A near thing changes
 * nothing, so whatever goes by this does not keep changing its mind.
 */
class FOOTBALLGAME_API FBallClaim
{
public:
	/** Every frame, as it remembers what it said last. */
	void Read(const FBrainView& View, const UJustFootballSettings& Settings);

	/** They have it, or one of their team gets there before any rival. */
	bool IsOurs() const { return bOurs.Get(false); }

	/** It is at their own feet, or about to be and slow enough to trap. */
	bool IsMine() const { return bMine; }

	/** A pass, or a call for one, makes more sense than a tackle. */
	bool IsToPass() const { return bToPass; }

private:
	TOptional<bool> bOurs;
	bool bMine = false;
	bool bToPass = false;
};
