#include "Ball/BallPhysics.h"
#include "Core/JustFootballSettings.h"
#include "Match/PowerUps.h"
#include "Misc/AutomationTest.h"
#include "Player/Tackling.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FTacklingSpec, "JustFootball.Tackling",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	const UJustFootballSettings& Settings() const { return UJustFootballSettings::Get(); }

	/** Somebody running along +X with the ball on their right foot, and somebody sliding in from this far round them: 0 is head on, 180 from behind. */
	FTackleContext RunningAt(double Pace, double Angle) const
	{
		constexpr double Contact = 110.0;

		FTackleContext Context;
		Context.Ball.Position = FVector(58, 54, 18);
		Context.Victim = FTackled{FVector::ZeroVector, FVector(Pace, 0, 0), Settings().Footballer.BodyRadius};
		Context.Slide = FVector(-1, 0, 0).RotateAngleAxis(Angle, FVector::UpVector);
		Context.Feet = (Context.Ball.Position - Context.Slide * Contact) * FVector(1, 1, 0);
		Context.Speed = 950.0;
		Context.AimPoint = Context.Ball.Position + Context.Slide * 1000.0;
		return Context;
	}

	/** Right behind them, so that they are in the way of the ball. */
	FTackleContext Through(double Pace) const
	{
		FTackleContext Context = RunningAt(Pace, 180.0);
		Context.Feet = FVector(-45, -15, 0);
		Context.Slide = (Context.Ball.Position - Context.Feet).GetSafeNormal2D();
		return Context;
	}

	FTackleResult Solve(const FTackleContext& Context) const
	{
		return Tackling::Solve(Context, Settings().Tackle, Settings().Footballer, FBallTuning(), FArenaTuning());
	}

	static FVector SlidesTo(const FTackleContext& Context, const FTackleResult& Result)
	{
		return Context.Feet + Context.Slide * Context.Speed * Result.SlideOn * 0.5;
	}

	static FVector CarriedTo(const FTackleContext& Context, const FTackleResult& Result)
	{
		return Context.Victim->Feet + Result.Momentum * Result.Stumble * 0.5;
	}

	static FVector BallAfter(const FTackleContext& Context, const FTackleResult& Result, double Seconds, const FBallTuning& Ball = FBallTuning())
	{
		FBallState State = Context.Ball;
		State.Velocity = Result.Ball;
		BallPhysics::Advance(State, Seconds, Ball, FArenaTuning());
		return State.Position;
	}
END_DEFINE_SPEC(FTacklingSpec)

void FTacklingSpec::Define()
{
	Describe("whether somebody is in the way", [this]()
	{
		It("goes by whose side the ball is on", [this]()
		{
			for (const double Angle : {0.0, 45.0, 90.0, 135.0})
			{
				TestFalse(FString::Printf(TEXT("clean from %.0f degrees"), Angle), Solve(RunningAt(620.0, Angle)).bScramble);
			}
			TestTrue("a scramble from right behind", Solve(Through(620.0)).bScramble);
			TestTrue("and from the far side", Solve(RunningAt(620.0, 230.0)).bScramble);
		});

		It("takes nobody to be in the way of a loose ball", [this]()
		{
			FTackleContext Context = Through(0.0);
			Context.Victim.Reset();
			const FTackleResult Result = Solve(Context);
			TestFalse("clean", Result.bScramble);
			TestTrue("nobody to put off balance", Result.Stumble == 0.0 && Result.Momentum.IsZero());
		});
	});

	Describe("a clean one", [this]()
	{
		It("leaves the ball right in front of them as they get up", [this]()
		{
			for (const double Angle : {0.0, 45.0, 90.0, 135.0})
			{
				for (const double Contact : {60.0, 110.0, 135.0})
				{
					FTackleContext Context = RunningAt(620.0, Angle);
					Context.Feet = (Context.Ball.Position - Context.Slide * Contact) * FVector(1, 1, 0);
					const FTackleResult Result = Solve(Context);
					const FVector Gap = BallAfter(Context, Result, Result.SlideOn + Result.Recovery) - SlidesTo(Context, Result);
					TestTrue(FString::Printf(TEXT("in reach from %.0f degrees and %.0f cm: %.0f"), Angle, Contact, Gap.Size2D()), Gap.Size2D() < 90.0);
					TestTrue("not behind them", FVector::DotProduct(Gap, Context.Slide) > 0.0);
				}
			}
		});

		It("lets the cursor turn the ball a little, but not send it back the other way", [this]()
		{
			FTackleContext Context = RunningAt(620.0, 0.0);
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Context.Slide);
			for (const double Sign : {-1.0, 1.0})
			{
				Context.AimPoint = Context.Ball.Position + (Side * Sign - Context.Slide * 3.0) * 1000.0;
				const FTackleResult Result = Solve(Context);
				const FVector Gap = BallAfter(Context, Result, 5.0) - SlidesTo(Context, Result);
				TestTrue("to that side", FVector::DotProduct(Gap, Side * Sign) > 20.0);
				TestTrue("still ahead of them", FVector::DotProduct(Gap, Context.Slide) > 20.0);
			}
		});

		It("carries whoever had it on past, further the faster they were going", [this]()
		{
			const auto Past = [this](double Pace)
			{
				const FTackleContext Context = RunningAt(Pace, 0.0);
				return CarriedTo(Context, Solve(Context)).X;
			};
			TestTrue("a step from close control", Past(Settings().Footballer.CloseControlSpeed) < 130.0);
			const double Jogging = Past(Settings().Footballer.JogSpeed);
			TestTrue("a metre or two from a jog", Jogging > 130.0 && Jogging < 230.0);
			const double Sprinting = Past(Settings().Footballer.SprintSpeed);
			TestTrue("three or four from a sprint", Sprinting > 290.0 && Sprinting < 420.0);
		});

		It("knocks them the way of the slide and off the ball, even from standing", [this]()
		{
			for (const double Angle : {0.0, 45.0, 90.0, 135.0})
			{
				const FTackleContext Context = RunningAt(0.0, Angle);
				const FTackleResult Result = Solve(Context);
				const FVector Knocked = CarriedTo(Context, Result);
				TestTrue(FString::Printf(TEXT("a good step from %.0f degrees: %.0f"), Angle, Knocked.Size2D()), Knocked.Size2D() > 110.0 && Knocked.Size2D() < 220.0);
				TestTrue("along with it", FVector::DotProduct(Knocked, Context.Slide) > -1.0);
				TestTrue("away from the ball", FVector::DotProduct(Knocked, Context.Ball.Position) < 1.0);
			}
		});

		It("gives the tackler longer the faster they were going, and always gets them up first", [this]()
		{
			const FTackleResult Standing = Solve(RunningAt(0.0, 0.0));
			const FTackleResult Sprinting = Solve(RunningAt(900.0, 0.0));
			TestTrue("longer", Sprinting.Stumble > Standing.Stumble + 0.2);
			TestTrue("up first", Standing.SlideOn + Standing.Recovery < Standing.Stumble);
		});

		It("costs somebody tired a little longer on the floor", [this]()
		{
			FTackleContext Context = RunningAt(620.0, 0.0);
			const double Fresh = Solve(Context).Recovery;
			Context.bTired = true;
			TestTrue("longer", Solve(Context).Recovery > Fresh);
		});
	});

	Describe("a scramble", [this]()
	{
		It("puts them both down for as long", [this]()
		{
			const FTackleResult Result = Solve(Through(620.0));
			TestEqual("the same", Result.SlideOn + Result.Recovery, Result.Stumble);
		});

		It("leaves the ball as far from one as from the other", [this]()
		{
			for (const FTackleContext& Context : {Through(0.0), RunningAt(0.0, 230.0)})
			{
				const FTackleResult Result = Solve(Context);
				TestTrue("a scramble", Result.bScramble);
				const FVector Ball = BallAfter(Context, Result, 5.0);
				const double Theirs = FVector::Dist2D(Ball, CarriedTo(Context, Result));
				TestEqual("level", FVector::Dist2D(Ball, SlidesTo(Context, Result)), Theirs, 25.0);
				TestTrue("clear of them both", Theirs > 120.0);
			}
		});

		It("favours the tackler a little if they were sprinting", [this]()
		{
			const FTackleContext Context = Through(900.0);
			const FTackleResult Result = Solve(Context);
			const FVector Ball = BallAfter(Context, Result, Result.Stumble);
			TestTrue("nearer", FVector::Dist2D(Ball, SlidesTo(Context, Result)) < FVector::Dist2D(Ball, CarriedTo(Context, Result)));
		});
	});

	Describe("either", [this]()
	{
		It("never knocks the ball more than a few metres", [this]()
		{
			for (const double Pace : {0.0, 620.0, 900.0, 1440.0})
			{
				for (const FTackleContext& Context : {RunningAt(Pace, 0.0), RunningAt(Pace, 90.0), Through(Pace)})
				{
					TestTrue("not far", FVector::Dist2D(BallAfter(Context, Solve(Context), 10.0), Context.Ball.Position) < 400.0);
				}
			}
		});

		It("never knocks it into a goal, even from right in front of one", [this]()
		{
			FPowerUps PowerUps(1);
			PowerUps.Give(EPowerUp::BeachBall, 0, FPowerUpTuning());
			for (const FBallTuning& Ball : {FBallTuning(), PowerUps.PowersOfBall(FPowerUpTuning()).Apply(FBallTuning())})
			{
				for (const double End : {-1.0, 1.0})
				{
					for (FTackleContext Context : {RunningAt(900.0, 0.0), RunningAt(900.0, 90.0), RunningAt(900.0, 135.0), Through(900.0)})
					{
						const FVector There(End * 1470.0 - Context.Ball.Position.X, -Context.Ball.Position.Y, 0.0);
						Context.Ball.Position += There;
						Context.Ball.Position.Z = Ball.Radius;
						Context.Feet += There;
						Context.Victim->Feet += There;
						Context.AimPoint = FVector(End * 1500.0, 0, 0);
						const FTackleResult Result = Tackling::Solve(Context, Settings().Tackle, Settings().Footballer, Ball, FArenaTuning());
						TestTrue("stays out", FMath::Abs(BallAfter(Context, Result, 10.0, Ball).X) < 1490.0);
					}
				}
			}
		});
	});
}

#endif
