#include "Audio/MenuSound.h"
#include "Misc/AutomationTest.h"
#include "Tests/ScreenLayout.h"
#include "UI/PauseMenu.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPauseMenuSpec, "JustFootball.PauseMenu",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	int32 Resumes = 0;
	int32 Leaves = 0;
	FVolumes Volumes;
	TArray<EMenuSound> Heard;
	FDelegateHandle Listening;
	TSharedPtr<SPauseMenu> Menu;

	void Open(bool bThumbs)
	{
		Resumes = 0;
		Leaves = 0;
		Volumes = {0.5f, 0.5f};
		SAssignNew(Menu, SPauseMenu)
			.Thumbs(bThumbs)
			.Volumes_Lambda([this]() { return Volumes; })
			.OnVolumes_Lambda([this](const FVolumes& Chosen) { Volumes = Chosen; })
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
	BeforeEach([this]()
	{
		Heard.Reset();
		Listening = MenuSound::OnPlayed().AddLambda([this](EMenuSound Sound) { Heard.Add(Sound); });
		Open(false);
	});
	AfterEach([this]()
	{
		MenuSound::OnPlayed().Remove(Listening);
		Menu.Reset();
	});

	It("turns the music and the sounds up and down, one without the other", [this]()
	{
		const FKeyEvent Right(EKeys::Right, FModifierKeysState(), 0, false, 0, 0);
		const FKeyEvent Left(EKeys::Left, FModifierKeysState(), 0, false, 0, 0);
		Menu->GetDial(EVolume::Music)->OnKeyDown(FGeometry(), Right);
		TestTrue("music up", Volumes.Music > 0.5f);
		TestEqual("sounds as they were", Volumes.Sounds, 0.5f);
		Menu->GetDial(EVolume::Sounds)->OnKeyDown(FGeometry(), Left);
		TestTrue("sounds down", Volumes.Sounds < 0.5f);
	});

	It("clicks when a button is pressed", [this]()
	{
		PressEnterOn(EPauseMenuButton::Resume);
		TestTrue("one press", Heard == TArray<EMenuSound>{EMenuSound::Press});
		Heard.Reset();
		PressEnterOn(EPauseMenuButton::MainMenu);
		Press(EKeys::Escape, false);
		TestTrue("another sound for going back", Heard == TArray<EMenuSound>{EMenuSound::Back, EMenuSound::Back});
	});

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

	It("fits a phone even with every button it can have", [this]()
	{
		SAssignNew(Menu, SPauseMenu).Thumbs(true).Online(true).OnLobby_Lambda([]() {});
		for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Menu.ToSharedRef(), FVector2D(2400.0, 1080.0)))
		{
			const FVector2D Start(Shown.Geometry.LocalToAbsolute(FVector2D::ZeroVector));
			const FVector2D End(Shown.Geometry.LocalToAbsolute(Shown.Geometry.GetLocalSize()));
			TestTrue(Shown.Widget->GetType().ToString() + TEXT(" on screen"), Start.Y >= 0.0 && End.Y <= 1080.0);
		}
	});

	It("fits a phone, with buttons big enough for a thumb", [this]()
	{
		Open(true);
		const FVector2D Phone(2400.0, 1080.0);
		TMap<FName, int32> Count;
		for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Menu.ToSharedRef(), Phone))
		{
			if (ScreenLayout::IsForPressing(*Shown.Widget))
			{
				const FName Type = Shown.Widget->GetType();
				++Count.FindOrAdd(Type);
				TestTrue("tall enough", Shown.Geometry.GetLocalSize().Y >= (Type == "SDial" ? 84.0 : 120.0));
				const FVector2D End(Shown.Geometry.LocalToAbsolute(Shown.Geometry.GetLocalSize()));
				TestTrue("on screen", End.X < Phone.X && End.Y < Phone.Y);
			}
		}
		TestEqual("buttons", Count.FindRef("SStickerButton"), 2);
		TestEqual("sliders", Count.FindRef("SDial"), 2);
	});
}

#endif
