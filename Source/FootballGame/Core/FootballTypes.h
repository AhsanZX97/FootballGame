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
	Nutmeg,
	StepOver,
	Elastico,
	BallRoll,
	DragBack,
	Roulette,
	FakeShot
};

/**
 * Tricks to beat somebody with. The flick is a touch like any other, and TouchSolver plays it. The rest are done
 * on the ground with the ball at the feet, and Skills works those out.
 */
UENUM(BlueprintType)
enum class ESkill : uint8
{
	None,

	/** Lifts the ball up toward the cursor. */
	Flick,

	/** A foot round the ball one way, and off the other. */
	StepOver,

	/** Pushed one way and snapped back the other. */
	Elastico,

	/** Rolled across under the sole, without turning. */
	BallRoll,

	/** Pulled back under the sole, and turned away with. */
	DragBack,

	/** Spins all the way round over the ball. */
	Roulette,

	/** Shapes to shoot, and does not. */
	FakeShot
};

UENUM(BlueprintType)
enum class EMatchPhase : uint8
{
	Kickoff,
	Playing,
	GoalScored,
	Finished
};

/** Things to run into on the pitch. Each does something silly for a few seconds. */
UENUM(BlueprintType)
enum class EPowerUp : uint8
{
	/** Double size: longer reach, and flattens whoever is in the way. */
	Giant,

	/** Very fast, and never tires. */
	Turbo,

	/** Shots catch fire and blast through people. */
	Fireball,

	/** The ball comes to them. */
	Magnet,

	/** The rival and the ball are stuck in blocks of ice. */
	Freeze,

	/** The rival is half size. */
	Shrink,

	/** Everybody runs backwards. */
	Dizzy,

	/** A huge bouncy ball, for everybody. */
	BeachBall,

	/** Everybody floats. */
	MoonGravity
};

/** Who a power-up acts on. */
enum class EPowerUpTarget : uint8
{
	Finder,
	Rival,
	Everyone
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

	/** What a trick counts as in the style chain. Not for ESkill::None. */
	FOOTBALLGAME_API EStyleMove StyleMoveFor(ESkill Skill);
	FOOTBALLGAME_API FText TouchName(ETouchKind Kind);

	constexpr int32 PowerUpCount = static_cast<int32>(EPowerUp::MoonGravity) + 1;

	FOOTBALLGAME_API EPowerUpTarget PowerUpTarget(EPowerUp Kind);
	FOOTBALLGAME_API FText PowerUpName(EPowerUp Kind);

	/** One line on what it does. bGood is whether the reader is the one who benefits. */
	FOOTBALLGAME_API FText PowerUpBlurb(EPowerUp Kind, bool bGood);

	/** Whether a power-up found by one team acts on the other. */
	inline bool PowerUpActsOn(EPowerUp Kind, EFootballTeam Finder, EFootballTeam Team)
	{
		const EPowerUpTarget Target = PowerUpTarget(Kind);
		return Target == EPowerUpTarget::Everyone || (Target == EPowerUpTarget::Finder) == (Finder == Team);
	}
}

/**
 * What a footballer wants to do this frame. The human controller and the AI both
 * fill in this same struct, so the AI plays by exactly the player's rules.
 */
USTRUCT()
struct FFootballerIntent
{
	GENERATED_BODY()

	/** World-space move direction, length 0..1. Also tilts the touch at contact. */
	UPROPERTY() FVector2D Move = FVector2D::ZeroVector;

	/** World-space point the cursor is over. Every touch goes here. */
	UPROPERTY() FVector AimPoint = FVector::ZeroVector;

	UPROPERTY() bool bStrikeHeld = false;

	/** The trick they are asking for, for as long as its button is down. Move is the way they want to come out of it. */
	UPROPERTY() ESkill Skill = ESkill::None;
	UPROPERTY() bool bJumpHeld = false;
	UPROPERTY() bool bLungeHeld = false;
	UPROPERTY() bool bSprint = false;
	UPROPERTY() bool bCloseControl = false;
};
