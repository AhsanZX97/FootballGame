#pragma once

#include "CoreMinimal.h"

/** What to shout about a moment: a word or two in big letters, and a line under it, which can be empty. */
struct FCall
{
	FText Headline;
	FText Quip;
};

/** How a match stands for whoever is reading. */
struct FStanding
{
	int32 Mine = 0;
	int32 Theirs = 0;
	int32 GoalsToWin = 2;

	bool IsMatchPointToMe() const { return Mine == GoalsToWin - 1; }
	bool IsMatchPointToThem() const { return Theirs == GoalsToWin - 1; }
	bool IsOver() const { return FMath::Max(Mine, Theirs) >= GoalsToWin; }
};

/**
 * The commentator. Where there are several things to say Pick chooses one, and can be any number, so that the same
 * moment is not always called the same way.
 */
namespace Commentary
{
	/** Before a kickoff, which is a chance to say what is at stake. */
	FOOTBALLGAME_API FCall ForKickoff(const FStanding& Standing);

	/** Standing counts the goal. Tricks is how long a style chain it was scored with. */
	FOOTBALLGAME_API FCall ForGoal(const FStanding& Standing, bool bMine, int32 Tricks, uint32 Pick);
	FOOTBALLGAME_API FCall ForResult(const FStanding& Standing, uint32 Pick);

	/** The tutorial, before it starts and after the goal that ends it. The last word sends them off to a real match. */
	FOOTBALLGAME_API FCall ForTutorial();
	FOOTBALLGAME_API FCall ForTutorialOver();

	/** How long a style chain has to be to make a goal a golazo. */
	constexpr int32 GolazoTricks = 2;
}
