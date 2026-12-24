#include "Misc/AutomationTest.h"
#include "Player/CursorAim.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCursorAimSpec, "JustFootball.CursorAim",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FArenaTuning Arena;
	FVector Camera = FVector(-1200, 0, 700);

	FVector PointToward(const FVector& Target) const
	{
		return CursorAim::PointFromRay(Camera, (Target - Camera).GetSafeNormal(), Arena);
	}
END_DEFINE_SPEC(FCursorAimSpec)

void FCursorAimSpec::Define()
{
	It("finds the spot on the pitch under the cursor", [this]()
	{
		const FVector Target(300, 250, 0);
		TestTrue("on target", FVector::Dist(PointToward(Target), Target) < 1.0);
	});

	It("finds the top corner of the goal under the cursor", [this]()
	{
		const FVector Target(Arena.HalfLength, 200, 220);
		TestTrue("on target", FVector::Dist(PointToward(Target), Target) < 1.0);
	});

	It("finds the side wall under the cursor", [this]()
	{
		const FVector Target(400, Arena.HalfWidth, 100);
		TestTrue("on target", FVector::Dist(PointToward(Target), Target) < 1.0);
	});

	It("stays in the cage when the cursor points at the sky", [this]()
	{
		const FVector Point = CursorAim::PointFromRay(Camera, FVector(0.2, 0.1, 1).GetSafeNormal(), Arena);
		TestTrue("inside", FMath::Abs(Point.X) <= Arena.HalfLength && FMath::Abs(Point.Y) <= Arena.HalfWidth && Point.Z >= 0.0 && Point.Z <= Arena.Height);
	});
}

#endif
