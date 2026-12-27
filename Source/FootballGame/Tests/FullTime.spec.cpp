#include "Audio/MenuSound.h"
#include "Misc/AutomationTest.h"
#include "Tests/ScreenLayout.h"
#include "UI/FullTime.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFullTimeSpec, "JustFootball.FullTime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	int32 Rematches = 0;
	int32 Leaves = 0;
	int32 Pauses = 0;
	bool bWaiting = false;
	bool bRivalReady = false;
	TSharedPtr<SFullTime> Screen;

	void Open(bool bThumbs, bool bOnline, const FSimpleDelegate& ToLobby = FSimpleDelegate(), bool bTutorial = false)
	{
		Rematches = Leaves = Pauses = 0;
		bWaiting = bRivalReady = false;
		SAssignNew(Screen, SFullTime)
			.Thumbs(bThumbs)
			.Online(bOnline)
			.Tutorial(bTutorial)
			.Rival(INVTEXT("Alex"))
			.Waiting_Lambda([this]() { return bWaiting; })
			.RivalReady_Lambda([this]() { return bRivalReady; })
			.OnRematch_Lambda([this]() { ++Rematches; })
			.OnLobby(ToLobby)
			.OnLeave_Lambda([this]() { ++Leaves; })
			.OnPause_Lambda([this]() { ++Pauses; });
	}

	void PressEnterOn(EFullTimeButton Button)
	{
		const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
		Screen->GetButton(Button)->OnKeyDown(FGeometry(), Enter);
		Screen->GetButton(Button)->OnKeyUp(FGeometry(), Enter);
	}

	void Press(const FKey& Key, bool bRepeat = false)
	{
		Screen->OnKeyDown(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, bRepeat, 0, 0));
	}

	/** Whether these words can be seen. */
	bool Says(const TCHAR* Words)
	{
		return ScreenLayout::Arrange(Screen.ToSharedRef(), FVector2D(1920.0, 1080.0)).ContainsByPredicate([Words](const FArrangedWidget& Shown)
		{
			return Shown.Widget->GetType() == "STextBlock" && static_cast<const STextBlock&>(*Shown.Widget).GetText().ToString().Contains(Words);
		});
	}

	bool CanPress(EFullTimeButton Button)
	{
		return ScreenLayout::Arrange(Screen.ToSharedRef(), FVector2D(1920.0, 1080.0)).ContainsByPredicate([this, Button](const FArrangedWidget& Shown)
		{
			return Shown.Widget == Screen->GetButton(Button);
		});
	}
END_DEFINE_SPEC(FFullTimeSpec)

void FFullTimeSpec::Define()
{
	BeforeEach([this]() { Open(false, false); });
	AfterEach([this]() { Screen.Reset(); });

	It("plays again when Rematch is pressed, or R", [this]()
	{
		PressEnterOn(EFullTimeButton::Rematch);
		TestEqual("the button", Rematches, 1);
		Press(EKeys::R);
		TestEqual("the key", Rematches, 2);
		TestEqual("and stays", Leaves, 0);
	});

	It("does not take a key that is still held down for an answer", [this]()
	{
		Press(EKeys::R, true);
		Press(EKeys::Escape, true);
		TestEqual("rematches", Rematches, 0);
		TestEqual("pauses", Pauses, 0);
	});

	It("leaves only when that button is pressed", [this]()
	{
		Press(EKeys::Escape);
		Press(EKeys::Android_Back);
		TestEqual("Escape opens the pause menu", Pauses, 2);
		TestEqual("not yet", Leaves, 0);
		PressEnterOn(EFullTimeButton::Leave);
		TestEqual("leaves", Leaves, 1);
	});

	It("says who it is waiting for, and only asks them once", [this]()
	{
		Open(false, true);
		TestTrue("there to press", CanPress(EFullTimeButton::Rematch));
		TestFalse("not waiting yet", Says(TEXT("Waiting for Alex")));
		bWaiting = true;
		TestTrue("waiting", Says(TEXT("Waiting for Alex")));
		TestFalse("nothing left to press", CanPress(EFullTimeButton::Rematch));
		Press(EKeys::R);
		TestEqual("not asked again", Rematches, 0);
	});

	It("passes on that the other player wants another go", [this]()
	{
		Open(false, true);
		TestFalse("not yet", Says(TEXT("Alex wants a rematch")));
		bRivalReady = true;
		TestTrue("asked", Says(TEXT("Alex wants a rematch")));
	});

	It("only offers the lobby to somebody who can go back to one", [this]()
	{
		TestFalse("against the computer", Screen->HasButton(EFullTimeButton::Lobby));
		int32 Returns = 0;
		Open(false, true, FSimpleDelegate::CreateLambda([&Returns]() { ++Returns; }));
		PressEnterOn(EFullTimeButton::Lobby);
		TestEqual("returns", Returns, 1);
	});

	It("goes on to a real match after the tutorial, rather than the same again", [this]()
	{
		TestTrue("usually a rematch", Says(TEXT("Rematch")));
		Open(false, false, FSimpleDelegate(), true);
		TestFalse("not of the tutorial", Says(TEXT("Rematch")));
		TestTrue("play now", Says(TEXT("Play Now")));
		PressEnterOn(EFullTimeButton::Rematch);
		TestEqual("pressed", Rematches, 1);
	});

	It("mentions the key on a computer, and not on a phone", [this]()
	{
		const auto HasKey = [this]()
		{
			return ScreenLayout::Arrange(Screen.ToSharedRef(), FVector2D(1920.0, 1080.0)).ContainsByPredicate([](const FArrangedWidget& Shown)
			{
				return Shown.Widget->GetType() == "STextBlock" && static_cast<const STextBlock&>(*Shown.Widget).GetText().ToString() == TEXT("R");
			});
		};
		TestTrue("computer", HasKey());
		Open(true, false);
		TestFalse("phone", HasKey());
	});

	It("keeps every button on the screen, and big enough for a thumb on a phone", [this]()
	{
		for (const bool bThumbs : {false, true})
		{
			for (const FVector2D& Window : {FVector2D(1920.0, 1080.0), FVector2D(1600.0, 1080.0), FVector2D(2400.0, 1080.0)})
			{
				Open(bThumbs, true, FSimpleDelegate::CreateLambda([]() {}));
				int32 Count = 0;
				for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Screen.ToSharedRef(), Window))
				{
					if (ScreenLayout::IsForPressing(*Shown.Widget))
					{
						++Count;
						TestTrue("on screen", FSlateRect::IsRectangleContained(FSlateRect(0.f, 0.f, Window.X, Window.Y), Shown.Geometry.GetLayoutBoundingRect()));
						TestTrue("tall enough", Shown.Geometry.GetLocalSize().Y >= (bThumbs ? 120.0 : 80.0));
					}
				}
				TestEqual("buttons", Count, 3);
			}
		}
	});
}

#endif
