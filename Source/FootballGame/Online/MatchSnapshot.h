#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Match/MatchRules.h"
#include "Match/PowerUps.h"
#include "Match/StyleChain.h"
#include "MatchSnapshot.generated.h"

/** One player, as they are on the host. */
USTRUCT()
struct FFootballerSnapshot
{
	GENERATED_BODY()

	UPROPERTY() FVector_NetQuantize10 Feet;
	UPROPERTY() FVector_NetQuantize10 Velocity;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Stamina = 0.f;
	UPROPERTY() FVector_NetQuantize AimPoint;
	UPROPERTY() float StrikeHeld = 0.f;
	UPROPERTY() float FlickHeld = 0.f;
	UPROPERTY() float JumpHeld = 0.f;

	/** AFootballer's ELunge. */
	UPROPERTY() uint8 Lunge = 0;

	/** How long the slide they are in takes from start to finish. 0 until that is known. */
	UPROPERTY() float SlideLength = 0.f;
	UPROPERTY() bool bAirborne = false;
	UPROPERTY() bool bStumbling = false;
	UPROPERTY() bool bDribbling = false;
	UPROPERTY() bool bBallSafe = false;
	UPROPERTY() bool bPullingBall = false;
	UPROPERTY() bool bCloseControl = false;
	UPROPERTY() bool bCalling = false;

	/** The last move they acted out, an EAvatarAction. Moves is how many there have been, so that two the same are told apart. */
	UPROPERTY() uint8 Move = 0;
	UPROPERTY() uint8 Moves = 0;
	UPROPERTY() bool bRightFoot = true;

	/** The last time something put them off balance. Launch is zero unless it also sent them flying, and Momentum unless it carried them on. */
	UPROPERTY() uint8 Blows = 0;
	UPROPERTY() FVector_NetQuantize Launch;
	UPROPERTY() FVector_NetQuantize Momentum;
	UPROPERTY() float StumbleTime = 0.f;
};

/** The ball, as it is on the host. */
USTRUCT()
struct FBallSnapshot
{
	GENERATED_BODY()

	UPROPERTY() FVector_NetQuantize10 Position;
	UPROPERTY() FVector_NetQuantize10 Velocity;
	UPROPERTY() FVector_NetQuantize100 Spin;
	UPROPERTY() float Knuckle = 0.f;
	UPROPERTY() float KnuckleTime = 0.f;
	UPROPERTY() bool bOnFire = false;
	UPROPERTY() bool bIced = false;

	/** The seat of whoever touched it last, or Football::NoSeat. */
	UPROPERTY() int8 Toucher = Football::NoSeat;

	/** Whoever it has just gone through. It cannot bounce off them again straight away. */
	UPROPERTY() int8 Beaten = Football::NoSeat;
	UPROPERTY() float SinceKick = 0.f;
};

/** Everything about a match that changes from one moment to the next. The host sends the joiner about 60 a second. */
USTRUCT()
struct FMatchSnapshot
{
	GENERATED_BODY()

	/** Goes up by one each time. Packets can overtake each other. */
	UPROPERTY() uint32 Serial = 0;

	/** The FControlFrame that the host had got to, and how much of the joiner's time it had played since it began. */
	UPROPERTY() uint32 Played = 0;
	UPROPERTY() float Age = 0.f;

	UPROPERTY() FMatchRules Rules;
	UPROPERTY() FStyleChain Style;
	UPROPERTY() TArray<FPowerUpDrop> Drops;
	UPROPERTY() TArray<FActivePowerUp> Active;

	/** By seat. */
	UPROPERTY() TArray<FFootballerSnapshot> Players;
	UPROPERTY() FBallSnapshot Ball;
};
