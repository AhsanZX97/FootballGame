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

/** How many there are on each side. It is saved and sent between computers, so new ones go at the end. */
UENUM()
enum class EMatchMode : uint8
{
	OneVsOne,
	TwoVsTwo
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

/** Defending to practise in the tutorial, where there is no rival to call for it. */
enum class EDrill : uint8
{
	None,

	/** The ball will not stay at their feet, so it has to be slid into. */
	Tackle,
	Jump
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

	constexpr int32 ModeCount = static_cast<int32>(EMatchMode::TwoVsTwo) + 1;

	inline int32 PerSide(EMatchMode Mode)
	{
		return static_cast<int32>(Mode) + 1;
	}

	/** "1v1" and so on. Named goes the other way, and is unset if there is no such thing. */
	FOOTBALLGAME_API FText ModeName(EMatchMode Mode);
	FOOTBALLGAME_API TOptional<EMatchMode> ModeNamed(const FString& Name);

	/**
	 * Everybody on the pitch has a seat. 0 and 1 are the first home and away players, 2 and 3 are the second, and so
	 * on. So a bigger match only adds seats, and nobody already on the pitch changes theirs.
	 */
	constexpr int32 NoSeat = -1;

	inline int32 SeatCount(EMatchMode Mode)
	{
		return PerSide(Mode) * 2;
	}

	inline int32 SeatOf(EFootballTeam Team, int32 Number = 0)
	{
		return Number * 2 + TeamIndex(Team);
	}

	inline EFootballTeam TeamOf(int32 Seat)
	{
		return Seat % 2 == 0 ? EFootballTeam::Home : EFootballTeam::Away;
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

	/** The same when there are teams, for whoever is in the seat Reader. */
	FOOTBALLGAME_API FText PowerUpTeamBlurb(EPowerUp Kind, int32 Finder, int32 Reader);

	/** Whether a power-up that somebody has found acts on whoever is in Seat. The good ones are theirs alone, and the bad ones get everybody on the other side. */
	inline bool PowerUpActsOn(EPowerUp Kind, int32 Finder, int32 Seat)
	{
		switch (PowerUpTarget(Kind))
		{
		case EPowerUpTarget::Finder: return Finder == Seat;
		case EPowerUpTarget::Rival: return TeamOf(Finder) != TeamOf(Seat);
		default: return true;
		}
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

	/** -1..1. Bends a strike out to the right of the aim, or the left, and back. For thumbs, as with keys that is what Move does. */
	UPROPERTY() float Curl = 0.f;

	/** Drops a strike that was winding up. Only letting go of it swings. */
	UPROPERTY() bool bCallOff = false;

	/** Keeps a strike ready without any more power going into it. */
	UPROPERTY() bool bStrikeWaits = false;

	UPROPERTY() bool bStrikeHeld = false;

	/** The trick they are asking for, for as long as its button is down. Move is the way they want to come out of it. */
	UPROPERTY() ESkill Skill = ESkill::None;
	UPROPERTY() bool bJumpHeld = false;
	UPROPERTY() bool bLungeHeld = false;

	/** Plays the ball to a teammate, who is found for them. While a teammate has it, asks for it instead. */
	UPROPERTY() bool bPassHeld = false;
	UPROPERTY() bool bSprint = false;
	UPROPERTY() bool bCloseControl = false;
};
