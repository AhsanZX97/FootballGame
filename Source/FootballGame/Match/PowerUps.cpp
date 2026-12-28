#include "Match/PowerUps.h"

FFootballerTuning FPlayerPowers::Apply(const FFootballerTuning& Base, double BallSwell) const
{
	FFootballerTuning Tuning = Base;

	for (float* Pace : {&Tuning.JogSpeed, &Tuning.SprintSpeed, &Tuning.CloseControlSpeed, &Tuning.SlideSpeed, &Tuning.DiveSpeed})
	{
		*Pace *= Speed;
	}
	for (float* Length : {&Tuning.BodyRadius, &Tuning.BodyHeight, &Tuning.StrikeReach, &Tuning.AirReach, &Tuning.SlideReach,
		&Tuning.SaveReach, &Tuning.ControlRadius, &Tuning.DribbleDistance, &Tuning.DribbleWidth})
	{
		*Length *= Size;
	}
	for (float* Reach : {&Tuning.StrikeReach, &Tuning.AirReach, &Tuning.SlideReach, &Tuning.SaveReach, &Tuning.ControlRadius, &Tuning.DribbleDistance})
	{
		*Reach += BallSwell;
	}

	// Turning at speed takes more grip, or the ball is left behind.
	for (float* Grip : {&Tuning.DribbleGrip, &Tuning.SprintDribbleGrip, &Tuning.CloseControlGrip})
	{
		*Grip *= FMath::Max(1.0, Speed * Speed);
	}
	if (bTireless)
	{
		Tuning.SprintDrain = 0.f;
		Tuning.LungeCost = 0.f;
	}
	return Tuning;
}

FTouchTuning FPlayerPowers::Apply(const FTouchTuning& Base) const
{
	FTouchTuning Tuning = Base;
	for (float* Pace : {&Tuning.MinShotSpeed, &Tuning.MaxShotSpeed, &Tuning.SpeedCap})
	{
		*Pace *= Strength;
	}
	Tuning.VolleyHeight *= Size;
	Tuning.HeaderHeight *= Size;

	// The same height takes longer to fall from when gravity is weak.
	const double Hang = 1.0 / FMath::Sqrt(Gravity);
	Tuning.FlickHighTime *= Hang;
	Tuning.FlickFlatTime *= Hang;
	return Tuning;
}

FBallTuning FBallPowers::Apply(const FBallTuning& Base) const
{
	constexpr double FullyBlownUp = 2.0;
	constexpr double BlownUpDrag = 2.5;
	constexpr float LivelyGround = 0.84f;
	constexpr float LivelyWall = 0.9f;

	FBallTuning Tuning = Base;
	Tuning.Radius *= Size;
	Tuning.Gravity *= Gravity;

	const double Blown = FMath::Clamp((Size - 1.0) / (FullyBlownUp - 1.0), 0.0, 1.0);
	Tuning.AirDrag *= FMath::Lerp(1.0, BlownUpDrag, Blown);

	const double Lively = FMath::Max(Blown, FMath::Clamp((1.0 - Gravity) * 2.0, 0.0, 1.0));
	Tuning.GroundRestitution = FMath::Lerp(Base.GroundRestitution, FMath::Max(Base.GroundRestitution, LivelyGround), Lively);
	Tuning.WallRestitution = FMath::Lerp(Base.WallRestitution, FMath::Max(Base.WallRestitution, LivelyWall), Lively);
	return Tuning;
}

void FPowerUps::Clear()
{
	Drops.Reset();
	Active.Reset();
	SinceDrop = 0.0;
	Gap.Reset();
}

void FPowerUps::WearOff(double DeltaTime, const FPowerUpTuning& Tuning)
{
	for (FActivePowerUp& PowerUp : Active)
	{
		PowerUp.TimeLeft -= DeltaTime;
	}
	Active.RemoveAll([](const FActivePowerUp& PowerUp) { return PowerUp.TimeLeft <= 0.0; });

	for (FPowerUpDrop& Waiting : Drops)
	{
		Waiting.Age += DeltaTime;
	}
	Drops.RemoveAll([&Tuning](const FPowerUpDrop& Waiting) { return Waiting.Age >= Tuning.Lifetime; });
}

void FPowerUps::Tick(double DeltaTime, const FPowerUpTuning& Tuning, const FArenaTuning& Arena, TConstArrayView<FVector> Players)
{
	WearOff(DeltaTime, Tuning);

	SinceDrop += DeltaTime;
	if (SinceDrop >= Gap.Get(Tuning.FirstDelay) && Drops.Num() < Tuning.MaxWaiting)
	{
		Drop(NextKind(), PickSpot(Tuning, Arena, Players));
		SinceDrop = 0.0;
		Gap = Random.FRandRange(Tuning.MinInterval, Tuning.MaxInterval);
	}
}

int32 FPowerUps::Drop(EPowerUp Kind, const FVector& Location)
{
	Drops.Add({++LastId, Kind, Location});
	return LastId;
}

bool FPowerUps::Take(int32 Id, int32 BySeat, const FPowerUpTuning& Tuning)
{
	const int32 Index = Drops.IndexOfByPredicate([Id](const FPowerUpDrop& Waiting) { return Waiting.Id == Id; });
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Give(Drops[Index].Kind, BySeat, Tuning);
	Drops.RemoveAt(Index);
	return true;
}

void FPowerUps::Give(EPowerUp Kind, int32 ToSeat, const FPowerUpTuning& Tuning)
{
	// The bad ones get a whole team, and being hit by both of its rivals must not double them up.
	const auto DoesTheSame = [Kind, ToSeat](const FActivePowerUp& PowerUp)
	{
		return PowerUp.Kind == Kind && (PowerUp.Owner == ToSeat
			|| (Football::PowerUpTarget(Kind) == EPowerUpTarget::Rival && Football::TeamOf(PowerUp.Owner) == Football::TeamOf(ToSeat)));
	};
	Active.RemoveAll(DoesTheSame);
	const double Duration = Tuning.DurationOf(Kind);
	Active.Add({Kind, ToSeat, Duration, Duration});
}

void FPowerUps::Mirror(const TArray<FPowerUpDrop>& NewDrops, const TArray<FActivePowerUp>& NewActive)
{
	Drops = NewDrops;
	Active = NewActive;
}

FPlayerPowers FPowerUps::PowersOf(int32 Seat, const FPowerUpTuning& Tuning) const
{
	FPlayerPowers Powers;
	for (const FActivePowerUp& PowerUp : Active)
	{
		if (!Football::PowerUpActsOn(PowerUp.Kind, PowerUp.Owner, Seat))
		{
			continue;
		}
		switch (PowerUp.Kind)
		{
		case EPowerUp::Giant:
			Powers.Size *= Tuning.GiantSize;
			Powers.Strength *= Tuning.GiantStrength;
			break;
		case EPowerUp::Turbo:
			Powers.Speed *= Tuning.TurboSpeed;
			Powers.bTireless = true;
			break;
		case EPowerUp::Fireball:
			Powers.Strength *= Tuning.FireballStrength;
			Powers.bFire = true;
			break;
		case EPowerUp::Magnet:
			Powers.bMagnet = true;
			break;
		case EPowerUp::Freeze:
			Powers.bIced = true;
			break;
		case EPowerUp::Shrink:
			Powers.Size *= Tuning.ShrinkSize;
			Powers.Speed *= Tuning.ShrinkSpeed;
			Powers.Strength *= Tuning.ShrinkStrength;
			break;
		case EPowerUp::Dizzy:
			Powers.bDizzy = true;
			break;
		case EPowerUp::BeachBall:
			break;
		case EPowerUp::MoonGravity:
			Powers.Gravity = Tuning.MoonGravity;
			break;
		}
	}
	return Powers;
}

FBallPowers FPowerUps::PowersOfBall(const FPowerUpTuning& Tuning) const
{
	const auto IsOn = [this](EPowerUp Kind)
	{
		return Active.ContainsByPredicate([Kind](const FActivePowerUp& PowerUp) { return PowerUp.Kind == Kind; });
	};

	FBallPowers Powers;
	if (IsOn(EPowerUp::BeachBall))
	{
		Powers.Size = Tuning.BeachBallSize;
		Powers.Gravity *= Tuning.BeachBallGravity;
	}
	if (IsOn(EPowerUp::MoonGravity))
	{
		Powers.Gravity *= Tuning.MoonGravity;
	}
	Powers.bIced = IsOn(EPowerUp::Freeze);
	return Powers;
}

EPowerUp FPowerUps::NextKind()
{
	if (Bag.IsEmpty())
	{
		for (int32 Index = 0; Index < Football::PowerUpCount; ++Index)
		{
			Bag.Insert(static_cast<EPowerUp>(Index), Random.RandRange(0, Bag.Num()));
		}
	}
	return Bag.Pop();
}

FVector FPowerUps::PickSpot(const FPowerUpTuning& Tuning, const FArenaTuning& Arena, TConstArrayView<FVector> Players)
{
	constexpr int32 Tries = 24;
	constexpr double LengthShare = 0.6;
	constexpr double WidthShare = 0.75;
	constexpr double BetweenDrops = 400.0;
	constexpr double TooClose = 10000.0;

	// The fairest of a few random spots: as near as possible to the same run for both teams.
	FVector Best = FVector::ZeroVector;
	double BestUnfairness = TNumericLimits<double>::Max();
	for (int32 Try = 0; Try < Tries; ++Try)
	{
		const FVector Spot(Arena.HalfLength * LengthShare * Random.FRandRange(-1.0, 1.0), Arena.HalfWidth * WidthShare * Random.FRandRange(-1.0, 1.0), 0.0);

		double Runs[] = {TooClose, TooClose};
		for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
		{
			double& Run = Runs[Football::TeamIndex(Football::TeamOf(Seat))];
			Run = FMath::Min(Run, FVector::Dist2D(Spot, Players[Seat]));
		}
		const double Nearest = FMath::Min(Runs[0], Runs[1]);
		double Unfairness = FMath::Abs(Runs[0] - Runs[1]);
		Unfairness += Nearest < Tuning.KeepAway ? TooClose + Tuning.KeepAway - Nearest : 0.0;
		for (const FPowerUpDrop& Waiting : Drops)
		{
			Unfairness += FVector::Dist2D(Spot, Waiting.Location) < BetweenDrops ? TooClose : 0.0;
		}
		if (Unfairness < BestUnfairness)
		{
			BestUnfairness = Unfairness;
			Best = Spot;
		}
	}
	return Best;
}

bool PowerUps::Tramples(double Size, double OtherSize, const FPowerUpTuning& Tuning)
{
	return Size >= OtherSize * Tuning.TrampleRatio;
}
