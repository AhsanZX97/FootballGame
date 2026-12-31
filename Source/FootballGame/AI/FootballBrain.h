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

	/** Running with the ball at their feet. */
	bool bDribbling = false;

	/** Runs the opposite way to the one they want. */
	bool bDizzy = false;

	/** Swinging back to strike the ball. */
	bool bWindingUp = false;
	double Stamina = 100.0;

	/** 1 is normal. Power-ups change both. */
	double Size = 1.0;
	double Speed = 1.0;

	int32 Seat = 0;

	/** Asking for the ball. */
	bool bCalling = false;
};

struct FBrainView
{
	EFootballTeam Team = EFootballTeam::Away;
	FBrainPlayer Self;

	/** The rival who matters most: whoever is closing them down when they have the ball, or is nearest to it when they do not. */
	FBrainPlayer Rival;

	/** Everybody else. Nobody, in a 1v1. */
	TArray<FBrainPlayer> OtherRivals;
	TArray<FBrainPlayer> Mates;

	/** There is a spot to pass to in place of a teammate, as in the tutorial. */
	bool bPassSpot = false;
	EDrill Drill = EDrill::None;
	FBallState Ball;
	FArenaTuning Arena;

	/** How the ball is behaving at the moment, which power-ups can change. */
	FBallTuning BallTuning;

	/** The nearest power-up waiting on the pitch. */
	TOptional<FVector> PowerUp;

	/** A teammate has just played it to them, and nobody has touched it since. */
	bool bPassedTo = false;

	/** Team that touched the ball last, unset at kickoff. */
	TOptional<EFootballTeam> Possession;
	double Now = 0.0;

	/** How good a player it is. */
	FBrainTuning Skill;

	/** Where to knock a ball that has just been won: forward to run on to, and out to the side the rival is not on. */
	FVector FindClearance() const;

	/** A slide at the ball from here would have to go through a rival, and leave it for either of them. */
	bool IsShielded() const;

	/** Rival first, then the others. */
	TArray<const FBrainPlayer*, TInlineAllocator<4>> GetRivals() const;

	/** The teammate who has the ball at their feet, or is as good as on it. Null if nobody is. */
	const FBrainPlayer* GetMateOnBall() const;

	/** It is at their feet, and nobody else's. Never in a drill, which is about being without it. */
	bool HasBall() const;

	/** How far the nearest rival is from a spot on the pitch, and from the straight line between two. */
	double RoomAt(const FVector& Spot) const;
	double RoomAlong(const FVector& From, const FVector& To) const;
};

/** Decides what the AI footballer does. Produces the same intent a human's controls would. */
class FOOTBALLGAME_API FFootballBrain
{
public:
	explicit FFootballBrain(int32 Seed = 0) : Random(Seed) {}

	FFootballerIntent Think(const FBrainView& View, const UJustFootballSettings& Settings);
	void Reset();

	/** Somewhere good to be for a teammate with the ball: free, easy to find and with a view of the goal. bStayBack keeps it behind the ball. */
	static FVector FindSupport(const FBrainView& View, const FVector& Now, bool bStayBack, const UJustFootballSettings& Settings);

	/** Where to stand while a teammate closes down the ball: goal side of whoever they could pass to. */
	static FVector FindCover(const FBrainView& View);

private:
	/** A button the AI has committed to holding, and for how long. */
	enum class EPlay : uint8
	{
		None,
		Shoot,
		Trick,
		Poke,
		Lunge,

		/** Or asks for one, if a teammate has the ball. */
		Pass
	};

	/** What needs doing, now that there might be a teammate to do some of it. */
	enum class ERole : uint8
	{
		Attack,
		Defend,
		Support,
		Cover
	};

	ERole PickRole(const FBrainView& View, bool bOnBall, double MyTime, double TheirTime, TConstArrayView<double> MateTimes) const;

	FFootballerIntent Attack(const FBrainView& View, const FVector& MeetPoint, const UJustFootballSettings& Settings);
	FFootballerIntent Defend(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Finds some space for a teammate who has the ball. */
	FFootballerIntent Support(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Watches whoever is free while a teammate goes for the ball. */
	FFootballerIntent Cover(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Goes to a spot in good time, watching the ball. */
	FFootballerIntent GoTo(const FBrainView& View, const FVector& Spot) const;

	/** Whether to give it to a teammate rather than carry on, and to whom. Null to keep it. */
	const FBrainPlayer* PickPass(const FBrainView& View, bool bBlocked, bool bCanShoot, const UJustFootballSettings& Settings);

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

	/** Where it is running to for a pass, and until when. */
	FVector SupportSpot = FVector::ZeroVector;
	double SupportUntil = -1.0;

	/** Leaves the attacking to the teammate this time. Decided afresh whenever they win the ball. */
	bool bStaysBack = false;
	bool bWasOurs = false;

	/** When the ball came to its feet. Unset while it is not there. */
	TOptional<double> GotBallAt;
	ERole Role = ERole::Defend;

	/** When it was last set in front of its goal, waiting for a shot. */
	double SetAt = -1.0;
	double WeaveSign = 1.0;
};
