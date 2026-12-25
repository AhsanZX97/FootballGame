#include "Misc/AutomationTest.h"
#include "Tests/ScreenLayout.h"
#include "UI/PauseMenu.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPauseMenuSpec, "JustFootball.PauseMenu",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	int32 Resumes = 0;
	int32 Leaves = 0;
	TSharedPtr<SPauseMenu> Menu;

	void Open(bool bThumbs)
	{
		Resumes = 0;
		Leaves = 0;
		SAssignNew(Menu, SPauseMenu)
			.Thumbs(bThumbs)
			.OnResume_Lambda([this]() { ++Resumes; })
			.OnMainMenu_Lambda([this]() { ++Leaves; });
	}

	void PressEnterOn(EPauseMenuButton Button)
	{
		const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
		Menu->GetButton(Button)->OnKeyDown(FGeometry(), Enter);
		Menu->GetButton(Button)->OnKeyUp(FGeometry(), Enter);
	}

	void Press(const FKey& Key, bool bRepeat)
	{
		Menu->OnKeyDown(FGeometry(), FKeyEvent(Key, FModifierKeysState(), 0, bRepeat, 0, 0));
	}
END_DEFINE_SPEC(FPauseMenuSpec)

void FPauseMenuSpec::Define()
{
	BeforeEach([this]() { Open(false); });
	AfterEach([this]() { Menu.Reset(); });

	It("carries on when Keep Playing is pressed", [this]()
	{
		PressEnterOn(EPauseMenuButton::Resume);
		TestEqual("resumes", Resumes, 1);
		TestEqual("leaves", Leaves, 0);
	});

	It("leaves when Main Menu is pressed", [this]()
	{
		PressEnterOn(EPauseMenuButton::MainMenu);
		TestEqual("resumes", Resumes, 0);
		TestEqual("leaves", Leaves, 1);
	});

	It("carries on when Escape or the phone's back button is pressed, and never leaves", [this]()
	{
		Press(EKeys::Escape, false);
		Press(EKeys::Android_Back, false);
		TestEqual("resumes", Resumes, 2);
		TestEqual("leaves", Leaves, 0);
	});

	It("stays open while the key that opened it is still held", [this]()
	{
		Press(EKeys::Escape, true);
		TestEqual("resumes", Resumes, 0);
	});

	It("only offers the lobby to somebody who can go back to one", [this]()
	{
		TestFalse("against the computer", Menu->HasButton(EPauseMenuButton::Lobby));
		int32 Returns = 0;
		SAssignNew(Menu, SPauseMenu).Online(true).OnLobby_Lambda([&Returns]() { ++Returns; });
		PressEnterOn(EPauseMenuButton::Lobby);
		TestEqual("returns", Returns, 1);
	});

	It("fits a phone, with buttons big enough for a thumb", [this]()
	{
		Open(true);
		const FVector2D Phone(2400.0, 1080.0);
		int32 Count = 0;
		for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Menu.ToSharedRef(), Phone))
		{
			if (ScreenLayout::IsForPressing(*Shown.Widget))
			{
				++Count;
				TestTrue("tall enough", Shown.Geometry.GetLocalSize().Y >= 120.0);
				const FVector2D End(Shown.Geometry.LocalToAbsolute(Shown.Geometry.GetLocalSize()));
				TestTrue("on screen", End.X < Phone.X && End.Y < Phone.Y);
			}
		}
		TestEqual("buttons", Count, 2);
	});
}

#endif
