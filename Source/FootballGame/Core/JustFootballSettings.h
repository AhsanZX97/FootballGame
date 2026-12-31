#pragma once

#include "Core/FootballTypes.h"
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "JustFootballSettings.generated.h"

/** Cage dimensions in cm. The pitch is centred on the world origin, goals on the X axis. */
USTRUCT(BlueprintType)
struct FArenaTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Arena") float HalfLength = 1500.f;
	UPROPERTY(EditAnywhere, Category = "Arena") float HalfWidth = 900.f;
	UPROPERTY(EditAnywhere, Category = "Arena") float Height = 1000.f;
	UPROPERTY(EditAnywhere, Category = "Arena") float GoalHalfWidth = 220.f;
	UPROPERTY(EditAnywhere, Category = "Arena") float GoalHeight = 240.f;
	UPROPERTY(EditAnywhere, Category = "Arena") float GoalDepth = 160.f;
	UPROPERTY(EditAnywhere, Category = "Arena") float PostRadius = 8.f;
};

USTRUCT(BlueprintType)
struct FBallTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Ball") float Radius = 18.f;

	/** Lower than real gravity so flicks hang long enough to attack. */
	UPROPERTY(EditAnywhere, Category = "Ball") float Gravity = 800.f;

	/** Quadratic drag: deceleration = AirDrag * speed^2. */
	UPROPERTY(EditAnywhere, Category = "Ball") float AirDrag = 0.00008f;

	/** Sideways turn rate (rad/s) at full spin. Higher bends shots more. */
	UPROPERTY(EditAnywhere, Category = "Ball") float SpinTurnRate = 1.6f;

	/** How quickly spin fades, per second. */
	UPROPERTY(EditAnywhere, Category = "Ball") float SpinDecay = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Ball") float GroundRestitution = 0.62f;
	UPROPERTY(EditAnywhere, Category = "Ball") float GroundGrip = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Ball") float WallRestitution = 0.74f;
	UPROPERTY(EditAnywhere, Category = "Ball") float NetRestitution = 0.12f;
	UPROPERTY(EditAnywhere, Category = "Ball") float BodyRestitution = 0.3f;
	UPROPERTY(EditAnywhere, Category = "Ball") float RollingDeceleration = 170.f;

	/** Bounces slower than this settle into a roll. */
	UPROPERTY(EditAnywhere, Category = "Ball") float SettleSpeed = 70.f;

	UPROPERTY(EditAnywhere, Category = "Ball") float KnuckleAcceleration = 1500.f;
	UPROPERTY(EditAnywhere, Category = "Ball") float KnuckleFrequency = 10.f;
};

/** A hold-and-release meter with a sweet spot, shared by strikes and jumps. */
USTRUCT(BlueprintType)
struct FChargeTuning
{
	GENERATED_BODY()

	/** Releases faster than this count as a tap. */
	UPROPERTY(EditAnywhere, Category = "Charge") float TapTime = 0.13f;
	UPROPERTY(EditAnywhere, Category = "Charge") float FillTime = 0.6f;

	/** The meter flashes for this long once full. Release inside it for a perfect. */
	UPROPERTY(EditAnywhere, Category = "Charge") float PerfectWindow = 0.14f;

	/** Power left if the perfect window is missed. */
	UPROPERTY(EditAnywhere, Category = "Charge") float OverchargedPower = 0.8f;

	/** The meter never reads less than this. */
	UPROPERTY(EditAnywhere, Category = "Charge") float MinPower = 0.f;
};

USTRUCT(BlueprintType)
struct FTouchTuning
{
	GENERATED_BODY()

	/** Speed of a pass lifted at a wall. */
	UPROPERTY(EditAnywhere, Category = "Touch") float PassSpeed = 1150.f;

	/** Pace a rolling pass still has when it reaches the cursor. */
	UPROPERTY(EditAnywhere, Category = "Touch") float PassArrivalSpeed = 560.f;
	UPROPERTY(EditAnywhere, Category = "Touch") float MinShotSpeed = 1400.f;
	UPROPERTY(EditAnywhere, Category = "Touch") float MaxShotSpeed = 2800.f;
	UPROPERTY(EditAnywhere, Category = "Touch") float PerfectMultiplier = 1.15f;
	UPROPERTY(EditAnywhere, Category = "Touch") float VolleyMultiplier = 1.12f;
	UPROPERTY(EditAnywhere, Category = "Touch") float HeaderMultiplier = 0.8f;
	UPROPERTY(EditAnywhere, Category = "Touch") float BicycleMultiplier = 1.25f;

	/** No strike leaves the boot faster than this, however many bonuses stack. */
	UPROPERTY(EditAnywhere, Category = "Touch") float SpeedCap = 4000.f;

	/** Extra power per link in the style chain. */
	UPROPERTY(EditAnywhere, Category = "Touch") float StylePowerPerLink = 0.05f;

	/** Holding toward the target at contact adds this much power, plus dip. */
	UPROPERTY(EditAnywhere, Category = "Touch") float DrivenMultiplier = 1.1f;
	UPROPERTY(EditAnywhere, Category = "Touch") float DipSpin = 0.35f;

	/** Curl is limited so the ball never turns more than this (radians) in flight. */
	UPROPERTY(EditAnywhere, Category = "Touch") float MaxCurlTurn = 1.1f;

	/** Hang time of a tapped flick (high) and a fully held flick (flat). */
	UPROPERTY(EditAnywhere, Category = "Touch") float FlickHighTime = 1.45f;
	UPROPERTY(EditAnywhere, Category = "Touch") float FlickFlatTime = 0.8f;
	UPROPERTY(EditAnywhere, Category = "Touch") float FlickMaxDistance = 900.f;

	/** Pace a pass to a teammate still has when it gets there, and one that has to be hit harder to get past somebody. */
	UPROPERTY(EditAnywhere, Category = "Passing") float MatePassArrival = 780.f;
	UPROPERTY(EditAnywhere, Category = "Passing") float HardPassArrival = 1050.f;

	/** How long a chipped one hangs, and a higher one. Any less than 1.25 and it does not get over anybody's head. */
	UPROPERTY(EditAnywhere, Category = "Passing") float ChipTime = 1.3f;
	UPROPERTY(EditAnywhere, Category = "Passing") float HighChipTime = 1.6f;

	/** The furthest ahead of them it is played. Any further and it gets away from them as soon as they do anything but sprint on. */
	UPROPERTY(EditAnywhere, Category = "Passing") float MaxLead = 450.f;

	/** The computer takes a pass or a shot to be blocked by a rival this close to the line of it. */
	UPROPERTY(EditAnywhere, Category = "Passing") float LaneWidth = 95.f;

	/**
	 * For strikes with a foot on the ground, which these can make much softer than MinShotSpeed when they are rushed. The
	 * curve is how much of the power comes at the end of the charge, with 1 for evenly.
	 */
	UPROPERTY(EditAnywhere, Category = "Touch") float SoftShotSpeed = 1400.f;
	UPROPERTY(EditAnywhere, Category = "Touch") float ShotCurve = 1.f;

	/** They are never softer than NearShotSpeed at something within NearShotRange, which fades away by twice as far. */
	UPROPERTY(EditAnywhere, Category = "Touch") float NearShotSpeed = 0.f;
	UPROPERTY(EditAnywhere, Category = "Touch") float NearShotRange = 900.f;

	/** A shot along the ground with less power than this never goes through anybody's legs. */
	UPROPERTY(EditAnywhere, Category = "Touch") float NutmegPower = 0.f;

	/** Seconds before one of those has to come down. A soft one drops short of a target that is further off, and rolls. 0 for no limit. */
	UPROPERTY(EditAnywhere, Category = "Touch") float LongestFlight = 0.f;

	/** Ball centre above this height (from the player's feet) is volleyed, not kicked. */
	UPROPERTY(EditAnywhere, Category = "Touch") float VolleyHeight = 48.f;
	UPROPERTY(EditAnywhere, Category = "Touch") float HeaderHeight = 105.f;
};

/** Tricks on the ground. How a flick flies is with the other touches. */
USTRUCT(BlueprintType)
struct FSkillTuning
{
	GENERATED_BODY()

	/** Seconds each one takes. */
	UPROPERTY(EditAnywhere, Category = "Skills") float StepOverTime = 0.4f;
	UPROPERTY(EditAnywhere, Category = "Skills") float ElasticoTime = 0.42f;
	UPROPERTY(EditAnywhere, Category = "Skills") float BallRollTime = 0.36f;
	UPROPERTY(EditAnywhere, Category = "Skills") float DragBackTime = 0.46f;
	UPROPERTY(EditAnywhere, Category = "Skills") float RouletteTime = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Skills") float FakeShotTime = 0.4f;

	/** Pace they come out of one with, as a multiple of a sprint. */
	UPROPERTY(EditAnywhere, Category = "Skills") float Burst = 1.05f;

	/** Seconds before they can do another. The ball can be won in between. */
	UPROPERTY(EditAnywhere, Category = "Skills") float Rest = 0.3f;

	/** Asked for this long before the ball arrives, a trick still comes off. */
	UPROPERTY(EditAnywhere, Category = "Skills") float Window = 0.2f;

	/** Nobody can win the ball in the middle of a trick. This is how long it takes to get it under the foot first. */
	UPROPERTY(EditAnywhere, Category = "Skills") float ExposedTime = 0.05f;

	/** How far through a trick the ball goes the other way, which is when the rival falls for it. 0..1. */
	UPROPERTY(EditAnywhere, Category = "Fooling", meta = (ClampMin = 0, ClampMax = 1)) float TurnsAt = 0.4f;

	/** Somebody closer than this falls for it, unless they are standing their ground. People brace for a shot from further off. */
	UPROPERTY(EditAnywhere, Category = "Fooling") float FoolRange = 270.f;
	UPROPERTY(EditAnywhere, Category = "Fooling") float FakeShotRange = 480.f;

	/** How long they are off balance. Much longer, and every trick is a free run at goal. */
	UPROPERTY(EditAnywhere, Category = "Fooling") float FooledTime = 0.4f;

	/** Then no other trick puts them off balance for this long. */
	UPROPERTY(EditAnywhere, Category = "Fooling") float FooledRespite = 1.5f;

	/** They have seen a trick coming if they last fell for it this recently. */
	UPROPERTY(EditAnywhere, Category = "Fooling") float Memory = 8.f;
};

USTRUCT(BlueprintType)
struct FFootballerTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Movement") float JogSpeed = 620.f;
	UPROPERTY(EditAnywhere, Category = "Movement") float SprintSpeed = 900.f;
	UPROPERTY(EditAnywhere, Category = "Movement") float CloseControlSpeed = 400.f;

	/** Speed multiplier while a strike, flick or jump is charging. */
	UPROPERTY(EditAnywhere, Category = "Movement") float ChargingSpeedScale = 0.7f;
	UPROPERTY(EditAnywhere, Category = "Movement") float HopSpeed = 430.f;
	UPROPERTY(EditAnywhere, Category = "Movement") float FullJumpSpeed = 780.f;
	UPROPERTY(EditAnywhere, Category = "Movement") float SuperJumpSpeed = 960.f;

	UPROPERTY(EditAnywhere, Category = "Body") float BodyRadius = 34.f;
	UPROPERTY(EditAnywhere, Category = "Body") float BodyHeight = 150.f;

	UPROPERTY(EditAnywhere, Category = "Reach") float StrikeReach = 135.f;
	UPROPERTY(EditAnywhere, Category = "Reach") float AirReach = 150.f;
	UPROPERTY(EditAnywhere, Category = "Reach") float SlideReach = 125.f;
	UPROPERTY(EditAnywhere, Category = "Reach") float SaveReach = 160.f;

	/** How long a released strike keeps looking for the ball. */
	UPROPERTY(EditAnywhere, Category = "Reach") float SwingWindow = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Dribble") float ControlRadius = 125.f;
	UPROPERTY(EditAnywhere, Category = "Dribble") float ControlMaxRelativeSpeed = 1000.f;

	/** How much faster than that a ball from a teammate can be and still be brought under control. */
	UPROPERTY(EditAnywhere, Category = "Dribble") float ReceivingScale = 1.7f;
	UPROPERTY(EditAnywhere, Category = "Dribble") float DribbleDistance = 58.f;

	/** How far to the side of the body the ball is carried. */
	UPROPERTY(EditAnywhere, Category = "Dribble") float DribbleWidth = 54.f;
	UPROPERTY(EditAnywhere, Category = "Dribble") float DribbleGrip = 5200.f;
	UPROPERTY(EditAnywhere, Category = "Dribble") float SprintDribbleGrip = 3000.f;
	UPROPERTY(EditAnywhere, Category = "Dribble") float CloseControlGrip = 11000.f;

	UPROPERTY(EditAnywhere, Category = "Lunge") float SlideSpeed = 1150.f;
	UPROPERTY(EditAnywhere, Category = "Lunge") float SlideTime = 0.42f;
	UPROPERTY(EditAnywhere, Category = "Lunge") float DiveSpeed = 1050.f;
	UPROPERTY(EditAnywhere, Category = "Lunge") float DiveTime = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Lunge") float LungeRecovery = 0.45f;

	/** Recovery when lunging without enough stamina. */
	UPROPERTY(EditAnywhere, Category = "Lunge") float ExhaustedRecovery = 1.3f;
	UPROPERTY(EditAnywhere, Category = "Lunge") float StumbleTime = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Stamina") float MaxStamina = 100.f;
	UPROPERTY(EditAnywhere, Category = "Stamina") float SprintDrain = 20.f;
	UPROPERTY(EditAnywhere, Category = "Stamina") float StaminaRegen = 16.f;
	UPROPERTY(EditAnywhere, Category = "Stamina") float LungeCost = 35.f;
};

/** Slide tackles, from the moment one gets to the ball. How far and how fast they slide is with the footballers. */
USTRUCT(BlueprintType)
struct FTackleTuning
{
	GENERATED_BODY()

	/** Seconds the tackler slides on for with the ball, which is until it is at their feet, within these. */
	UPROPERTY(EditAnywhere, Category = "Clean") float MinSlideOn = 0.06f;
	UPROPERTY(EditAnywhere, Category = "Clean") float MaxSlideOn = 0.16f;

	/** Seconds to get up again with the ball won, and for somebody who had no stamina left for it. */
	UPROPERTY(EditAnywhere, Category = "Clean") float CleanRecovery = 0.35f;
	UPROPERTY(EditAnywhere, Category = "Clean") float TiredRecovery = 0.5f;

	/** The ball rolls this much further ahead of them than it is carried. */
	UPROPERTY(EditAnywhere, Category = "Clean") float RollOn = 8.f;

	/** Degrees the cursor can turn the ball away from the slide. */
	UPROPERTY(EditAnywhere, Category = "Clean") float SteerAngle = 45.f;

	/** Seconds whoever had the ball is off balance for, at close control or less and at a sprint. Much longer, and every tackle is a free run at goal. */
	UPROPERTY(EditAnywhere, Category = "Clean") float SlowStumble = 0.7f;
	UPROPERTY(EditAnywhere, Category = "Clean") float FastStumble = 0.95f;

	/** Pace the slide knocks them away with, along it and off the ball, on top of their own, and the share of it in a scramble. */
	UPROPERTY(EditAnywhere, Category = "Clean") float Shove = 450.f;
	UPROPERTY(EditAnywhere, Category = "Scramble") float ScrambleShove = 0.4f;

	/** How fast they reel from side to side on the way. */
	UPROPERTY(EditAnywhere, Category = "Clean") float Reel = 200.f;

	/** The share of their pace that carries them on past, and the most it can be. */
	UPROPERTY(EditAnywhere, Category = "Clean") float Carry = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Clean") float MaxCarrySpeed = 950.f;

	/** Through somebody to get to the ball: seconds they are both down for, and how much of that the tackler slides. */
	UPROPERTY(EditAnywhere, Category = "Scramble") float ScrambleTime = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Scramble") float ScrambleSlide = 0.08f;

	/** How far from both of them the ball ends up, and the share of their pace that whoever had it keeps. */
	UPROPERTY(EditAnywhere, Category = "Scramble") float ScrambleSpill = 230.f;
	UPROPERTY(EditAnywhere, Category = "Scramble") float ScrambleCarry = 0.4f;

	/** Seconds to get up from a slide that never got to the ball. */
	UPROPERTY(EditAnywhere, Category = "Miss") float MissRecovery = 0.65f;
};

/** When a ball counts as somebody's before they have touched it. */
USTRUCT(BlueprintType)
struct FClaimTuning
{
	GENERATED_BODY()

	/**
	 * They have to get there this many seconds before any rival. Less than that is a near thing, which changes nothing.
	 * The closer they are to it the less can go wrong, so it need be no more than the time they still take, down to LeastLead.
	 */
	UPROPERTY(EditAnywhere, Category = "Claim") float Lead = 0.15f;
	UPROPERTY(EditAnywhere, Category = "Claim") float LeastLead = 0.05f;

	/** How much the time it takes to run there counts for on top, as two who can both be there before the ball are not even: the nearer one is waiting for it. */
	UPROPERTY(EditAnywhere, Category = "Claim") float Nearness = 0.5f;

	/** It is as good as at their feet with this many seconds to go. */
	UPROPERTY(EditAnywhere, Category = "Claim") float Soon = 0.5f;
};

USTRUCT(BlueprintType)
struct FMatchTuning
{
	GENERATED_BODY()

	/** The match ends as soon as one side has won more than half of this many goals. */
	UPROPERTY(EditAnywhere, Category = "Match", meta = (ClampMin = 1)) int32 BestOf = 3;
	UPROPERTY(EditAnywhere, Category = "Match") float KickoffDelay = 2.f;
	UPROPERTY(EditAnywhere, Category = "Match") float CelebrationTime = 3.f;

	/** Seconds without a touch before the chain is lost. */
	UPROPERTY(EditAnywhere, Category = "Style") float ChainTimeout = 4.f;

	int32 GoalsToWin() const { return BestOf / 2 + 1; }
};

/** What is different when there are two on each side. The rest is as it is in a 1v1. */
USTRUCT(BlueprintType)
struct FTwoVsTwoTuning
{
	GENERATED_BODY()

	FTwoVsTwoTuning()
	{
		Arena.HalfLength = 1800.f;
		Arena.HalfWidth = 1080.f;
	}

	/** The four of them need more room, but not so much that there would be none left to give six. */
	UPROPERTY(EditAnywhere, Category = "2v2") FArenaTuning Arena;
	UPROPERTY(EditAnywhere, Category = "2v2", meta = (ClampMin = 1)) int32 BestOf = 5;
};

/** Coins: what matches pay, and what things in the locker cost. */
USTRUCT(BlueprintType)
struct FMoneyTuning
{
	GENERATED_BODY()

	/** Winning or losing pays this for each goal it takes to win, so that longer matches pay more. */
	UPROPERTY(EditAnywhere, Category = "Earning", meta = (ClampMin = 0)) int32 Win = 30;
	UPROPERTY(EditAnywhere, Category = "Earning", meta = (ClampMin = 0)) int32 Loss = 10;
	UPROPERTY(EditAnywhere, Category = "Earning", meta = (ClampMin = 0)) int32 Goal = 10;

	/** For each link of the style chain that a goal was scored with. */
	UPROPERTY(EditAnywhere, Category = "Earning", meta = (ClampMin = 0)) int32 Trick = 5;

	/** How much more all of that is worth against somebody else than against the computer. */
	UPROPERTY(EditAnywhere, Category = "Earning", meta = (ClampMin = 0)) float OnlineBonus = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Earning", meta = (ClampMin = 0)) int32 FirstWinOfDay = 100;

	UPROPERTY(EditAnywhere, Category = "Prices", meta = (ClampMin = 0)) int32 Common = 200;
	UPROPERTY(EditAnywhere, Category = "Prices", meta = (ClampMin = 0)) int32 Nice = 700;
	UPROPERTY(EditAnywhere, Category = "Prices", meta = (ClampMin = 0)) int32 Best = 2500;

	/** A lookalike, with everything it wears, and one of the most famous. */
	UPROPERTY(EditAnywhere, Category = "Prices", meta = (ClampMin = 0)) int32 Star = 1500;
	UPROPERTY(EditAnywhere, Category = "Prices", meta = (ClampMin = 0)) int32 Legend = 3000;
};

USTRUCT(BlueprintType)
struct FPowerUpTuning
{
	GENERATED_BODY()

	/** Seconds of play before the first power-up after a kickoff. */
	UPROPERTY(EditAnywhere, Category = "Appearing") float FirstDelay = 5.f;

	/**
	 * Seconds of play between one and the next, different every time. Two only wait at once when nobody takes the first
	 * and the gap is shorter than its Lifetime, so keep MinInterval just below that for it to stay rare.
	 */
	UPROPERTY(EditAnywhere, Category = "Appearing") float MinInterval = 10.f;
	UPROPERTY(EditAnywhere, Category = "Appearing") float MaxInterval = 20.f;
	UPROPERTY(EditAnywhere, Category = "Appearing") int32 MaxWaiting = 2;

	/** One that nobody takes goes away after this long. */
	UPROPERTY(EditAnywhere, Category = "Appearing") float Lifetime = 12.f;

	/** They never appear closer to a player than this. */
	UPROPERTY(EditAnywhere, Category = "Appearing") float KeepAway = 380.f;

	/** How close a player has to get to take one. The ball can knock into one too. */
	UPROPERTY(EditAnywhere, Category = "Appearing") float TakeRadius = 95.f;

	UPROPERTY(EditAnywhere, Category = "Giant") float GiantTime = 9.f;
	UPROPERTY(EditAnywhere, Category = "Giant") float GiantSize = 1.9f;
	UPROPERTY(EditAnywhere, Category = "Giant") float GiantStrength = 1.2f;

	/** Being this many times bigger than someone is enough to run them over. */
	UPROPERTY(EditAnywhere, Category = "Giant") float TrampleRatio = 1.4f;

	/** How long a flattened or blasted player stays down, and how long before it can happen again. */
	UPROPERTY(EditAnywhere, Category = "Giant") float KnockdownTime = 1.f;
	UPROPERTY(EditAnywhere, Category = "Giant") float KnockdownRespite = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Turbo") float TurboTime = 8.f;
	UPROPERTY(EditAnywhere, Category = "Turbo") float TurboSpeed = 1.6f;

	UPROPERTY(EditAnywhere, Category = "Fireball") float FireballTime = 9.f;
	UPROPERTY(EditAnywhere, Category = "Fireball") float FireballStrength = 1.45f;

	UPROPERTY(EditAnywhere, Category = "Magnet") float MagnetTime = 8.f;
	UPROPERTY(EditAnywhere, Category = "Magnet") float MagnetRange = 750.f;

	/** Within this range the ball is pulled off a rival's foot. */
	UPROPERTY(EditAnywhere, Category = "Magnet") float MagnetStealRange = 330.f;

	/** Acceleration toward the magnet, and the speed the ball arrives at. */
	UPROPERTY(EditAnywhere, Category = "Magnet") float MagnetPull = 5200.f;
	UPROPERTY(EditAnywhere, Category = "Magnet") float MagnetSpeed = 850.f;

	UPROPERTY(EditAnywhere, Category = "Freeze") float FreezeTime = 2.4f;

	UPROPERTY(EditAnywhere, Category = "Shrink") float ShrinkTime = 8.f;
	UPROPERTY(EditAnywhere, Category = "Shrink") float ShrinkSize = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Shrink") float ShrinkSpeed = 0.85f;
	UPROPERTY(EditAnywhere, Category = "Shrink") float ShrinkStrength = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Dizzy") float DizzyTime = 5.f;

	UPROPERTY(EditAnywhere, Category = "Beach Ball") float BeachBallTime = 11.f;
	UPROPERTY(EditAnywhere, Category = "Beach Ball") float BeachBallSize = 2.8f;

	/** Beach balls and footballs both fall slowly, but only one is on the moon. */
	UPROPERTY(EditAnywhere, Category = "Beach Ball") float BeachBallGravity = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Moon Gravity") float MoonTime = 11.f;
	UPROPERTY(EditAnywhere, Category = "Moon Gravity") float MoonGravity = 0.4f;

	double DurationOf(EPowerUp Kind) const
	{
		switch (Kind)
		{
		case EPowerUp::Giant: return GiantTime;
		case EPowerUp::Turbo: return TurboTime;
		case EPowerUp::Fireball: return FireballTime;
		case EPowerUp::Magnet: return MagnetTime;
		case EPowerUp::Freeze: return FreezeTime;
		case EPowerUp::Shrink: return ShrinkTime;
		case EPowerUp::Dizzy: return DizzyTime;
		case EPowerUp::BeachBall: return BeachBallTime;
		case EPowerUp::MoonGravity: return MoonTime;
		}
		return 0.0;
	}
};

USTRUCT(BlueprintType)
struct FBrainTuning
{
	GENERATED_BODY()

	/** Seconds between decisions. Higher is slower to react. */
	UPROPERTY(EditAnywhere, Category = "AI") float ReactionTime = 0.18f;

	/** Aim error at full shooting range, in cm. */
	UPROPERTY(EditAnywhere, Category = "AI") float AimError = 130.f;
	UPROPERTY(EditAnywhere, Category = "AI") float ShootingRange = 1000.f;

	/** 0..1 chance of picking a trick over a plain option when both are on. */
	UPROPERTY(EditAnywhere, Category = "AI") float Flair = 0.45f;

	/** 0..1 chance of standing its ground when somebody comes at it with the ball, where tricks do not fool it. */
	UPROPERTY(EditAnywhere, Category = "AI") float Composure = 0.3f;

	/** 0..1 chance of committing to a slide when one is on. */
	UPROPERTY(EditAnywhere, Category = "AI") float Aggression = 0.35f;

	/** Multiplies how long it swings back before a shot. Longer gives more warning. */
	UPROPERTY(EditAnywhere, Category = "AI") float WindUp = 1.f;

	/** Fraction of full pace it runs at with the ball. */
	UPROPERTY(EditAnywhere, Category = "AI") float CarryPace = 1.f;

	/** Multiplies how far off somebody with the ball it stands. Less makes it harder to run past, and easier to trick. */
	UPROPERTY(EditAnywhere, Category = "AI") float StandOff = 1.f;

	/** Drops back to its goal when somebody shapes to shoot from a distance. */
	UPROPERTY(EditAnywhere, Category = "AI") bool bGuardsGoal = false;

	/** Knocks saves out to the side, and turns tackles that way. Down the pitch, a save can roll all the way in. */
	UPROPERTY(EditAnywhere, Category = "AI") bool bClearsWide = false;

	/** Stands still over the ball while it swings back for a shot, as somebody playing with their thumbs has to. */
	UPROPERTY(EditAnywhere, Category = "AI") bool bPlants = false;

	/** Seconds it runs the wrong way for before it gets the hang of being dizzy. */
	UPROPERTY(EditAnywhere, Category = "AI") float DizzyLag = 1.f;

	/** 0..1 chance, each time it thinks about it, of passing to a teammate who is better placed. */
	UPROPERTY(EditAnywhere, Category = "AI") float Teamwork = 0.45f;
};

/** On-screen controls. Distances are in 1080p pixels, which on a phone are about 150 to the centimetre. */
USTRUCT(BlueprintType)
struct FTouchscreenTuning
{
	GENERATED_BODY()

	/** How far the thumb moves from the middle of the stick to run flat out. */
	UPROPERTY(EditAnywhere, Category = "Stick") float StickRadius = 120.f;

	/** Fraction of the radius that does nothing, so a resting thumb stands still. */
	UPROPERTY(EditAnywhere, Category = "Stick") float DeadZone = 0.15f;

	/** Fraction of the radius past which a jog becomes a sprint. */
	UPROPERTY(EditAnywhere, Category = "Stick") float SprintPush = 0.9f;

	/**
	 * Degrees to turn the stick away from the goal to shoot right into a corner. From ten metres out the whole goal is only
	 * 25 degrees wide, which is a few millimetres of thumb, so the stick is spread out. Much further round than this goes wide.
	 */
	UPROPERTY(EditAnywhere, Category = "Aim") float CornerAngle = 45.f;

	/** A thumb that slides less than this on the big button is only a slip. Any further bends the shot, or lifts it. */
	UPROPERTY(EditAnywhere, Category = "Aim") float SwipeSlip = 40.f;

	/** How far it slides to bend a shot as much as it goes, or lift it to the bar. */
	UPROPERTY(EditAnywhere, Category = "Aim") float SwipeReach = 170.f;

	/** Seconds a button still does what it said before it changed, for a thumb that was already on its way. */
	UPROPERTY(EditAnywhere, Category = "Buttons") float Grace = 0.15f;
};

/** What makes the game kinder to somebody playing with their thumbs. None of it applies to keyboard and mouse. */
USTRUCT(BlueprintType)
struct FEasyTuning
{
	GENERATED_BODY()

	FEasyTuning()
	{
		// Even a tap is a real shot, and the gold flash is easy to catch.
		StrikeCharge.TapTime = 0.f;
		StrikeCharge.FillTime = 0.5f;
		StrikeCharge.PerfectWindow = 0.28f;
		StrikeCharge.OverchargedPower = 0.95f;
		StrikeCharge.MinPower = 0.45f;

		Rival.ReactionTime = 0.19f;
		Rival.AimError = 160.f;
		Rival.ShootingRange = 950.f;

		// Tricks are most of what a thumb has to get past it with, so they should come off.
		Rival.Composure = 0.f;
		Rival.Aggression = 0.8f;
		Rival.WindUp = 1.15f;
		Rival.CarryPace = 0.9f;
		Rival.StandOff = 0.5f;
		Rival.bGuardsGoal = true;
		Rival.bClearsWide = true;
		Rival.bPlants = true;
		Rival.DizzyLag = 1.6f;

		// Two of them who find each other get many more chances, and close to the goal, so they take longer over them.
		Pair = Rival;
		Pair.ReactionTime = 0.27f;
		Pair.AimError = 200.f;
		Pair.WindUp = 1.7f;
		Pair.CarryPace = 0.75f;

		// Good enough to be some use, but it should be the player who wins the match.
		Mate.ReactionTime = 0.25f;
		Mate.AimError = 230.f;
		Mate.WindUp = 1.6f;
		Mate.CarryPace = 0.75f;
		Mate.bPlants = true;
	}

	UPROPERTY(EditAnywhere, Category = "Easy") FChargeTuning StrikeCharge;

	/** Plays in place of Opponent. */
	UPROPERTY(EditAnywhere, Category = "Easy") FBrainTuning Rival;

	/** The same for each of two rivals. */
	UPROPERTY(EditAnywhere, Category = "Easy") FBrainTuning Pair;

	/** The same for a teammate, as a brilliant one beside them against two gentle rivals would win every match. */
	UPROPERTY(EditAnywhere, Category = "Easy") FBrainTuning Mate;

	/** How much better the ball sticks to the foot, and how much further it can be won or struck from. */
	UPROPERTY(EditAnywhere, Category = "Easy") float Grip = 1.6f;
	UPROPERTY(EditAnywhere, Category = "Easy") float Reach = 1.2f;

	/** How much faster a ball anybody can stop. Without it a firm tap rolls through a rival who has run to meet it. */
	UPROPERTY(EditAnywhere, Category = "Easy") float Trap = 1.4f;

	/** Multiplies the speed of shots, which would otherwise nearly all be perfect and too fast to save. */
	UPROPERTY(EditAnywhere, Category = "Easy") float ShotPower = 0.85f;

	/**
	 * Seconds to stand over the ball before a shot along the ground can leave, however short the tap. It is what a rival has
	 * to get back up or get a foot in. Without it, a tackle and a tap is a goal.
	 */
	UPROPERTY(EditAnywhere, Category = "Easy") float PlantTime = 0.3f;

	/** Seconds they stay where they are once it has left. Otherwise they could tap it ahead and be first to it again. */
	UPROPERTY(EditAnywhere, Category = "Easy") float FollowThrough = 0.35f;

	/**
	 * How fast the most rushed shot along the ground is, how late in the charge the power comes, and the seconds before it has
	 * to come down. So a tap is for tapping in, and from further out a rival can run it down. Smashes are as hard as ever.
	 */
	UPROPERTY(EditAnywhere, Category = "Easy") float SoftShotSpeed = 750.f;
	UPROPERTY(EditAnywhere, Category = "Easy") float ShotCurve = 3.f;
	UPROPERTY(EditAnywhere, Category = "Easy") float LongestFlight = 0.7f;

	/** Near the goal even a tap is a proper shot. Any softer and it looks like a pass, on a small screen most of all. */
	UPROPERTY(EditAnywhere, Category = "Easy") float NearShotSpeed = 1350.f;

	/** A rushed shot straight at somebody hits them. Through the legs of a rival running in, every tap would be past them. */
	UPROPERTY(EditAnywhere, Category = "Easy") float NutmegPower = 0.7f;

	/** Smashes the game aims go right in the corner from this close, and nearer the middle from further out. */
	UPROPERTY(EditAnywhere, Category = "Easy") float SharpRange = 500.f;
	UPROPERTY(EditAnywhere, Category = "Easy") float BluntRange = 1400.f;

	/** 0..1. How far a run is bent toward the ball or a power-up it is nearly pointing at. */
	UPROPERTY(EditAnywhere, Category = "Easy") float SteerHelp = 0.6f;

	/** Game speed while leaping into a smash. */
	UPROPERTY(EditAnywhere, Category = "Easy") float SmashSlowdown = 0.5f;

	FTouchTuning Apply(const FTouchTuning& Base) const
	{
		FTouchTuning Tuning = Base;
		Tuning.MinShotSpeed *= ShotPower;
		Tuning.MaxShotSpeed *= ShotPower;
		Tuning.SoftShotSpeed = SoftShotSpeed;
		Tuning.ShotCurve = ShotCurve;
		Tuning.LongestFlight = LongestFlight;
		Tuning.NearShotSpeed = NearShotSpeed;
		Tuning.NutmegPower = NutmegPower;
		return Tuning;
	}

	FFootballerTuning Apply(const FFootballerTuning& Base) const
	{
		FFootballerTuning Tuning = Base;
		Tuning.SprintDrain = 0.f;
		Tuning.ControlMaxRelativeSpeed *= Trap;
		for (float* Hold : {&Tuning.DribbleGrip, &Tuning.SprintDribbleGrip})
		{
			*Hold *= Grip;
		}
		for (float* Range : {&Tuning.ControlRadius, &Tuning.StrikeReach, &Tuning.AirReach, &Tuning.SlideReach, &Tuning.SaveReach})
		{
			*Range *= Reach;
		}
		return Tuning;
	}
};

/** How the music follows the game. The volumes are out of 1, and are multiplied by the player's own. */
USTRUCT(BlueprintType)
struct FMusicTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Volume") float MenuVolume = 1.f;

	/** Low enough to hear the ball over. */
	UPROPERTY(EditAnywhere, Category = "Volume") float PlayVolume = 0.8f;
	UPROPERTY(EditAnywhere, Category = "Volume") float MatchPointVolume = 1.f;

	/** While there is a goal to cheer, or a jingle to hear. */
	UPROPERTY(EditAnywhere, Category = "Volume") float HushedVolume = 0.12f;
	UPROPERTY(EditAnywhere, Category = "Volume") float PausedVolume = 0.4f;

	/** Hz. The treble above this is held back, until match point lets it all through. */
	UPROPERTY(EditAnywhere, Category = "Brightness") float PlayCutoff = 2800.f;
	UPROPERTY(EditAnywhere, Category = "Brightness") float PausedCutoff = 500.f;

	/** Seconds to get most of the way to a quieter mood, or back to a louder one. */
	UPROPERTY(EditAnywhere, Category = "Timing") float DipTime = 0.12f;
	UPROPERTY(EditAnywhere, Category = "Timing") float SwellTime = 0.9f;

	/** How long the music stays out of the way of the jingle at the end of a match. */
	UPROPERTY(EditAnywhere, Category = "Timing") float JingleTime = 4.f;
};

/** The notifications that bring somebody back to the game, on a phone. */
USTRUCT(BlueprintType)
struct FReminderTuning
{
	GENERATED_BODY()

	/** One a day for this many days, unless they play before that, which starts it all over. */
	UPROPERTY(EditAnywhere, Category = "Reminders", meta = (ClampMin = 0, ClampMax = 60)) int32 Days = 30;

	/** They come at the time of day the game was last played, but never before or after these hours. */
	UPROPERTY(EditAnywhere, Category = "Reminders", meta = (ClampMin = 0, ClampMax = 23)) int32 Earliest = 10;
	UPROPERTY(EditAnywhere, Category = "Reminders", meta = (ClampMin = 0, ClampMax = 23)) int32 Latest = 20;
};

/** When to ask somebody what they think of the game. */
USTRUCT(BlueprintType)
struct FFeedbackTuning
{
	GENERATED_BODY()

	/** Matches they have to finish before they are asked at all. */
	UPROPERTY(EditAnywhere, Category = "Feedback", meta = (ClampMin = 1)) int32 FirstAsk = 3;

	/** How long to leave somebody alone who did not feel like it. */
	UPROPERTY(EditAnywhere, Category = "Feedback", meta = (ClampMin = 1)) int32 MatchesBetween = 5;
	UPROPERTY(EditAnywhere, Category = "Feedback", meta = (ClampMin = 0)) int32 DaysBetween = 2;

	/** After this many times it never asks again. */
	UPROPERTY(EditAnywhere, Category = "Feedback", meta = (ClampMin = 0)) int32 MostAsks = 2;
};

/** Every gameplay number, editable in Project Settings > Game > Just Football. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Just Football"))
class FOOTBALLGAME_API UJustFootballSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	static const UJustFootballSettings& Get() { return *GetDefault<UJustFootballSettings>(); }

	/** The pitch for a match with this many on each side. While one is being played, ask AMatchBall::GetArena. */
	const FArenaTuning& GetArena(EMatchMode Mode) const { return Mode == EMatchMode::TwoVsTwo ? TwoVsTwo.Arena : Arena; }
	int32 GetBestOf(EMatchMode Mode) const { return Mode == EMatchMode::TwoVsTwo ? TwoVsTwo.BestOf : Match.BestOf; }

	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FArenaTuning Arena;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FBallTuning Ball;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FTouchTuning Touch;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FSkillTuning Skills;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FTackleTuning Tackle;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FClaimTuning Claim;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FChargeTuning StrikeCharge;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FChargeTuning JumpCharge;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FFootballerTuning Footballer;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FMatchTuning Match;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FTwoVsTwoTuning TwoVsTwo;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FPowerUpTuning PowerUps;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FBrainTuning Opponent;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FTouchscreenTuning Touchscreen;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FEasyTuning Easy;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FMoneyTuning Money;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FMusicTuning Music;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FReminderTuning Reminders;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FFeedbackTuning Feedback;
};
