#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "Core/JustFootballSettings.h"

/** The match loop: kickoff, play, goal, repeat, until someone reaches the target. */
struct FOOTBALLGAME_API FMatchRules
{
	void Start(EFootballTeam FirstKickoff);

	/** Returns true when the phase has just changed. */
	bool Tick(double DeltaTime, const FMatchTuning& Tuning);

	/** Returns the points awarded. Zero if the ball was not in play. */
	int32 ScoreGoal(EFootballTeam Team, bool bGolazo, const FMatchTuning& Tuning);

	EMatchPhase GetPhase() const { return Phase; }
	double GetPhaseTime() const { return PhaseTime; }
	int32 GetScore(EFootballTeam Team) const { return Scores[Football::TeamIndex(Team)]; }

	/** The team that takes the next kickoff: whoever conceded last. */
	EFootballTeam GetKickoffTeam() const { return KickoffTeam; }
	TOptional<EFootballTeam> GetWinner(const FMatchTuning& Tuning) const;

private:
	void EnterPhase(EMatchPhase NewPhase);

	EMatchPhase Phase = EMatchPhase::Kickoff;
	double PhaseTime = 0.0;
	int32 Scores[2] = {0, 0};
	EFootballTeam KickoffTeam = EFootballTeam::Home;
};
