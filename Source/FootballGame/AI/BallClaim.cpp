#include "AI/BallClaim.h"

FIntercepts BallRace::Run(TConstArrayView<const FBrainPlayer*> Players, const FBrainView& View, const FFootballerTuning& Tuning, double Slice, double Horizon)
{
	FIntercepts Found;
	Found.Init({FVector::ZeroVector, -1.0}, Players.Num());
	int32 Left = Players.Num();
	FBallState Ball = View.Ball;
	for (double Time = 0.0; Time < Horizon && Left > 0; Time += Slice)
	{
		for (int32 Index = 0; Index < Players.Num() && Ball.Position.Z < PlayableHeight; ++Index)
		{
			const double Distance = FMath::Max(0.0, FVector::Dist2D(Players[Index]->Feet, Ball.Position) - Tuning.DribbleDistance);
			if (Found[Index].Time < 0.0 && Distance <= Tuning.SprintSpeed * Players[Index]->Speed * Time + 1.0)
			{
				Found[Index] = {Ball.Position, Time, Ball.Velocity.Size2D()};
				--Left;
			}
		}
		if (Left > 0)
		{
			BallPhysics::Advance(Ball, Slice, View.BallTuning, View.Arena);
		}
	}
	for (FIntercept& Never : Found)
	{
		if (Never.Time < 0.0)
		{
			Never = {Ball.Position, Horizon, Ball.Velocity.Size2D()};
		}
	}
	return Found;
}

void FBallClaim::Read(const FBrainView& View, const UJustFootballSettings& Settings)
{
	/** Fine enough to change on time, and as far ahead as anybody would run for it. */
	constexpr double Slice = 1.0 / 30.0;
	constexpr double Horizon = 2.5;

	/** About how long somebody on the floor is out of it. */
	constexpr double GetUp = 0.3;

	/** As low as it can be trapped, and how much longer than soon it can take once it was. */
	constexpr double Low = 60.0;
	constexpr double Slack = 0.2;

	if (View.Ball.bIced && bOurs.IsSet())
	{
		// Whoever had it still has it when it thaws.
		return;
	}
	const TArray<const FBrainPlayer*, TInlineAllocator<4>> Rivals = View.GetRivals();
	if (Rivals.ContainsByPredicate([](const FBrainPlayer* Each) { return Each->bDribbling; }))
	{
		bOurs = false;
		bMine = bToPass = false;
		return;
	}

	TArray<const FBrainPlayer*, TInlineAllocator<8>> Everybody = {&View.Self};
	Everybody.Append(Rivals);
	const int32 FirstMate = Everybody.Num();
	for (const FBrainPlayer& Mate : View.Mates)
	{
		Everybody.Add(&Mate);
	}
	const FIntercepts Meets = BallRace::Run(Everybody, View, Settings.Footballer, Slice, Horizon);
	const auto Arrival = [&Everybody, &Meets](int32 Index)
	{
		return Meets[Index].Time + (Everybody[Index]->bBusy ? GetUp : 0.0);
	};
	const auto Soonest = [&Everybody, &Meets, &Arrival, &Settings](int32 First, int32 End)
	{
		double Time = Horizon * 2.0;
		for (int32 Index = First; Index < End; ++Index)
		{
			const double Run = FVector::Dist2D(Everybody[Index]->Feet, Meets[Index].Point) / (Settings.Footballer.SprintSpeed * Everybody[Index]->Speed);
			Time = FMath::Min(Time, Arrival(Index) + Run * Settings.Claim.Nearness);
		}
		return Time;
	};
	const double Mine = Soonest(0, 1);
	const double Theirs = Soonest(1, FirstMate);
	const double Mates = Soonest(FirstMate, Everybody.Num());

	const bool bMateHas = View.GetMateOnBall() != nullptr;
	const double Ours = FMath::Min(Mine, Mates);
	const double Lead = Theirs - Ours;
	if (View.HasBall() || bMateHas || Lead >= FMath::Clamp(Ours, static_cast<double>(Settings.Claim.LeastLead), static_cast<double>(Settings.Claim.Lead)))
	{
		bOurs = true;
	}
	else if (!bOurs.IsSet() || Lead < 0.0)
	{
		bOurs = Lead >= 0.0;
	}

	const bool bPassed = !View.Mates.IsEmpty() && View.Possession == View.Team;
	const double TrapPace = Settings.Footballer.ControlMaxRelativeSpeed * (bPassed ? Settings.Footballer.ReceivingScale : 1.0);
	const bool bNearlyThere = Arrival(0) <= Settings.Claim.Soon + (bMine ? Slack : 0.0) && Meets[0].Point.Z < Low + View.BallTuning.Radius;
	const bool bComing = *bOurs && !bMateHas && Mine <= Mates && bNearlyThere;
	const bool bDrill = View.Drill != EDrill::None;
	bMine = !bDrill && (View.HasBall() || (bComing && Meets[0].Pace < TrapPace));
	bToPass = !bDrill && (bMine || bComing || bMateHas || (*bOurs && View.Possession == View.Team));
}
