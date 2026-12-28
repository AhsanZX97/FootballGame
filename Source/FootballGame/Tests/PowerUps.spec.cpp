#include "Match/PowerUps.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPowerUpsSpec, "JustFootball.PowerUps",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FPowerUpTuning Tuning;
	FArenaTuning Arena;
	FFootballerTuning Body;
	FTouchTuning Touch;
	FBallTuning Ball;
	const TArray<FVector> Players = {FVector(-400, 0, 0), FVector(900, 0, 0)};

	// By seat.
	static constexpr int32 Home = 0;
	static constexpr int32 Away = 1;
	static constexpr int32 HomeMate = 2;
	static constexpr int32 AwayMate = 3;

	void Wait(FPowerUps& PowerUps, double Seconds) const
	{
		constexpr double Frame = 1.0 / 60.0;
		for (double Time = 0.0; Time < Seconds; Time += Frame)
		{
			PowerUps.Tick(Frame, Tuning, Arena, Players);
		}
	}

	FPlayerPowers PowersWith(EPowerUp Kind, int32 Of) const
	{
		FPowerUps PowerUps(1);
		PowerUps.Give(Kind, Home, Tuning);
		return PowerUps.PowersOf(Of, Tuning);
	}
END_DEFINE_SPEC(FPowerUpsSpec)

void FPowerUpsSpec::Define()
{
	Describe("Appearing", [this]()
	{
		It("keeps the pitch clear at first, then drops one", [this]()
		{
			FPowerUps PowerUps(1);
			Wait(PowerUps, Tuning.FirstDelay * 0.5);
			TestEqual("nothing yet", PowerUps.GetDrops().Num(), 0);
			Wait(PowerUps, Tuning.FirstDelay);
			TestEqual("one", PowerUps.GetDrops().Num(), 1);
		});

		It("leaves a different gap before each one, within the limits", [this]()
		{
			constexpr double Frame = 1.0 / 60.0;
			constexpr int32 Gaps = 200;
			FPowerUps PowerUps(1);
			Wait(PowerUps, Tuning.FirstDelay + 0.1);

			int32 LastId = PowerUps.GetDrops().Last().Id;
			double Gap = 0.0;
			double Shortest = TNumericLimits<double>::Max();
			double Longest = 0.0;
			for (int32 Seen = 0; Seen < Gaps && Gap <= Tuning.MaxInterval + 1.0;)
			{
				PowerUps.Tick(Frame, Tuning, Arena, Players);
				Gap += Frame;
				if (!PowerUps.GetDrops().IsEmpty() && PowerUps.GetDrops().Last().Id != LastId)
				{
					LastId = PowerUps.GetDrops().Last().Id;
					Shortest = FMath::Min(Shortest, Gap);
					Longest = FMath::Max(Longest, Gap);
					Gap = 0.0;
					++Seen;
				}
			}
			const double Spread = Tuning.MaxInterval - Tuning.MinInterval;
			TestTrue("never too soon", Shortest >= Tuning.MinInterval - 0.2);
			TestTrue("never too late", Longest <= Tuning.MaxInterval + 0.2 && Gap <= Tuning.MaxInterval + 0.2);
			TestTrue("sometimes soon", Shortest < Tuning.MinInterval + Spread * 0.2);
			TestTrue("sometimes late", Longest > Tuning.MaxInterval - Spread * 0.2);
		});

		It("rarely has two waiting at once, even when nobody takes any", [this]()
		{
			constexpr double Frame = 1.0 / 60.0;
			constexpr int32 Frames = 60 * 60 * 30;
			FPowerUps PowerUps(1);
			int32 WithTwo = 0;
			for (int32 Index = 0; Index < Frames; ++Index)
			{
				PowerUps.Tick(Frame, Tuning, Arena, Players);
				WithTwo += PowerUps.GetDrops().Num() == 2 ? 1 : 0;
				if (!TestTrue("within the limit", PowerUps.GetDrops().Num() <= Tuning.MaxWaiting))
				{
					return;
				}
			}
			TestTrue("it happens", WithTwo > 0);
			TestTrue("but rarely", WithTwo < Frames / 20);
		});

		It("takes away one that nobody wants", [this]()
		{
			FPowerUps PowerUps(1);
			PowerUps.Drop(EPowerUp::Giant, FVector::ZeroVector);
			PowerUps.WearOff(1.0, Tuning);
			TestEqual("getting older", PowerUps.GetDrops()[0].Age, 1.0);
			PowerUps.WearOff(Tuning.Lifetime, Tuning);
			TestEqual("gone", PowerUps.GetDrops().Num(), 0);
		});

		It("drops them on the pitch, out of everyone's immediate reach", [this]()
		{
			for (int32 Seed = 0; Seed < 40; ++Seed)
			{
				FPowerUps PowerUps(Seed);
				Wait(PowerUps, Tuning.FirstDelay + 0.1);
				if (!TestEqual("dropped", PowerUps.GetDrops().Num(), 1))
				{
					return;
				}
				const FVector At = PowerUps.GetDrops()[0].Location;
				TestTrue("inside the lines", FMath::Abs(At.X) < Arena.HalfLength - 200.0 && FMath::Abs(At.Y) < Arena.HalfWidth - 100.0);
				for (const FVector& Player : Players)
				{
					TestTrue("a run away", FVector::Dist2D(At, Player) >= Tuning.KeepAway);
				}
			}
		});

		It("shows every kind before repeating one", [this]()
		{
			FPowerUps PowerUps(5);
			TSet<EPowerUp> Seen;
			for (int32 Index = 0; Index < Football::PowerUpCount; ++Index)
			{
				Wait(PowerUps, Tuning.FirstDelay + 0.1);
				if (!TestTrue("dropped", PowerUps.GetDrops().Num() > 0))
				{
					return;
				}
				Seen.Add(PowerUps.GetDrops()[0].Kind);
				PowerUps.Clear();
			}
			TestEqual("all different", Seen.Num(), Football::PowerUpCount);
		});
	});

	Describe("Holding", [this]()
	{
		It("can only be taken once", [this]()
		{
			FPowerUps PowerUps(1);
			const int32 Id = PowerUps.Drop(EPowerUp::Turbo, FVector::ZeroVector);
			TestTrue("first", PowerUps.Take(Id, Home, Tuning));
			TestFalse("second", PowerUps.Take(Id, Away, Tuning));
			TestTrue("home is fast", PowerUps.PowersOf(Home, Tuning).Speed > 1.0);
			TestEqual("away is not", PowerUps.PowersOf(Away, Tuning).Speed, 1.0);
		});

		It("wears off", [this]()
		{
			FPowerUps PowerUps(1);
			PowerUps.Give(EPowerUp::Turbo, Home, Tuning);
			Wait(PowerUps, Tuning.DurationOf(EPowerUp::Turbo) + 0.1);
			TestEqual("nothing active", PowerUps.GetActive().Num(), 0);
			TestEqual("back to normal", PowerUps.PowersOf(Home, Tuning).Speed, 1.0);
		});

		It("starts the clock again rather than doubling up", [this]()
		{
			FPowerUps PowerUps(1);
			PowerUps.Give(EPowerUp::Giant, Home, Tuning);
			Wait(PowerUps, 2.0);
			PowerUps.Give(EPowerUp::Giant, Home, Tuning);
			TestEqual("still one", PowerUps.GetActive().Num(), 1);
			TestEqual("same size", PowerUps.PowersOf(Home, Tuning).Size, static_cast<double>(Tuning.GiantSize));
			TestEqual("full time", PowerUps.GetActive()[0].TimeLeft, Tuning.DurationOf(EPowerUp::Giant));
		});

		It("stacks different ones", [this]()
		{
			FPowerUps PowerUps(1);
			PowerUps.Give(EPowerUp::Giant, Home, Tuning);
			PowerUps.Give(EPowerUp::Turbo, Home, Tuning);
			const FPlayerPowers Powers = PowerUps.PowersOf(Home, Tuning);
			TestTrue("big and fast", Powers.Size > 1.0 && Powers.Speed > 1.0);
		});

		It("clears everything for a kickoff", [this]()
		{
			FPowerUps PowerUps(1);
			PowerUps.Drop(EPowerUp::Turbo, FVector::ZeroVector);
			PowerUps.Give(EPowerUp::Giant, Home, Tuning);
			PowerUps.Clear();
			TestEqual("pitch", PowerUps.GetDrops().Num(), 0);
			TestEqual("players", PowerUps.GetActive().Num(), 0);
		});
	});

	Describe("Effects", [this]()
	{
		It("aims curses at the rival and boosts at the finder", [this]()
		{
			TestTrue("freeze", PowersWith(EPowerUp::Freeze, Away).bIced && !PowersWith(EPowerUp::Freeze, Home).bIced);
			TestTrue("shrink", PowersWith(EPowerUp::Shrink, Away).Size < 1.0 && PowersWith(EPowerUp::Shrink, Home).Size == 1.0);
			TestTrue("fire", PowersWith(EPowerUp::Fireball, Home).bFire && !PowersWith(EPowerUp::Fireball, Away).bFire);
			TestTrue("magnet", PowersWith(EPowerUp::Magnet, Home).bMagnet && !PowersWith(EPowerUp::Magnet, Away).bMagnet);
		});

		It("keeps the good ones to whoever finds them, and gets both rivals with the bad ones", [this]()
		{
			TestTrue("the finder is big", PowersWith(EPowerUp::Giant, Home).Size > 1.0);
			TestEqual("a teammate is not", PowersWith(EPowerUp::Giant, HomeMate).Size, 1.0);
			TestTrue("both rivals freeze", PowersWith(EPowerUp::Freeze, Away).bIced && PowersWith(EPowerUp::Freeze, AwayMate).bIced);
			TestFalse("a teammate does not", PowersWith(EPowerUp::Freeze, HomeMate).bIced);
			TestTrue("everybody is dizzy", PowersWith(EPowerUp::Dizzy, HomeMate).bDizzy && PowersWith(EPowerUp::Dizzy, AwayMate).bDizzy);
		});

		It("does not shrink a team twice when both of its rivals find a shrink", [this]()
		{
			FPowerUps PowerUps(1);
			PowerUps.Give(EPowerUp::Shrink, Home, Tuning);
			PowerUps.Give(EPowerUp::Shrink, HomeMate, Tuning);
			TestEqual("one at a time", PowerUps.GetActive().Num(), 1);
			PowerUps.Give(EPowerUp::Giant, Home, Tuning);
			PowerUps.Give(EPowerUp::Giant, HomeMate, Tuning);
			TestEqual("but two can be giants", PowerUps.GetActive().Num(), 3);
		});

		It("freezes the ball along with the rival, so that nobody gets a free goal", [this]()
		{
			FPowerUps PowerUps(1);
			TestFalse("not until somebody takes it", PowerUps.PowersOfBall(Tuning).bIced);
			PowerUps.Give(EPowerUp::Freeze, Home, Tuning);
			TestTrue("frozen", PowerUps.PowersOfBall(Tuning).bIced);
			Wait(PowerUps, Tuning.FreezeTime - 0.1);
			TestTrue("as long as the rival is", PowerUps.PowersOfBall(Tuning).bIced && PowerUps.PowersOf(Away, Tuning).bIced);
			Wait(PowerUps, 0.2);
			TestFalse("and they thaw together", PowerUps.PowersOfBall(Tuning).bIced || PowerUps.PowersOf(Away, Tuning).bIced);
		});

		It("makes both players dizzy, whoever took it", [this]()
		{
			TestTrue("the rival", PowersWith(EPowerUp::Dizzy, Away).bDizzy);
			TestTrue("and the finder", PowersWith(EPowerUp::Dizzy, Home).bDizzy);
		});

		It("floats both players in moon gravity", [this]()
		{
			TestTrue("home", PowersWith(EPowerUp::MoonGravity, Home).Gravity < 1.0);
			TestTrue("away", PowersWith(EPowerUp::MoonGravity, Away).Gravity < 1.0);
		});

		It("leaves a player with no powers exactly as tuned", [this]()
		{
			const FFootballerTuning Same = FPlayerPowers().Apply(Body, 0.0);
			TestEqual("speed", Same.SprintSpeed, Body.SprintSpeed);
			TestEqual("reach", Same.StrikeReach, Body.StrikeReach);
			TestEqual("shot", FPlayerPowers().Apply(Touch).MaxShotSpeed, Touch.MaxShotSpeed);
			TestEqual("ball", FBallPowers().Apply(Ball).Radius, Ball.Radius);
		});

		It("gives a giant a longer reach and a harder shot", [this]()
		{
			const FPlayerPowers Giant = PowersWith(EPowerUp::Giant, Home);
			TestTrue("reach", Giant.Apply(Body, 0.0).StrikeReach > Body.StrikeReach * 1.5f);
			TestTrue("body", Giant.Apply(Body, 0.0).BodyRadius > Body.BodyRadius * 1.5f);
			TestTrue("shot", Giant.Apply(Touch).MaxShotSpeed > Touch.MaxShotSpeed);
			TestTrue("still meets the ball with a boot", Giant.Apply(Touch).VolleyHeight > Touch.VolleyHeight);
		});

		It("never tires a player on turbo", [this]()
		{
			const FFootballerTuning Fast = PowersWith(EPowerUp::Turbo, Home).Apply(Body, 0.0);
			TestTrue("fast", Fast.SprintSpeed > Body.SprintSpeed * 1.4f);
			TestEqual("no drain", Fast.SprintDrain, 0.f);
			TestTrue("keeps hold of the ball", Fast.SprintDribbleGrip > Body.SprintDribbleGrip);
		});

		It("hits a fireball harder than any normal shot can go", [this]()
		{
			const FTouchTuning Hot = PowersWith(EPowerUp::Fireball, Home).Apply(Touch);
			TestTrue("harder", Hot.MaxShotSpeed > Touch.MaxShotSpeed * 1.3f);
			TestTrue("higher cap", Hot.SpeedCap > Touch.SpeedCap);
		});

		It("blows the ball up without it outgrowing the goal", [this]()
		{
			FPowerUps PowerUps(1);
			PowerUps.Give(EPowerUp::BeachBall, Home, Tuning);
			const FBallTuning Big = PowerUps.PowersOfBall(Tuning).Apply(Ball);
			TestTrue("big", Big.Radius > Ball.Radius * 2.f);
			TestTrue("bouncy", Big.GroundRestitution > Ball.GroundRestitution && Big.WallRestitution > Ball.WallRestitution);
			TestTrue("never gains speed from a bounce", Big.GroundRestitution < 1.f && Big.WallRestitution < 1.f);
			TestTrue("fits in the net", Big.Radius * 2.f < Arena.GoalDepth);
		});

		It("makes room at a player's feet for a big ball", [this]()
		{
			TestTrue("carried further out", FPlayerPowers().Apply(Body, 30.0).DribbleDistance > Body.DribbleDistance);
			TestTrue("still in reach", FPlayerPowers().Apply(Body, 30.0).StrikeReach > Body.StrikeReach);
		});
	});

	Describe("Tramples", [this]()
	{
		It("lets the big flatten the small, and nobody else", [this]()
		{
			TestTrue("giant on normal", PowerUps::Tramples(Tuning.GiantSize, 1.0, Tuning));
			TestTrue("normal on tiny", PowerUps::Tramples(1.0, Tuning.ShrinkSize, Tuning));
			TestFalse("equals", PowerUps::Tramples(1.0, 1.0, Tuning));
			TestFalse("tiny on giant", PowerUps::Tramples(Tuning.ShrinkSize, Tuning.GiantSize, Tuning));
		});
	});
}

#endif
