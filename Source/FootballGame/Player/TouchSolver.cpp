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

bool TouchSolver::IsLaneOpen(const FVector& From, const FVector& To, TConstArrayView<FVector> Rivals, const FTouchTuning& Tuning)
{
	const FVector Flat(1.0, 1.0, 0.0);
	for (const FVector& Rival : Rivals)
	{
		if (FMath::PointDistToSegment(Rival * Flat, From * Flat, To * Flat) < Tuning.LaneWidth)
		{
			return false;
		}
	}
	return true;
}

FTouchResult TouchSolver::Pass(const FTouchContext& Context, const FReceiver& To, TConstArrayView<FVector> Rivals,
	const FTouchTuning& Tuning, const FBallTuning& BallTuning, const FArenaTuning& Arena)
{
	/** Room to bring it under control before the wall. */
	constexpr double Margin = 110.0;
	constexpr int32 Refinements = 12;

	/** How much of the pace of somebody running away from it is added, so that it still gets to them. */
	constexpr double KeepUp = 0.6;

	/** A chip has to clear heads, and goes no higher than this many seconds take it. */
	constexpr double OverHeads = 185.0;
	constexpr double LongestChip = 1.7;

	const FVector& Ball = Context.Ball.Position;
	FVector Target = To.Feet;
	const auto Lead = [&](double Time)
	{
		const FVector Run = (To.Velocity * FVector(1.0, 1.0, 0.0) * Time).GetClampedToMaxSize(Tuning.MaxLead);
		Target = To.Feet + Run;
		Target.X = FMath::Clamp(Target.X, -Arena.HalfLength + Margin, Arena.HalfLength - Margin);
		Target.Y = FMath::Clamp(Target.Y, -Arena.HalfWidth + Margin, Arena.HalfWidth - Margin);
		Target.Z = BallTuning.Radius;
	};

	// How long it takes depends on where they will be, and where they will be on how long it takes.
	double Speed = Tuning.MatePassArrival;
	for (int32 Step = 0; Step < Refinements; ++Step)
	{
		const FVector Way = (Target - Ball) * FVector(1.0, 1.0, 0.0);
		const double Arrival = Tuning.MatePassArrival + KeepUp * FMath::Max(0.0, FVector::DotProduct(To.Velocity, Way.GetSafeNormal()));
		Speed = FMath::Min(RollingSpeed(Way.Size(), Arrival, BallTuning), static_cast<double>(Tuning.SpeedCap));
		Lead(Way.Size() / ((Speed + Arrival) * 0.5));
	}

	FTouchResult Result;
	Result.Kind = Context.BallHeight >= Tuning.HeaderHeight ? ETouchKind::Header : Context.BallHeight > Tuning.VolleyHeight ? ETouchKind::Volley : ETouchKind::Pass;
	if (IsLaneOpen(Ball, Target, Rivals, Tuning))
	{
		const FVector Direction = (Target - Ball).GetSafeNormal2D();
		Result.Velocity = (Direction.IsNearlyZero() ? Context.Facing.GetSafeNormal2D() : Direction) * Speed;
		return Result;
	}

	const FVector Flat(1.0, 1.0, 0.0);
	double Hang = Tuning.ChipTime;
	for (int32 Step = 0; Step < Refinements; ++Step)
	{
		Lead(Hang);
		Hang = Tuning.ChipTime;
		const FVector Way = (Target - Ball) * Flat;
		for (const FVector& Rival : Rivals)
		{
			// How far along the way they are, and so how high the ball is as it gets to them.
			constexpr double Nearest = 0.18;
			const double Along = FVector::DotProduct((Rival - Ball) * Flat, Way) / FMath::Max(1.0, Way.SizeSquared());
			if (Along > 0.0 && Along < 1.0 && FMath::PointDistToSegment(Rival * Flat, Ball * Flat, Target * Flat) < Tuning.LaneWidth)
			{
				const double Share = FMath::Clamp(Along, Nearest, 1.0 - Nearest);
				Hang = FMath::Max(Hang, FMath::Sqrt(2.0 * OverHeads / (BallTuning.Gravity * Share * (1.0 - Share))));
			}
		}
		Hang = FMath::Min(Hang, LongestChip);
	}
	FBallState Launch = Context.Ball;
	Launch.Spin = FVector::ZeroVector;
	Result.Velocity = BallPhysics::SolveLaunch(Launch, Target, Hang, BallTuning);
	return Result;
}

FVector TouchSolver::Roll(const FVector& From, const FVector& To, const FBallTuning& BallTuning)
{
	return (To - From).GetSafeNormal2D() * RollingSpeed(FVector::Dist2D(From, To), 0.0, BallTuning);
}
