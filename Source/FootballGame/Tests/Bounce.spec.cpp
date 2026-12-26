#include "Misc/AutomationTest.h"
#include "UI/Bounce.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBounceSpec, "JustFootball.Bounce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static constexpr double Step = 1.0 / 120.0;

	/** The lowest and highest something gets to in the first Seconds. */
	static FVector2D Range(TFunctionRef<double(double)> Move, double Seconds = 2.0)
	{
		FVector2D Found(MAX_dbl, -MAX_dbl);
		for (double T = 0.0; T < Seconds; T += Step)
		{
			Found.X = FMath::Min(Found.X, Move(T));
			Found.Y = FMath::Max(Found.Y, Move(T));
		}
		return Found;
	}
END_DEFINE_SPEC(FBounceSpec)

void FBounceSpec::Define()
{
	Describe("moving", [this]()
	{
		It("pops up from nothing, a little too big, and settles", [this]()
		{
			TestEqual("before", Bounce::Pop(-1.0), 0.0);
			TestEqual("at first", Bounce::Pop(0.0), 0.0);
			TestTrue("overshoots", Range(Bounce::Pop).Y > 1.08);
			TestTrue("but not silly", Range(Bounce::Pop).Y < 1.5);
			TestTrue("never inside out", Range(Bounce::Pop).X >= 0.0);
			TestEqual("in the end", Bounce::Pop(1.0), 1.0, 0.01);
		});

		It("drops, and bounces without going through the floor", [this]()
		{
			TestEqual("held up until it is let go", Bounce::Drop(-0.5), 1.0);
			TestEqual("starts at the top", Bounce::Drop(0.0), 1.0);
			TestTrue("never below", Range(Bounce::Drop).X >= 0.0);
			int32 Landings = 0;
			for (double T = Step; T < 2.0; T += Step)
			{
				Landings += Bounce::Drop(T) < Bounce::Drop(T - Step) && Bounce::Drop(T) < Bounce::Drop(T + Step);
			}
			TestTrue("bounces", Landings >= 2);
			TestEqual("in the end", Bounce::Drop(1.0), 0.0, 0.001);
		});

		It("slams in, past where it belongs and back", [this]()
		{
			TestEqual("before", Bounce::Slam(-1.0), 1.0);
			TestEqual("at first", Bounce::Slam(0.0), 1.0);
			TestTrue("goes past", Range(Bounce::Slam).X < -0.01);
			TestEqual("in the end", Bounce::Slam(1.0), 0.0, 0.01);
		});

		It("shakes both ways and stops", [this]()
		{
			const FVector2D Swing = Range([](double T) { return Bounce::Shake(T); });
			TestTrue("one way", Swing.Y > 0.5);
			TestTrue("and the other", Swing.X < -0.3);
			TestEqual("not before", Bounce::Shake(-0.1), 0.0);
			TestEqual("in the end", Bounce::Shake(1.0), 0.0, 0.02);
		});

		It("ramps from 0 to 1 in the time it is given", [this]()
		{
			TestEqual("before", Bounce::Ramp(0.9, 1.0, 0.5), 0.0);
			TestEqual("half way", Bounce::Ramp(1.25, 1.0, 0.5), 0.5, 0.001);
			TestEqual("after", Bounce::Ramp(9.0, 1.0, 0.5), 1.0);
		});
	});

	Describe("chance", [this]()
	{
		It("is the same for the same seed, and spread out over the rest", [this]()
		{
			double Sum = 0.0;
			for (uint32 Seed = 0; Seed < 1000; ++Seed)
			{
				const double Roll = Bounce::Chance(Seed);
				TestEqual("same again", Bounce::Chance(Seed), Roll);
				if (Roll < 0.0 || Roll > 1.0)
				{
					AddError(FString::Printf(TEXT("%f is not from 0 to 1"), Roll));
				}
				Sum += Roll;
			}
			TestEqual("evenly", Sum / 1000.0, 0.5, 0.05);
		});
	});

	Describe("confetti", [this]()
	{
		It("comes from both corners, fills the screen and is gone in the end", [this]()
		{
			constexpr double Width = 2400.0;
			constexpr int32 Bits = 100;
			int32 Left = 0;
			int32 Up = 0;
			int32 Middle = 0;
			for (int32 Index = 0; Index < Bits; ++Index)
			{
				const FVector2D Start = Confetti::Bit(Index, 0.0, Width).At;
				TestTrue("starts off the bottom", Start.Y >= 1080.0);
				Left += Start.X < Width * 0.5;
				double Highest = 1080.0;
				for (double T = 0.0; T < Confetti::Life; T += Step)
				{
					Highest = FMath::Min(Highest, Confetti::Bit(Index, T, Width).At.Y);
				}
				Up += Highest < 540.0;
				Middle += FMath::Abs(Confetti::Bit(Index, 1.5, Width).At.X - Width * 0.5) < Width * 0.25;
				TestTrue("gone", Confetti::Bit(Index, Confetti::Life, Width).At.Y > 1080.0);
			}
			TestEqual("half from each side", Left, Bits / 2);
			TestTrue("most of it gets well up the screen", Up > Bits / 2);
			TestTrue("some of it over the middle", Middle > Bits / 6);
		});

		It("falls as rain that never runs out", [this]()
		{
			for (const double T : {0.0, 0.7, 40.0})
			{
				int32 Showing = 0;
				for (int32 Index = 0; Index < 60; ++Index)
				{
					const FConfettiBit Drop = Confetti::Drop(Index, T, 1920.0);
					Showing += Drop.At.Y > 0.0 && Drop.At.Y < 1080.0;
				}
				TestTrue("raining", Showing > 30);
			}
			const FConfettiBit Before = Confetti::Drop(3, 5.0, 1920.0);
			const FConfettiBit After = Confetti::Drop(3, 5.02, 1920.0);
			TestTrue("downward", After.At.Y > Before.At.Y || After.At.Y < 0.0);
		});
	});

	Describe("since something changed", [this]()
	{
		It("does not make a fuss about how it was to begin with", [this]()
		{
			TSinceChange<int32> Score;
			Score.Watch(3, 0.1);
			TestTrue("a long time ago", Score.GetAge() > 100.0);
		});

		It("starts again whenever it changes, and counts while it does not", [this]()
		{
			TSinceChange<int32> Score;
			Score.Watch(0, 0.1);
			Score.Watch(1, 0.1);
			TestEqual("just now", Score.GetAge(), 0.0);
			Score.Watch(1, 0.25);
			Score.Watch(1, 0.25);
			TestEqual("half a second", Score.GetAge(), 0.5, 0.0001);
			Score.Watch(0, 0.25);
			TestEqual("again", Score.GetAge(), 0.0);
		});

		It("can count from the start", [this]()
		{
			TSinceChange<int32> Phase(0.0);
			Phase.Watch(2, 0.0);
			TestEqual("just now", Phase.GetAge(), 0.0);
		});
	});
}

#endif
