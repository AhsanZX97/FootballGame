#include "Player/Tackling.h"

#include "Player/TouchSolver.h"

namespace
{
	const FVector Flat(1.0, 1.0, 0.0);

	/** Where the ball is sent, kept off the walls and out of both goals. */
	FVector KeepIn(FVector Point, const FBallTuning& Ball, const FArenaTuning& Arena)
	{
		constexpr double Margin = 15.0;

		const double Room = Ball.Radius + Margin;
		Point.X = FMath::Clamp(Point.X, -Arena.HalfLength + Room, Arena.HalfLength - Room);
		Point.Y = FMath::Clamp(Point.Y, -Arena.HalfWidth + Room, Arena.HalfWidth - Room);
		return Point;
	}

	/** The way they slid, turned toward the cursor by no more than SteerAngle. */
	FVector Steer(const FTackleContext& Context, const FTackleTuning& Tuning)
	{
		const FVector Aim = (Context.AimPoint - Context.Ball.Position).GetSafeNormal2D();
		if (Aim.IsNearlyZero())
		{
			return Context.Slide;
		}
		const double Turn = FMath::FindDeltaAngleDegrees(Context.Slide.Rotation().Yaw, Aim.Rotation().Yaw);
		return Context.Slide.RotateAngleAxis(FMath::Clamp(Turn, -static_cast<double>(Tuning.SteerAngle), static_cast<double>(Tuning.SteerAngle)), FVector::UpVector);
	}

	/** Somewhere as far from one of them as from the other, on the side of them that the ball is on. */
	FVector Between(const FVector& One, const FVector& Other, const FVector& Slide, const FVector& Ball, double Distance)
	{
		const FVector Middle = (One + Other) * 0.5;
		const FVector Across = (Other - One).GetSafeNormal2D(1.0, Slide);
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Across);
		const double Out = FMath::Sqrt(FMath::Max(0.0, FMath::Square(Distance) - FVector::DistSquared2D(One, Other) * 0.25));
		return Middle + Side * (FVector::DotProduct(Ball - Middle, Side) < 0.0 ? -Out : Out);
	}
}

bool Tackling::IsInTheWay(const FVector& Body, double Radius, const FVector& From, const FVector& Ball)
{
	/** Less than all of them, so that a foot can get round. */
	constexpr double Share = 0.8;

	return FMath::PointDistToSegment(Body * Flat, From * Flat, Ball * Flat) < Radius * Share;
}

FTackleResult Tackling::Solve(const FTackleContext& Context, const FTackleTuning& Tuning, const FFootballerTuning& Footballer,
	const FBallTuning& BallTuning, const FArenaTuning& Arena)
{
	const FVector Feet = Context.Feet * Flat;
	const FVector BallAt = Context.Ball.Position * Flat;

	FTackleResult Result;
	Result.bScramble = Context.Victim.IsSet() && IsInTheWay(Context.Victim->Feet, Context.Victim->Radius, Feet, BallAt);

	FVector Target;
	if (Result.bScramble)
	{
		// They run into each other, which takes most of the pace out of both of them.
		const FTackled& Victim = *Context.Victim;
		Result.SlideOn = Tuning.ScrambleSlide;
		Result.Stumble = Tuning.ScrambleTime;
		Result.Recovery = Context.bTired ? Footballer.ExhaustedRecovery : Result.Stumble - Result.SlideOn;
		Result.Momentum = Victim.Velocity * Flat * Tuning.ScrambleCarry;

		// Level between them, except that whoever had it is carried twice as far as this allows for.
		const FVector Stopped = Feet + Context.Slide * GlideDistance(Context.Speed, Result.SlideOn);
		const FVector Halfway = Victim.Feet * Flat + Result.Momentum * GlideDistance(0.5, Result.Stumble);
		Target = Between(Stopped, Halfway, Context.Slide, BallAt, Tuning.ScrambleSpill);
	}
	else
	{
		// They slide until the ball is at their feet, and take it on with them.
		const double Ahead = FVector::DotProduct(BallAt - Feet, Context.Slide) - Footballer.DribbleDistance;
		Result.SlideOn = FMath::Clamp(2.0 * Ahead / FMath::Max(1.0, Context.Speed), static_cast<double>(Tuning.MinSlideOn), static_cast<double>(Tuning.MaxSlideOn));
		Result.Recovery = Context.bTired ? Tuning.TiredRecovery : Tuning.CleanRecovery;
		Target = Feet + Context.Slide * GlideDistance(Context.Speed, Result.SlideOn) + Steer(Context, Tuning) * (Footballer.DribbleDistance + Tuning.RollOn);
		if (Context.Victim.IsSet())
		{
			// Anybody no quicker than in close control has their balance about them, and is up again right after the tackler.
			const double Pace = Context.Victim->Velocity.Size2D();
			const double Share = FMath::Clamp((Pace - Footballer.CloseControlSpeed) / (Footballer.SprintSpeed - Footballer.CloseControlSpeed), 0.0, 1.0);
			Result.Stumble = FMath::Lerp(static_cast<double>(Tuning.SlowStumble), static_cast<double>(Tuning.FastStumble), Share);
			Result.Momentum = (Context.Victim->Velocity * Flat * Tuning.Carry).GetClampedToMaxSize(Tuning.MaxCarrySpeed);
		}
	}
	Result.Ball = TouchSolver::Roll(Context.Ball.Position, KeepIn(Target, BallTuning, Arena), BallTuning);
	return Result;
}
