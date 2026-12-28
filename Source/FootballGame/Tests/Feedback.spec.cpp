#include "Community/Feedback.h"
#include "Core/JustFootballSettings.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFeedbackSpec, "JustFootball.Feedback",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FFeedbackTuning Tuning;
	FFeedbackAsk Ask;
	const FDateTime Monday = FDateTime(2026, 12, 28, 18, 0, 0);

	void Play(int32 Matches)
	{
		for (int32 Index = 0; Index < Matches; ++Index)
		{
			Ask.NoteMatch();
		}
	}
	bool IsDue(int32 DaysLater = 0) const { return Ask.IsDue(Monday + FTimespan::FromDays(DaysLater), Tuning); }
END_DEFINE_SPEC(FFeedbackSpec)

void FFeedbackSpec::Define()
{
	BeforeEach([this]()
	{
		Tuning = FFeedbackTuning();
		Ask = FFeedbackAsk();
		UFeedbackSave::Forget();
	});
	AfterEach([]() { UFeedbackSave::Forget(); });

	It("is not asked for until they have played a few matches", [this]()
	{
		TestFalse("before the first", IsDue());
		Play(Tuning.FirstAsk - 1);
		TestFalse("not yet", IsDue());
		Play(1);
		TestTrue("now", IsDue());
	});

	It("is never asked for again once they have sent some", [this]()
	{
		Play(Tuning.FirstAsk);
		Ask.NoteSent();
		TestFalse("not now", IsDue());
		Play(100);
		TestFalse("nor ever", IsDue(100));
	});

	It("leaves somebody alone who did not feel like it, for some matches and some days", [this]()
	{
		Play(Tuning.FirstAsk);
		Ask.NoteAsked(Monday);
		TestFalse("not straight away", IsDue());
		Play(Tuning.MatchesBetween);
		TestFalse("not on the same day, however much they play", IsDue());
		TestTrue("a few days later", IsDue(Tuning.DaysBetween));
	});

	It("waits for the matches as well as the days", [this]()
	{
		Play(Tuning.FirstAsk);
		Ask.NoteAsked(Monday);
		Play(Tuning.MatchesBetween - 1);
		TestFalse("not enough of them", IsDue(30));
		Play(1);
		TestTrue("enough", IsDue(30));
	});

	It("gives up after being ignored a couple of times", [this]()
	{
		Play(Tuning.FirstAsk);
		for (int32 Time = 0; Time < Tuning.MostAsks; ++Time)
		{
			const int32 Later = Time * 10;
			TestTrue("asked", IsDue(Later));
			Ask.NoteAsked(Monday + FTimespan::FromDays(Later));
			Play(Tuning.MatchesBetween);
		}
		TestFalse("never again", IsDue(365));
	});

	It("is kept until it can be sent, and counts as sent", [this]()
	{
		UFeedbackSave::NoteMatch();
		Feedback::Send(EMood::Great, TEXT("  More hats  "));
		const UFeedbackSave* Save = UFeedbackSave::Load();
		TestTrue("sent", Save->Ask.bSent);
		if (TestEqual("waiting", Save->Unsent.Num(), 1))
		{
			TestTrue("what they thought", Save->Unsent[0].Mood == EMood::Great);
			TestEqual("what they said", Save->Unsent[0].Comment, FString(TEXT("More hats")));
			TestEqual("how much they had played", Save->Unsent[0].Matches, 1);
			TestTrue("with something to know it by", Save->Unsent[0].Id.IsValid());
		}
	});

	It("does not pile up on a phone that is never online", [this]()
	{
		for (int32 Index = 0; Index < 30; ++Index)
		{
			Feedback::Send(EMood::Okay, FString::FromInt(Index));
		}
		const TArray<FFeedback>& Unsent = UFeedbackSave::Load()->Unsent;
		TestTrue("only a few", Unsent.Num() <= 10);
		TestEqual("and the newest", Unsent.Last().Comment, FString(TEXT("29")));
	});

	It("is cut short if it goes on forever", [this]()
	{
		Feedback::Send(EMood::Bad, FString::ChrN(5000, TEXT('a')));
		TestEqual("how much is kept", UFeedbackSave::Load()->Unsent[0].Comment.Len(), Feedback::Longest);
	});

	It("fills in the form, whatever is in the comment", [this]()
	{
		FFeedback Written;
		Written.Mood = EMood::Bad;
		Written.Comment = TEXT("50% & more = \u00fcber?");
		Written.Matches = 12;
		Written.Version = 4;
		Written.Device = TEXT("Phone 9");
		TArray<FString> Parts;
		Feedback::ToForm(Written).ParseIntoArray(Parts, TEXT("&"));
		if (!TestEqual("answers", Parts.Num(), 5))
		{
			return;
		}
		for (const FString& Part : Parts)
		{
			TestTrue("each for a question", Part.StartsWith(TEXT("entry.")) && Part.Contains(TEXT("=")));
		}
		const auto Has = [&Parts](const TCHAR* Answer) { return Parts.ContainsByPredicate([Answer](const FString& Part) { return Part.EndsWith(FString(TEXT("=")) + Answer); }); };
		TestTrue("mood", Has(TEXT("Bad")));
		TestTrue("comment", Has(TEXT("50%25%20%26%20more%20%3D%20%C3%BCber%3F")));
		TestTrue("matches", Has(TEXT("12")));
		TestTrue("version", Has(TEXT("4")));
		TestTrue("device", Has(TEXT("Phone%209")));
	});

	It("knows which version of the game it is about", [this]()
	{
		Feedback::Send(EMood::Okay, FString());
		TestTrue("the number Google Play goes by", UFeedbackSave::Load()->Unsent[0].Version > 0);
		TestFalse("and what it runs on", UFeedbackSave::Load()->Unsent[0].Device.IsEmpty());
	});
}

/** Sends an answer for real, so it needs the internet, and there is one more marked as a test in the form. Not part of the logic tests. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFeedbackFormTest, "JustFootball.FeedbackForm.takes an answer from the game",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FFeedbackFormTest::RunTest(const FString&)
{
	FFeedback Written;
	Written.Mood = EMood::Great;
	Written.Comment = TEXT("Automated test, ignore");
	Written.Device = TEXT("Test");
	const TSharedRef<TOptional<bool>> Arrived = MakeShared<TOptional<bool>>();
	Feedback::Post(Written, [Arrived](bool bArrived) { *Arrived = bArrived; });
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([Arrived]() { return Arrived->IsSet(); }, [this]() { AddError(TEXT("no answer")); return true; }, 45.f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Arrived]()
	{
		TestTrue("it arrived", Arrived->Get(false));
		return true;
	}));
	return true;
}

#endif
