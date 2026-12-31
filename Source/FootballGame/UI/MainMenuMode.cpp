#include "UI/MainMenuMode.h"
#include "Audio/GameAudio.h"
#include "Community/Feedback.h"
#include "Community/Reminders.h"
#include "Community/Updates.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Locker/LockerSave.h"
#include "Locker/LockerSession.h"
#include "Match/FootballMatch.h"
#include "Match/Tutorial.h"
#include "Misc/CoreDelegates.h"
#include "MoviePlayer.h"
#include "Online/EpicLogin.h"
#include "Online/MatchLobbies.h"
#include "Online/LobbySave.h"
#include "Player/FootballPlayerController.h"
#include "TimerManager.h"
#include "UI/Locker.h"
#include "UI/LockerWidgets.h"
#include "UI/MainMenu.h"
#include "UI/MainMenuStage.h"
#include "UI/PictureBooth.h"
#include "UI/Shop.h"
#include "UI/UpdateScreen.h"
#include "UI/Versus.h"

namespace
{
	/** The app stores want this reachable from inside the game. It is PRIVACY.md in this repo. */
	const TCHAR* const PrivacyPolicy = TEXT("https://github.com/AhsanZX97/FootballGame/blob/main/PRIVACY.md");
}

AMainMenuController::AMainMenuController()
{
	bShowMouseCursor = true;
	bAutoManageActiveCameraTarget = false;
}

void AMainMenuController::OpenMenu(AMainMenuStage* InStage, bool bInThumbs)
{
	bThumbs = bInThumbs;
	Stage = InStage;
	Stage->StandAside(FLockerSizes::For(bThumbs).PlayerLeft);
	Stage->StandOnTheRight(SMainMenu::PlayerFromRight, bThumbs);
	SetViewTarget(Stage);

	// Only a phone sends any, but the switch is there whenever the menus look like a phone's.
	FOnRemindersFlipped OnReminders;
	if (bThumbs)
	{
		OnReminders.BindLambda([this](bool bOn) { UReminders::In(this)->TurnOn(bOn); });
	}

	Coins = ULockerSave::Load()->Wallet.GetCoins();
	Logo = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/T_Logo.T_Logo"));
	SAssignNew(Menu, SMainMenu)
		.Logo(Logo)
		.Thumbs(bThumbs)
		.Newcomer(UTutorialSave::IsNeeded())
		.Coins_Lambda([this]() { return Coins; })
		.Volumes_Lambda([this]() { return UGameAudio::In(this)->GetVolumes(); })
		.OnVolumes_Lambda([this](const FVolumes& Volumes) { UGameAudio::In(this)->SetVolumes(Volumes); })
		.OnVsComputer_UObject(this, &AMainMenuController::PlayMatch)
		.OnVsHuman_UObject(this, &AMainMenuController::OpenVersus)
		.OnCustomize_UObject(this, &AMainMenuController::OpenLocker)
		.OnShop_UObject(this, &AMainMenuController::OpenShop)
		.OnPrivacy_Lambda([]() { FPlatformProcess::LaunchURL(PrivacyPolicy, nullptr, nullptr); })
		.OnTutorial_UObject(this, &AMainMenuController::PlayTutorial)
		.Reminders_Lambda([this]() { return UReminders::In(this)->AreOn(); })
		.OnReminders(OnReminders)
		.OnFeedback_Static(&Feedback::Send)
		.OnTapped_UObject(this, &AMainMenuController::PokePlayer)
		.OnExit_UObject(this, &AMainMenuController::ExitGame);
	ShowOnScreen(Menu.ToSharedRef());

	// The loading screen is still up, and hands the keyboard to the game once it goes.
	GetMoviePlayer()->OnMoviePlaybackFinished().AddUObject(this, &AMainMenuController::TakeKeyboard);

	// Once the menu is up. The phone's question would stop the game in the middle of loading.
	constexpr float BeforeAsking = 1.5f;
	FTimerHandle Asking;
	GetWorldTimerManager().SetTimer(Asking, FTimerDelegate::CreateWeakLambda(this, [this]() { UReminders::In(this)->AskOnce(); }), BeforeAsking, false);
	Feedback::SendWaiting();

	// And again whenever they come back, which may be from Google Play.
	Updates::Check();
	BackInFront = FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddStatic(&Updates::Check);

	// Whoever has just left a lobby, or not got into one, is likely to want another.
	if (UMatchLobbies::Get(this).TakeWasOnline())
	{
		OpenVersus();
	}
}

void AMainMenuController::ShowOnScreen(const TSharedRef<SWidget>& Widget)
{
	GetWorld()->GetGameViewport()->AddViewportWidgetContent(Widget);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Widget);
	SetInputMode(InputMode);
	Shown = Widget;
}

void AMainMenuController::TakeKeyboard()
{
	if (const TSharedPtr<SWidget> Widget = Shown.Pin())
	{
		FSlateApplication::Get().SetAllUserFocus(Widget);
	}
}

void AMainMenuController::TickUpdate()
{
	if (Updates::IsNeeded() == Update.IsValid())
	{
		return;
	}
	if (Update)
	{
		GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Update.ToSharedRef());
		Update.Reset();
		Shown = Covered;
		TakeKeyboard();
		return;
	}
	Covered = Shown;
	SAssignNew(Update, SUpdateScreen)
		.Thumbs(bThumbs)
		.OnUpdate_Static(&Updates::OpenStore)
		.OnExit_UObject(this, &AMainMenuController::ExitGame);
	ShowOnScreen(Update.ToSharedRef());
}

ULockerSave* AMainMenuController::StartDressing()
{
	ULockerSave* Save = ULockerSave::Load();
	Session = MakeShared<FLockerSession>(Save->Worn);
	DressedFor = Session->GetRevision();
	if (!Booth)
	{
		Booth = GetWorld()->SpawnActor<APictureBooth>();
	}
	GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Menu.ToSharedRef());
	return Save;
}

void AMainMenuController::StopDressing(const TSharedRef<SWidget>& Screen)
{
	GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Screen);
	Session.Reset();

	const ULockerSave* Save = ULockerSave::Load();
	Coins = Save->Wallet.GetCoins();
	Stage->Show(EStageView::Menu);
	Stage->Dress(Save->Worn);
	ShowOnScreen(Menu.ToSharedRef());
}

void AMainMenuController::OpenLocker()
{
	ULockerSave* Save = StartDressing();
	SAssignNew(Locker, SLocker)
		.Session(Session)
		.Save(Save)
		.Pictures(Booth)
		.Thumbs(bThumbs)
		.OnView_UObject(Stage.Get(), &AMainMenuStage::Show)
		.OnTurn_UObject(Stage.Get(), &AMainMenuStage::Turn)
		.OnZoom_UObject(Stage.Get(), &AMainMenuStage::Zoom)
		.OnSpin_UObject(Stage.Get(), &AMainMenuStage::SetSpinning)
		.OnBought_Lambda([]() { MenuSound::Play(EMenuSound::Bought); })
		.OnClosed_UObject(this, &AMainMenuController::CloseLocker);
	ShowOnScreen(Locker.ToSharedRef());
}

void AMainMenuController::CloseLocker()
{
	StopDressing(Locker.ToSharedRef());
	Locker.Reset();
}

void AMainMenuController::OpenShop()
{
	ULockerSave* Save = StartDressing();
	Stage->Show(EStageView::Whole);
	SAssignNew(Shop, SShop)
		.Session(Session)
		.Save(Save)
		.Pictures(Booth)
		.Thumbs(bThumbs)
		.OnTurn_UObject(Stage.Get(), &AMainMenuStage::Turn)
		.OnBought_Lambda([]() { MenuSound::Play(EMenuSound::Bought); })
		.OnClosed_UObject(this, &AMainMenuController::CloseShop);
	ShowOnScreen(Shop.ToSharedRef());
}

void AMainMenuController::CloseShop()
{
	StopDressing(Shop.ToSharedRef());
	Shop.Reset();
}

void AMainMenuController::OpenVersus()
{
	const ULobbySave* Save = ULobbySave::Load();
	UMatchLobbies& Lobbies = UMatchLobbies::Get(this);
	GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Menu.ToSharedRef());
	SAssignNew(Versus, SVersus)
		.Thumbs(bThumbs)
		.PlayerName(Save->PlayerName)
		.Address(Save->Address)
		.Message(Lobbies.TakeMessage())
		.OnNamed_Lambda([](const FString& Name)
		{
			ULobbySave* Named = ULobbySave::Load();
			Named->PlayerName = Lobby::TidyName(Name, Named->PlayerName);
			Named->Store();
		})
		.OnHost_UObject(this, &AMainMenuController::HostLobby)
		.OnJoin_UObject(this, &AMainMenuController::JoinLobby)
		.OnStopJoining_Lambda([this]() { UMatchLobbies::Get(this).StopJoining(); })
		.OnBack_UObject(this, &AMainMenuController::CloseVersus);
	ShowOnScreen(Versus.ToSharedRef());
	NextSearch = 0.0;
	UEpicLogin::Get(this).SignIn();
	Versus->ShowOnline(UEpicLogin::Get(this).IsHopeful());

	if (const FString Locked = Lobbies.TakeLockedAddress(); !Locked.IsEmpty())
	{
		Versus->AskPassword(Locked);
	}
}

void AMainMenuController::CloseVersus()
{
	GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Versus.ToSharedRef());
	Versus.Reset();
	ShowOnScreen(Menu.ToSharedRef());
}

void AMainMenuController::HostLobby()
{
	SetInputMode(FInputModeGameOnly());
	UMatchLobbies::Get(this).Host(bThumbs);
}

void AMainMenuController::JoinLobby(const FString& Address, const FString& Password)
{
	UMatchLobbies& Lobbies = UMatchLobbies::Get(this);
	if (Lobby::TidyAddress(Address) && !Lobbies.GetFound().ContainsByPredicate([&Address](const FFoundLobby& Lobby) { return Lobby.Address == Address; }))
	{
		// Typed in, so worth keeping.
		ULobbySave* Save = ULobbySave::Load();
		Save->Address = Address;
		Save->Store();
	}
	Lobbies.Join(Address, Password, bThumbs);
}

void AMainMenuController::TickVersus()
{
	constexpr double SearchEvery = 3.0;

	UMatchLobbies& Lobbies = UMatchLobbies::Get(this);
	const bool bJoining = Lobbies.IsJoining();
	Versus->ShowOnline(UEpicLogin::Get(this).IsHopeful());
	Versus->ShowJoining(bJoining);
	if (!bJoining && GetWorld()->GetRealTimeSeconds() > NextSearch)
	{
		NextSearch = GetWorld()->GetRealTimeSeconds() + SearchEvery;
		Lobbies.Search();
	}
	Versus->ShowLobbies(Lobbies.GetFound());
}

void AMainMenuController::EndPlay(const EEndPlayReason::Type Reason)
{
	FCoreDelegates::ApplicationHasEnteredForegroundDelegate.Remove(BackInFront);
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	for (const TSharedPtr<SWidget>& Widget : {TSharedPtr<SWidget>(Menu), TSharedPtr<SWidget>(Locker), TSharedPtr<SWidget>(Shop), TSharedPtr<SWidget>(Versus), TSharedPtr<SWidget>(Update)})
	{
		if (Widget && Viewport)
		{
			Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
	}
	Menu.Reset();
	Locker.Reset();
	Shop.Reset();
	Versus.Reset();
	Update.Reset();
	Super::EndPlay(Reason);
}

void AMainMenuController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	TickUpdate();
	if (Versus)
	{
		TickVersus();
	}
	if (Session && DressedFor != Session->GetRevision())
	{
		DressedFor = Session->GetRevision();
		Stage->Dress(Session->Get());
	}

	FVector Origin;
	FVector Direction;
	if (Stage && DeprojectMousePositionToWorld(Origin, Direction))
	{
		Stage->LookAlong(Origin, Direction);
	}
}

void AMainMenuController::PokePlayer(const FVector2D& Spot)
{
	int32 Width = 0;
	int32 Height = 0;
	GetViewportSize(Width, Height);
	FVector Origin;
	FVector Direction;
	if (DeprojectScreenPositionToWorld(Spot.X * Width, Spot.Y * Height, Origin, Direction) && Stage->Poke(Origin, Direction))
	{
		MenuSound::Play(EMenuSound::Pick);
	}
}

void AMainMenuController::PlayMatch(EMatchMode Mode)
{
	// Gives the keyboard back to the game. The match sets up the mouse for itself.
	SetInputMode(FInputModeGameOnly());
	AFootballMatch::Open(this, Mode, bThumbs);
}

void AMainMenuController::PlayTutorial()
{
	SetInputMode(FInputModeGameOnly());
	AFootballMatch::OpenTutorial(this, bThumbs);
}

void AMainMenuController::ExitGame()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

AMainMenuMode::AMainMenuMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AMainMenuController::StaticClass();
}

void AMainMenuMode::StartPlay()
{
	Super::StartPlay();

	AMainMenuStage* Stage = GetWorld()->SpawnActor<AMainMenuStage>();
	if (AMainMenuController* Controller = Cast<AMainMenuController>(GetWorld()->GetFirstPlayerController()))
	{
		Controller->OpenMenu(Stage, AFootballPlayerController::HasTouchscreen() || UGameplayStatics::HasOption(OptionsString, TEXT("Touch")));
	}
}
