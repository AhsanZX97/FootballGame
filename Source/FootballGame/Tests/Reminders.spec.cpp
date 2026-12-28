#include "Community/Reminders.h"
#include "Core/JustFootballSettings.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FRemindersSpec, "JustFootball.Reminders",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FReminderTuning Tuning;
	const FDateTime Afternoon = FDateTime(2026, 12, 28, 16, 45, 12);

	/** The hour and minute of the first one, for somebody who last played then. */
	FTimespan TimeAfter(int32 Hour, int32 Minute) const
	{
		return Reminders::Plan(FDateTime(2026, 12, 28, Hour, Minute), Tuning, 100)[0].When.GetTimeOfDay();
	}
END_DEFINE_SPEC(FRemindersSpec)

void FRemindersSpec::Define()
{
	BeforeEach([this]() { Tuning = FReminderTuning(); });

	It("come once a day, from the day after they played", [this]()
	{
		const TArray<FReminder> Plan = Reminders::Plan(Afternoon, Tuning, 100);
		if (!TestEqual("how many", Plan.Num(), Tuning.Days))
		{
			return;
		}
		for (int32 Index = 0; Index < Plan.Num(); ++Index)
		{
			TestTrue("one a day", Plan[Index].When.GetDate() == Afternoon.GetDate() + FTimespan::FromDays(Index + 1));
		}
	});

	It("come at the time of day they last played", [this]()
	{
		TestTrue("in the afternoon", TimeAfter(16, 45) == FTimespan(16, 45, 0));
	});

	It("never come at night", [this]()
	{
		TestTrue("after a late one", TimeAfter(23, 50) == FTimespan(Tuning.Latest, 0, 0));
		TestTrue("after midnight", TimeAfter(0, 10) == FTimespan(Tuning.Earliest, 0, 0));
		TestTrue("after an early one", TimeAfter(6, 30) == FTimespan(Tuning.Earliest, 0, 0));
	});

	It("always have something to say, and not the same as the day before", [this]()
	{
		const TArray<FReminder> Plan = Reminders::Plan(Afternoon, Tuning, 100);
		for (int32 Index = 0; Index < Plan.Num(); ++Index)
		{
			TestFalse("a title", Plan[Index].Title.IsEmpty());
			TestFalse("and a line", Plan[Index].Body.IsEmpty());
			TestFalse("with everything filled in", (Plan[Index].Title.ToString() + Plan[Index].Body.ToString()).Contains(TEXT("{")));
			TestTrue("another one than yesterday", Index == 0 || !Plan[Index].Title.EqualTo(Plan[Index - 1].Title));
		}
	});

	It("say something else each day to somebody who plays every day", [this]()
	{
		const FText Today = Reminders::Plan(Afternoon, Tuning, 100)[0].Title;
		const FText Tomorrow = Reminders::Plan(Afternoon + FTimespan::FromDays(1), Tuning, 100)[0].Title;
		TestFalse("not the same first one", Today.EqualTo(Tomorrow));
	});

	It("promise what the first win really pays", [this]()
	{
		int32 Promises = 0;
		for (const FReminder& Reminder : Reminders::Plan(Afternoon, Tuning, 275))
		{
			Promises += (Reminder.Title.ToString() + Reminder.Body.ToString()).Contains(TEXT("275"));
		}
		TestTrue("some mention it", Promises > 0);
	});

	It("can be turned off in the settings", [this]()
	{
		Tuning.Days = 0;
		TestEqual("none", Reminders::Plan(Afternoon, Tuning, 100).Num(), 0);
	});

	It("are wanted until somebody says otherwise, and that is remembered", [this]()
	{
		UReminderSave::Forget();
		TestTrue("wanted", UReminderSave::Load()->bWanted);
		TestFalse("not asked yet", UReminderSave::Load()->bAsked);
		UReminderSave* Save = UReminderSave::Load();
		Save->bWanted = false;
		Save->bAsked = true;
		TestTrue("saved", Save->Store());
		TestFalse("not wanted", UReminderSave::Load()->bWanted);
		TestTrue("asked", UReminderSave::Load()->bAsked);
		UReminderSave::Forget();
	});
}

#endif
