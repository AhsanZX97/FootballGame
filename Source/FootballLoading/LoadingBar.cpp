#include "LoadingBar.h"

void FLoadingBar::Reach(double Share, double Next)
{
	Reached = FMath::Max(Reached, Share);
	Limit = FMath::Max3(Limit, Reached, Next);
}

void FLoadingBar::Advance(double DeltaTime)
{
	constexpr double GlideRate = 9.0;
	constexpr double CreepRate = 0.35;

	/** A share a second on top of the glide, which would never quite arrive by itself. */
	constexpr double GlideSpeed = 0.4;

	if (Shown < Reached)
	{
		constexpr double Extra = GlideSpeed / GlideRate;
		const double Left = (Reached - Shown + Extra) * FMath::Exp(-GlideRate * DeltaTime) - Extra;
		Shown = Reached - FMath::Max(0.0, Left);
	}
	else
	{
		// Never more than most of the way, however long it takes.
		constexpr double Most = 0.95;
		const double Goal = FMath::Max(Shown, FMath::Lerp(Reached, Limit, Most));
		Shown = Goal - (Goal - Shown) * FMath::Exp(-CreepRate * DeltaTime);
	}
}
