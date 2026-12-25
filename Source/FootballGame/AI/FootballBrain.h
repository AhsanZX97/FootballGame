#pragma once

#include "CoreMinimal.h"
#include "Ball/BallPhysics.h"
#include "Core/FootballTypes.h"
#include "Core/JustFootballSettings.h"

/** A footballer as the AI sees them. */
struct FBrainPlayer
{
	FVector Feet = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	bool bAirborne = false;
	bool bBusy = false;

	/** Swinging back to strike the ball. */
	bool bWindingUp = false;
	double Stamina = 100.0;

	/** 1 is normal. Power-ups change both. */
	double Size = 1.0;
	double Speed = 1.0;
};

struct FBrainView
{
	EFootballTeam Team = EFootballTeam::Away;
	FBrainPlayer Self;
	FBrainPlayer Rival;
	FBallState Ball;

	/** How the ball is behaving at the moment, which power-ups can change. */
	FBallTuning BallTuning;

	/** The nearest power-up waiting on the pitch. */
	TOptional<FVector> PowerUp;

	/** Team that touched the ball last, unset at kickoff. */
	TOptional<EFootballTeam> Possession;
	double Now = 0.0;

	/** How good a player it is. */
	FBrainTuning Skill;

	/** Where to knock a ball that has just been won: forward to run on to, and out to the side the rival is not on. */
	FVector FindClearance() const;
};

/** Decides what the AI footballer does. Produces the same intent a human's controls would. */
class FOOTBALLGAME_API FFootballBrain
{
public:
	explicit FFootballBrain(int32 Seed = 0) : Random(Seed) {}

	FFootballerIntent Think(const FBrainView& View, const UJustFootballSettings& Settings);
	void Reset();

private:
	/** A button the AI has committed to holding, and for how long. */
	enum class EPlay : uint8
	{
		None,
		Shoot,
		Flick,
		Poke,
		Lunge
	};

	FFootballerIntent Attack(const FBrainView& View, const FVector& MeetPoint, const UJustFootballSettings& Settings);
	FFootballerIntent Defend(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Goes and stands in front of the goal if the rival is about to shoot from a distance. */
	void GuardGoal(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent);

	/** Reads an incoming shot and gets in its way, lunging if there is no time to run. */
	void TrySave(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent);

	/** Whether the power-up is worth a detour right now. */
	bool WantsPowerUp(const FBrainView& View, bool bOnBall, const UJustFootballSettings& Settings) const;

	void StartPlay(EPlay NewPlay, const FVector& Aim, double HoldTime, double Now);
	void ContinuePlay(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	FVector PickShotTarget(const FBrainView& View, const UJustFootballSettings& Settings);

	FRandomStream Random;
	EPlay Play = EPlay::None;
	FVector PlayAim = FVector::ZeroVector;
	FVector2D PlayTilt = FVector2D::ZeroVector;
	double PlayEnds = 0.0;

	/** Until then the move keys only shape the strike just released. */
	double FollowThroughEnds = -1.0;
	double NextDecision = 0.0;
	double ShotSeenAt = -1.0;

	/** When it was last set in front of its goal, waiting for a shot. */
	double SetAt = -1.0;
	double WeaveSign = 1.0;
};
