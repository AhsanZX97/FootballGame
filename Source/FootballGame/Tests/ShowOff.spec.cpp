#include "Misc/AutomationTest.h"
#include "UI/ShowOff.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShowOffSpec, "JustFootball.ShowOff",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static constexpr double Step = 1.0 / 60.0;

	/** Everything there was to do in the next Seconds. */
	static TArray<EShowOffCue> Run(FShowOff& ShowOff, double Seconds, double DeltaTime = Step)
	{
		TArray<EShowOffCue> Cues;
		for (double Time = 0.0; Time < Seconds; Time += DeltaTime)
		{
			if (const EShowOffCue Cue = ShowOff.Tick(DeltaTime); Cue != EShowOffCue::None)
			{
				Cues.Add(Cue);
			}
		}
		return Cues;
	}
END_DEFINE_SPEC(FShowOffSpec)

void FShowOffSpec::Define()
{
	It("stands still at first, so that the menu can settle", [this]()
	{
		FShowOff ShowOff;
		TestEqual("cues", Run(ShowOff, 3.0).Num(), 0);
		TestFalse("busy", ShowOff.IsBusy());
	});

	It("flips and cheers in turn, with a rest in between", [this]()
	{
		FShowOff ShowOff;
		const TArray<EShowOffCue> Cues = Run(ShowOff, 40.0);
		const TArray<EShowOffCue> Expected = {EShowOffCue::TakeOff, EShowOffCue::Land, EShowOffCue::Cheer, EShowOffCue::TakeOff, EShowOffCue::Land, EShowOffCue::Cheer};
		if (TestTrue("a few of each", Cues.Num() >= Expected.Num()))
		{
			TestTrue("in turn", TArray<EShowOffCue>(Cues.GetData(), Expected.Num()) == Expected);
		}
		TestTrue("not all the time", Cues.Num() < 12);
	});

	It("does the same at any frame rate", [this]()
	{
		FShowOff Slow;
		FShowOff Fast;
		TestTrue("cues", Run(Slow, 30.0, 1.0 / 30.0) == Run(Fast, 30.0, 1.0 / 120.0));
	});

	It("starts at once when tapped, but never in the middle of a flip", [this]()
	{
		FShowOff ShowOff;
		TestTrue("tapped", ShowOff.Poke());
		TestTrue("busy", ShowOff.IsBusy());
		Run(ShowOff, 0.4);
		TestTrue("off the ground", ShowOff.IsInAir());
		TestFalse("tapped again", ShowOff.Poke());
		TestTrue("lands as it would have", Run(ShowOff, 1.0) == TArray<EShowOffCue>{EShowOffCue::Land});
	});

	It("cuts a cheer short for a tap, once there has been some of it", [this]()
	{
		FShowOff ShowOff;
		ShowOff.Poke();
		Run(ShowOff, 2.0);
		TestTrue("now they cheer", ShowOff.Poke() && Run(ShowOff, 0.1) == TArray<EShowOffCue>{EShowOffCue::Cheer});
		TestFalse("not straight away", ShowOff.Poke());
		Run(ShowOff, 1.0);
		TestTrue("but soon", ShowOff.Poke());
		TestTrue("and they flip", Run(ShowOff, 0.5) == TArray<EShowOffCue>{EShowOffCue::TakeOff});
	});

	It("crouches, goes up and comes down again", [this]()
	{
		FShowOff ShowOff;
		TestEqual("on the ground", ShowOff.GetHeight(), 0.0);
		TestFalse("standing", ShowOff.GetCrouch().IsSet());
		ShowOff.Poke();
		ShowOff.Tick(Step);
		TestTrue("crouching first", ShowOff.GetCrouch().IsSet());
		TestEqual("with their feet on the ground", ShowOff.GetHeight(), 0.0);

		double Highest = 0.0;
		for (double Time = 0.0; Time < 2.0; Time += Step)
		{
			ShowOff.Tick(Step);
			TestTrue("never below the pitch", ShowOff.GetHeight() >= 0.0);
			Highest = FMath::Max(Highest, ShowOff.GetHeight());
		}
		TestTrue("well off the ground", Highest > 30.0);
		TestEqual("back on it", ShowOff.GetHeight(), 0.0);
		TestFalse("done", ShowOff.IsBusy());
	});

	It("stops at once for the locker", [this]()
	{
		FShowOff ShowOff;
		ShowOff.Poke();
		Run(ShowOff, 0.5);
		ShowOff.Stop();
		TestFalse("busy", ShowOff.IsBusy());
		TestEqual("on the ground", ShowOff.GetHeight(), 0.0);
	});
}

#endif
