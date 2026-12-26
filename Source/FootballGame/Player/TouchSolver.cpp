#include "Player/TouchSolver.h"

namespace
{
	/** How far a key must be held toward one side before it shapes the shot. */
	constexpr double TiltThreshold = 0.5;

	/** Softer strikes than this do not bend, so a touch on the run is not a trick. */
	constexpr double MinCurlPower = 0.4;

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
	const FVector Target = ResolveTarget(Context, Direction, BallTuning);
	const double Distance = FVector::Dist(Target, Context.Ball.Position);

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
		Speed = FMath::Lerp(static_cast<double>(Tuning.MinShotSpeed), static_cast<double>(Tuning.MaxShotSpeed), Context.Charge.Power);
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
			Result.Moves.Add(EStyleMove::Curl);
		}
	}
	Speed = FMath::Min(Speed, static_cast<double>(Tuning.SpeedCap));

	const double FlightTime = Distance / Speed;
	if (CurlSide != 0.0)
	{
		// The ball swings out to the held side, then bends back onto the cursor.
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

FTouchResult TouchSolver::Tackle(const FTouchContext& Context, const FTouchTuning& Tuning, const FBallTuning& BallTuning)
{
	FTouchResult Result;
	Result.Kind = ETouchKind::Slide;
	Result.Velocity = AimDirection(Context) * RollingSpeed(Tuning.TackleDistance, 0.0, BallTuning);
	return Result;
}
