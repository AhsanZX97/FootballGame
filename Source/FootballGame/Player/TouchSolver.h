#pragma once

#include "CoreMinimal.h"
#include "Ball/BallPhysics.h"
#include "Core/FootballTypes.h"
#include "Core/JustFootballSettings.h"
#include "Player/ChargeMeter.h"

struct FTouchContext
{
	FBallState Ball;
	FVector AimPoint = FVector::ZeroVector;
	FVector Facing = FVector::ForwardVector;

	/** Move keys held at contact, in world space. They shape the ball's flight. */
	FVector2D Move = FVector2D::ZeroVector;

	/** -1..1. How far the ball swings out on its way, to the right of the aim if it is positive. Takes over from Move if it is not 0. */
	double Curl = 0.0;

	/** Ball centre above the player's feet. */
	double BallHeight = 0.0;
	bool bAirborne = false;
	FChargeReading Charge;

	/** Current style chain value, which adds power. */
	int32 StyleChain = 0;

	/** The player has a fireball. */
	bool bFire = false;
};

/** Somebody to pass to. */
struct FReceiver
{
	FVector Feet = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
};

struct FTouchResult
{
	ETouchKind Kind = ETouchKind::Pass;
	FVector Velocity = FVector::ZeroVector;
	FVector Spin = FVector::ZeroVector;
	double Knuckle = 0.0;
	bool bPerfect = false;

	/** The ball leaves in flames. */
	bool bOnFire = false;

	/** A tackle that left the ball for either of them. */
	bool bScramble = false;

	/** Too rushed to go through anybody's legs. */
	bool bRushed = false;
	FStyleMoves Moves;
};

/** Turns "what the player did" into "what the ball does". */
namespace TouchSolver
{
	/** Turned far enough from Direction that a strike in the air goes overhead. */
	FOOTBALLGAME_API bool HasBackTo(const FVector& Facing, const FVector& Direction);

	/** Which strike this is: pass, shot, volley, header or bicycle kick. */
	FOOTBALLGAME_API ETouchKind ClassifyStrike(const FTouchContext& Context, const FTouchTuning& Tuning);

	FOOTBALLGAME_API FTouchResult Strike(const FTouchContext& Context, const FTouchTuning& Tuning, const FBallTuning& BallTuning);

	/** The "set": lifts the ball toward the cursor so it can be attacked. */
	FOOTBALLGAME_API FTouchResult Flick(const FTouchContext& Context, const FTouchTuning& Tuning, const FBallTuning& BallTuning);

	/**
	 * Plays the ball to a teammate, far enough ahead of them to run on to. It rolls, unless one of the Rivals could cut
	 * it out: then it is chipped over them. Rivals are where their feet are.
	 */
	FOOTBALLGAME_API FTouchResult Pass(const FTouchContext& Context, const FReceiver& To, TConstArrayView<FVector> Rivals,
		const FTouchTuning& Tuning, const FBallTuning& BallTuning, const FArenaTuning& Arena);

	/** Whether a rival is standing where they could cut out a pass along the ground from one place to another. */
	FOOTBALLGAME_API bool IsLaneOpen(const FVector& From, const FVector& To, TConstArrayView<FVector> Rivals, const FTouchTuning& Tuning);

	/** The velocity that has a ball roll to somewhere and stop there. */
	FOOTBALLGAME_API FVector Roll(const FVector& From, const FVector& To, const FBallTuning& BallTuning);
}
