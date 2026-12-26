#include "LoadingBar.h"
#include "Misc/AutomationTest.h"
#include "MoviePlayer.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FLoadingBarSpec, "JustFootball.LoadingBar",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FLoadingBar Bar;

	void Wait(double Seconds, int32 FramesPerSecond = 60)
	{
		for (int32 Frame = 0; Frame < FMath::RoundToInt32(Seconds * FramesPerSecond); ++Frame)
		{
			Bar.Advance(1.0 / FramesPerSecond);
		}
	}
END_DEFINE_SPEC(FLoadingBarSpec)

void FLoadingBarSpec::Define()
{
	BeforeEach([this]() { Bar = FLoadingBar(); });

	It("starts empty", [this]()
	{
		TestEqual("shown", Bar.GetShown(), 0.0);
	});

	It("glides to a step once it has been reached", [this]()
	{
		Bar.Reach(0.5, 0.5);
		Bar.Advance(1.0 / 60.0);
		TestTrue("does not jump there", Bar.GetShown() < 0.25);
		Wait(1.0);
		TestEqual("gets there", Bar.GetShown(), 0.5);
	});

	It("keeps creeping during a long step, but never gets to the next one", [this]()
	{
		Bar.Reach(0.2, 0.6);
		Wait(2.0);
		const double Before = Bar.GetShown();
		Wait(1.0);
		TestTrue("still moving", Bar.GetShown() > Before + 0.01);
		Wait(120.0);
		TestTrue("short of the next step", Bar.GetShown() < 0.6);
	});

	It("never goes back", [this]()
	{
		Bar.Reach(0.6, 0.6);
		Wait(1.0);
		Bar.Reach(0.3, 0.4);
		Wait(1.0);
		TestEqual("shown", Bar.GetShown(), 0.6);
	});

	It("is full soon after the loading is over", [this]()
	{
		Bar.Reach(0.1, 0.4);
		Wait(0.2);
		Bar.Reach(1.0, 1.0);
		Wait(0.5);
		TestEqual("shown", Bar.GetShown(), 1.0);
	});

	It("copes with one very long frame", [this]()
	{
		Bar.Reach(0.2, 0.7);
		Bar.Advance(30.0);
		TestTrue("past the step it has reached", Bar.GetShown() >= 0.2);
		TestTrue("short of the next one", Bar.GetShown() < 0.7);
	});

	It("moves as fast at any frame rate", [this]()
	{
		const auto ShownAfter = [this](int32 FramesPerSecond)
		{
			Bar = FLoadingBar();
			Bar.Reach(0.3, 0.8);
			Wait(1.5, FramesPerSecond);
			return Bar.GetShown();
		};
		TestEqual("30 against 120", ShownAfter(30), ShownAfter(120), 0.01);
	});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayLoadingTest, "JustFootball.Play.shows the loading screen while a match opens",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayLoadingTest::RunTest(const FString&)
{
	const TSharedRef<int32> Shown = MakeShared<int32>(0);
	const TSharedRef<int32> Gone = MakeShared<int32>(0);
	const FDelegateHandle Starting = GetMoviePlayer()->OnMoviePlaybackStarted().AddLambda([Shown]() { ++*Shown; });
	const FDelegateHandle Finishing = GetMoviePlayer()->OnMoviePlaybackFinished().AddLambda([Gone]() { ++*Gone; });

	AutomationOpenMap(TEXT("/Game/Maps/Arena1v1?game=Match?NoPowerUps"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Shown, Gone, Starting, Finishing]()
	{
		GetMoviePlayer()->OnMoviePlaybackStarted().Remove(Starting);
		GetMoviePlayer()->OnMoviePlaybackFinished().Remove(Finishing);
		TestEqual("times shown", *Shown, 1);
		TestEqual("times taken away", *Gone, 1);
		return true;
	}));
	return true;
}

#endif
