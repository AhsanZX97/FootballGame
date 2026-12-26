#include "Match/PowerUps.h"
#include "Misc/AutomationTest.h"
#include "Player/ChargeMeter.h"
#include "Player/TouchSolver.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FChargeMeterSpec, "JustFootball.ChargeMeter",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FChargeTuning Tuning;
END_DEFINE_SPEC(FChargeMeterSpec)

void FChargeMeterSpec::Define()
{
	It("reads a quick press as a tap", [this]()
	{
		TestTrue("tap", ChargeMeter::Read(0.05, Tuning).bTap);
		TestFalse("not a tap", ChargeMeter::Read(0.3, Tuning).bTap);
	});

	It("gains power the longer it is held", [this]()
	{
		TestTrue("more power", ChargeMeter::Read(0.5, Tuning).Power > ChargeMeter::Read(0.25, Tuning).Power);
	});

	It("is perfect only inside the window after it fills", [this]()
	{
		TestFalse("just before", ChargeMeter::Read(Tuning.FillTime - 0.01, Tuning).bPerfect);
		TestTrue("inside", ChargeMeter::Read(Tuning.FillTime + 0.05, Tuning).bPerfect);
		TestFalse("too late", ChargeMeter::Read(Tuning.FillTime + Tuning.PerfectWindow + 0.05, Tuning).bPerfect);
	});

	It("loses power when overcharged", [this]()
	{
		TestEqual("overcharged", ChargeMeter::Read(3.0, Tuning).Power, static_cast<double>(Tuning.OverchargedPower), 0.001);
	});

	It("can promise some power to the quickest tap", [this]()
	{
		Tuning.MinPower = 0.4f;
		TestEqual("tap", ChargeMeter::Read(0.01, Tuning).Power, 0.4, 0.001);
		TestEqual("a full charge is no different", ChargeMeter::Read(Tuning.FillTime, Tuning).Power, 1.0, 0.001);
	});
}

BEGIN_DEFINE_SPEC(FTouchSolverSpec, "JustFootball.TouchSolver",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FTouchTuning Tuning;
	FBallTuning Ball;
	FChargeTuning Charge;

	/** A grounded player at the origin facing +X with a fully charged strike, aiming at the +X goal. */
	FTouchContext GroundShot() const
	{
		FTouchContext Context;
		Context.Ball.Position = FVector(60, 0, 18);
		Context.BallHeight = 18.0;
		Context.AimPoint = FVector(1500, 0, 120);
		Context.Charge = ChargeMeter::Read(Charge.FillTime * 0.9, Charge);
		return Context;
	}

	FTouchContext AirStrike(double BallHeight) const
	{
		FTouchContext Context = GroundShot();
		Context.bAirborne = true;
		Context.BallHeight = BallHeight;
		Context.Ball.Position.Z = 150.0 + BallHeight;
		return Context;
	}

	/** Furthest sideways the ball strays from the straight line to the target on the way there. */
	double SidewaysBulge(const FTouchContext& Context) const
	{
		const FTouchResult Touch = TouchSolver::Strike(Context, Tuning, Ball);
		FBallState State = Context.Ball;
		State.Velocity = Touch.Velocity;
		State.Spin = Touch.Spin;
		double Bulge = 0.0;
		while (State.Position.X < Context.AimPoint.X && State.Velocity.X > 0.0)
		{
			BallPhysics::Fly(State, 0.01, Ball);
			if (FMath::Abs(State.Position.Y) > FMath::Abs(Bulge))
			{
				Bulge = State.Position.Y;
			}
		}
		return Bulge;
	}
END_DEFINE_SPEC(FTouchSolverSpec)

void FTouchSolverSpec::Define()
{
	Describe("ClassifyStrike", [this]()
	{
		It("calls a tap on a rolling ball a pass", [this]()
		{
			FTouchContext Context = GroundShot();
			Context.Charge = ChargeMeter::Read(0.05, Charge);
			TestTrue("pass", TouchSolver::ClassifyStrike(Context, Tuning) == ETouchKind::Pass);
		});

		It("calls a charged strike on a rolling ball a shot", [this]()
		{
			TestTrue("shot", TouchSolver::ClassifyStrike(GroundShot(), Tuning) == ETouchKind::Shot);
		});

		It("calls a strike on a bouncing ball a volley", [this]()
		{
			FTouchContext Context = GroundShot();
			Context.BallHeight = 80.0;
			TestTrue("volley", TouchSolver::ClassifyStrike(Context, Tuning) == ETouchKind::Volley);
		});

		It("calls a jumping strike at head height a header", [this]()
		{
			TestTrue("header", TouchSolver::ClassifyStrike(AirStrike(130.0), Tuning) == ETouchKind::Header);
		});

		It("calls a jumping strike with your back to the target a bicycle kick", [this]()
		{
			FTouchContext Context = AirStrike(130.0);
			Context.Facing = FVector(-1, 0, 0);
			TestTrue("bicycle", TouchSolver::ClassifyStrike(Context, Tuning) == ETouchKind::BicycleKick);
		});
	});

	Describe("Strike", [this]()
	{
		It("hits harder with a perfect release", [this]()
		{
			FTouchContext Perfect = GroundShot();
			Perfect.Charge = ChargeMeter::Read(Charge.FillTime + 0.02, Charge);
			const FTouchResult PerfectTouch = TouchSolver::Strike(Perfect, Tuning, Ball);
			TestTrue("flagged", PerfectTouch.bPerfect);
			TestTrue("faster", PerfectTouch.Velocity.Size() > TouchSolver::Strike(GroundShot(), Tuning, Ball).Velocity.Size());
		});

		It("hits harder with a longer style chain", [this]()
		{
			FTouchContext Stylish = GroundShot();
			Stylish.StyleChain = 3;
			TestTrue("faster", TouchSolver::Strike(Stylish, Tuning, Ball).Velocity.Size() > TouchSolver::Strike(GroundShot(), Tuning, Ball).Velocity.Size());
		});

		It("bends around the side you hold, and still arrives on target", [this]()
		{
			FTouchContext Right = GroundShot();
			Right.Move = FVector2D(0, 1);
			FTouchContext Left = GroundShot();
			Left.Move = FVector2D(0, -1);
			TestTrue("right", SidewaysBulge(Right) > 40.0);
			TestTrue("left", SidewaysBulge(Left) < -40.0);
			TestTrue("counts as a curl", TouchSolver::Strike(Right, Tuning, Ball).Moves.Contains(EStyleMove::Curl));
		});

		It("goes straight when no side is held", [this]()
		{
			TestTrue("straight", FMath::Abs(SidewaysBulge(GroundShot())) < 5.0);
		});

		It("knuckles when you hold away from the target", [this]()
		{
			FTouchContext Context = GroundShot();
			Context.Move = FVector2D(-1, 0);
			const FTouchResult Touch = TouchSolver::Strike(Context, Tuning, Ball);
			TestTrue("wobbles", Touch.Knuckle > 0.0);
			TestTrue("counts as a knuckleball", Touch.Moves.Contains(EStyleMove::Knuckle));
		});

		It("does not count a soft touch hit on the run as a curl", [this]()
		{
			FTouchContext Context = GroundShot();
			Context.BallHeight = 80.0;
			Context.Charge = ChargeMeter::Read(0.05, Charge);
			Context.Move = FVector2D(0, 1);
			TestFalse("no curl", TouchSolver::Strike(Context, Tuning, Ball).Moves.Contains(EStyleMove::Curl));
		});

		It("does not count a plain shot as style", [this]()
		{
			TestEqual("no moves", TouchSolver::Strike(GroundShot(), Tuning, Ball).Moves.Num(), 0);
		});

		It("rolls a pass along the ground to a spot on the pitch, with pace left on arrival", [this]()
		{
			const FArenaTuning Arena;
			for (const double Distance : {250.0, 700.0, 1300.0})
			{
				FTouchContext Context = GroundShot();
				Context.Charge = ChargeMeter::Read(0.05, Charge);
				Context.Ball.Position = FVector(-200, 0, 18);
				Context.AimPoint = FVector(-200 + Distance, 0, 0);

				FBallState State = Context.Ball;
				State.Velocity = TouchSolver::Strike(Context, Tuning, Ball).Velocity;
				double Highest = 0.0;
				for (double Time = 0.0; Time < 4.0 && State.Position.X < Context.AimPoint.X; Time += BallPhysics::StepTime)
				{
					BallPhysics::Advance(State, BallPhysics::StepTime, Ball, Arena);
					Highest = FMath::Max(Highest, State.Position.Z);
				}
				TestTrue("gets there", State.Position.X >= Context.AimPoint.X);
				TestTrue("stays low enough to go through legs", Highest < 30.0);
				TestTrue("still rolling", State.Velocity.Size() > 400.0);
				TestTrue("not hammered", State.Velocity.Size() < 750.0);
			}
		});

		It("lifts a pass aimed up a wall", [this]()
		{
			FTouchContext Context = GroundShot();
			Context.Charge = ChargeMeter::Read(0.05, Charge);
			Context.AimPoint = FVector(300, 900, 200);
			TestTrue("goes up", TouchSolver::Strike(Context, Tuning, Ball).Velocity.Z > 100.0);
		});

		It("sets the ball alight for a player with a fireball, but not when passing", [this]()
		{
			FTouchContext Context = GroundShot();
			TestFalse("normally not", TouchSolver::Strike(Context, Tuning, Ball).bOnFire);
			Context.bFire = true;
			TestTrue("shot", TouchSolver::Strike(Context, Tuning, Ball).bOnFire);
			Context.Charge = ChargeMeter::Read(0.05, Charge);
			TestFalse("pass", TouchSolver::Strike(Context, Tuning, Ball).bOnFire);
		});

		It("still arrives on target with a beach ball in moon gravity", [this]()
		{
			const FBallTuning Silly = FBallPowers{2.8, 0.26}.Apply(Ball);
			FTouchContext Context = GroundShot();
			Context.Ball.Position.Z = Silly.Radius;
			FBallState State = Context.Ball;
			const FTouchResult Touch = TouchSolver::Strike(Context, Tuning, Silly);
			State.Velocity = Touch.Velocity;
			State.Spin = Touch.Spin;
			double Nearest = 1.e6;
			for (double Time = 0.0; Time < 2.0; Time += BallPhysics::StepTime)
			{
				BallPhysics::Fly(State, BallPhysics::StepTime, Silly);
				Nearest = FMath::Min(Nearest, FVector::Dist(State.Position, Context.AimPoint));
			}
			TestTrue("on the cursor", Nearest < 15.0);
		});

		It("still works when the cursor is on top of the ball", [this]()
		{
			FTouchContext Context = GroundShot();
			Context.AimPoint = Context.Ball.Position;
			TestFalse("finite", TouchSolver::Strike(Context, Tuning, Ball).Velocity.ContainsNaN());
		});
	});

	Describe("Flick", [this]()
	{
		It("lifts the ball high enough to attack in the air", [this]()
		{
			FTouchContext Context = GroundShot();
			Context.AimPoint = FVector(200, 0, 0);
			Context.Charge = ChargeMeter::Read(0.05, Charge);
			const FTouchResult Touch = TouchSolver::Flick(Context, Tuning, Ball);
			const double Peak = Context.Ball.Position.Z + FMath::Square(Touch.Velocity.Z) / (2.0 * Ball.Gravity);
			TestTrue("above head height", Peak > 180.0);
			TestTrue("counts as a flick", Touch.Moves.Contains(EStyleMove::Flick));
		});

		It("flies flatter when held", [this]()
		{
			FTouchContext Held = GroundShot();
			FTouchContext Tapped = GroundShot();
			Tapped.Charge = ChargeMeter::Read(0.05, Charge);
			TestTrue("flatter", TouchSolver::Flick(Held, Tuning, Ball).Velocity.Z < TouchSolver::Flick(Tapped, Tuning, Ball).Velocity.Z);
		});

		It("only carries so far, however far away the cursor is", [this]()
		{
			FTouchContext Context = GroundShot();
			Context.AimPoint = FVector(3000, 0, 0);
			Context.Charge = ChargeMeter::Read(0.05, Charge);
			FBallState State = Context.Ball;
			State.Velocity = TouchSolver::Flick(Context, Tuning, Ball).Velocity;
			BallPhysics::Fly(State, Tuning.FlickHighTime, Ball);
			TestEqual("distance", FVector::Dist2D(State.Position, Context.Ball.Position), static_cast<double>(Tuning.FlickMaxDistance), 20.0);
		});
	});

	Describe("Tackle", [this]()
	{
		const auto EndsUp = [this](const FTouchContext& Context, const FBallTuning& BallTuning)
		{
			FBallState State = Context.Ball;
			State.Velocity = TouchSolver::Tackle(Context, Tuning, BallTuning).Velocity;
			BallPhysics::Advance(State, 10.0, BallTuning, FArenaTuning());
			return State.Position;
		};

		It("knocks the ball a short way toward the cursor, however far away that is", [this, EndsUp]()
		{
			FTouchContext Context = GroundShot();
			Context.AimPoint = Context.Ball.Position + FVector(900, 900, 0);
			TestTrue("a tackle", TouchSolver::Tackle(Context, Tuning, Ball).Kind == ETouchKind::Slide);
			const FVector Moved = EndsUp(Context, Ball) - Context.Ball.Position;
			TestEqual("so far", Moved.Size2D(), static_cast<double>(Tuning.TackleDistance), 15.0);
			TestTrue("that way", FVector::DotProduct(Moved.GetSafeNormal2D(), FVector(1, 1, 0).GetSafeNormal()) > 0.99);
		});

		It("does not roll into the goal from anywhere but right in front of it", [this, EndsUp]()
		{
			FPowerUps PowerUps(1);
			PowerUps.Give(EPowerUp::BeachBall, EFootballTeam::Home, FPowerUpTuning());
			for (const FBallTuning& BallTuning : {Ball, PowerUps.PowersOfBall(FPowerUpTuning()).Apply(Ball)})
			{
				FTouchContext Context = GroundShot();
				Context.Ball.Position = FVector(900, 0, BallTuning.Radius);
				Context.Ball.Velocity = FVector(-900, 0, 0);
				TestTrue("stops short", EndsUp(Context, BallTuning).X < 1500.0);
			}
		});

		It("goes the way the player is facing when the cursor is on top of the ball", [this]()
		{
			FTouchContext Context = GroundShot();
			Context.AimPoint = Context.Ball.Position;
			const FVector Velocity = TouchSolver::Tackle(Context, Tuning, Ball).Velocity;
			TestTrue("forward", !Velocity.ContainsNaN() && Velocity.X > 100.0);
		});
	});
}

#endif
