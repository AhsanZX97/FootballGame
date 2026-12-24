#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "Core/JustFootballSettings.h"

/**
 * Counts the different tricks one team strings together before the other team wins the ball.
 * Each link adds a little shot power. Repeating a trick adds nothing: it has to be a different one.
 */
struct FOOTBALLGAME_API FStyleChain
{
	/** Records a deliberate touch. A touch by the other team starts a new chain. */
	void AddTouch(EFootballTeam Team, TConstArrayView<EStyleMove> NewMoves);

	/** Returns true when the chain has just timed out. */
	bool Tick(double DeltaTime, const FMatchTuning& Tuning);

	void Reset();

	int32 Value() const;
	int32 ValueFor(EFootballTeam Team) const { return Team == Owner ? Value() : 0; }

	const TArray<EStyleMove>& GetMoves() const { return Moves; }
	EFootballTeam GetOwner() const { return Owner; }

private:
	TArray<EStyleMove> Moves;
	EFootballTeam Owner = EFootballTeam::Home;
	double IdleTime = 0.0;
};
