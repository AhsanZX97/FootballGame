#include "Player/TouchSolver.h"

namespace
{
	/** How far a key must be held toward one side before it shapes the shot. */
	constexpr double TiltThreshold = 0.5;

	/** Softer strikes than this do not bend, so a touch on the run is not a trick. */
	constexpr double MinCurlPower = 0.4;

	/** Less of a bend than this is not a trick either. */
	constexpr double ShowyCurl = 0.5;

	FVector AimDirection(const FTouchContext& Context)
	{
		const FVector Direction = (Context.AimPoint - Context.Ball.Position).GetSafeNormal2D();
		return Direction.IsNearlyZero() ? Context.Facing.GetSafeNormal2D() : Direction;
	}

	/** The aim point, pushed out if the cursor is right on top of the ball. */
	FVector ResolveTarget(const FTouchContext& Context, const FVector& Direction, const FBallTuning& BallTuning)
	{
		constexpr double MinDistance = 100.0;

		FVector Target = Context.AimPoint;
		if (FVector::Dist2D(Target, Context.Ball.Position) < MinDistance)
		{
			Target = Context.Ball.Position + Direction * MinDistance;
			Target.Z = Context.AimPoint.Z;
		}
		Target.Z = FMath::Max(Target.Z, static_cast<double>(BallTuning.Radius));
		return Target;
	}

	/** A pass aimed at the pitch, or low at a wall, rolls. That is what lets it go through someone's legs. */
	bool IsRollingPass(ETouchKind Kind, const FTouchContext& Context, const FBallTuning& BallTuning)
	{
		return Kind == ETouchKind::Pass && Context.AimPoint.Z < BallTuning.Radius * 2.0;
	}

	double RollingSpeed(double Distance, double ArrivalSpeed, const FBallTuning& BallTuning)
	{
		// Drag is small at passing pace, so treating it as constant is close enough.
		const double Slowing = BallTuning.RollingDeceleration + BallTuning.AirDrag * FMath::Square(ArrivalSpeed);
		return FMath::Sqrt(FMath::Square(ArrivalSpeed) + 2.0 * Slowing * Distance);
	}

	double KindMultiplier(ETouchKind Kind, const FTouchTuning& Tuning)
	{
		switch (Kind)
		{
		case ETouchKind::Volley: return Tuning.VolleyMultiplier;
		case ETouchKind::Header: return Tuning.HeaderMultiplier;
		case ETouchKind::BicycleKick: return Tuning.BicycleMultiplier;
		default: return 1.0;
		}
	}

	/** Where they will be if they have not seen it by then. */
	FVector CarryOn(const FRunner& Runner, double Time)
	{
		return Runner.Feet + Runner.Velocity * FVector(1.0, 1.0, 0.0) * FMath::Min(Time, Runner.Reaction);
	}

	/** Whether it runs into them, even if they do nothing about it. */
	bool IsInTheWay(const FRunner& Runner, const FVector& Spot, double Time, double BallRadius)
	{
		/** Nobody can thread it any closer past somebody than this. */
		constexpr double Slack = 15.0;

		return FVector::Dist2D(Spot, CarryOn(Runner, Time)) <= Runner.Radius + BallRadius + Slack;
	}

	/** Whether somebody going for the ball flat out could be at Spot by then. */
	bool IsThere(const FRunner& Runner, const FVector& Spot, double Time)
	{
		const double Running = Time - Runner.Reaction;
		return Running > 0.0 && FVector::Dist2D(Spot, CarryOn(Runner, Time)) <= Runner.Reach + Runner.Speed * Running;
	}

	/**
	 * How good a pass is, in seconds: how long somebody has it to themselves before the first rival could have been there,
	 * and a little more for getting it early. Below zero a rival cuts it out. Gives up on one that cannot be better than
	 * Enough, which saves most of the work.
	 */
	double Safety(FBallState Ball, const FRunner& To, TConstArrayView<FRunner> Rivals, double Enough, const FBallTuning& BallTuning, const FArenaTuning& Arena)
	{
		constexpr double Slice = 1.0 / 30.0;
		constexpr double Horizon = 2.2;

		/** Being any further ahead of a rival than this makes no odds. */
		constexpr double Plenty = 0.5;

		/** How much sooner is worth. */
		constexpr double Hurry = 0.3;

		/** As high as it can be brought under control. A rival can put their head in the way of a higher one. */
		constexpr double Low = 48.0;

		double Theirs = Horizon + Plenty;
		double Ours = Horizon;
		const auto Worth = [&](double At) { return FMath::Min(Plenty, Theirs - At) - Hurry * At; };
		for (double Time = 0.0; Time < FMath::Min(Horizon, Ours + Plenty); Time += Slice)
		{
			if (Ours >= Horizon && Ball.Position.Z < Low + BallTuning.Radius
				&& (IsThere(To, Ball.Position, Time) || IsInTheWay(To, Ball.Position, Time, BallTuning.Radius)))
			{
				Ours = Time;
			}
			for (const FRunner& Rival : Rivals)
			{
				if (Ball.Position.Z >= Rival.Height + BallTuning.Radius)
				{
					continue;
				}
				const bool bBlocked = IsInTheWay(Rival, Ball.Position, Time, BallTuning.Radius);
				if (bBlocked || IsThere(Rival, Ball.Position, Time))
				{
					Theirs = FMath::Min(Theirs, Time);
				}
				if (bBlocked && Theirs < Ours)
				{
					// It gets no further than this, which is worse than a rival who has to be quick.
					return Worth(Horizon);
				}
			}
			if (Worth(FMath::Min(Ours, Time)) <= Enough)
			{
				break;
			}
			BallPhysics::Advance(Ball, Slice, BallTuning, Arena);
		}
		return Worth(Ours);
	}
}

bool TouchSolver::HasBackTo(const FVector& Facing, const FVector& Direction)
{
	constexpr double TurnedAway = -0.2;

	return FVector::DotProduct(Facing.GetSafeNormal2D(), Direction) < TurnedAway;
}

ETouchKind TouchSolver::ClassifyStrike(const FTouchContext& Context, const FTouchTuning& Tuning)
{
	if (Context.bAirborne && Context.BallHeight > Tuning.VolleyHeight
		&& HasBackTo(Context.Facing, AimDirection(Context)))
	{
		return ETouchKind::BicycleKick;
	}
	if (Context.BallHeight >= Tuning.HeaderHeight)
	{
		return ETouchKind::Header;
	}
	if (Context.bAirborne || Context.BallHeight > Tuning.VolleyHeight)
	{
		return ETouchKind::Volley;
	}
	return Context.Charge.bTap ? ETouchKind::Pass : ETouchKind::Shot;
}

FTouchResult TouchSolver::Strike(const FTouchContext& Context, const FTouchTuning& Tuning, const FBallTuning& BallTuning)
{
	FTouchResult Result;
	Result.Kind = ClassifyStrike(Context, Tuning);

	const FVector Direction = AimDirection(Context);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Direction);
	FVector Target = ResolveTarget(Context, Direction, BallTuning);
	double Distance = FVector::Dist(Target, Context.Ball.Position);

	if (IsRollingPass(Result.Kind, Context, BallTuning))
	{
		Result.Velocity = Direction * RollingSpeed(Distance, Tuning.PassArrivalSpeed, BallTuning);
		return Result;
	}

	double Speed = Tuning.PassSpeed;
	double CurlSide = 0.0;
	if (Result.Kind != ETouchKind::Pass)
	{
		Result.bPerfect = Context.Charge.bPerfect;
		Result.bOnFire = Context.bFire;
		Speed = Context.bAirborne
			? FMath::Lerp(static_cast<double>(Tuning.MinShotSpeed), static_cast<double>(Tuning.MaxShotSpeed), Context.Charge.Power)
			: FMath::Lerp(static_cast<double>(Tuning.SoftShotSpeed), static_cast<double>(Tuning.MaxShotSpeed), FMath::Pow(Context.Charge.Power, static_cast<double>(Tuning.ShotCurve)));
		if (!Context.bAirborne)
		{
			const double Near = 1.0 - FMath::Clamp(Distance / Tuning.NearShotRange - 1.0, 0.0, 1.0);
			Speed = FMath::Max(Speed, Tuning.NearShotSpeed * Near);
		}
		Result.bRushed = !Context.bAirborne && Context.Charge.Power < Tuning.NutmegPower;
		Speed *= KindMultiplier(Result.Kind, Tuning);
		Speed *= 1.0 + Tuning.StylePowerPerLink * Context.StyleChain;
		Speed *= Result.bPerfect ? Tuning.PerfectMultiplier : 1.0;

		const FVector Move(Context.Move.X, Context.Move.Y, 0.0);
		const double Toward = FVector::DotProduct(Move, Direction);
		const double Sideways = FVector::DotProduct(Move, Right);

		if (Toward > TiltThreshold)
		{
			Speed *= Tuning.DrivenMultiplier;
			Result.Spin += Right * Tuning.DipSpin;
		}
		else if (Toward < -TiltThreshold)
		{
			Result.Knuckle = 1.0;
			Result.Moves.Add(EStyleMove::Knuckle);
		}
		if (FMath::Abs(Sideways) > TiltThreshold && Context.Charge.Power >= MinCurlPower)
		{
			CurlSide = FMath::Sign(Sideways);
		}
		if (Context.Curl != 0.0)
		{
			CurlSide = FMath::Clamp(Context.Curl, -1.0, 1.0);
		}
		if (FMath::Abs(CurlSide) >= ShowyCurl)
		{
			Result.Moves.Add(EStyleMove::Curl);
		}
	}
	Speed = FMath::Min(Speed, static_cast<double>(Tuning.SpeedCap));

	if (!Context.bAirborne && Result.Kind != ETouchKind::Pass && Tuning.LongestFlight > 0.f && Distance > Speed * Tuning.LongestFlight)
	{
		Target = Context.Ball.Position + Direction * Speed * Tuning.LongestFlight;
		Target.Z = BallTuning.Radius;
		Distance = FVector::Dist(Target, Context.Ball.Position);
	}
	const double FlightTime = Distance / Speed;
	if (CurlSide != 0.0)
	{
		// The ball swings out to that side, then bends back onto the cursor.
		const double Amount = FMath::Min(1.0, Tuning.MaxCurlTurn / (BallTuning.SpinTurnRate * FlightTime));
		Result.Spin += FVector::DownVector * (CurlSide * Amount);
	}

	switch (Result.Kind)
	{
	case ETouchKind::Volley: Result.Moves.Add(EStyleMove::Volley); break;
	case ETouchKind::Header: Result.Moves.Add(EStyleMove::Header); break;
	case ETouchKind::BicycleKick: Result.Moves.Add(EStyleMove::BicycleKick); break;
	default: break;
	}

	FBallState Launch = Context.Ball;
	Launch.Spin = Result.Spin;
	Result.Velocity = BallPhysics::SolveLaunch(Launch, Target, FlightTime, BallTuning);
	return Result;
}

FTouchResult TouchSolver::Flick(const FTouchContext& Context, const FTouchTuning& Tuning, const FBallTuning& BallTuning)
{
	FTouchResult Result;
	Result.Kind = ETouchKind::Flick;
	Result.Moves.Add(EStyleMove::Flick);

	const FVector Offset = FVector(Context.AimPoint - Context.Ball.Position) * FVector(1.0, 1.0, 0.0);
	FVector Target = Context.Ball.Position + Offset.GetClampedToMaxSize(Tuning.FlickMaxDistance);
	Target.Z = BallTuning.Radius;

	const double Flatness = Context.Charge.bTap ? 0.0 : Context.Charge.Power;
	const double FlightTime = FMath::Lerp(static_cast<double>(Tuning.FlickHighTime), static_cast<double>(Tuning.FlickFlatTime), Flatness);

	FBallState Launch = Context.Ball;
	Launch.Spin = FVector::ZeroVector;
	Result.Velocity = BallPhysics::SolveLaunch(Launch, Target, FlightTime, BallTuning);
	return Result;
}

FTouchResult TouchSolver::Pass(const FTouchContext& Context, const FRunner& To, TConstArrayView<FRunner> Rivals,
	const FTouchTuning& Tuning, const FBallTuning& BallTuning, const FArenaTuning& Arena)
{
	/** Room to bring it under control before the wall. */
	constexpr double Margin = 110.0;
	constexpr int32 Refinements = 8;

	/** How much of the pace of somebody running away from it is added, so that it still gets to them. */
	constexpr double KeepUp = 0.6;

	/** What to try: how much of their run to play it ahead of, and how many degrees to either side of that. */
	constexpr double Shares[] = {1.0, 0.5, 0.0};
	constexpr double Angles[] = {0.0, -10.0, 10.0, -20.0, 20.0, -30.0, 30.0, -45.0, 45.0};

	/** Any shorter and a ball over the top has no room to come down. */
	constexpr double ShortestChip = 450.0;

	/**
	 * What each of those has to be worth, in seconds of being first to it. So with nobody about it goes along the ground,
	 * straight into their path, and no harder than it needs to.
	 */
	constexpr double BreakingStride = 0.1;
	constexpr double PerMetreAside = 0.03;
	constexpr double Hard = 0.15;
	constexpr double Chipped = 0.2;

	const FVector Flat(1.0, 1.0, 0.0);
	const FVector& Ball = Context.Ball.Position;
	const auto KeepIn = [&](FVector Spot)
	{
		Spot.X = FMath::Clamp(Spot.X, -Arena.HalfLength + Margin, Arena.HalfLength - Margin);
		Spot.Y = FMath::Clamp(Spot.Y, -Arena.HalfWidth + Margin, Arena.HalfWidth - Margin);
		Spot.Z = BallTuning.Radius;
		return Spot;
	};
	const auto Lead = [&](double Time)
	{
		return KeepIn(To.Feet + (To.Velocity * Flat * Time).GetClampedToMaxSize(Tuning.MaxLead));
	};

	FTouchResult Result;
	Result.Kind = Context.BallHeight >= Tuning.HeaderHeight ? ETouchKind::Header : Context.BallHeight > Tuning.VolleyHeight ? ETouchKind::Volley : ETouchKind::Pass;

	FBallState Still;
	Still.Position = Ball;
	double Best = -TNumericLimits<double>::Max();
	const auto Try = [&](const FVector& Velocity, double Cost)
	{
		FBallState Launch = Still;
		Launch.Velocity = Velocity;
		const double Worth = Safety(Launch, To, Rivals, Best + Cost, BallTuning, Arena) - Cost;
		if (Worth > Best)
		{
			Best = Worth;
			Result.Velocity = Velocity;
		}
	};
	for (const double Share : Shares)
	{
		if (Share < 1.0 && To.Velocity.IsNearlyZero(1.0))
		{
			// There is no run to play it ahead of, so these are all the same.
			break;
		}
		const double Cost = (1.0 - Share) * BreakingStride;
		for (const double Pace : {Tuning.MatePassArrival, Tuning.HardPassArrival})
		{
			// How long it takes depends on where they will be, and where they will be on how long it takes.
			FVector Target = Lead(0.0);
			double Arrival = Pace;
			for (int32 Step = 0; Step < Refinements; ++Step)
			{
				const FVector Way = (Target - Ball) * Flat;
				Arrival = Pace + KeepUp * FMath::Max(0.0, FVector::DotProduct(To.Velocity, Way.GetSafeNormal()));
				Target = Lead(Share * Way.Size() / ((RollingSpeed(Way.Size(), Arrival, BallTuning) + Arrival) * 0.5));
			}
			for (const double Angle : Angles)
			{
				const FVector Spot = KeepIn(Ball + ((Target - Ball) * Flat).RotateAngleAxis(Angle, FVector::UpVector));
				const FVector Way = (Spot - Ball) * Flat;
				const FVector Direction = Way.IsNearlyZero() ? Context.Facing.GetSafeNormal2D() : Way.GetSafeNormal();
				const double Speed = FMath::Min(RollingSpeed(Way.Size(), Arrival, BallTuning), static_cast<double>(Tuning.SpeedCap));
				Try(Direction * Speed, Cost + FVector::Dist2D(Spot, Target) / 100.0 * PerMetreAside + (Pace > Tuning.MatePassArrival ? Hard : 0.0));
			}
		}
		for (const double Hang : {Tuning.ChipTime, Tuning.HighChipTime})
		{
			const FVector Target = Lead(Share * Hang);
			if (FVector::Dist2D(Target, Ball) > ShortestChip)
			{
				Try(BallPhysics::SolveLaunch(Still, Target, Hang, BallTuning), Cost + Chipped);
			}
		}
	}
	return Result;
}

FVector TouchSolver::Roll(const FVector& From, const FVector& To, const FBallTuning& BallTuning)
{
	return (To - From).GetSafeNormal2D() * RollingSpeed(FVector::Dist2D(From, To), 0.0, BallTuning);
}
