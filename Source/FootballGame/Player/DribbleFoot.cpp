#include "Player/DribbleFoot.h"

namespace
{
	FVector RightOf(const FVector& Direction)
	{
		return FVector::CrossProduct(FVector::UpVector, Direction);
	}
}

double DribbleFoot::Choose(double Current, const FVector& Direction, const FVector& ToAim)
{
	/** Sine of the angle off dead ahead before the ball changes foot, so it does not flutter. */
	constexpr double SwitchAt = 0.2;

	const double Side = FVector::DotProduct(RightOf(Direction), ToAim.GetSafeNormal2D());
	return FMath::Abs(Side) < SwitchAt ? Current : FMath::Sign(Side);
}

double DribbleFoot::ForStrike(double Current, const FVector& Facing, const FVector& ToBall)
{
	/** Closer to the middle than this, either foot will do. */
	constexpr double Between = 8.0;

	const double Side = FVector::DotProduct(RightOf(Facing.GetSafeNormal2D()), ToBall);
	return FMath::Abs(Side) < Between ? Current : FMath::Sign(Side);
}

FVector DribbleFoot::CarrySpot(const FVector& Feet, const FVector& Direction, double Foot, const FFootballerTuning& Tuning)
{
	return Feet + Direction * Tuning.DribbleDistance + RightOf(Direction) * Foot * Tuning.DribbleWidth;
}
