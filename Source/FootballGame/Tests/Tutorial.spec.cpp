#include "Core/JustFootballSettings.h"
#include "Match/Tutorial.h"
#include "Match/Venue.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FTutorialSpec, "JustFootball.Tutorial",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FTutorial Tutorial;
END_DEFINE_SPEC(FTutorialSpec)

void FTutorialSpec::Define()
{
	Describe("the lessons", [this]()
	{
		BeforeEach([this]() { Tutorial = FTutorial(); });

		It("go from the ball at their feet to defending to scoring", [this]()
		{
			TestTrue("run first", Tutorial.GetLesson() == ELesson::Run);
			TestTrue("done", Tutorial.Learn(ELesson::Run));
			TestTrue("then a trick", Tutorial.GetLesson() == ELesson::Trick);
			TestTrue("done", Tutorial.Learn(ELesson::Trick));
			TestTrue("then a pass", Tutorial.GetLesson() == ELesson::Pass);
			TestTrue("done", Tutorial.Learn(ELesson::Pass));
			TestTrue("then a tackle", Tutorial.GetLesson() == ELesson::Tackle);
			TestTrue("done", Tutorial.Learn(ELesson::Tackle));
			TestTrue("then a jump", Tutorial.GetLesson() == ELesson::Jump);
			TestTrue("done", Tutorial.Learn(ELesson::Jump));
			TestTrue("then score", Tutorial.GetLesson() == ELesson::Score);
		});

		It("are each only learnt once", [this]()
		{
			Tutorial.Learn(ELesson::Run);
			TestFalse("already knows that", Tutorial.Learn(ELesson::Run));
			TestTrue("still on the trick", Tutorial.GetLesson() == ELesson::Trick);
		});

		It("wait for the one being taught", [this]()
		{
			TestFalse("a trick comes later", Tutorial.Learn(ELesson::Trick));
			TestTrue("still running", Tutorial.GetLesson() == ELesson::Run);
		});

		It("end with the goal, which is up to the match", [this]()
		{
			Tutorial.Learn(ELesson::Run);
			Tutorial.Learn(ELesson::Trick);
			Tutorial.Learn(ELesson::Pass);
			Tutorial.Learn(ELesson::Tackle);
			Tutorial.Learn(ELesson::Jump);
			TestFalse("nothing comes after it", Tutorial.Learn(ELesson::Score));
			TestTrue("still scoring", Tutorial.GetLesson() == ELesson::Score);
		});
	});

	It("is won with one goal, and wastes no time", [this]()
	{
		const FMatchTuning Usual = UJustFootballSettings::Get().Match;
		const FMatchTuning Quick = FTutorial::Hurry(Usual);
		TestEqual("goals", Quick.GoalsToWin(), 1);
		TestTrue("a shorter wait to start", Quick.KickoffDelay < Usual.KickoffDelay);
		TestTrue("and to finish", Quick.CelebrationTime < Usual.CelebrationTime);
	});

	It("puts the ball on the pitch, a run away from the player", [this]()
	{
		const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
		const FVector Ball = FTutorial::BallSpot();
		TestTrue("between the goals", FMath::Abs(Ball.X) < Arena.HalfLength * 0.5);
		TestTrue("between the walls", FMath::Abs(Ball.Y) < Arena.HalfWidth * 0.5);
	});

	It("asks for a pass worth the name, from wherever they are", [this]()
	{
		constexpr double WorthPassing = 290.0;
		constexpr double ShortOfGoal = 400.0;
		const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
		for (const double X : {-0.9, -0.5, 0.0, 0.5, 0.7, 0.9})
		{
			for (const double Y : {-0.9, -0.3, 0.0, 0.3, 0.9})
			{
				const FVector From(X * Arena.HalfLength, Y * Arena.HalfWidth, 0.0);
				const FVector Spot = FTutorial::PassSpot(From, Arena);
				TestTrue("some way off", FVector::Dist2D(From, Spot) > WorthPassing);
				TestTrue("short of the goal", FMath::Abs(Spot.X) < Arena.HalfLength - ShortOfGoal);
				TestTrue("between the walls", FMath::Abs(Spot.Y) < Arena.HalfWidth * 0.5);
			}
		}
	});

	Describe("showing it by itself", [this]()
	{
		const auto Forget = []()
		{
			UTutorialSave::Forget();
			UVenueSave::Forget();
		};
		BeforeEach(Forget);
		AfterEach(Forget);

		It("is for somebody who has never played", [this]()
		{
			TestTrue("needed", UTutorialSave::IsNeeded());
		});

		It("only happens once", [this]()
		{
			UTutorialSave::NoteSeen();
			TestFalse("needed again", UTutorialSave::IsNeeded());
		});

		It("is not for somebody who played before there was one", [this]()
		{
			UVenueSave::Load()->Store();
			TestFalse("needed", UTutorialSave::IsNeeded());
		});
	});
}

#endif
