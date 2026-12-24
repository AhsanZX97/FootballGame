#include "Misc/AutomationTest.h"
#include "Player/DribbleFoot.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDribbleFootSpec, "JustFootball.DribbleFoot",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FFootballerTuning Tuning;
	const FVector North = FVector(1, 0, 0);
END_DEFINE_SPEC(FDribbleFootSpec)

void FDribbleFootSpec::Define()
{
	It("moves the ball to the foot nearest the cursor", [this]()
	{
		TestEqual("cursor right", DribbleFoot::Choose(DribbleFoot::Left, North, FVector(300, 300, 0)), DribbleFoot::Right);
		TestEqual("cursor left", DribbleFoot::Choose(DribbleFoot::Right, North, FVector(300, -300, 0)), DribbleFoot::Left);
	});

	It("judges left and right from the way the player is running", [this]()
	{
		const FVector South(-1, 0, 0);
		TestEqual("running back", DribbleFoot::Choose(DribbleFoot::Right, South, FVector(-300, 300, 0)), DribbleFoot::Left);
	});

	It("keeps the same foot while the cursor is roughly ahead", [this]()
	{
		TestEqual("slightly left", DribbleFoot::Choose(DribbleFoot::Right, North, FVector(1000, -60, 0)), DribbleFoot::Right);
		TestEqual("slightly right", DribbleFoot::Choose(DribbleFoot::Left, North, FVector(1000, 60, 0)), DribbleFoot::Left);
	});

	It("keeps the same foot when the cursor is on the player", [this]()
	{
		TestEqual("no direction", DribbleFoot::Choose(DribbleFoot::Left, North, FVector::ZeroVector), DribbleFoot::Left);
	});

	It("strikes with the foot nearest the ball", [this]()
	{
		TestEqual("ball on the right", DribbleFoot::ForStrike(DribbleFoot::Left, North, FVector(60, 40, 0)), DribbleFoot::Right);
		TestEqual("ball on the left", DribbleFoot::ForStrike(DribbleFoot::Right, North, FVector(60, -40, 0)), DribbleFoot::Left);
		TestEqual("dead ahead keeps the same foot", DribbleFoot::ForStrike(DribbleFoot::Left, North, FVector(60, 2, 0)), DribbleFoot::Left);
	});

	It("carries the ball in front and clear of the body", [this]()
	{
		const FBallTuning Ball;
		for (const double Foot : {DribbleFoot::Left, DribbleFoot::Right})
		{
			const FVector Spot = DribbleFoot::CarrySpot(FVector(100, 50, 0), North, Foot, Tuning) - FVector(100, 50, 0);
			TestTrue("in front", Spot.X > Tuning.BodyRadius);
			TestTrue("on that foot, most of it showing past the body", Spot.Y * Foot > Tuning.BodyRadius + Ball.Radius * 0.5);
			TestTrue("still within control", Spot.Size2D() < Tuning.ControlRadius);
		}
	});
}

#endif
