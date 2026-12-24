#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Match/FootballMatch.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Player/FootballerAvatar.h"
#include "Tests/AutomationCommon.h"
#include "UI/MainMenu.h"
#include "UI/MainMenuMode.h"
#include "UI/MainMenuStage.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"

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
		Slate.ProcessMouseMoveEvent(FPointerEvent(0, At, At, TSet<FKey>(), EKeys::Invalid, 0.f, NoModifiers));
		Slate.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(0, At, At, Held, EKeys::LeftMouseButton, 0.f, NoModifiers));
		Slate.ProcessMouseButtonUpEvent(FPointerEvent(0, At, At, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, NoModifiers));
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

	bool IsMatchOn()
	{
		const UWorld* World = AutomationCommon::GetAnyGameWorld();
		const AFootballMatch* Match = World ? World->GetAuthGameMode<AFootballMatch>() : nullptr;
		return Match && Match->GetRules().GetPhase() == EMatchPhase::Playing;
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
	int32 Plays = 0;
	int32 Exits = 0;
	TSharedPtr<SMainMenu> Menu;

	void PressEnterOn(EMainMenuButton Button)
	{
		const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
		Menu->GetButton(Button)->OnKeyDown(FGeometry(), Enter);
		Menu->GetButton(Button)->OnKeyUp(FGeometry(), Enter);
	}
END_DEFINE_SPEC(FMainMenuSpec)

void FMainMenuSpec::Define()
{
	BeforeEach([this]()
	{
		Plays = 0;
		Exits = 0;
		SAssignNew(Menu, SMainMenu)
			.OnPlay_Lambda([this]() { ++Plays; })
			.OnExit_Lambda([this]() { ++Exits; });
	});
	AfterEach([this]() { Menu.Reset(); });

	It("plays when Play Now is pressed", [this]()
	{
		PressEnterOn(EMainMenuButton::Play);
		TestEqual("plays", Plays, 1);
		TestEqual("exits", Exits, 0);
	});

	It("exits when Exit is pressed", [this]()
	{
		PressEnterOn(EMainMenuButton::Exit);
		TestEqual("plays", Plays, 0);
		TestEqual("exits", Exits, 1);
	});

	It("greys out Customize and nothing else", [this]()
	{
		TestTrue("play", Menu->GetButton(EMainMenuButton::Play)->IsEnabled());
		TestFalse("customize", Menu->GetButton(EMainMenuButton::Customize)->IsEnabled());
		TestTrue("exit", Menu->GetButton(EMainMenuButton::Exit)->IsEnabled());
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

	// Without a game mode, as when the game starts.
	GEngine->Exec(AutomationCommon::GetAnyGameWorld(), TEXT("open /Game/Maps/Arena1v1"));
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return FindMenu().IsValid(); }, [this]() { AddError(TEXT("the menu never opened")); return true; }, 30.f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(IntroTime));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		const TSharedPtr<SMainMenu> Menu = FindMenu();
		if (!TestTrue("the menu is open", Menu.IsValid()))
		{
			return true;
		}
		const TArray<double> Heights = FeetAbovePitch();
		TestEqual("footballers", Heights.Num(), 2);
		for (const double Height : Heights)
		{
			TestNearlyEqual("height of their feet above the pitch", Height, 0.0, 1.0);
		}

		const TSharedRef<SWidget> Play = Menu->GetButton(EMainMenuButton::Play);
		const TSharedRef<SWidget> Exit = Menu->GetButton(EMainMenuButton::Exit);
		TestTrue("Play Now is picked to start with", Play->HasKeyboardFocus());
		Tap(EKeys::Down);
		TestTrue("down skips Customize and picks Exit", Exit->HasKeyboardFocus());
		Tap(EKeys::Up);
		TestTrue("up goes back to Play Now", Play->HasKeyboardFocus());

		Click(*Menu->GetButton(EMainMenuButton::Customize));
		TestTrue("clicking Customize does nothing", FindMenu() == Menu && Play->HasKeyboardFocus());
		Capture(TEXT("menu"));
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
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsMatchOn(); }, [this]() { AddError(TEXT("Play Now never started a match")); return true; }, 30.f));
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

#endif
