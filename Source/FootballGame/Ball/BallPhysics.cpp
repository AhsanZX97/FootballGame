#include "Ball/BallPhysics.h"

namespace
{
	void FlyStep(FBallState& Ball, double Dt, const FBallTuning& Tuning)
	{
		FVector Acceleration(0.0, 0.0, -Tuning.Gravity);
		Acceleration -= Ball.Velocity * (Ball.Velocity.Size() * Tuning.AirDrag);
		Acceleration += FVector::CrossProduct(Ball.Spin, Ball.Velocity) * Tuning.SpinTurnRate;

		if (Ball.Knuckle > 0.0)
		{
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Ball.Velocity).GetSafeNormal();
			Acceleration += Side * (FMath::Sin(Ball.KnuckleTime * Tuning.KnuckleFrequency) * Tuning.KnuckleAcceleration * Ball.Knuckle);
			Ball.KnuckleTime += Dt;
		}

		Ball.Position += Ball.Velocity * Dt + Acceleration * (0.5 * Dt * Dt);
		Ball.Velocity += Acceleration * Dt;
		Ball.Spin *= FMath::Exp(-Tuning.SpinDecay * Dt);
	}

	bool IsRolling(const FBallState& Ball, const FBallTuning& Tuning)
	{
		return Ball.Position.Z <= Tuning.Radius + 0.5 && FMath::Abs(Ball.Velocity.Z) < 1.0;
	}

	void RollStep(FBallState& Ball, double Dt, const FBallTuning& Tuning)
	{
		const double Speed = Ball.Velocity.Size2D();
		const double NewSpeed = FMath::Max(0.0, Speed - Tuning.RollingDeceleration * Dt);
		Ball.Velocity = Speed > UE_KINDA_SMALL_NUMBER ? FVector(Ball.Velocity.X, Ball.Velocity.Y, 0.0) * (NewSpeed / Speed) : FVector::ZeroVector;
		Ball.Position += Ball.Velocity * Dt;
		Ball.Position.Z = Tuning.Radius;
	}

	struct FStepScope
	{
		FBallState& Ball;
		FBallStep& Step;

		/** Reflects the ball if it is moving into the surface. */
		void Bounce(const FVector& Normal, double Restitution, double Grip, EBallContact Contact)
		{
			const double Into = -FVector::DotProduct(Ball.Velocity, Normal);
			if (Into <= 0.0)
			{
				return;
			}
			const FVector Along = Ball.Velocity + Normal * Into;
			Ball.Velocity = Along * Grip + Normal * (Into * Restitution);
			Ball.Spin *= 0.5;
			Ball.Knuckle = 0.0;
			Step.Contacts |= Contact;
			Step.Impact = FMath::Max(Step.Impact, Into);
		}
	};

	void CollideWithFrame(FStepScope& Scope, const FBallTuning& Tuning, const FArenaTuning& Arena)
	{
		FBallState& Ball = Scope.Ball;
		const double LineX = Ball.Position.X >= 0.0 ? Arena.HalfLength : -Arena.HalfLength;
		const double PostY = Arena.GoalHalfWidth + Arena.PostRadius;
		const double BarZ = Arena.GoalHeight + Arena.PostRadius;
		const double Reach = Tuning.Radius + Arena.PostRadius;

		const FVector Closest[] = {
			FVector(LineX, PostY, FMath::Clamp(Ball.Position.Z, 0.0, BarZ)),
			FVector(LineX, -PostY, FMath::Clamp(Ball.Position.Z, 0.0, BarZ)),
			FVector(LineX, FMath::Clamp(Ball.Position.Y, -PostY, PostY), BarZ)
		};

		for (const FVector& Point : Closest)
		{
			const FVector Offset = Ball.Position - Point;
			const double Distance = Offset.Size();
			if (Distance < Reach && Distance > UE_KINDA_SMALL_NUMBER)
			{
				const FVector Normal = Offset / Distance;
				Ball.Position = Point + Normal * Reach;
				Scope.Bounce(Normal, Tuning.WallRestitution, 1.0, EBallContact::Frame);
			}
		}
	}

	/** Holds one axis inside +-Limit, bouncing off whichever side was crossed. */
	void ContainAxis(FStepScope& Scope, int32 Axis, double Limit, double Restitution, double Grip, EBallContact Contact)
	{
		double& Coordinate = Scope.Ball.Position[Axis];
		if (FMath::Abs(Coordinate) > Limit)
		{
			const double Side = FMath::Sign(Coordinate);
			Coordinate = Side * Limit;
			FVector Normal = FVector::ZeroVector;
			Normal[Axis] = -Side;
			Scope.Bounce(Normal, Restitution, Grip, Contact);
		}
	}

	void CollideWithArena(FStepScope& Scope, bool bWasInGoal, const FBallTuning& Tuning, const FArenaTuning& Arena)
	{
		FBallState& Ball = Scope.Ball;
		constexpr double WallGrip = 0.95;
		constexpr double NetGrip = 0.5;

		if (!bWasInGoal)
		{
			CollideWithFrame(Scope, Tuning, Arena);
		}

		const bool bInMouth = FMath::Abs(Ball.Position.Y) < Arena.GoalHalfWidth && Ball.Position.Z < Arena.GoalHeight;
		if (bWasInGoal)
		{
			ContainAxis(Scope, 0, Arena.HalfLength + Arena.GoalDepth - Tuning.Radius, Tuning.NetRestitution, NetGrip, EBallContact::Net);
			ContainAxis(Scope, 1, Arena.GoalHalfWidth - Tuning.Radius, Tuning.NetRestitution, NetGrip, EBallContact::Net);
			if (Ball.Position.Z > Arena.GoalHeight - Tuning.Radius)
			{
				Ball.Position.Z = Arena.GoalHeight - Tuning.Radius;
				Scope.Bounce(FVector::DownVector, Tuning.NetRestitution, NetGrip, EBallContact::Net);
			}
		}
		else if (!bInMouth)
		{
			ContainAxis(Scope, 0, Arena.HalfLength - Tuning.Radius, Tuning.WallRestitution, WallGrip, EBallContact::Wall);
		}

		ContainAxis(Scope, 1, Arena.HalfWidth - Tuning.Radius, Tuning.WallRestitution, WallGrip, EBallContact::Wall);

		if (Ball.Position.Z > Arena.Height - Tuning.Radius)
		{
			Ball.Position.Z = Arena.Height - Tuning.Radius;
			Scope.Bounce(FVector::DownVector, Tuning.WallRestitution, WallGrip, EBallContact::Wall);
		}

		if (Ball.Position.Z < Tuning.Radius)
		{
			Ball.Position.Z = Tuning.Radius;
			Scope.Bounce(FVector::UpVector, Tuning.GroundRestitution, Tuning.GroundGrip, EBallContact::Ground);
			if (Ball.Velocity.Z < Tuning.SettleSpeed)
			{
				Ball.Velocity.Z = 0.0;
			}
		}
	}

	void AdvanceStep(FBallState& Ball, double Dt, const FBallTuning& Tuning, const FArenaTuning& Arena, FBallStep& Step)
	{
		// Decided before moving: a fast ball can jump past the line in one step without entering the goal.
		const bool bWasInGoal = FMath::Abs(Ball.Position.X) > Arena.HalfLength;

		if (IsRolling(Ball, Tuning))
		{
			RollStep(Ball, Dt, Tuning);
		}
		else
		{
			FlyStep(Ball, Dt, Tuning);
		}

		FStepScope Scope{Ball, Step};
		CollideWithArena(Scope, bWasInGoal, Tuning, Arena);
	}

	/** Splits DeltaTime into fixed steps so results do not depend on frame rate. */
	template <typename StepFunction>
	void ForEachStep(double DeltaTime, StepFunction&& Function)
	{
		double Remaining = DeltaTime;
		while (Remaining > UE_DOUBLE_SMALL_NUMBER)
		{
			const double Dt = FMath::Min(Remaining, BallPhysics::StepTime);
			Function(Dt);
			Remaining -= Dt;
		}
	}
}

FBallStep BallPhysics::Advance(FBallState& Ball, double DeltaTime, const FBallTuning& Tuning, const FArenaTuning& Arena)
{
	FBallStep Step;
	if (Ball.bIced)
	{
		return Step;
	}
	ForEachStep(DeltaTime, [&](double Dt) { AdvanceStep(Ball, Dt, Tuning, Arena, Step); });
	return Step;
}

void BallPhysics::Fly(FBallState& Ball, double DeltaTime, const FBallTuning& Tuning)
{
	ForEachStep(DeltaTime, [&](double Dt) { FlyStep(Ball, Dt, Tuning); });
}

FVector BallPhysics::SolveLaunch(const FBallState& Ball, const FVector& Target, double FlightTime, const FBallTuning& Tuning)
{
	constexpr int32 MaxIterations = 40;
	constexpr double Tolerance = 0.5;

	const double Time = FMath::Max(FlightTime, 0.05);
	FVector Launch = (Target - Ball.Position) / Time + FVector(0.0, 0.0, 0.5 * Tuning.Gravity * Time);

	// Fly the shot, see how far it missed, correct the aim, repeat.
	for (int32 Iteration = 0; Iteration < MaxIterations; ++Iteration)
	{
		FBallState Probe = Ball;
		Probe.Velocity = Launch;
		Probe.Knuckle = 0.0;
		Fly(Probe, Time, Tuning);

		const FVector Miss = Target - Probe.Position;
		if (Miss.SizeSquared() < FMath::Square(Tolerance))
		{
			break;
		}
		Launch += Miss / Time;
	}
	return Launch;
}

bool BallPhysics::PredictLanding(FBallState Ball, const FBallTuning& Tuning, const FArenaTuning& Arena, FVector& OutPoint, double& OutTime)
{
	constexpr double MaxTime = 5.0;

	if (Ball.bIced || IsRolling(Ball, Tuning))
	{
		return false;
	}

	for (double Time = StepTime; Time < MaxTime; Time += StepTime)
	{
		FBallStep Step;
		AdvanceStep(Ball, StepTime, Tuning, Arena, Step);
		if (EnumHasAnyFlags(Step.Contacts, EBallContact::Ground))
		{
			OutPoint = Ball.Position;
			OutTime = Time;
			return true;
		}
	}
	return false;
}

void BallPhysics::Attract(FBallState& Ball, const FVector& Point, double Pull, double TopSpeed, double DeltaTime)
{
	if (Ball.bIced)
	{
		return;
	}
	const FVector Wanted = (Point - Ball.Position).GetSafeNormal() * TopSpeed;
	Ball.Velocity += (Wanted - Ball.Velocity).GetClampedToMaxSize(Pull * DeltaTime);
	Ball.Spin = FVector::ZeroVector;
	Ball.Knuckle = 0.0;
}

EBodyContact BallPhysics::CollideWithBody(FBallState& Ball, const FBallBody& Body, const FBallTuning& Tuning)
{
	constexpr double NutmegMaxHeight = 45.0;
	constexpr double NutmegMinSpeed = 450.0;
	constexpr double NutmegMaxOffset = 17.0;
	constexpr double NutmegFacing = 0.82;
	constexpr double TrapGrip = 0.6;
	constexpr double BlastMinSpeed = 900.0;
	constexpr double BlastSpeedKept = 0.85;

	const FVector Offset = Ball.Position - Body.Feet;
	const double Contact = Body.Radius + Tuning.Radius;
	const double Distance = Offset.Size2D();
	if (Ball.bIced || Distance >= Contact || Offset.Z > Body.Height + Tuning.Radius * 0.5 || Offset.Z < -Tuning.Radius)
	{
		return EBodyContact::None;
	}

	const FVector Normal = Distance > UE_KINDA_SMALL_NUMBER ? FVector(Offset.X, Offset.Y, 0.0) / Distance : Body.Facing.GetSafeNormal2D();
	const FVector Relative = Ball.Velocity - Body.Velocity;
	const double Into = -FVector::DotProduct(Relative, Normal);

	if (Ball.bOnFire && Into > 0.0 && Ball.Velocity.Size() > BlastMinSpeed)
	{
		Ball.Velocity *= BlastSpeedKept;
		return EBodyContact::Blasted;
	}

	const FVector Travel = Ball.Velocity.GetSafeNormal2D();
	const double Sideways = FMath::Abs(Offset.X * Travel.Y - Offset.Y * Travel.X);
	const bool bThroughLegs = !Body.bLegsClosed
		&& Into > 0.0
		&& Offset.Z < NutmegMaxHeight * Body.Size
		&& Ball.Velocity.Size2D() > NutmegMinSpeed
		&& Sideways < NutmegMaxOffset * Body.Size
		&& FMath::Abs(FVector::DotProduct(Travel, Body.Facing.GetSafeNormal2D())) > NutmegFacing;
	if (bThroughLegs)
	{
		return EBodyContact::Nutmeg;
	}

	Ball.Position.X = Body.Feet.X + Normal.X * Contact;
	Ball.Position.Y = Body.Feet.Y + Normal.Y * Contact;
	if (Into <= 0.0)
	{
		return EBodyContact::None;
	}

	const FVector Along = Relative + Normal * Into;
	Ball.Velocity = Body.Velocity + Along * TrapGrip + Normal * (Into * Tuning.BodyRestitution);
	Ball.Spin *= 0.3;
	Ball.Knuckle = 0.0;
	Ball.bOnFire = false;
	return EBodyContact::Blocked;
}

TOptional<EFootballTeam> BallPhysics::GoalFor(const FBallState& Ball, const FBallTuning& Tuning, const FArenaTuning& Arena)
{
	if (FMath::Abs(Ball.Position.X) <= Arena.HalfLength + Tuning.Radius)
	{
		return {};
	}
	return Ball.Position.X > 0.0 ? EFootballTeam::Home : EFootballTeam::Away;
}
