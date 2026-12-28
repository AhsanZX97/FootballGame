#pragma once

#include "CoreMinimal.h"
#include "Ball/BallPhysics.h"
#include "Core/JustFootballSettings.h"

/** Whoever has the ball as somebody slides in on them. */
struct FTackled
{
	FVector Feet = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	double Radius = 34.0;
};

/** How things are as a slide gets to the ball. */
struct FTackleContext
{
	FBallState Ball;

	/** The tackler, the way they are sliding, and how fast. */
	FVector Feet = FVector::ZeroVector;
	FVector Slide = FVector::ForwardVector;
	double Speed = 0.0;
	FVector AimPoint = FVector::ZeroVector;

	/** They went in without the stamina for it. */
	bool bTired = false;

	/** Unset for a loose ball. */
	TOptional<FTackled> Victim;
};

struct FTackleResult
{
	/** They went through whoever had it, so the ball is anybody's. */
	bool bScramble = false;

	/** What the ball does. */
	FVector Ball = FVector::ZeroVector;

	/** Seconds the tackler still slides for, slowing to a stop, and then takes to get up. */
	double SlideOn = 0.0;
	double Recovery = 0.0;

	/** Seconds whoever had it is off balance for, and the pace that carries them on, which fades away over that time. */
	double Stumble = 0.0;
	FVector Momentum = FVector::ZeroVector;
};

/**
 * What comes of a slide tackle. The way in decides who gets the ball: from the side it is on the tackler comes away with
 * it, and through the body of whoever has it it spills loose. Their own pace decides how far they are carried past.
 */
namespace Tackling
{
	/** Whether somebody is standing between a place and the ball. */
	FOOTBALLGAME_API bool IsInTheWay(const FVector& Body, double Radius, const FVector& From, const FVector& Ball);

	FOOTBALLGAME_API FTackleResult Solve(const FTackleContext& Context, const FTackleTuning& Tuning, const FFootballerTuning& Footballer,
		const FBallTuning& BallTuning, const FArenaTuning& Arena);

	/** How far somebody gets at a pace that fades away evenly over this many seconds. */
	inline double GlideDistance(double Speed, double Seconds) { return Speed * Seconds * 0.5; }
}
