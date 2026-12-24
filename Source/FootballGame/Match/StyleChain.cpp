#include "Match/StyleChain.h"

void FStyleChain::AddTouch(EFootballTeam Team, TConstArrayView<EStyleMove> NewMoves)
{
	if (Team != Owner)
	{
		Reset();
		Owner = Team;
	}
	for (const EStyleMove Move : NewMoves)
	{
		Moves.AddUnique(Move);
	}
	IdleTime = 0.0;
}

bool FStyleChain::Tick(double DeltaTime, const FMatchTuning& Tuning)
{
	if (Moves.IsEmpty())
	{
		return false;
	}
	IdleTime += DeltaTime;
	if (IdleTime < Tuning.ChainTimeout)
	{
		return false;
	}
	Reset();
	return true;
}

void FStyleChain::Reset()
{
	Moves.Reset();
	IdleTime = 0.0;
}

int32 FStyleChain::Value() const
{
	// A bicycle kick is hard enough to be worth two.
	return Moves.Num() + (Moves.Contains(EStyleMove::BicycleKick) ? 1 : 0);
}

bool FStyleChain::IsGolazo(EFootballTeam ScoringTeam, const FMatchTuning& Tuning) const
{
	return ValueFor(ScoringTeam) >= Tuning.GolazoChain;
}
