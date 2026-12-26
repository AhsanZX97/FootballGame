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

	/** Runs the opposite way to the one they want. */
	bool bDizzy = false;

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
		Trick,
		Poke,
		Lunge
	};

	FFootballerIntent Attack(const FBrainView& View, const FVector& MeetPoint, const UJustFootballSettings& Settings);
	FFootballerIntent Defend(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Gets into position by a ball in a block of ice. */
	FFootballerIntent WaitForThaw(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Turns a run round for somebody who goes backwards, once it has had time to get used to that. */
	void CopeWithDizziness(const FBrainView& View, FFootballerIntent& Intent);

	/** Goes and stands in front of the goal if the rival is about to shoot from a distance. */
	void GuardGoal(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent);

	/** Reads an incoming shot and gets in its way, lunging if there is no time to run. */
	void TrySave(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent);

	/** Whether the power-up is worth a detour right now. */
	bool WantsPowerUp(const FBrainView& View, bool bOnBall, const UJustFootballSettings& Settings) const;

	void StartPlay(EPlay NewPlay, const FVector& Aim, double HoldTime, double Now);

	/** Takes on the rival with a different trick from last time. */
	void StartTrick(const FBrainView& View, const FVector2D& ToGoal);
	void ContinuePlay(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	FVector PickShotTarget(const FBrainView& View, const UJustFootballSettings& Settings);

	FRandomStream Random;
	EPlay Play = EPlay::None;
	FVector PlayAim = FVector::ZeroVector;

	/** The move keys held as a strike is let go or a trick starts. */
	FVector2D PlayTilt = FVector2D::ZeroVector;
	ESkill PlaySkill = ESkill::None;
	double PlayEnds = 0.0;

	/** Until then the move keys only shape the strike just released. */
	double FollowThroughEnds = -1.0;
	double NextDecision = 0.0;
	double ShotSeenAt = -1.0;
	double DizzySince = -1.0;

	/** Running the wrong way on purpose, to go the right way. */
	bool bCoping = false;

	/** Standing its ground, where it is hard to fool. */
	bool bHolding = false;

	/** Waiting for the ice to melt, to get a tackle in. */
	bool bPouncing = false;

	/** When it was last set in front of its goal, waiting for a shot. */
	double SetAt = -1.0;
	double WeaveSign = 1.0;
};
