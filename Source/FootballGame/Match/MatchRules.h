#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "Core/JustFootballSettings.h"

/** The match loop: kickoff, play, goal, repeat, until someone has won most of the goals on offer. */
struct FOOTBALLGAME_API FMatchRules
{
	void Start(EFootballTeam FirstKickoff);

	/** Returns true when the phase has just changed. */
	bool Tick(double DeltaTime, const FMatchTuning& Tuning);

	/** Returns false, and changes nothing, if the ball was not in play. */
	bool ScoreGoal(EFootballTeam Team);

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
