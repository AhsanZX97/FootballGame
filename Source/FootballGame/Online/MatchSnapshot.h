#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Match/MatchRules.h"
#include "Match/PowerUps.h"
#include "Match/StyleChain.h"
#include "MatchSnapshot.generated.h"

/** The other way of naming a team, for when it might be nobody. */
UENUM()
enum class EMaybeTeam : uint8
{
	Nobody,
	Home,
	Away
};

namespace Football
{
	inline EMaybeTeam MaybeTeam(const TOptional<EFootballTeam>& Team)
	{
		return !Team.IsSet() ? EMaybeTeam::Nobody : *Team == EFootballTeam::Home ? EMaybeTeam::Home : EMaybeTeam::Away;
	}

	inline TOptional<EFootballTeam> TeamFrom(EMaybeTeam Team)
	{
		return Team == EMaybeTeam::Nobody ? TOptional<EFootballTeam>() : Team == EMaybeTeam::Home ? EFootballTeam::Home : EFootballTeam::Away;
	}
}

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
	UPROPERTY() bool bAirborne = false;
	UPROPERTY() bool bStumbling = false;
	UPROPERTY() bool bDribbling = false;
	UPROPERTY() bool bBallSafe = false;
	UPROPERTY() bool bPullingBall = false;
	UPROPERTY() bool bCloseControl = false;

	/** The last move they acted out, an EAvatarAction. Moves is how many there have been, so that two the same are told apart. */
	UPROPERTY() uint8 Move = 0;
	UPROPERTY() uint8 Moves = 0;
	UPROPERTY() bool bRightFoot = true;

	/** The last time something put them off balance. Launch is zero unless it also sent them flying. */
	UPROPERTY() uint8 Blows = 0;
	UPROPERTY() FVector_NetQuantize Launch;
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
	UPROPERTY() EMaybeTeam Toucher = EMaybeTeam::Nobody;

	/** Whoever it has just gone through. It cannot bounce off them again straight away. */
	UPROPERTY() EMaybeTeam Beaten = EMaybeTeam::Nobody;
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

	UPROPERTY() FFootballerSnapshot Home;
	UPROPERTY() FFootballerSnapshot Away;
	UPROPERTY() FBallSnapshot Ball;
};
