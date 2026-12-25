#include "Online/PastMoments.h"
#include "Algo/BinarySearch.h"

void FPastMoments::Add(const FPastMoment& Moment)
{
	constexpr double LongEnough = 1.5;

	Moments.Add(Moment);
	const double Oldest = Moment.Time - LongEnough;
	const int32 Kept = Algo::LowerBoundBy(Moments, Oldest, &FPastMoment::Time);
	Moments.RemoveAt(0, Kept, EAllowShrinking::No);
}

TOptional<double> FPastMoments::TimeOf(uint32 Number, double Age) const
{
	const int32 Index = Algo::LowerBoundBy(Moments, Number, &FPastMoment::Number);
	return Moments.IsValidIndex(Index) && Moments[Index].Number == Number ? Moments[Index].Time + Age : TOptional<double>();
}

FPastMoment FPastMoments::At(double Time) const
{
	if (Moments.IsEmpty())
	{
		return FPastMoment();
	}
	const int32 After = Algo::LowerBoundBy(Moments, Time, &FPastMoment::Time);
	if (After == 0 || After == Moments.Num())
	{
		return After == 0 ? Moments[0] : Moments.Last();
	}
	const FPastMoment& From = Moments[After - 1];
	const FPastMoment& To = Moments[After];
	const double Along = (Time - From.Time) / FMath::Max(To.Time - From.Time, UE_DOUBLE_SMALL_NUMBER);

	FPastMoment Then = Along < 0.5 ? From : To;
	Then.Time = Time;
	Then.Player = FMath::Lerp(From.Player, To.Player, Along);
	Then.Ball = FMath::Lerp(From.Ball, To.Ball, Along);
	return Then;
}

bool FPastMoments::AgreesOnBall(double Time, const FVector& Position, const FVector& Velocity, TOptional<EFootballTeam> Toucher, bool bLoosely) const
{
	/** A little more than a frame at 30 frames a second. */
	constexpr double GiveOrTake = 0.035;
	constexpr double NearEnough = 32.0;
	constexpr double DribbledNear = 90.0;
	constexpr double SpeedNear = 160.0;
	constexpr double DribbledSpeedNear = 600.0;

	const auto Agrees = [&](const FPastMoment& Then)
	{
		// A fast ball covers a lot of ground in the time being allowed for.
		const double Between = FMath::PointDistToSegment(Then.Ball, Position - Velocity * GiveOrTake, Position + Velocity * GiveOrTake);
		return Then.Toucher == Toucher
			&& Between < (bLoosely ? DribbledNear : NearEnough)
			&& FVector::Dist(Then.BallVelocity, Velocity) < (bLoosely ? DribbledSpeedNear : SpeedNear);
	};
	if (Agrees(At(Time)))
	{
		return true;
	}
	return Moments.ContainsByPredicate([&](const FPastMoment& Moment)
	{
		return FMath::Abs(Moment.Time - Time) <= GiveOrTake && Agrees(Moment);
	});
}

void FPastMoments::MovePlayer(const FVector& By)
{
	for (FPastMoment& Moment : Moments)
	{
		Moment.Player += By;
	}
}

void FPastMoments::MoveBall(const FVector& By)
{
	for (FPastMoment& Moment : Moments)
	{
		Moment.Ball += By;
	}
}

void FPastMoments::ReplayBall(double Time, TFunctionRef<void(FPastMoment&, double)> Change)
{
	double Before = Time;
	for (FPastMoment& Moment : Moments)
	{
		if (Moment.Time > Time)
		{
			Change(Moment, Moment.Time - Before);
			Before = Moment.Time;
		}
	}
}

void FGlide::Begin(const FVector& Shown, const FVector& Actual)
{
	/** Further than this looks better as a jump than as a slide. A hard shot is 5 m away before a slow connection says so. */
	constexpr double TooFar = 1000.0;

	Offset = Shown - Actual;
	if (Offset.Size() > TooFar)
	{
		Offset = FVector::ZeroVector;
	}
}

void FGlide::Tick(double DeltaTime)
{
	constexpr double Rate = 14.0;
	Offset *= FMath::Exp(-Rate * DeltaTime);
}
