#include "Match/MatchRules.h"

void FMatchRules::Start(EFootballTeam FirstKickoff)
{
	Scores[0] = 0;
	Scores[1] = 0;
	KickoffTeam = FirstKickoff;
	EnterPhase(EMatchPhase::Kickoff);
}

bool FMatchRules::Tick(double DeltaTime, const FMatchTuning& Tuning)
{
	PhaseTime += DeltaTime;

	if (Phase == EMatchPhase::Kickoff && PhaseTime >= Tuning.KickoffDelay)
	{
		EnterPhase(EMatchPhase::Playing);
		return true;
	}
	if (Phase == EMatchPhase::GoalScored && PhaseTime >= Tuning.CelebrationTime)
	{
		EnterPhase(GetWinner(Tuning).IsSet() ? EMatchPhase::Finished : EMatchPhase::Kickoff);
		return true;
	}
	return false;
}

int32 FMatchRules::ScoreGoal(EFootballTeam Team, bool bGolazo, const FMatchTuning& Tuning)
{
	if (Phase != EMatchPhase::Playing)
	{
		return 0;
	}
	const int32 Points = bGolazo ? Tuning.GolazoPoints : Tuning.GoalPoints;
	Scores[Football::TeamIndex(Team)] += Points;
	KickoffTeam = Football::Opponent(Team);
	EnterPhase(EMatchPhase::GoalScored);
	return Points;
}

TOptional<EFootballTeam> FMatchRules::GetWinner(const FMatchTuning& Tuning) const
{
	for (const EFootballTeam Team : {EFootballTeam::Home, EFootballTeam::Away})
	{
		if (GetScore(Team) >= Tuning.PointsToWin)
		{
			return Team;
		}
	}
	return {};
}

void FMatchRules::EnterPhase(EMatchPhase NewPhase)
{
	Phase = NewPhase;
	PhaseTime = 0.0;
}
