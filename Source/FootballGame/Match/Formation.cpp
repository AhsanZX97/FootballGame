#include "Match/Formation.h"
#include "Core/JustFootballSettings.h"

namespace
{
	constexpr double BallOffset = 250.0;
	constexpr double RunUp = 150.0;
}

FVector Formation::BallSpot(EFootballTeam Taker)
{
	return FVector(-Football::AttackSign(Taker) * BallOffset, 0.0, 0.0);
}

FVector Formation::KickoffSpot(int32 Seat, EMatchMode Mode, EFootballTeam Taker, const FArenaTuning& Arena)
{
	/** With nobody to help, they stand off in front of the goal. */
	constexpr double Alone = 950.0;

	// Out of their own goal, and out to the side as they look up the pitch. As shares of the half they are in.
	constexpr double SupportDepth = 0.32;
	constexpr double SupportWidth = 0.52;
	constexpr double PressDepth = 0.52;
	constexpr double PressWidth = 0.2;
	constexpr double CoverDepth = 0.74;

	const EFootballTeam Team = Football::TeamOf(Seat);
	const int32 Number = Seat / 2;
	const double Sign = Football::AttackSign(Team);

	// Each further player goes to the other side from the one before.
	const double Flank = Number % 2 == 1 ? 1.0 : -1.0;
	double Depth = BallOffset + RunUp;
	double Width = 0.0;
	if (Team == Taker && Number > 0)
	{
		Depth = Arena.HalfLength * SupportDepth;
		Width = Arena.HalfWidth * SupportWidth * Flank;
	}
	else if (Team != Taker)
	{
		Depth = Mode == EMatchMode::OneVsOne ? Alone : Arena.HalfLength * (Number == 0 ? PressDepth : CoverDepth);
		Width = Mode == EMatchMode::OneVsOne ? 0.0 : Arena.HalfWidth * PressWidth * Flank;
	}
	return FVector(-Sign * Depth, Sign * Width, 0.0);
}
