#pragma once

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

	/** Ball centre above this height (from the player's feet) is volleyed, not kicked. */
	UPROPERTY(EditAnywhere, Category = "Touch") float VolleyHeight = 48.f;
	UPROPERTY(EditAnywhere, Category = "Touch") float HeaderHeight = 105.f;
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

USTRUCT(BlueprintType)
struct FMatchTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Match") int32 PointsToWin = 5;
	UPROPERTY(EditAnywhere, Category = "Match") int32 GoalPoints = 1;
	UPROPERTY(EditAnywhere, Category = "Match") int32 GolazoPoints = 2;
	UPROPERTY(EditAnywhere, Category = "Match") float KickoffDelay = 2.f;
	UPROPERTY(EditAnywhere, Category = "Match") float CelebrationTime = 3.f;

	/** Chain value that turns a goal into a Golazo. */
	UPROPERTY(EditAnywhere, Category = "Style") int32 GolazoChain = 3;

	/** Seconds without a touch before the chain is lost. */
	UPROPERTY(EditAnywhere, Category = "Style") float ChainTimeout = 4.f;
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

	/** 0..1 chance of committing to a slide when one is on. */
	UPROPERTY(EditAnywhere, Category = "AI") float Aggression = 0.35f;
};

/** Every gameplay number, editable in Project Settings > Game > Just Football. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Just Football"))
class FOOTBALLGAME_API UJustFootballSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	static const UJustFootballSettings& Get() { return *GetDefault<UJustFootballSettings>(); }

	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FArenaTuning Arena;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FBallTuning Ball;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FTouchTuning Touch;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FChargeTuning StrikeCharge;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FChargeTuning JumpCharge;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FFootballerTuning Footballer;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FMatchTuning Match;
	UPROPERTY(Config, EditAnywhere, Category = "Just Football") FBrainTuning Opponent;
};
