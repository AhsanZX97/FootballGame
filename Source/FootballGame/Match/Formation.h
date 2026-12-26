#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"

struct FArenaTuning;

/** Where everybody stands before a kickoff. */
namespace Formation
{
	/** Where the ball is put down when a team kicks off: just inside its own half. */
	FOOTBALLGAME_API FVector BallSpot(EFootballTeam Taker);

	/** Where the player in a seat stands. The first of each team takes the kick or closes it down, and the others give them somewhere to pass or cover behind them. */
	FOOTBALLGAME_API FVector KickoffSpot(int32 Seat, EMatchMode Mode, EFootballTeam Taker, const FArenaTuning& Arena);
}
