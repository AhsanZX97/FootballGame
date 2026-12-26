#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "Core/JustFootballSettings.h"

/** Everything needed to move the ball. Plain data, so it can be simulated ahead or in tests. */
struct FBallState
{
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;

	/** Axis is the spin axis, length 0..1 is how much spin. */
	FVector Spin = FVector::ZeroVector;

	/** 0..1. A knuckleball wobbles sideways and misses where it was aimed. */
	double Knuckle = 0.0;
	double KnuckleTime = 0.0;

	/** A burning ball goes through people. */
	bool bOnFire = false;

	/** Stuck in a block of ice: it stays where it is, whatever hits it. */
	bool bIced = false;
};

enum class EBallContact : uint8
{
	None = 0,
	Ground = 1 << 0,
	Wall = 1 << 1,
	Frame = 1 << 2,
	Net = 1 << 3
};
ENUM_CLASS_FLAGS(EBallContact);

struct FBallStep
{
	EBallContact Contacts = EBallContact::None;

	/** Speed into the hardest surface hit this step. */
	double Impact = 0.0;
};

/** A player as the ball sees them. */
struct FBallBody
{
	/** On the ground beneath the player when standing, at their feet when jumping. */
	FVector Feet = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FVector Facing = FVector::ForwardVector;
	double Radius = 34.0;
	double Height = 150.0;

	/** 1 is a normal player. Bigger ones leave a bigger gap between their legs. */
	double Size = 1.0;

	/** Close control keeps the legs shut, so no nutmeg. */
	bool bLegsClosed = false;
};

enum class EBodyContact : uint8
{
	None,
	Blocked,
	Nutmeg,
	Blasted
};

namespace BallPhysics
{
	constexpr double StepTime = 1.0 / 240.0;

	/** Moves the ball through the arena, bouncing off everything except players. */
	FOOTBALLGAME_API FBallStep Advance(FBallState& Ball, double DeltaTime, const FBallTuning& Tuning, const FArenaTuning& Arena);

	/** Moves the ball through open air with no collisions. */
	FOOTBALLGAME_API void Fly(FBallState& Ball, double DeltaTime, const FBallTuning& Tuning);

	/**
	 * Launch velocity that puts the ball on Target after FlightTime, allowing for drag and
	 * for the spin already set on Ball. Curved shots still arrive where they were aimed.
	 */
	FOOTBALLGAME_API FVector SolveLaunch(const FBallState& Ball, const FVector& Target, double FlightTime, const FBallTuning& Tuning);

	/** Where and when an airborne ball next touches the ground. False if it is already rolling. */
	FOOTBALLGAME_API bool PredictLanding(FBallState Ball, const FBallTuning& Tuning, const FArenaTuning& Arena, FVector& OutPoint, double& OutTime);

	/** Steers the ball toward a point, changing its velocity by at most Pull a second, until it is closing in at TopSpeed. */
	FOOTBALLGAME_API void Attract(FBallState& Ball, const FVector& Point, double Pull, double TopSpeed, double DeltaTime);

	/** Bounces the ball off a player, slips it through their legs or, if it is on fire, blasts it through them. */
	FOOTBALLGAME_API EBodyContact CollideWithBody(FBallState& Ball, const FBallBody& Body, const FBallTuning& Tuning);

	/** The team that scores if the whole ball is over a goal line, unset otherwise. */
	FOOTBALLGAME_API TOptional<EFootballTeam> GoalFor(const FBallState& Ball, const FBallTuning& Tuning, const FArenaTuning& Arena);
}
