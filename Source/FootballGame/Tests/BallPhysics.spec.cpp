#include "Ball/BallPhysics.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBallPhysicsSpec, "JustFootball.BallPhysics",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FBallTuning Ball;
	FArenaTuning Arena;

	FBallState BallAt(const FVector& Position, const FVector& Velocity = FVector::ZeroVector) const
	{
		FBallState State;
		State.Position = Position;
		State.Velocity = Velocity;
		return State;
	}

	/** Launches at Target with the given spin and returns how far it ends up from Target. */
	double MissDistance(const FVector& From, const FVector& Target, double FlightTime, const FVector& Spin) const
	{
		FBallState State = BallAt(From);
		State.Spin = Spin;
		State.Velocity = BallPhysics::SolveLaunch(State, Target, FlightTime, Ball);
		BallPhysics::Fly(State, FlightTime, Ball);
		return FVector::Dist(State.Position, Target);
	}
END_DEFINE_SPEC(FBallPhysicsSpec)

void FBallPhysicsSpec::Define()
{
	Describe("Advance", [this]()
	{
		It("drops a ball onto the ground and lets it settle", [this]()
		{
			FBallState State = BallAt(FVector(0, 0, 300));
			BallPhysics::Advance(State, 10.0, Ball, Arena);
			TestEqual("rests on its radius", State.Position.Z, static_cast<double>(Ball.Radius), 0.5);
			TestTrue("has stopped", State.Velocity.Size() < 1.0);
		});

		It("reports the ground contact and loses height on each bounce", [this]()
		{
			FBallState State = BallAt(FVector(0, 0, 300));
			bool bBounced = false;
			double Peak = 0.0;
			for (int32 Frame = 0; Frame < 120; ++Frame)
			{
				const FBallStep Step = BallPhysics::Advance(State, 1.0 / 60.0, Ball, Arena);
				bBounced |= EnumHasAnyFlags(Step.Contacts, EBallContact::Ground);
				if (bBounced)
				{
					Peak = FMath::Max(Peak, State.Position.Z);
				}
			}
			TestTrue("bounced", bBounced);
			TestTrue("bounced up again", Peak > 80.0);
			TestTrue("lower than it fell from", Peak < 250.0);
		});

		It("bounces off a side wall instead of leaving the cage", [this]()
		{
			FBallState State = BallAt(FVector(0, 700, 100), FVector(0, 2000, 0));
			const FBallStep Step = BallPhysics::Advance(State, 0.2, Ball, Arena);
			TestTrue("hit the wall", EnumHasAnyFlags(Step.Contacts, EBallContact::Wall));
			TestTrue("now travels back", State.Velocity.Y < 0.0);
			TestTrue("reports a hard impact", Step.Impact > 1000.0);
		});

		It("bounces off the end wall above the crossbar", [this]()
		{
			FBallState State = BallAt(FVector(1300, 0, 500), FVector(2500, 0, 200));
			BallPhysics::Advance(State, 0.2, Ball, Arena);
			TestTrue("came back off the wall", State.Velocity.X < 0.0);
			TestFalse("no goal", BallPhysics::GoalFor(State, Ball, Arena).IsSet());
		});

		It("rebounds off the post", [this]()
		{
			FBallState State = BallAt(FVector(1200, Arena.GoalHalfWidth + Arena.PostRadius, 60), FVector(2500, 0, 0));
			const FBallStep Step = BallPhysics::Advance(State, 0.15, Ball, Arena);
			TestTrue("hit the frame", EnumHasAnyFlags(Step.Contacts, EBallContact::Frame));
			TestTrue("came back", State.Velocity.X < 0.0);
		});

		It("keeps the ball inside the arena whatever happens to it", [this]()
		{
			FRandomStream Random(7);
			for (int32 Shot = 0; Shot < 300; ++Shot)
			{
				FBallState State = BallAt(FVector(Random.FRandRange(-1400, 1400), Random.FRandRange(-850, 850), Random.FRandRange(18, 900)),
					Random.VRand() * Random.FRandRange(0, 4500));
				State.Spin = Random.VRand();
				State.Knuckle = Random.FRand();
				for (int32 Frame = 0; Frame < 180; ++Frame)
				{
					BallPhysics::Advance(State, 1.0 / 60.0, Ball, Arena);
				}
				const bool bInside = !State.Position.ContainsNaN()
					&& FMath::Abs(State.Position.X) <= Arena.HalfLength + Arena.GoalDepth
					&& FMath::Abs(State.Position.Y) <= Arena.HalfWidth
					&& State.Position.Z >= Ball.Radius - 1.0 && State.Position.Z <= Arena.Height;
				if (!TestTrue(FString::Printf(TEXT("shot %d stays inside, ended at %s"), Shot, *State.Position.ToString()), bInside))
				{
					break;
				}
			}
		});
	});

	Describe("GoalFor", [this]()
	{
		It("gives Home the goal when the ball crosses the +X line", [this]()
		{
			FBallState State = BallAt(FVector(1200, 0, 100), FVector(2500, 0, 0));
			BallPhysics::Advance(State, 0.3, Ball, Arena);
			const TOptional<EFootballTeam> Scorer = BallPhysics::GoalFor(State, Ball, Arena);
			TestTrue("scored", Scorer.IsSet());
			TestTrue("for Home", Scorer.Get(EFootballTeam::Away) == EFootballTeam::Home);
		});

		It("gives Away the goal when the ball crosses the -X line", [this]()
		{
			FBallState State = BallAt(FVector(-1200, 0, 100), FVector(-2500, 0, 0));
			BallPhysics::Advance(State, 0.3, Ball, Arena);
			TestTrue("for Away", BallPhysics::GoalFor(State, Ball, Arena).Get(EFootballTeam::Home) == EFootballTeam::Away);
		});

		It("needs the whole ball over the line", [this]()
		{
			TestFalse("on the line", BallPhysics::GoalFor(BallAt(FVector(1500, 0, 50)), Ball, Arena).IsSet());
			TestTrue("over the line", BallPhysics::GoalFor(BallAt(FVector(1520, 0, 50)), Ball, Arena).IsSet());
		});
	});

	Describe("SolveLaunch", [this]()
	{
		It("lands a plain shot on the target", [this]()
		{
			TestTrue("within 5cm", MissDistance(FVector(0, 0, 18), FVector(1500, 150, 180), 0.6, FVector::ZeroVector) < 5.0);
		});

		It("lands a curled shot on the target", [this]()
		{
			TestTrue("within 5cm", MissDistance(FVector(0, 0, 18), FVector(1500, 150, 180), 0.6, FVector(0, 0, 1)) < 5.0);
		});

		It("lands a dipping shot on the target", [this]()
		{
			TestTrue("within 5cm", MissDistance(FVector(0, 0, 18), FVector(1500, 0, 60), 0.6, FVector(0, 0.4, 0)) < 5.0);
		});

		It("lands a high lob on the target", [this]()
		{
			TestTrue("within 5cm", MissDistance(FVector(0, 0, 18), FVector(-400, 300, 18), 1.45, FVector::ZeroVector) < 5.0);
		});
	});

	Describe("A ball in a block of ice", [this]()
	{
		It("hangs where it froze", [this]()
		{
			FBallState State = BallAt(FVector(100, 50, 200));
			State.bIced = true;
			const FBallStep Step = BallPhysics::Advance(State, 2.0, Ball, Arena);
			BallPhysics::Attract(State, FVector(900, 0, 18), 5000.0, 800.0, 0.5);
			TestEqual("in the same place", State.Position, FVector(100, 50, 200));
			TestTrue("still", State.Velocity.IsZero());
			TestTrue("touching nothing", Step.Contacts == EBallContact::None);

			FVector Point;
			double Time = 0.0;
			TestFalse("and is not about to land", BallPhysics::PredictLanding(State, Ball, Arena, Point, Time));
		});

		It("is not moved by somebody running into it", [this]()
		{
			FBallState State = BallAt(FVector(40, 0, 18));
			State.bIced = true;
			FBallBody Body;
			Body.Velocity = FVector(900, 0, 0);
			TestTrue("no touch", BallPhysics::CollideWithBody(State, Body, Ball) == EBodyContact::None);
			TestEqual("in the same place", State.Position, FVector(40, 0, 18));
		});
	});

	Describe("PredictLanding", [this]()
	{
		It("matches where the ball actually comes down", [this]()
		{
			const FBallState Start = BallAt(FVector(-300, 200, 200), FVector(500, -200, 500));
			FVector Point;
			double Time = 0.0;
			TestTrue("is airborne", BallPhysics::PredictLanding(Start, Ball, Arena, Point, Time));

			FBallState Actual = Start;
			BallPhysics::Advance(Actual, Time, Ball, Arena);
			TestTrue("within 15cm", FVector::Dist2D(Actual.Position, Point) < 15.0);
			TestTrue("on the ground", Actual.Position.Z < Ball.Radius + 10.0);
		});

		It("has nothing to predict for a rolling ball", [this]()
		{
			FVector Point;
			double Time = 0.0;
			TestFalse("rolling", BallPhysics::PredictLanding(BallAt(FVector(0, 0, Ball.Radius), FVector(400, 0, 0)), Ball, Arena, Point, Time));
		});
	});

	Describe("CollideWithBody", [this]()
	{
		It("ignores a ball that is out of reach", [this]()
		{
			FBallState State = BallAt(FVector(200, 0, 18), FVector(-1000, 0, 0));
			TestTrue("no contact", BallPhysics::CollideWithBody(State, FBallBody(), Ball) == EBodyContact::None);
		});

		It("blocks a shot at chest height", [this]()
		{
			FBallState State = BallAt(FVector(45, 0, 90), FVector(-2000, 0, 0));
			TestTrue("blocked", BallPhysics::CollideWithBody(State, FBallBody(), Ball) == EBodyContact::Blocked);
			TestTrue("bounced away", State.Velocity.X > 0.0);
		});

		It("slips a low ball through open legs", [this]()
		{
			FBallState State = BallAt(FVector(45, 5, 18), FVector(-1200, 0, 0));
			TestTrue("nutmeg", BallPhysics::CollideWithBody(State, FBallBody(), Ball) == EBodyContact::Nutmeg);
			TestTrue("keeps going", State.Velocity.X < -1000.0);
		});

		It("blocks the same ball when the legs are closed", [this]()
		{
			FBallState State = BallAt(FVector(45, 5, 18), FVector(-1200, 0, 0));
			FBallBody Body;
			Body.bLegsClosed = true;
			TestTrue("blocked", BallPhysics::CollideWithBody(State, Body, Ball) == EBodyContact::Blocked);
		});

		It("blocks a low ball that comes from the side", [this]()
		{
			FBallState State = BallAt(FVector(0, 45, 18), FVector(0, -1200, 0));
			TestTrue("blocked", BallPhysics::CollideWithBody(State, FBallBody(), Ball) == EBodyContact::Blocked);
		});

		It("lets a ball pass over the player's head", [this]()
		{
			FBallState State = BallAt(FVector(10, 0, 190), FVector(-600, 0, 0));
			TestTrue("no contact", BallPhysics::CollideWithBody(State, FBallBody(), Ball) == EBodyContact::None);
		});

		It("blasts a burning shot straight through a player", [this]()
		{
			FBallState State = BallAt(FVector(45, 0, 90), FVector(-3000, 0, 0));
			State.bOnFire = true;
			TestTrue("blasted", BallPhysics::CollideWithBody(State, FBallBody(), Ball) == EBodyContact::Blasted);
			TestTrue("hardly slowed", State.Velocity.X < -2000.0);
			TestTrue("still burning", State.bOnFire);
		});

		It("blocks a burning ball that has run out of pace", [this]()
		{
			FBallState State = BallAt(FVector(45, 0, 90), FVector(-300, 0, 0));
			State.bOnFire = true;
			TestTrue("blocked", BallPhysics::CollideWithBody(State, FBallBody(), Ball) == EBodyContact::Blocked);
			TestFalse("put out", State.bOnFire);
		});

		It("leaves more room between the legs of a giant", [this]()
		{
			FBallState Low = BallAt(FVector(75, 25, 18), FVector(-1200, 0, 0));
			FBallBody Body;
			Body.Size = 1.9;
			Body.Radius *= Body.Size;
			Body.Height *= Body.Size;
			TestTrue("nutmeg", BallPhysics::CollideWithBody(Low, Body, Ball) == EBodyContact::Nutmeg);
		});
	});

	Describe("Attract", [this]()
	{
		It("brings a loose ball in at a pace that can be controlled", [this]()
		{
			const FVector Feet(0, 0, Ball.Radius);
			FBallState State = BallAt(FVector(600, 200, Ball.Radius));
			double Nearest = 1.e6;
			double Fastest = 0.0;
			for (double Time = 0.0; Time < 1.5; Time += 1.0 / 60.0)
			{
				BallPhysics::Attract(State, Feet, 5200.0, 850.0, 1.0 / 60.0);
				BallPhysics::Advance(State, 1.0 / 60.0, Ball, Arena);
				Nearest = FMath::Min(Nearest, FVector::Dist2D(State.Position, Feet));
				Fastest = FMath::Max(Fastest, State.Velocity.Size());
			}
			TestTrue("arrives", Nearest < 40.0);
			TestTrue("not too fast", Fastest < 900.0);
		});

		It("pulls just as hard at any frame rate", [this]()
		{
			const auto After = [this](double Frame)
			{
				FBallState State = BallAt(FVector(700, 0, 100), FVector(0, 900, 0));
				for (int32 Index = 0; Index < FMath::RoundToInt32(0.1 / Frame); ++Index)
				{
					BallPhysics::Attract(State, FVector::ZeroVector, 5200.0, 850.0, Frame);
				}
				return State.Velocity;
			};
			TestTrue("same at 30 and 120", FVector::Dist(After(1.0 / 30.0), After(1.0 / 120.0)) < 5.0);
		});
	});
}

#endif
