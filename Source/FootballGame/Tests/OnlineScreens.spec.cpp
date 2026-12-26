#include "Framework/Application/SlateApplication.h"
#include "Misc/AutomationTest.h"
#include "Tests/ScreenLayout.h"
#include "UI/LobbyScreen.h"
#include "UI/Versus.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace OnlineScreensTest
{
	void PressEnterOn(const TSharedPtr<SWidget>& Button)
	{
		const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
		Button->OnKeyDown(FGeometry(), Enter);
		Button->OnKeyUp(FGeometry(), Enter);
	}

	FKeyEvent Escape()
	{
		return FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0);
	}

	void Type(const TSharedPtr<SWidget>& Box, const TCHAR* Text)
	{
		StaticCastSharedPtr<SEditableTextBox>(Box)->SetText(FText::FromString(Text));
	}

	FFoundLobby MakeLobby(const TCHAR* Name, const TCHAR* Address, bool bLocked)
	{
		FFoundLobby Lobby;
		Lobby.Settings.Name = Name;
		Lobby.Settings.bLocked = bLocked;
		Lobby.Host = TEXT("Sam");
		Lobby.Address = Address;
		return Lobby;
	}

	/** Everything written on the screen. */
	FString Read(const TSharedRef<SWidget>& Screen)
	{
		FString All;
		for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Screen, FVector2D(1920.0, 1080.0)))
		{
			if (Shown.Widget->GetType() == "STextBlock")
			{
				All += static_cast<const STextBlock&>(*Shown.Widget).GetText().ToString() + TEXT("\n");
			}
		}
		return All;
	}

	/** As wide as a name can be. Those are allowed to be cut short, as long as nothing else suffers. */
	const FString LongName(TEXT("WWWWWWWWWWWWWWWWWW"));

	/** Complains about anything too small to press or read, or off the edge of the window. */
	void CheckFit(FAutomationTestBase& Test, const TSharedRef<SWidget>& Screen, const FVector2D& Window, bool bThumbs)
	{
		constexpr double SmallestButton = 78.0;
		constexpr float SmallestWords = 21.f;
		const FSlateRect Whole(0.f, 0.f, Window.X, Window.Y);
		for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Screen, Window))
		{
			const bool bPress = ScreenLayout::IsForPressing(*Shown.Widget) || Shown.Widget->GetType() == "SEditableTextBox";
			const bool bWords = Shown.Widget->GetType() == "STextBlock";
			if (!bPress && !bWords)
			{
				continue;
			}
			const FString What = bWords ? static_cast<const STextBlock&>(*Shown.Widget).GetText().ToString() : Shown.Widget->GetTypeAsString();
			const FVector2D Size(Shown.Geometry.GetLocalSize());
			Test.TestTrue(What + TEXT(" is on the screen"), FSlateRect::IsRectangleContained(Whole.ExtendBy(1.f), Shown.Geometry.GetLayoutBoundingRect()));
			if (bWords && !What.Contains(LongName))
			{
				Test.TestTrue(What + TEXT(" is not cut short"), Shown.Widget->GetDesiredSize().X <= Size.X + 1.0);
			}
			if (bThumbs && bPress)
			{
				Test.TestTrue(What + TEXT(" is big enough to press"), Size.GetMin() >= SmallestButton);
			}
			if (bThumbs && bWords)
			{
				Test.TestTrue(What + TEXT(" is big enough to read"), static_cast<const STextBlock&>(*Shown.Widget).GetFont().Size >= SmallestWords);
			}
		}
	}
}

using namespace OnlineScreensTest;

BEGIN_DEFINE_SPEC(FVersusSpec, "JustFootball.Versus",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	int32 Hosted = 0;
	int32 Backs = 0;
	int32 Stops = 0;
	TArray<FString> Joined;
	TSharedPtr<SVersus> Versus;

	void Open(bool bThumbs)
	{
		SAssignNew(Versus, SVersus)
			.Thumbs(bThumbs)
			.PlayerName(TEXT("Alex"))
			.OnHost_Lambda([this]() { ++Hosted; })
			.OnJoin_Lambda([this](const FString& Address, const FString& Password) { Joined.Add(Address + TEXT("|") + Password); })
			.OnStopJoining_Lambda([this]() { ++Stops; })
			.OnBack_Lambda([this]() { ++Backs; });
	}
END_DEFINE_SPEC(FVersusSpec)

void FVersusSpec::Define()
{
	BeforeEach([this]()
	{
		Hosted = Backs = Stops = 0;
		Joined.Reset();
		Open(false);
	});
	AfterEach([this]() { Versus.Reset(); });

	It("hosts a lobby", [this]()
	{
		PressEnterOn(Versus->Find("Host"));
		TestEqual("hosted", Hosted, 1);
	});

	It("says it is looking until there is one to show", [this]()
	{
		const FString Looking(TEXT("Looking"));
		Versus->ShowLobbies({});
		TestTrue("none yet", Read(Versus.ToSharedRef()).Contains(Looking));
		Versus->ShowLobbies({MakeLobby(TEXT("One"), TEXT("10.0.0.1:7777"), false)});
		TestFalse("one", Read(Versus.ToSharedRef()).Contains(Looking));
		Versus->ShowLobbies({});
		TestTrue("gone again", Read(Versus.ToSharedRef()).Contains(Looking));
	});

	It("says how many play in each lobby", [this]()
	{
		FFoundLobby Big = MakeLobby(TEXT("Two"), TEXT("10.0.0.2:7777"), false);
		Big.Settings.SetMode(EMatchMode::TwoVsTwo);
		Versus->ShowLobbies({MakeLobby(TEXT("One"), TEXT("10.0.0.1:7777"), false), Big});
		TestTrue("1v1", Read(Versus.ToSharedRef()).Contains(TEXT("1v1, best of 3")));
		TestTrue("2v2", Read(Versus.ToSharedRef()).Contains(TEXT("2v2, best of 5")));
	});

	It("joins a lobby from the list", [this]()
	{
		Versus->ShowLobbies({MakeLobby(TEXT("One"), TEXT("10.0.0.1:7777"), false), MakeLobby(TEXT("Two"), TEXT("10.0.0.2:7777"), false)});
		PressEnterOn(Versus->Find("Lobby1"));
		TestTrue("the one that was picked", Joined == TArray<FString>({TEXT("10.0.0.2:7777|")}));
	});

	It("asks for the password of a locked one first", [this]()
	{
		Versus->ShowLobbies({MakeLobby(TEXT("One"), TEXT("10.0.0.1:7777"), true)});
		PressEnterOn(Versus->Find("Lobby0"));
		TestTrue("asking", Versus->IsAsking());
		TestEqual("joined so far", Joined.Num(), 0);
		Type(Versus->Find("Password"), TEXT("goal"));
		PressEnterOn(Versus->Find("Enter"));
		TestTrue("with what was typed", Joined == TArray<FString>({TEXT("10.0.0.1:7777|goal")}));
		TestFalse("no longer asking", Versus->IsAsking());
	});

	It("joins by address, but not by nonsense", [this]()
	{
		Type(Versus->Find("Address"), TEXT("not an address"));
		PressEnterOn(Versus->Find("Join"));
		TestEqual("joined", Joined.Num(), 0);
		TestTrue("says so", Read(Versus.ToSharedRef()).Contains(TEXT("not an address")));
		Type(Versus->Find("Address"), TEXT(" 192.168.1.20 "));
		PressEnterOn(Versus->Find("Join"));
		TestEqual("joined", Joined.Num(), 1);
		TestTrue("tidied", Joined[0].StartsWith(TEXT("192.168.1.20")));
	});

	It("has no use for an address when lobbies are online", [this]()
	{
		const FString Typing(TEXT("address"));
		TestTrue("nearby", Read(Versus.ToSharedRef()).Contains(Typing));
		Versus->ShowOnline(true);
		TestFalse("online", Read(Versus.ToSharedRef()).Contains(Typing));
	});

	It("backs out one step at a time with Escape", [this]()
	{
		Versus->AskPassword(TEXT("10.0.0.1:7777"));
		Versus->OnKeyDown(FGeometry(), Escape());
		TestFalse("first the password", Versus->IsAsking());
		Versus->ShowJoining(true);
		Versus->OnKeyDown(FGeometry(), Escape());
		TestEqual("then the joining", Stops, 1);
		TestEqual("and not the screen", Backs, 0);
		Versus->ShowJoining(false);
		Versus->OnKeyDown(FGeometry(), Escape());
		TestEqual("then the screen", Backs, 1);
	});

	It("fits any window, and thumbs on a phone", [this]()
	{
		for (const bool bThumbs : {false, true})
		{
			Open(bThumbs);
			CheckFit(*this, Versus.ToSharedRef(), FVector2D(1920.0, 1080.0), bThumbs);
			Versus->ShowLobbies({MakeLobby(*LongName, TEXT("10.0.0.1:7777"), true)});
			CheckFit(*this, Versus.ToSharedRef(), FVector2D(2400.0, 1080.0), bThumbs);
			Versus->ShowOnline(true);
			CheckFit(*this, Versus.ToSharedRef(), FVector2D(1920.0, 1080.0), bThumbs);
			Versus->AskPassword(TEXT("10.0.0.1:7777"));
			CheckFit(*this, Versus.ToSharedRef(), FVector2D(1920.0, 1080.0), bThumbs);
			Versus->ShowJoining(true);
			CheckFit(*this, Versus.ToSharedRef(), FVector2D(1920.0, 1080.0), bThumbs);
		}
	});
}

BEGIN_DEFINE_SPEC(FLobbyScreenSpec, "JustFootball.LobbyScreen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FLobbyView View;
	FString Password;
	int32 Starts = 0;
	int32 Leaves = 0;
	TSharedPtr<SLobby> Screen;

	void Open(bool bHosting, bool bThumbs = false)
	{
		View = FLobbyView();
		View.bHosting = bHosting;
		View.Settings.Name = TEXT("Alex's lobby");
		View.Host = {true, TEXT("Alex")};
		View.Address = TEXT("192.168.1.20");
		SAssignNew(Screen, SLobby)
			.Thumbs(bThumbs)
			.View(View)
			.OnChanged_Lambda([this](const FLobbySettings& Settings, const FString& NewPassword)
			{
				View.Settings = Settings;
				Password = NewPassword;
				Screen->Show(View);
			})
			.OnStart_Lambda([this]() { ++Starts; })
			.OnLeave_Lambda([this]() { ++Leaves; });
	}
END_DEFINE_SPEC(FLobbyScreenSpec)

void FLobbyScreenSpec::Define()
{
	BeforeEach([this]()
	{
		Starts = Leaves = 0;
		Password.Reset();
		Open(true);
	});
	AfterEach([this]() { Screen.Reset(); });

	It("only starts once somebody has joined", [this]()
	{
		TestFalse("alone", Screen->CanStart());
		View.Guest = {true, TEXT("Sam")};
		Screen->Show(View);
		TestTrue("together", Screen->CanStart());
		TestTrue("shows who", Read(Screen.ToSharedRef()).Contains(TEXT("Sam")));
		PressEnterOn(Screen->Find("Start"));
		TestEqual("starts", Starts, 1);
	});

	It("lets the host choose the rules", [this]()
	{
		PressEnterOn(Screen->Find("BestOf5"));
		TestEqual("best of", View.Settings.BestOf, 5);
		PressEnterOn(Screen->Find("PowerUpsOff"));
		TestFalse("power-ups", View.Settings.bPowerUps);
		TestEqual("and keeps the rest", View.Settings.BestOf, 5);
	});

	It("lets the host choose how many play, and on whose side the guest is", [this]()
	{
		TestTrue("against each other in a 1v1", Read(Screen.ToSharedRef()).Contains(TEXT("vs\n")));
		PressEnterOn(Screen->Find("Together"));
		TestTrue("a 2v2", View.Settings.Mode == EMatchMode::TwoVsTwo && View.Settings.AreTogether());
		TestEqual("which is longer", View.Settings.BestOf, 5);
		TestTrue("on the same side", Read(Screen.ToSharedRef()).Contains(TEXT("&\n")));
		PressEnterOn(Screen->Find("BestOf7"));
		PressEnterOn(Screen->Find("Against"));
		TestTrue("against", View.Settings.Mode == EMatchMode::TwoVsTwo && !View.Settings.AreTogether());
		TestEqual("and keeps the length", View.Settings.BestOf, 7);
		TestTrue("vs again", Read(Screen.ToSharedRef()).Contains(TEXT("vs\n")));
		PressEnterOn(Screen->Find("OneVsOne"));
		TestTrue("back to two", View.Settings.Mode == EMatchMode::OneVsOne);
	});

	It("tells the host who can find the lobby", [this]()
	{
		TestTrue("nearby", Read(Screen.ToSharedRef()).Contains(View.Address));
		View.bOnline = true;
		Screen->Show(View);
		TestFalse("no address online", Read(Screen.ToSharedRef()).Contains(View.Address));
		TestFalse("not there yet", Read(Screen.ToSharedRef()).Contains(TEXT("Anybody online")));
		View.bListed = true;
		Screen->Show(View);
		TestTrue("there", Read(Screen.ToSharedRef()).Contains(TEXT("Anybody online")));
	});

	It("only shows the guest the rules", [this]()
	{
		Open(false);
		View.Guest = {true, TEXT("Sam")};
		View.Settings.BestOf = 7;
		Screen->Show(View);
		TestFalse("nothing to change", Screen->Find("BestOf5").IsValid());
		TestFalse("cannot start", Screen->CanStart());
		TestTrue("best of", Read(Screen.ToSharedRef()).Contains(TEXT("Best of 7")));
		TestFalse("nor how many play", Screen->Find("Together").IsValid());
		View.Settings.SetMode(EMatchMode::TwoVsTwo);
		Screen->Show(View);
		TestTrue("whose side they are on", Read(Screen.ToSharedRef()).Contains(TEXT("2v2, on the same team")));
	});

	It("leaves with Escape", [this]()
	{
		Screen->OnKeyDown(FGeometry(), Escape());
		TestEqual("leaves", Leaves, 1);
	});

	It("fits any window, and thumbs on a phone", [this]()
	{
		for (const bool bThumbs : {false, true})
		{
			for (const bool bHosting : {false, true})
			{
				Open(bHosting, bThumbs);
				CheckFit(*this, Screen.ToSharedRef(), FVector2D(1920.0, 1080.0), bThumbs);
				View.Guest = {true, LongName};
				View.Settings.SetMode(EMatchMode::TwoVsTwo);
				Screen->Show(View);
				CheckFit(*this, Screen.ToSharedRef(), FVector2D(2400.0, 1080.0), bThumbs);
				View.bOnline = View.bListed = true;
				Screen->Show(View);
				CheckFit(*this, Screen.ToSharedRef(), FVector2D(1920.0, 1080.0), bThumbs);
			}
		}
	});
}

#endif
