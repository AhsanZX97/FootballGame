#pragma once

#include "CoreMinimal.h"
#include "FootballTypes.generated.h"

/** Home defends the -X goal and attacks +X. Away does the opposite. */
UENUM(BlueprintType)
enum class EFootballTeam : uint8
{
	Home,
	Away
};

/** Every way a player can contact the ball. */
UENUM(BlueprintType)
enum class ETouchKind : uint8
{
	Body,
	Dribble,
	Pass,
	Shot,
	Flick,
	Volley,
	Header,
	BicycleKick,
	Slide,
	Save
};

/** Tricks that build the style chain. Each counts once per possession. */
UENUM(BlueprintType)
enum class EStyleMove : uint8
{
	Flick,
	WallPass,
	Curl,
	Knuckle,
	Volley,
	Header,
	BicycleKick,
	Nutmeg
};

UENUM(BlueprintType)
enum class EMatchPhase : uint8
{
	Kickoff,
	Playing,
	GoalScored,
	Finished
};

using FStyleMoves = TArray<EStyleMove, TInlineAllocator<4>>;

namespace Football
{
	inline EFootballTeam Opponent(EFootballTeam Team)
	{
		return Team == EFootballTeam::Home ? EFootballTeam::Away : EFootballTeam::Home;
	}

	/** +1 for Home (attacks +X), -1 for Away. */
	inline double AttackSign(EFootballTeam Team)
	{
		return Team == EFootballTeam::Home ? 1.0 : -1.0;
	}

	inline int32 TeamIndex(EFootballTeam Team)
	{
		return static_cast<int32>(Team);
	}

	FOOTBALLGAME_API FText StyleMoveName(EStyleMove Move);
	FOOTBALLGAME_API FText TouchName(ETouchKind Kind);
}

/**
 * What a footballer wants to do this frame. The human controller and the AI both
 * fill in this same struct, so the AI plays by exactly the player's rules.
 */
struct FFootballerIntent
{
	/** World-space move direction, length 0..1. Also tilts the touch at contact. */
	FVector2D Move = FVector2D::ZeroVector;

	/** World-space point the cursor is over. Every touch goes here. */
	FVector AimPoint = FVector::ZeroVector;

	bool bStrikeHeld = false;
	bool bFlickHeld = false;
	bool bJumpHeld = false;
	bool bLungeHeld = false;
	bool bSprint = false;
	bool bCloseControl = false;
};
