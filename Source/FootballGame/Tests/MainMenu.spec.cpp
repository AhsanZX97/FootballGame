#include "Audio/GameAudio.h"
#include "Audio/MenuSound.h"
#include "Ball/MatchBall.h"
#include "Community/Feedback.h"
#include "Community/Reminders.h"
#include "Community/Updates.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Core/JustFootballSettings.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Match/FootballMatch.h"
#include "Match/MatchState.h"
#include "Match/Tutorial.h"
#include "Match/Venue.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Player/FootballerAvatar.h"
#include "Player/FootballPlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/ScreenLayout.h"
#include "UI/FullTime.h"
#include "UI/MainMenu.h"
#include "UI/MainMenuMode.h"
#include "UI/MainMenuStage.h"
#include "UI/MoodFace.h"
#include "UI/PauseMenu.h"
#include "UI/UpdateScreen.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MainMenuTest
{
	void Tap(const FKey& Key)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}

	void Click(const SWidget& Target)
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		const FVector2D At(Target.GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5)));
		const TSet<FKey> Held = {EKeys::LeftMouseButton};
		const FModifierKeysState NoModifiers;
		Slate.SetCursorPos(At);
		Slate.ProcessMouseMoveEvent(FPointerEvent(FSlateApplicationBase::CursorPointerIndex, At, At, TSet<FKey>(), EKeys::Invalid, 0.f, NoModifiers));
		Slate.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(FSlateApplicationBase::CursorPointerIndex, At, At, Held, EKeys::LeftMouseButton, 0.f, NoModifiers));
		Slate.ProcessMouseButtonUpEvent(FPointerEvent(FSlateApplicationBase::CursorPointerIndex, At, At, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, NoModifiers));
	}

	TSharedPtr<SMainMenu> FindMenu()
	{
		const UWorld* World = AutomationCommon::GetAnyGameWorld();
		const AMainMenuController* Controller = World ? Cast<AMainMenuController>(World->GetFirstPlayerController()) : nullptr;
		return Controller ? Controller->GetMenu() : nullptr;
	}

	/** How far each footballer's feet are above the pitch. */
	TArray<double> FeetAbovePitch()
	{
		TArray<double> Heights;
		for (TActorIterator<AMainMenuStage> Stage(AutomationCommon::GetAnyGameWorld()); Stage; ++Stage)
		{
			Stage->ForEachComponent<UFootballerAvatar>(false, [&Heights](const UFootballerAvatar* Avatar) { Heights.Add(Avatar->GetComponentLocation().Z); });
		}
		return Heights;
	}

	AMainMenuStage* FindStage()
	{
		return Cast<AMainMenuController>(AutomationCommon::GetAnyGameWorld()->GetFirstPlayerController())->GetStage();
	}

	bool IsMatchOn()
	{
		const UWorld* World = AutomationCommon::GetAnyGameWorld();
		const AFootballMatch* Match = World ? World->GetAuthGameMode<AFootballMatch>() : nullptr;
		return Match && Match->GetRules().GetPhase() == EMatchPhase::Playing;
	}

	AFootballPlayerController* FindPlayer()
	{
		const UWorld* World = AutomationCommon::GetAnyGameWorld();
		return World ? Cast<AFootballPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	UGameAudio* FindAudio()
	{
		return UGameAudio::In(AutomationCommon::GetAnyGameWorld());
	}

	TSharedPtr<SPauseMenu> FindPauseMenu()
	{
		const AFootballPlayerController* Player = FindPlayer();
		return Player ? Player->GetPauseMenu() : nullptr;
	}

	/** Puts a finger on one of the match's buttons and takes it off again. */
	void Touch(EThumbButton Button)
	{
		AFootballPlayerController* Player = FindPlayer();
		int32 Width = 0;
		int32 Height = 0;
		Player->GetViewportSize(Width, Height);
		const FVector2D At = Player->GetTouchscreen().GetButton(Button).Centre * (Height / FTouchscreen::Height);
		const FTouchId Finger(IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), ETouchIndex::Touch1);
		Player->InputTouch(Finger, ETouchType::Began, At, 1.f, 0);
		Player->InputTouch(Finger, ETouchType::Ended, At, 0.f, 0);
	}

	void Capture(const FString& Name)
	{
		FString Folder;
		if (FParse::Value(FCommandLine::Get(), TEXT("JFShots="), Folder))
		{
			FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false);
		}
	}
}

BEGIN_DEFINE_SPEC(FMainMenuSpec, "JustFootball.MainMenu",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	int32 Matches = 0;
	TOptional<EMatchMode> Mode;
	int32 Humans = 0;
	int32 Exits = 0;
	int32 Customizes = 0;
	int32 Shops = 0;
	int32 Privacies = 0;
	int32 Tutorials = 0;
	FVolumes Volumes;
	bool bReminders = false;
	TArray<TPair<EMood, FString>> Sent;
	TSharedPtr<SMainMenu> Menu;

	void PressEnterOn(SWidget& Button)
	{
		const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
		Button.OnKeyDown(FGeometry(), Enter);
		Button.OnKeyUp(FGeometry(), Enter);
	}
	void PressEnterOn(EMainMenuButton Button) { PressEnterOn(*Menu->GetButton(Button)); }
	void PressEnterOn(ESettingsButton Button) { PressEnterOn(*Menu->GetSettings()->GetButton(Button)); }
	void PressEnterOn(EFeedbackButton Button) { PressEnterOn(*Menu->GetFeedback()->GetButton(Button)); }

	/** How big everything there is to press comes out on a phone, after checking that it is all on the screen. */
	TArray<FVector2D> MeasureOnPhone()
	{
		TArray<FVector2D> Sizes;
		for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Menu.ToSharedRef(), FVector2D(2400.0, 1080.0)))
		{
			if (ScreenLayout::IsForPressing(*Shown.Widget))
			{
				const FSlateRect Bounds = Shown.Geometry.GetLayoutBoundingRect();
				TestTrue("on the screen", Bounds.Top >= 0.f && Bounds.Bottom <= 1080.f);
				Sizes.Add(FVector2D(Bounds.GetSize()));
			}
		}
		return Sizes;
	}

	static TArray<FSlateRect> FindButtons(const TArray<FArrangedWidget>& Found)
	{
		TArray<FSlateRect> Buttons;
		for (const FArrangedWidget& Shown : Found)
		{
			if (Shown.Widget->GetType() == "SStickerButton")
			{
				Buttons.Add(Shown.Geometry.GetLayoutBoundingRect());
			}
		}
		return Buttons;
	}

	/** The left edge of where the player's footballer stands, which nothing may cover. */
	static double PlayerLeft(const FVector2D& Window) { return Window.X - SMainMenu::PlayerFromRight - SMainMenu::PlayerHalfWidth; }

	/** Every page of the menu, by name, one after another. */
	void ForEachPage(TFunctionRef<void(const FString& /*Page*/)> Look)
	{
		Look(TEXT("front"));
		PressEnterOn(EMainMenuButton::Play);
		Look(TEXT("rivals"));
		PressEnterOn(EMainMenuButton::Back);
		PressEnterOn(EMainMenuButton::Settings);
		Look(TEXT("settings"));
		PressEnterOn(ESettingsButton::Back);
		PressEnterOn(EMainMenuButton::Feedback);
		PressEnterOn(*Menu->GetFeedback()->GetFace(EMood::Great));
		Look(TEXT("feedback"));
		PressEnterOn(EFeedbackButton::Send);
		Look(TEXT("thanks"));
		PressEnterOn(EFeedbackButton::Done);
	}

	/** The usual shape for a phone, then the squarest, which is also a computer's. */
	static TConstArrayView<FVector2D> Shapes()
	{
		static const FVector2D All[] = {FVector2D(2400.0, 1080.0), FVector2D(1920.0, 1080.0)};
		return All;
	}
END_DEFINE_SPEC(FMainMenuSpec)

void FMainMenuSpec::Define()
{
	BeforeEach([this]()
	{
		Matches = 0;
		Mode.Reset();
		Humans = 0;
		Exits = 0;
		Customizes = 0;
		Shops = 0;
		Privacies = 0;
		Tutorials = 0;
		Volumes = {0.5f, 0.5f};
		bReminders = false;
		Sent.Reset();
		SAssignNew(Menu, SMainMenu)
			.OnFeedback_Lambda([this](EMood Mood, const FString& Comment) { Sent.Emplace(Mood, Comment); })
			.Volumes_Lambda([this]() { return Volumes; })
			.OnVolumes_Lambda([this](const FVolumes& Chosen) { Volumes = Chosen; })
			.OnVsComputer_Lambda([this](EMatchMode Chosen) { ++Matches; Mode = Chosen; })
			.OnVsHuman_Lambda([this]() { ++Humans; })
			.OnCustomize_Lambda([this]() { ++Customizes; })
			.OnShop_Lambda([this]() { ++Shops; })
			.OnPrivacy_Lambda([this]() { ++Privacies; })
			.OnTutorial_Lambda([this]() { ++Tutorials; })
			.OnExit_Lambda([this]() { ++Exits; });
	});
	AfterEach([this]() { Menu.Reset(); });

	It("shows how many coins there are to spend", [this]()
	{
		int32 Coins = 120;
		SAssignNew(Menu, SMainMenu).Coins_Lambda([&Coins]() { return Coins; });
		const auto IsShowing = [this](const TCHAR* Number)
		{
			return ScreenLayout::Arrange(Menu.ToSharedRef(), FVector2D(1920.0, 1080.0)).ContainsByPredicate([Number](const FArrangedWidget& Shown)
			{
				return Shown.Widget->GetType() == "STextBlock" && static_cast<const STextBlock&>(*Shown.Widget).GetText().ToString() == Number;
			});
		};
		TestTrue("120", IsShowing(TEXT("120")));
		Coins = 2500;
		TestTrue("2,500", IsShowing(TEXT("2,500")));
	});

	It("asks who to play when Play is pressed", [this]()
	{
		TestFalse("not until then", Menu->IsChoosingRival());
		PressEnterOn(EMainMenuButton::Play);
		TestTrue("asking", Menu->IsChoosingRival());
		TestEqual("matches started", Matches, 0);
	});

	It("starts a match against the computer", [this]()
	{
		PressEnterOn(EMainMenuButton::Play);
		PressEnterOn(EMainMenuButton::VsComputer);
		TestEqual("matches", Matches, 1);
		TestTrue("one against one", Mode == EMatchMode::OneVsOne);
		TestEqual("humans", Humans, 0);
	});

	It("starts one with a teammate, against two of them", [this]()
	{
		PressEnterOn(EMainMenuButton::Play);
		PressEnterOn(EMainMenuButton::VsComputers);
		TestEqual("matches", Matches, 1);
		TestTrue("two against two", Mode == EMatchMode::TwoVsTwo);
	});

	It("goes looking for a human", [this]()
	{
		PressEnterOn(EMainMenuButton::Play);
		PressEnterOn(EMainMenuButton::VsHuman);
		TestEqual("matches", Matches, 0);
		TestEqual("humans", Humans, 1);
	});

	It("goes back from choosing who to play", [this]()
	{
		PressEnterOn(EMainMenuButton::Play);
		PressEnterOn(EMainMenuButton::Back);
		TestFalse("with its button", Menu->IsChoosingRival());
		PressEnterOn(EMainMenuButton::Play);
		Menu->OnKeyDown(FGeometry(), FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0));
		TestFalse("with Escape", Menu->IsChoosingRival());
		TestEqual("exits", Exits, 0);
	});

	It("exits when Exit is pressed", [this]()
	{
		PressEnterOn(EMainMenuButton::Exit);
		TestEqual("matches", Matches, 0);
		TestEqual("exits", Exits, 1);
	});

	It("opens the locker when Customize is pressed", [this]()
	{
		PressEnterOn(EMainMenuButton::Customize);
		TestEqual("customizes", Customizes, 1);
		TestEqual("matches", Matches, 0);
	});

	It("opens the shop when Shop is pressed", [this]()
	{
		PressEnterOn(EMainMenuButton::Shop);
		TestEqual("shops", Shops, 1);
		TestEqual("customizes", Customizes, 0);
	});

	It("has the privacy policy behind Settings", [this]()
	{
		PressEnterOn(EMainMenuButton::Settings);
		PressEnterOn(ESettingsButton::Privacy);
		TestEqual("opened", Privacies, 1);
		TestEqual("matches", Matches, 0);
	});

	It("has the tutorial there too, for whenever they want it", [this]()
	{
		PressEnterOn(EMainMenuButton::Settings);
		PressEnterOn(ESettingsButton::Tutorial);
		TestEqual("started", Tutorials, 1);
		TestEqual("matches", Matches, 0);
	});

	It("starts somebody new off with the tutorial", [this]()
	{
		SAssignNew(Menu, SMainMenu).Newcomer(true).OnTutorial_Lambda([this]() { ++Tutorials; });
		PressEnterOn(EMainMenuButton::Play);
		TestEqual("started", Tutorials, 1);
		TestFalse("without asking who to play", Menu->IsChoosingRival());
	});

	It("has the volumes behind Settings", [this]()
	{
		TestFalse("not until then", Menu->IsShowingSettings());
		PressEnterOn(EMainMenuButton::Settings);
		TestTrue("showing", Menu->IsShowingSettings());
		Menu->GetSettings()->GetDial(EVolume::Music)->OnKeyDown(FGeometry(), FKeyEvent(EKeys::Left, FModifierKeysState(), 0, false, 0, 0));
		TestTrue("music down", Volumes.Music < 0.5f);
		TestEqual("sounds as they were", Volumes.Sounds, 0.5f);
		PressEnterOn(ESettingsButton::Back);
		TestFalse("and back", Menu->IsShowingSettings());
	});

	It("goes back from the settings with Escape", [this]()
	{
		PressEnterOn(EMainMenuButton::Settings);
		Menu->OnKeyDown(FGeometry(), FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0));
		TestFalse("closed", Menu->IsShowingSettings());
		TestEqual("exits", Exits, 0);
	});

	It("has every button in one column on the left, Play first, and the choices of who to play in the same place", [this]()
	{
		for (const bool bThumbs : {false, true})
		{
			SAssignNew(Menu, SMainMenu).Thumbs(bThumbs);
			for (const FVector2D& Window : bThumbs ? Shapes() : Shapes().Right(1))
			{
				const TArray<FSlateRect> Front = FindButtons(ScreenLayout::Arrange(Menu.ToSharedRef(), Window));
				PressEnterOn(EMainMenuButton::Play);
				const TArray<FSlateRect> Rivals = FindButtons(ScreenLayout::Arrange(Menu.ToSharedRef(), Window));
				PressEnterOn(EMainMenuButton::Back);
				if (!TestEqual("buttons", Front.Num(), bThumbs ? 5 : 6) || !TestEqual("choices", Rivals.Num(), 4))
				{
					return;
				}
				TestTrue("near the left edge", Front[0].Left < 100.f);
				TestTrue("Play is the biggest", Front[0].GetSize().Y > Front[1].GetSize().Y);
				for (const TArray<FSlateRect>& Column : {Front, Rivals})
				{
					TestEqual("starts where Play is", Column[0].Top, Front[0].Top, 1.f);
					for (int32 Index = 0; Index < Column.Num(); ++Index)
					{
						TestEqual("left edge", Column[Index].Left, Front[0].Left, 1.f);
						TestEqual("right edge", Column[Index].Right, Front[0].Right, 1.f);
						TestTrue("on the screen", Column[Index].Top >= 0.f && Column[Index].Bottom <= Window.Y);
						TestTrue("below the one before", Index == 0 || Column[Index].Top > Column[Index - 1].Bottom);
					}
				}
			}
		}
	});

	It("has the logo between the buttons and the player, and out of the way of the settings", [this]()
	{
		SAssignNew(Menu, SMainMenu).Thumbs(true);
		for (const FVector2D& Window : Shapes())
		{
			const auto FindLogo = [this, &Window]() -> TOptional<FSlateRect>
			{
				for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Menu.ToSharedRef(), Window))
				{
					if (Shown.Widget == Menu->GetLogo())
					{
						return Shown.Geometry.GetLayoutBoundingRect();
					}
				}
				return {};
			};
			const FSlateRect Column = FindButtons(ScreenLayout::Arrange(Menu.ToSharedRef(), Window))[0];
			const TOptional<FSlateRect> Logo = FindLogo();
			if (!TestTrue("there", Logo.IsSet()))
			{
				return;
			}
			TestTrue("clear of the buttons", Logo->Left > Column.Right);
			TestTrue("clear of the player", Logo->Right < PlayerLeft(Window));
			TestTrue("still big", Logo->GetSize().X > 800.f);
			TestTrue("about the middle", FMath::Abs(Logo->GetCenter().X - Window.X * 0.5) < 100.0);
			PressEnterOn(EMainMenuButton::Play);
			TestTrue("there for choosing who to play", FindLogo().IsSet());
			PressEnterOn(EMainMenuButton::Back);
			PressEnterOn(EMainMenuButton::Settings);
			TestFalse("not in the settings", FindLogo().IsSet());
			PressEnterOn(ESettingsButton::Back);
		}
	});

	It("never covers the player, and never cuts anything short", [this]()
	{
		for (const bool bThumbs : {false, true})
		{
			SAssignNew(Menu, SMainMenu).Thumbs(bThumbs).OnReminders_Lambda([](bool) {});
			for (const FVector2D& Window : bThumbs ? Shapes() : Shapes().Right(1))
			{
				ForEachPage([this, &Window](const FString& Page)
				{
					for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Menu.ToSharedRef(), Window))
					{
						const FSlateRect Bounds = Shown.Geometry.GetLayoutBoundingRect();
						if (ScreenLayout::IsForPressing(*Shown.Widget) && Bounds.Right > PlayerLeft(Window))
						{
							AddError(FString::Printf(TEXT("%s: a %s goes as far as %.0f of %.0f"), *Page, *Shown.Widget->GetTypeAsString(), Bounds.Right, Window.X));
						}
						if (Shown.Widget->GetType() == "STextBlock" && Shown.Widget->GetDesiredSize().X > Shown.Geometry.GetLocalSize().X + 1.0)
						{
							AddError(FString::Printf(TEXT("%s: \"%s\" is cut short"), *Page, *static_cast<const STextBlock&>(*Shown.Widget).GetText().ToString()));
						}
					}
				});
			}
		}
	});

	It("says where it was tapped, for the player to do something about it", [this]()
	{
		TOptional<FVector2D> Tapped;
		SAssignNew(Menu, SMainMenu).OnTapped_Lambda([&Tapped](const FVector2D& At) { Tapped = At; });
		const FVector2D Window(1600.0, 900.0);
		const FVector2D At(1200.0, 450.0);
		Menu->OnMouseButtonDown(FGeometry::MakeRoot(Window, FSlateLayoutTransform()), FPointerEvent(0, At, At, TSet<FKey>{EKeys::LeftMouseButton}, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
		if (TestTrue("told", Tapped.IsSet()))
		{
			TestEqual("across", Tapped->X, 0.75, 0.001);
			TestEqual("down", Tapped->Y, 0.5, 0.001);
		}
	});

	It("turns the reminders on and off, but only where there are any", [this]()
	{
		TestFalse("not on a computer", Menu->GetSettings()->HasButton(ESettingsButton::Reminders));
		SAssignNew(Menu, SMainMenu).Thumbs(true).Reminders_Lambda([this]() { return bReminders; }).OnReminders_Lambda([this](bool bOn) { bReminders = bOn; });
		PressEnterOn(EMainMenuButton::Settings);
		PressEnterOn(ESettingsButton::Reminders);
		TestTrue("on", bReminders);
		PressEnterOn(ESettingsButton::Reminders);
		TestFalse("off", bReminders);
	});

	It("sends feedback whenever they feel like it", [this]()
	{
		PressEnterOn(EMainMenuButton::Feedback);
		TestTrue("asking", Menu->IsShowingFeedback());
		PressEnterOn(EFeedbackButton::Send);
		TestEqual("nothing to send yet", Sent.Num(), 0);
		PressEnterOn(*Menu->GetFeedback()->GetFace(EMood::Okay));
		Menu->GetFeedback()->SetComment(TEXT("More hats"));
		PressEnterOn(EFeedbackButton::Send);
		PressEnterOn(EFeedbackButton::Send);
		if (TestEqual("sent once", Sent.Num(), 1))
		{
			TestTrue("the face", Sent[0].Key == EMood::Okay);
			TestEqual("the comment", Sent[0].Value, FString(TEXT("More hats")));
		}
		TestTrue("it says thanks", Menu->GetFeedback()->HasSent());
		PressEnterOn(EFeedbackButton::Done);
		TestFalse("and goes back", Menu->IsShowingFeedback());
	});

	It("sends nothing when they think better of it, and forgets what they wrote", [this]()
	{
		PressEnterOn(EMainMenuButton::Feedback);
		PressEnterOn(*Menu->GetFeedback()->GetFace(EMood::Bad));
		PressEnterOn(EFeedbackButton::Cancel);
		TestFalse("closed", Menu->IsShowingFeedback());
		PressEnterOn(EMainMenuButton::Feedback);
		PressEnterOn(EFeedbackButton::Send);
		TestEqual("sent", Sent.Num(), 0);
		Menu->GetFeedback()->OnKeyDown(FGeometry(), FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0));
		TestFalse("Escape closes it as well", Menu->IsShowingFeedback());
	});

	It("clicks, with another sound for going back", [this]()
	{
		TArray<EMenuSound> Heard;
		const FDelegateHandle Listening = MenuSound::OnPlayed().AddLambda([&Heard](EMenuSound Sound) { Heard.Add(Sound); });
		PressEnterOn(EMainMenuButton::Play);
		PressEnterOn(EMainMenuButton::Back);
		MenuSound::OnPlayed().Remove(Listening);
		TestTrue("a press, then back", Heard == TArray<EMenuSound>{EMenuSound::Press, EMenuSound::Back});
	});

	Describe("on a phone", [this]()
	{
		BeforeEach([this]() { SAssignNew(Menu, SMainMenu).Thumbs(true).OnReminders_Lambda([](bool) {}).OnExit_Lambda([this]() { ++Exits; }); });

		It("has buttons big enough for a thumb, and none to exit", [this]()
		{
			const auto CountButtons = [this]()
			{
				int32 Count = 0;
				for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Menu.ToSharedRef(), FVector2D(2400.0, 1080.0)))
				{
					if (ScreenLayout::IsForPressing(*Shown.Widget))
					{
						++Count;
						TestTrue("tall enough", Shown.Geometry.GetLocalSize().Y >= 120.0);
					}
				}
				return Count;
			};
			TestEqual("buttons", CountButtons(), 5);
			PressEnterOn(EMainMenuButton::Play);
			TestEqual("buttons for choosing who to play", CountButtons(), 4);
		});

		It("fits the settings and the feedback on the screen, big enough for a thumb", [this]()
		{
			PressEnterOn(EMainMenuButton::Settings);
			const TArray<FVector2D> InSettings = MeasureOnPhone();
			TestEqual("two dials, a switch and three buttons, and nothing from behind them", InSettings.Num(), 6);
			PressEnterOn(ESettingsButton::Back);
			PressEnterOn(EMainMenuButton::Feedback);
			TestEqual("three faces and a way out", MeasureOnPhone().Num(), 4);
			PressEnterOn(*Menu->GetFeedback()->GetFace(EMood::Great));
			const TArray<FVector2D> InFeedback = MeasureOnPhone();
			TestEqual("and Send, once a face is picked", InFeedback.Num(), 5);
			for (const FVector2D& Size : InSettings)
			{
				TestTrue("tall enough", Size.Y >= 84.0);
			}
			for (const FVector2D& Size : InFeedback)
			{
				TestTrue("tall enough", Size.Y >= 120.0);
			}
		});

		It("goes back before it exits", [this]()
		{
			const FKeyEvent Back(EKeys::Android_Back, FModifierKeysState(), 0, false, 0, 0);
			PressEnterOn(EMainMenuButton::Play);
			Menu->OnKeyDown(FGeometry(), Back);
			TestFalse("still choosing", Menu->IsChoosingRival());
			TestEqual("exits", Exits, 0);
		});

		It("exits when the phone's back button is pressed", [this]()
		{
			Menu->OnKeyDown(FGeometry(), FKeyEvent(EKeys::Android_Back, FModifierKeysState(), 0, false, 0, 0));
			TestEqual("exits", Exits, 1);
		});
	});
}

/** Drives the real menu with a simulated mouse and keyboard. Needs -game, like the other play tests. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayMenuTest, "JustFootball.Play.starts a match from the main menu",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayMenuTest::RunTest(const FString&)
{
	using namespace MainMenuTest;

	/** Long enough for the logo and buttons to finish popping in. */
	constexpr float IntroTime = 2.f;

	// Whatever the mouse is over gets picked, so it starts out of the way.
	FSlateApplication::Get().SetCursorPos(FVector2D::ZeroVector);

	// Not somebody new, whose Play is the tutorial. Without a game mode, as when the game starts.
	UTutorialSave::NoteSeen();
	GEngine->Exec(AutomationCommon::GetAnyGameWorld(), TEXT("open /Game/Maps/Arena1v1"));
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return FindMenu().IsValid(); }, [this]() { AddError(TEXT("the menu never opened")); return true; }, 30.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(IntroTime));
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return !FindStage()->GetShowOff().IsBusy(); }, [this]() { AddError(TEXT("the player never stood still")); return true; }, 10.f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		const TSharedPtr<SMainMenu> Menu = FindMenu();
		if (!TestTrue("the menu is open", Menu.IsValid()))
		{
			return true;
		}
		const TArray<double> Heights = FeetAbovePitch();
		TestEqual("footballers, only their own", Heights.Num(), 1);
		for (const double Height : Heights)
		{
			TestNearlyEqual("height of their feet above the pitch", Height, 0.0, 1.0);
		}

		const TSharedRef<SWidget> Play = Menu->GetButton(EMainMenuButton::Play);
		const TSharedRef<SWidget> Customize = Menu->GetButton(EMainMenuButton::Customize);
		TestTrue("Play is picked to start with", Play->HasKeyboardFocus());
		Tap(EKeys::Down);
		TestTrue("down picks Customize", Customize->HasKeyboardFocus());
		Tap(EKeys::Down);
		TestTrue("then Shop", Menu->GetButton(EMainMenuButton::Shop)->HasKeyboardFocus());
		Tap(EKeys::Up);
		Tap(EKeys::Up);
		TestTrue("up goes back to Play", Play->HasKeyboardFocus());

		TestTrue("its music is on", FindAudio()->GetMusic().GetTrack() == EMusicTrack::Menu && FindAudio()->GetMusic().GetVolume() > 0.3);
		Capture(TEXT("menu"));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		if (const TSharedPtr<SMainMenu> Menu = FindMenu())
		{
			Click(*Menu->GetButton(EMainMenuButton::Settings));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		const TSharedPtr<SMainMenu> Menu = FindMenu();
		if (TestTrue("the settings are showing", Menu.IsValid() && Menu->IsShowingSettings()))
		{
			TestTrue("and something in them is picked, whatever the mouse was left over", Menu->GetSettings()->HasFocusedDescendants());
			Capture(TEXT("menu_settings"));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		if (const TSharedPtr<SMainMenu> Menu = FindMenu())
		{
			Click(*Menu->GetSettings()->GetButton(ESettingsButton::Back));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		if (const TSharedPtr<SMainMenu> Menu = FindMenu())
		{
			Click(*Menu->GetButton(EMainMenuButton::Play));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		const TSharedPtr<SMainMenu> Menu = FindMenu();
		if (TestTrue("it asks who to play", Menu.IsValid() && Menu->IsChoosingRival()))
		{
			TestTrue("the 1v1 is where Play was, under the mouse", Menu->GetButton(EMainMenuButton::VsComputer)->HasKeyboardFocus());
			Tap(EKeys::Down);
			TestTrue("down picks the 2v2", Menu->GetButton(EMainMenuButton::VsComputers)->HasKeyboardFocus());
			Tap(EKeys::Up);
			Capture(TEXT("menu_rivals"));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		if (const TSharedPtr<SMainMenu> Menu = FindMenu())
		{
			Click(*Menu->GetButton(EMainMenuButton::VsComputer));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsMatchOn(); }, [this]() { AddError(TEXT("1v1 vs CPU never started a match")); return true; }, 30.f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		TestFalse("the menu has gone", FindMenu().IsValid());
		TestTrue("the keyboard controls the match", FSlateApplication::Get().GetKeyboardFocusedWidget() == FSlateApplication::Get().GetGameViewport());
		Capture(TEXT("menu_to_match"));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	return true;
}

namespace
{
	/** Looks for the player where the menu leaves room for them, and taps them there. */
	void TapPlayer(FAutomationTestBase& Test, bool bThumbs)
	{
		using namespace MainMenuTest;
		const auto Do = [](TFunction<void()> Step, float Pause)
		{
			FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FFunctionLatentCommand([Step]() { Step(); return true; })));
			FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FWaitLatentCommand(Pause)));
		};
		const auto Until = [&Test](TFunction<bool()> Ready, const TCHAR* Complaint)
		{
			FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FUntilCommand(Ready, [&Test, Complaint]() { Test.AddError(Complaint); return true; }, 30.f)));
		};
		const auto TapAt = [](const FVector2D& Spot)
		{
			const FVector2D At(FindMenu()->GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(Spot));
			FSlateApplication::Get().ProcessMouseButtonDownEvent(nullptr, FPointerEvent(FSlateApplicationBase::CursorPointerIndex, At, At, TSet<FKey>{EKeys::LeftMouseButton}, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
			FSlateApplication::Get().ProcessMouseButtonUpEvent(FPointerEvent(FSlateApplicationBase::CursorPointerIndex, At, At, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
		};

		/** Where they are on the screen, 0..1. */
		const auto FindPlayerSpot = []()
		{
			int32 Width = 0;
			int32 Height = 0;
			APlayerController* Controller = AutomationCommon::GetAnyGameWorld()->GetFirstPlayerController();
			Controller->GetViewportSize(Width, Height);
			FVector2D Seen;
			Controller->ProjectWorldLocationToScreen(FindStage()->GetPlayer()->GetAttachParent()->GetComponentLocation(), Seen);
			return Seen / FVector2D(Width, Height);
		};
		const auto Shoot = [Do, bThumbs](const TCHAR* Name) { Do([Name, bThumbs]() { Capture(FString(bThumbs ? TEXT("menu_phone_") : TEXT("menu_")) + Name); }, 0.2f); };

		UTutorialSave::NoteSeen();
		GEngine->Exec(AutomationCommon::GetAnyGameWorld(), bThumbs ? TEXT("open /Game/Maps/Arena1v1?Touch") : TEXT("open /Game/Maps/Arena1v1"));
		Until([]() { return FindMenu().IsValid(); }, TEXT("the menu never opened"));
		Do([]() {}, 2.f);
		Until([]() { return !FindStage()->GetShowOff().IsBusy(); }, TEXT("they never stood still"));
		Do([&Test, TapAt, FindPlayerSpot, bThumbs]()
		{
			const FVector2D Window(FindMenu()->GetTickSpaceGeometry().GetLocalSize());
			const double Scale = FMath::Min(Window.X / 1920.0, Window.Y / 1080.0);
			Test.TestEqual("the player is where there is room for them", (1.0 - FindPlayerSpot().X) * Window.X / Scale, SMainMenu::PlayerFromRight, 12.0);

			TapAt(FVector2D(0.5, 0.95));
			Test.TestFalse("a tap on the grass does nothing", FindStage()->GetShowOff().IsBusy());
			Capture(bThumbs ? TEXT("menu_phone_front") : TEXT("menu_front"));
			TapAt(FindPlayerSpot());
			Test.TestTrue("a tap on them does", FindStage()->GetShowOff().IsBusy());
		}, 0.f);

		// Either a flip or a cheer, as whatever comes next. Tapping them again gets to the other.
		Until([TapAt, FindPlayerSpot]()
		{
			TapAt(FindPlayerSpot());
			return FindStage()->GetPlayer()->GetAttachParent()->GetComponentLocation().Z > UJustFootballSettings::Get().Footballer.BodyHeight * 0.5 + 30.0;
		}, TEXT("they never flipped"));
		Shoot(TEXT("flip"));
		Until([]() { return !FindStage()->GetShowOff().IsBusy(); }, TEXT("they never landed"));
		Do([&Test]() { Test.TestNearlyEqual("back on their feet", FeetAbovePitch()[0], 0.0, 1.0); }, 0.1f);
		Until([TapAt, FindPlayerSpot]()
		{
			TapAt(FindPlayerSpot());
			return FindStage()->GetPlayer()->GetAction() == EAvatarAction::Celebrate;
		}, TEXT("they never cheered"));
		Do([]() {}, 0.2f);
		Shoot(TEXT("cheer"));

		// What there is behind each button takes the place of the column, and leaves them where they are.
		const auto Visit = [Do, Shoot](EMainMenuButton Button, const TCHAR* Name)
		{
			Do([Button]() { Click(*FindMenu()->GetButton(Button)); }, 0.8f);
			Shoot(Name);
			Do([]() { Tap(EKeys::Escape); }, 0.8f);
		};
		Visit(EMainMenuButton::Play, TEXT("rivals"));
		Visit(EMainMenuButton::Settings, TEXT("settings"));
		Visit(EMainMenuButton::Feedback, TEXT("feedback"));
		Do([&Test]() { Test.TestFalse("back at the front", FindMenu()->IsChoosingRival() || FindMenu()->IsShowingSettings() || FindMenu()->IsShowingFeedback()); }, 0.f);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayPokeTest, "JustFootball.Play.has the player show off on the menu when clicked",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayPokeTest::RunTest(const FString&)
{
	TapPlayer(*this, false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchPokeTest, "JustFootball.PlayTouch.has the player show off on the menu when tapped",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayTouchPokeTest::RunTest(const FString&)
{
	TapPlayer(*this, true);
	return true;
}

/** Pretends that Google Play has a newer version, and then that it has not after all. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayUpdateTest, "JustFootball.PlayTouch.has to be updated before playing on",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayUpdateTest::RunTest(const FString&)
{
	using namespace MainMenuTest;
	const auto FindUpdate = []() { return Cast<AMainMenuController>(AutomationCommon::GetAnyGameWorld()->GetFirstPlayerController())->GetUpdate(); };

	UTutorialSave::NoteSeen();
	GEngine->Exec(AutomationCommon::GetAnyGameWorld(), TEXT("open /Game/Maps/Arena1v1?Touch"));
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return FindMenu().IsValid(); }, [this]() { AddError(TEXT("the menu never opened")); return true; }, 30.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, FindUpdate]()
	{
		TestFalse("nothing in the way", FindUpdate().IsValid());
		Updates::Hear(Updates::Newer);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, FindUpdate]()
	{
		if (TestTrue("it asks them to update", FindUpdate().IsValid()))
		{
			TestTrue("with the button picked", FindUpdate()->GetButton()->HasKeyboardFocus());
			Click(*FindMenu()->GetButton(EMainMenuButton::Settings));
			TestFalse("and nothing behind it can be pressed", FindMenu()->IsShowingSettings());
			Capture(TEXT("update_phone"));
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { Updates::Hear(Updates::UpToDate); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, FindUpdate]()
	{
		TestFalse("it goes once there is nothing to get", FindUpdate().IsValid());
		TestTrue("and the menu has the keyboard back", FindMenu()->HasFocusedDescendants());
		return true;
	}));
	return true;
}

namespace
{
	/** Pauses a match, carries on, and then goes back to the menu. */
	void PauseAndLeave(FAutomationTestBase& Test, bool bThumbs)
	{
		using namespace MainMenuTest;
		constexpr float Moment = 0.5f;

		const auto Pause = [bThumbs]() { bThumbs ? Touch(EThumbButton::Pause) : Tap(EKeys::Escape); };
		const auto Do = [](TFunction<void()> Step)
		{
			FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FFunctionLatentCommand([Step]() { Step(); return true; })));
			FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FWaitLatentCommand(Moment)));
		};
		const auto Until = [&Test](TFunction<bool()> Ready, const TCHAR* Complaint)
		{
			FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FUntilCommand(Ready, [&Test, Complaint]() { Test.AddError(Complaint); return true; }, 30.f)));
		};

		GEngine->Exec(AutomationCommon::GetAnyGameWorld(), *FString::Printf(TEXT("open /Game/Maps/Arena1v1?game=Match?NoPowerUps%s"), bThumbs ? TEXT("?Touch") : TEXT("")));
		Until([]() { return IsMatchOn(); }, TEXT("the match never started"));
		Do([Pause]() { Pause(); });
		Do([&Test, bThumbs]()
		{
			const TSharedPtr<SPauseMenu> Menu = FindPauseMenu();
			if (Test.TestTrue("the match is paused", Menu.IsValid() && FindPlayer()->IsPaused()))
			{
				Test.TestTrue("Keep Playing is picked to start with", Menu->GetButton(EPauseMenuButton::Resume)->HasKeyboardFocus());
				Test.TestTrue("the music is hushed", FindAudio()->GetMusic().GetCutoff() < 1500.0);
				Capture(bThumbs ? TEXT("pause_phone") : TEXT("pause"));
			}
		});
		Do([]()
		{
			if (const TSharedPtr<SPauseMenu> Menu = FindPauseMenu())
			{
				FindAudio()->SetVolumes({0.5f, 0.5f});
				Click(*Menu->GetDial(EVolume::Music));
				Tap(EKeys::Right);
				Tap(EKeys::Right);
			}
		});
		Do([&Test]()
		{
			const FVolumes& Volumes = FindAudio()->GetVolumes();
			Test.TestNearlyEqual("the music is turned up", Volumes.Music, 0.6f, 0.001f);
			Test.TestEqual("and nothing else", Volumes.Sounds, 0.5f);
			Test.TestTrue("for good", UVolumeSave::Load()->Volumes == Volumes);
			UVolumeSave::Forget();
		});
		Do([]()
		{
			if (const TSharedPtr<SPauseMenu> Menu = FindPauseMenu())
			{
				Click(*Menu->GetButton(EPauseMenuButton::Resume));
			}
		});
		Do([&Test, Pause]()
		{
			Test.TestFalse("Keep Playing closes it", FindPauseMenu().IsValid());
			Test.TestFalse("and the match goes on", FindPlayer()->IsPaused());
			Test.TestTrue("under the player's control", FSlateApplication::Get().GetKeyboardFocusedWidget() == FSlateApplication::Get().GetGameViewport());
			Pause();
		});
		Do([&Test]()
		{
			const TSharedPtr<SPauseMenu> Menu = FindPauseMenu();
			if (Test.TestTrue("it can be paused again", Menu.IsValid()))
			{
				Click(*Menu->GetButton(EPauseMenuButton::MainMenu));
			}
		});
		Until([]() { return FindMenu().IsValid(); }, TEXT("Main Menu never opened the menu"));

		// The buttons take a moment to pop in.
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FWaitLatentCommand(1.5f)));
		Do([bThumbs]() { Capture(bThumbs ? TEXT("menu_phone") : TEXT("menu_after_pause")); });
		Do([&Test, bThumbs]()
		{
			const TSharedPtr<SMainMenu> Menu = FindMenu();
			if (Test.TestTrue("the menu is there", Menu.IsValid()))
			{
				Test.TestEqual("it has an Exit button only on a computer", Menu->HasButton(EMainMenuButton::Exit), !bThumbs);
				Test.TestEqual("and reminders only on a phone", Menu->GetSettings()->HasButton(ESettingsButton::Reminders), bThumbs);
				Click(*Menu->GetButton(EMainMenuButton::Settings));
			}
		});
		Do([bThumbs]() { Capture(bThumbs ? TEXT("menu_phone_settings") : TEXT("menu_settings_again")); });
		Do([&Test, bThumbs]()
		{
			const TSharedPtr<SMainMenu> Menu = FindMenu();
			if (Menu && bThumbs)
			{
				const TSharedRef<SWidget> Switch = Menu->GetSettings()->GetButton(ESettingsButton::Reminders);
				UReminders* Reminders = UReminders::In(AutomationCommon::GetAnyGameWorld());
				const bool bWereOn = Reminders->AreOn();
				Click(*Switch);
				Test.TestEqual("the switch works", Reminders->AreOn(), !bWereOn);
				Test.TestEqual("for good", UReminderSave::Load()->bWanted, !bWereOn);
				UReminderSave::Forget();
			}
		});
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayPauseTest, "JustFootball.Play.pauses with Escape and goes back to the menu",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayPauseTest::RunTest(const FString&)
{
	PauseAndLeave(*this, false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchPauseTest, "JustFootball.PlayTouch.pauses with a thumb and goes back to the phone's menu",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayTouchPauseTest::RunTest(const FString&)
{
	PauseAndLeave(*this, true);
	return true;
}

namespace
{
	/** Wins a match, asks for another at full time and loses that one, looking at what is shown on the way. */
	void PlayAgain(FAutomationTestBase& Test, bool bThumbs)
	{
		using namespace MainMenuTest;

		const auto FindState = []() { return AMatchState::In(AutomationCommon::GetAnyGameWorld()); };
		const auto FindFullTime = []()
		{
			const AFootballPlayerController* Player = FindPlayer();
			return Player ? Player->GetFullTime() : TSharedPtr<SFullTime>();
		};
		// Nothing after a step that never came has anything to say.
		const TSharedRef<bool> bLost = MakeShared<bool>(false);
		const auto Do = [bLost](TFunction<void()> Step)
		{
			FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FFunctionLatentCommand([bLost, Step]()
			{
				if (!*bLost)
				{
					Step();
				}
				return true;
			})));
		};

		// Once a phase has been going for a while, by the match's own clock.
		const auto At = [&Test, bLost, FindState, Do](EMatchPhase Phase, double Time, TFunction<void()> Step)
		{
			const auto Ready = [bLost, FindState, Phase, Time]()
			{
				const AMatchState* State = FindState();
				return *bLost || (State && State->IsSetUp() && State->GetRules().GetPhase() == Phase && State->GetRules().GetPhaseTime() >= Time);
			};
			const FString Complaint = FString::Printf(TEXT("the match never got to %s"), *UEnum::GetValueAsString(Phase));
			FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FUntilCommand(Ready, [&Test, bLost, Complaint]() { Test.AddError(Complaint); return *bLost = true; }, 20.f)));
			Do(Step);
		};
		const auto Shoot = [At, bThumbs](EMatchPhase Phase, double Time, const TCHAR* Name)
		{
			At(Phase, Time, [Name, bThumbs]() { Capture(FString(bThumbs ? TEXT("show_phone_") : TEXT("show_")) + Name); });
		};
		const auto Score = [At, FindState](EFootballTeam Team)
		{
			At(EMatchPhase::Playing, 1.0, [FindState, Team]()
			{
				constexpr double PastTheLine = 60.0;
				FindState()->GetBall()->PlaceAt(FVector((FindState()->GetArena().HalfLength + PastTheLine) * Football::AttackSign(Team), 0, 0));
			});
		};

		// The second match is the one to ask what they think of the game after.
		UFeedbackSave::Forget();
		for (int32 Match = 2; Match < UJustFootballSettings::Get().Feedback.FirstAsk; ++Match)
		{
			UFeedbackSave::NoteMatch();
		}
		GEngine->Exec(AutomationCommon::GetAnyGameWorld(), *FString::Printf(TEXT("open /Game/Maps/Arena1v1?game=Match?NoPowerUps?Venue=Park%s"), bThumbs ? TEXT("?Touch") : TEXT("")));
		Shoot(EMatchPhase::Kickoff, 0.12, TEXT("01_clash"));
		Shoot(EMatchPhase::Kickoff, 0.8, TEXT("02_versus"));
		Shoot(EMatchPhase::Kickoff, 1.8, TEXT("03_ready"));
		Shoot(EMatchPhase::Playing, 0.2, TEXT("04_play"));
		Score(EFootballTeam::Home);
		Shoot(EMatchPhase::GoalScored, 0.25, TEXT("05_goal"));
		Shoot(EMatchPhase::GoalScored, 1.2, TEXT("06_goal_quip"));
		Shoot(EMatchPhase::Kickoff, 1.2, TEXT("07_match_point"));
		At(EMatchPhase::Playing, 0.5, [&Test, bThumbs]() { Test.TestEqual("the help has made way by now", FindPlayer()->IsHelpVisible(), false); });
		Score(EFootballTeam::Home);
		At(EMatchPhase::Finished, 0.3, [&Test, FindFullTime]() { Test.TestFalse("the result comes first", FindFullTime().IsValid()); });
		At(EMatchPhase::Finished, 2.8, [&Test, FindFullTime, bThumbs]()
		{
			const TSharedPtr<SFullTime> Screen = FindFullTime();
			if (Test.TestTrue("then there is the choice of what to do", Screen.IsValid()))
			{
				Test.TestTrue("with the keyboard", Screen->HasKeyboardFocus());
				Test.TestFalse("and no lobby to go back to", Screen->HasButton(EFullTimeButton::Lobby));
				Test.TestFalse("nor any questions", Screen->GetFaces().IsValid());
				Capture(bThumbs ? TEXT("show_phone_08_win") : TEXT("show_08_win"));
			}
		});
		At(EMatchPhase::Finished, 3.0, []() { Tap(EKeys::Escape); });
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FWaitLatentCommand(0.5f)));
		Do([&Test]()
		{
			const TSharedPtr<SPauseMenu> Menu = FindPauseMenu();
			if (Test.TestTrue("Escape still opens the pause menu", Menu.IsValid()))
			{
				Tap(EKeys::Escape);
			}
		});
		At(EMatchPhase::Finished, 3.2, [&Test, FindFullTime]()
		{
			const TSharedPtr<SFullTime> Screen = FindFullTime();
			Test.TestFalse("and closes it", FindPauseMenu().IsValid());
			if (Test.TestTrue("the choice is still there", Screen.IsValid()))
			{
				Test.TestTrue("and has the keyboard back", Screen->HasKeyboardFocus());
				Click(*Screen->GetButton(EFullTimeButton::Rematch));
			}
		});
		At(EMatchPhase::Kickoff, 0.5, [&Test, FindState, FindFullTime]()
		{
			Test.TestEqual("it starts again from nothing", FindState()->GetRules().GetScore(EFootballTeam::Home), 0);
			Test.TestFalse("the choice has gone", FindFullTime().IsValid());
			Test.TestTrue("the player is in control again", FSlateApplication::Get().GetKeyboardFocusedWidget() == FSlateApplication::Get().GetGameViewport());
		});
		Score(EFootballTeam::Away);
		Shoot(EMatchPhase::GoalScored, 1.2, TEXT("09_conceded"));
		Score(EFootballTeam::Away);
		Shoot(EMatchPhase::Finished, 2.6, TEXT("10_loss"));
		At(EMatchPhase::Finished, 2.8, [&Test, FindFullTime]()
		{
			const TSharedPtr<SFullTime> Screen = FindFullTime();
			if (Test.TestTrue("full time again", Screen.IsValid()) && Test.TestTrue("they are asked what they think", Screen->GetFaces().IsValid()))
			{
				Click(*Screen->GetFaces()->GetButton(EMood::Great));
			}
		});
		Shoot(EMatchPhase::Finished, 3.3, TEXT("11_feedback"));
		At(EMatchPhase::Finished, 3.5, [&Test, FindFullTime]()
		{
			const TSharedPtr<SFullTime> Screen = FindFullTime();
			const TSharedPtr<SFeedback> Feedback = Screen ? Screen->GetFeedback() : nullptr;
			if (Test.TestTrue("there is room to say more", Feedback.IsValid()))
			{
				Tap(EKeys::R);
				Test.TestTrue("R is only a letter there", FindFullTime() == Screen);
				Click(*Feedback->GetButton(EFeedbackButton::Send));
			}
		});
		Shoot(EMatchPhase::Finished, 4.0, TEXT("12_thanks"));
		At(EMatchPhase::Finished, 4.2, [&Test, FindFullTime]()
		{
			const TSharedPtr<SFullTime> Screen = FindFullTime();
			const TSharedPtr<SFeedback> Feedback = Screen ? Screen->GetFeedback() : nullptr;
			Test.TestTrue("it is sent", UFeedbackSave::Load()->Ask.bSent && UFeedbackSave::Load()->Unsent.Num() == 1);
			if (Test.TestTrue("and they are thanked", Feedback && Feedback->HasSent()))
			{
				Click(*Feedback->GetButton(EFeedbackButton::Done));
				Test.TestFalse("which goes away", Screen->GetFeedback().IsValid());
			}
			UFeedbackSave::Forget();
		});
		At(EMatchPhase::Finished, 4.5, [&Test, FindFullTime]()
		{
			const TSharedPtr<SFullTime> Screen = FindFullTime();
			if (Test.TestTrue("the choice of what to do is still there", Screen.IsValid()))
			{
				Test.TestTrue("with the keyboard", Screen->HasKeyboardFocus());
				Click(*Screen->GetButton(EFullTimeButton::Leave));
			}
		});
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FUntilCommand([bLost]() { return *bLost || FindMenu().IsValid(); }, [&Test]() { Test.AddError(TEXT("Main Menu never opened the menu")); return true; }, 30.f)));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayAgainTest, "JustFootball.Play.introduces both sides and plays again at the press of a button",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayAgainTest::RunTest(const FString&)
{
	PlayAgain(*this, false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchAgainTest, "JustFootball.PlayTouch.introduces both sides and plays again on a phone",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayTouchAgainTest::RunTest(const FString&)
{
	PlayAgain(*this, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayFirstTimeTest, "JustFootball.PlayTutorial.comes before the first match, and after that only when asked for",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayFirstTimeTest::RunTest(const FString&)
{
	using namespace MainMenuTest;

	/** Long enough for the buttons to finish popping in. */
	constexpr float IntroTime = 2.f;

	const auto Do = [](TFunction<void()> Step, float Pause = 0.5f)
	{
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FFunctionLatentCommand([Step]() { Step(); return true; })));
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FWaitLatentCommand(Pause)));
	};
	const auto Until = [this](TFunction<bool()> Ready, const TCHAR* Complaint)
	{
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FUntilCommand(Ready, [this, Complaint]() { AddError(Complaint); return true; }, 30.f)));
	};
	const auto FindState = []() { return AMatchState::In(AutomationCommon::GetAnyGameWorld()); };
	const auto IsTutorialOn = [FindState]() { return IsMatchOn() && FindState()->GetTutorial(); };
	const auto OpenMenu = [Do, Until]()
	{
		Do([]() { GEngine->Exec(AutomationCommon::GetAnyGameWorld(), TEXT("open /Game/Maps/Arena1v1")); });
		Until([]() { return FindMenu().IsValid(); }, TEXT("the menu never opened"));
		Do([]() {}, IntroTime);
	};
	const auto ClickOn = [Do](EMainMenuButton Button)
	{
		Do([Button]()
		{
			if (const TSharedPtr<SMainMenu> Menu = FindMenu())
			{
				Click(*Menu->GetButton(Button));
			}
		});
	};

	UTutorialSave::Forget();
	UVenueSave::Forget();
	OpenMenu();
	Do([]() { Capture(TEXT("tutorial_0_menu")); });
	ClickOn(EMainMenuButton::Play);
	Until(IsTutorialOn, TEXT("the first Play did not start the tutorial"));

	// Leaves in the middle of it, which still counts as having had it.
	OpenMenu();
	ClickOn(EMainMenuButton::Play);
	Do([this]()
	{
		const TSharedPtr<SMainMenu> Menu = FindMenu();
		TestTrue("the second Play asks who to play", Menu.IsValid() && Menu->IsChoosingRival());
	});
	ClickOn(EMainMenuButton::Back);
	ClickOn(EMainMenuButton::Settings);
	Do([]()
	{
		if (const TSharedPtr<SMainMenu> Menu = FindMenu())
		{
			Click(*Menu->GetSettings()->GetButton(ESettingsButton::Tutorial));
		}
	});
	Until(IsTutorialOn, TEXT("the Tutorial button did not start it"));
	Do([FindState]()
	{
		constexpr double PastTheLine = 60.0;
		if (AMatchState* State = FindState())
		{
			State->GetBall()->PlaceAt(FVector(State->GetArena().HalfLength + PastTheLine, 0, 0));
		}
	});
	Until([]() { return FindPlayer() && FindPlayer()->GetFullTime().IsValid(); }, TEXT("the goal did not end the tutorial"));
	Do([]() {}, 1.f);
	Do([]()
	{
		if (const TSharedPtr<SFullTime> Screen = FindPlayer() ? FindPlayer()->GetFullTime() : nullptr)
		{
			Click(*Screen->GetButton(EFullTimeButton::Rematch));
		}
	});
	Until([FindState]() { return IsMatchOn() && !FindState()->GetTutorial(); }, TEXT("Play Now did not go on to a match"));
	Do([this, FindState]()
	{
		if (const AMatchState* State = FindState())
		{
			TestEqual("against somebody", State->GetPlayers().Num(), 2);
			TestTrue("the player is in control", FSlateApplication::Get().GetKeyboardFocusedWidget() == FSlateApplication::Get().GetGameViewport());
		}
	});
	return true;
}

#endif
