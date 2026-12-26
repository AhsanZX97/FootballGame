#include "Misc/AutomationTest.h"
#include "Online/PastMoments.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPastMomentsSpec, "JustFootball.PastMoments",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static constexpr double Frame = 0.1;
	FPastMoments Past;

	/** The player runs along X at 100 cm/s and the ball along Y at 1000. */
	void Run(uint32 First, uint32 Last)
	{
		for (uint32 Number = First; Number <= Last; ++Number)
		{
			FPastMoment Moment;
			Moment.Number = Number;
			Moment.Time = Number * Frame;
			Moment.Player = FVector(100.0 * Moment.Time, 0.0, 0.0);
			Moment.Ball = FVector(0.0, 1000.0 * Moment.Time, 0.0);
			Moment.BallVelocity = FVector(0.0, 1000.0, 0.0);
			Past.Add(Moment);
		}
	}
END_DEFINE_SPEC(FPastMomentsSpec)

void FPastMomentsSpec::Define()
{
	BeforeEach([this]()
	{
		Past = FPastMoments();
		Run(1, 6);
	});

	It("knows when the host's latest news is from", [this]()
	{
		TestNearlyEqual("part way into frame 3", Past.TimeOf(3, 0.04).Get(-1.0), 0.34, 1e-6);
		TestNearlyEqual("the time now", Past.Now(), 0.6, 1e-6);
	});

	It("cannot place news from before it started or that has not happened yet", [this]()
	{
		TestFalse("before", Past.TimeOf(0, 0.0).IsSet());
		TestFalse("never sent", Past.TimeOf(7, 0.0).IsSet());
		Past.Clear();
		TestFalse("after a kickoff", Past.TimeOf(3, 0.0).IsSet());
	});

	It("remembers where everybody was in between frames", [this]()
	{
		const FPastMoment Then = Past.At(0.34);
		TestNearlyEqual("the player", Then.Player.X, 34.0, 1e-3);
		TestNearlyEqual("the ball", Then.Ball.Y, 340.0, 1e-3);
	});

	It("stops at either end of what it remembers", [this]()
	{
		TestNearlyEqual("the first", Past.At(-5.0).Player.X, 10.0, 1e-3);
		TestNearlyEqual("the last", Past.At(5.0).Player.X, 60.0, 1e-3);
	});

	It("treats a correction as if they had always been there", [this]()
	{
		Past.MovePlayer(FVector(0.0, 7.0, 0.0));
		Past.MoveBall(FVector(3.0, 0.0, 0.0));
		TestNearlyEqual("the player", Past.At(0.34).Player.Y, 7.0, 1e-3);
		TestNearlyEqual("the ball", Past.At(0.34).Ball.X, 3.0, 1e-3);
	});

	It("forgets after a while", [this]()
	{
		Run(7, 100);
		TestFalse("long ago", Past.TimeOf(3, 0.0).IsSet());
		TestTrue("just now", Past.TimeOf(98, 0.0).IsSet());
	});

	It("can play the ball again from a moment on, without touching what came before", [this]()
	{
		double Total = 0.0;
		Past.ReplayBall(0.34, [&Total](FPastMoment& Moment, double Elapsed)
		{
			Total += Elapsed;
			Moment.Ball = FVector(Total, 0.0, 0.0);
		});
		TestNearlyEqual("right up to now", Total, 0.6 - 0.34, 1e-6);
		TestNearlyEqual("before it", Past.At(0.3).Ball.Y, 300.0, 1e-3);
		TestNearlyEqual("after it", Past.At(0.6).Ball.X, 0.26, 1e-6);
	});

	Describe("comparing the ball with the host's", [this]()
	{
		It("agrees when it is where it was", [this]()
		{
			TestTrue("same", Past.AgreesOnBall(0.34, FVector(0.0, 345.0, 0.0), FVector(0.0, 990.0, 0.0), Football::NoSeat, false));
		});

		It("allows for the host kicking it a frame sooner or later", [this]()
		{
			FPastMoment Kicked;
			Kicked.Number = 7;
			Kicked.Time = 0.63;
			Kicked.Ball = FVector(0.0, 630.0, 0.0);
			Kicked.BallVelocity = FVector(2000.0, 0.0, 0.0);
			Past.Add(Kicked);
			TestTrue("not kicked yet", Past.AgreesOnBall(0.63, FVector(0.0, 625.0, 0.0), FVector(0.0, 1000.0, 0.0), Football::NoSeat, false));
			TestTrue("already kicked", Past.AgreesOnBall(0.605, FVector(0.0, 630.0, 0.0), FVector(2000.0, 0.0, 0.0), Football::NoSeat, false));
		});

		It("notices when somebody else has kicked it", [this]()
		{
			TestFalse("going the other way", Past.AgreesOnBall(0.34, FVector(0.0, 340.0, 0.0), FVector(0.0, -1500.0, 0.0), Football::NoSeat, false));
			TestFalse("somewhere else", Past.AgreesOnBall(0.34, FVector(200.0, 340.0, 0.0), FVector(0.0, 1000.0, 0.0), Football::NoSeat, false));
			TestFalse("theirs now", Past.AgreesOnBall(0.34, FVector(0.0, 340.0, 0.0), FVector(0.0, 1000.0, 0.0), 0, false));
		});

		It("is less strict about a ball being dribbled, which is never at rest", [this]()
		{
			const FVector Near(0.0, 390.0, 0.0);
			TestFalse("strict", Past.AgreesOnBall(0.34, Near, FVector(0.0, 700.0, 0.0), Football::NoSeat, false));
			TestTrue("dribbled", Past.AgreesOnBall(0.34, Near, FVector(0.0, 700.0, 0.0), Football::NoSeat, true));
		});
	});

	Describe("gliding", [this]()
	{
		It("starts from what was shown and ends where it should be", [this]()
		{
			FGlide Glide;
			Glide.Begin(FVector(50.0, 0.0, 0.0), FVector::ZeroVector);
			TestNearlyEqual("no jump", Glide.Offset.X, 50.0, 1e-6);
			for (int32 Index = 0; Index < 60; ++Index)
			{
				Glide.Tick(1.0 / 60.0);
			}
			TestTrue("arrived", Glide.Offset.Size() < 0.1);
		});

		It("goes straight there when it is a long way", [this]()
		{
			FGlide Glide;
			Glide.Begin(FVector(5000.0, 0.0, 0.0), FVector::ZeroVector);
			TestTrue("at once", Glide.Offset.IsZero());
		});

		It("takes the same time at any frame rate", [this]()
		{
			FGlide Slow;
			FGlide Fast;
			Slow.Begin(FVector(50.0, 0.0, 0.0), FVector::ZeroVector);
			Fast.Begin(FVector(50.0, 0.0, 0.0), FVector::ZeroVector);
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Slow.Tick(1.0 / 30.0);
			}
			for (int32 Index = 0; Index < 12; ++Index)
			{
				Fast.Tick(1.0 / 120.0);
			}
			TestNearlyEqual("the same", Slow.Offset.X, Fast.Offset.X, 1e-6);
		});
	});
}

#endif
