#include "Player/FootballPlayerController.h"
#include "AI/FootballView.h"
#include "Audio/GameAudio.h"
#include "Ball/MatchBall.h"
#include "Community/Feedback.h"
#include "Core/JustFootballSettings.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Camera/CameraActor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "InputActionValue.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Match/FootballMatch.h"
#include "Match/MatchState.h"
#include "Online/MatchLobbies.h"
#include "Online/LobbySave.h"
#include "Online/MatchLink.h"
#include "Player/CursorAim.h"
#include "Player/FootballCamera.h"
#include "Player/FootballInput.h"
#include "Player/Footballer.h"
#include "UI/FullTime.h"
#include "UI/LobbyScreen.h"
#include "UI/MainMenuMode.h"
#include "UI/PauseMenu.h"

namespace
{
	/** The mouse, when it stands in for a finger. Real ones are numbered below this. */
	constexpr int32 MouseFinger = static_cast<int32>(ETouchIndex::CursorPointerIndex);
}

AFootballPlayerController::AFootballPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
	bAutoManageActiveCameraTarget = false;
	Link = CreateDefaultSubobject<UMatchLink>("Link");
}

void AFootballPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// The host has one of these for somebody on another computer as well.
	if (IsLocalController())
	{
		TakeControls();
		UseTouchscreen(HasTouchscreen() || (GetNetMode() == NM_Client && UMatchLobbies::Get(this).UsesThumbs()));
	}
}

void AFootballPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	RemovePauseMenu();
	CloseFullTime();
	CloseLobby();
	Super::EndPlay(Reason);
}

void AFootballPlayerController::TakeControls()
{
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
	SetInputMode(InputMode);
}

void AFootballPlayerController::HandControlsTo(const TSharedPtr<SWidget>& Screen)
{
	Touchscreen.LiftAll();
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Screen);
	SetInputMode(InputMode);
}

void AFootballPlayerController::PassControlsOn()
{
	if (PauseMenu || Lobby)
	{
		return;
	}
	if (FullTime)
	{
		HandControlsTo(FullTime);
		return;
	}
	TakeControls();

	// The keyboard was with the button that has just gone.
	FSlateApplication::Get().SetAllUserFocusToGameViewport();
}

void AFootballPlayerController::OpenPauseMenu()
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	const bool bOnline = GetNetMode() != NM_Standalone;
	if (PauseMenu || Lobby || !Viewport || (!bOnline && !SetPause(true)))
	{
		return;
	}
	FSimpleDelegate ToLobby;
	if (bOnline && HasAuthority())
	{
		ToLobby.BindUObject(this, &AFootballPlayerController::ReturnToLobby);
	}
	SAssignNew(PauseMenu, SPauseMenu)
		.Thumbs(bTouchscreen)
		.Online(bOnline)
		.Volumes_Lambda([this]() { return UGameAudio::In(this)->GetVolumes(); })
		.OnVolumes_Lambda([this](const FVolumes& Volumes) { UGameAudio::In(this)->SetVolumes(Volumes); })
		.OnResume_UObject(this, &AFootballPlayerController::Resume)
		.OnLobby(ToLobby)
		.OnMainMenu_UObject(this, &AFootballPlayerController::GoToMainMenu);
	Viewport->AddViewportWidgetContent(PauseMenu.ToSharedRef());
	HandControlsTo(PauseMenu);
}

void AFootballPlayerController::RemovePauseMenu()
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (PauseMenu && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(PauseMenu.ToSharedRef());
	}
	PauseMenu.Reset();
}

void AFootballPlayerController::Resume()
{
	RemovePauseMenu();
	if (GetNetMode() == NM_Standalone)
	{
		SetPause(false);
	}
	PassControlsOn();
}

void AFootballPlayerController::TickFullTime(const AMatchState& Match)
{
	/** Long enough that a thumb still playing does not skip the result. */
	constexpr double ShowResult = 1.0;

	const FMatchRules& Rules = Match.GetRules();
	if (Rules.GetPhase() == EMatchPhase::Finished && Footballer && !Lobby)
	{
		if (!FullTime && !PauseMenu && Rules.GetPhaseTime() > ShowResult)
		{
			OpenFullTime();
		}
	}
	else if (FullTime)
	{
		CloseFullTime();
		PassControlsOn();
	}

	// Whoever has seen a goal knows the way by now, and it can always be asked for again.
	if (Rules.GetPhase() == EMatchPhase::GoalScored && !bHelpTidied)
	{
		bHelpTidied = true;
		bHelpVisible = false;
	}
}

void AFootballPlayerController::OpenFullTime()
{
	/** Over the HUD, and under the pause menu. */
	constexpr int32 BehindPauseMenu = -5;

	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport)
	{
		return;
	}
	const AMatchState& Match = *AMatchState::In(this);
	FSimpleDelegate ToLobby;
	if (Match.IsOnline() && HasAuthority())
	{
		ToLobby.BindUObject(this, &AFootballPlayerController::ReturnToLobby);
	}
	const auto HasAsked = [this](bool bMyself)
	{
		const AMatchState* Now = AMatchState::In(this);
		return Now && Now->IsOnline() && (bMyself ? Now->GetMyself() : Now->GetOther()).bAgain;
	};

	// Not while somebody at the other end is waiting for a rematch.
	UFeedbackSave* Save = UFeedbackSave::Load();
	const bool bAskFeedback = !Match.IsOnline() && !Match.GetTutorial() && Save->Ask.IsDue(FDateTime::Now(), UJustFootballSettings::Get().Feedback);
	if (bAskFeedback)
	{
		Save->Ask.NoteAsked(FDateTime::Now());
		Save->Store();
	}
	SAssignNew(FullTime, SFullTime)
		.Thumbs(bTouchscreen)
		.Online(Match.IsOnline())
		.Tutorial(Match.GetTutorial() != nullptr)
		.Rival(FText::FromString(Match.GetOther().Name))
		.Waiting_Lambda([HasAsked]() { return HasAsked(true); })
		.RivalReady_Lambda([HasAsked]() { return HasAsked(false); })
		.OnRematch_UObject(this, &AFootballPlayerController::OnRematch)
		.OnLobby(ToLobby)
		.OnLeave_UObject(this, &AFootballPlayerController::GoToMainMenu)
		.AskFeedback(bAskFeedback)
		.OnFeedback_Static(&Feedback::Send)
		.OnPause_UObject(this, &AFootballPlayerController::OpenPauseMenu);
	Viewport->AddViewportWidgetContent(FullTime.ToSharedRef(), BehindPauseMenu);
	HandControlsTo(FullTime);
}

void AFootballPlayerController::CloseFullTime()
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (FullTime && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(FullTime.ToSharedRef());
	}
	FullTime.Reset();
}

void AFootballPlayerController::GoToMainMenu()
{
	if (GetNetMode() != NM_Standalone)
	{
		LeaveLobby();
		return;
	}

	RemovePauseMenu();
	CloseFullTime();
	const FString Menu = FString::Printf(TEXT("game=%s%s"), *AMainMenuMode::StaticClass()->GetPathName(), HasPhoneMenus() ? TEXT("?Touch") : TEXT(""));
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/Arena1v1"), true, Menu);
}

void AFootballPlayerController::GoToMatch()
{
	RemovePauseMenu();
	CloseFullTime();
	AFootballMatch::Open(this, EMatchMode::OneVsOne, HasPhoneMenus());
}

bool AFootballPlayerController::HasPhoneMenus() const
{
	const AGameModeBase* Match = GetWorld()->GetAuthGameMode();
	return Match && UGameplayStatics::HasOption(Match->OptionsString, TEXT("Touch"));
}

bool AFootballPlayerController::HasTouchscreen()
{
	return PLATFORM_ANDROID || PLATFORM_IOS || FSlateApplication::Get().IsFakingTouchEvents();
}

void AFootballPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	Input = UFootballInput::Create(this);
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(Input->Mapping, 0);
	}

	UEnhancedInputComponent* Bindings = CastChecked<UEnhancedInputComponent>(InputComponent);
	for (const UInputAction* Polled : {Input->Move, Input->Strike, Input->Skill, Input->Jump, Input->Lunge, Input->Sprint, Input->CloseControl})
	{
		Bindings->BindActionValue(Polled);
	}
	Bindings->BindAction(Input->CycleCamera, ETriggerEvent::Started, this, &AFootballPlayerController::OnCycleCamera);
	Bindings->BindAction(Input->Zoom, ETriggerEvent::Triggered, this, &AFootballPlayerController::OnZoom);
	Bindings->BindAction(Input->ToggleHelp, ETriggerEvent::Started, this, &AFootballPlayerController::OnToggleHelp);
	Bindings->BindAction(Input->Rematch, ETriggerEvent::Started, this, &AFootballPlayerController::OnRematch);
	Bindings->BindAction(Input->ToggleTouchscreen, ETriggerEvent::Started, this, &AFootballPlayerController::OnToggleTouchscreen);
	Bindings->BindAction(Input->Pause, ETriggerEvent::Started, this, &AFootballPlayerController::OpenPauseMenu);
}

void AFootballPlayerController::Play(AFootballer* InFootballer)
{
	Footballer = InFootballer;
	if (HasAuthority())
	{
		Possess(Footballer);
	}
	else
	{
		// Only the host can possess anybody, but this side moves its own copy all the same.
		Footballer->AddTickPrerequisiteActor(this);
	}
}

void AFootballPlayerController::JoinIn(const AMatchState& Match)
{
	// The host has nothing worth looking at for this side's camera.
	PlayerCameraManager->bClientSimulatingViewTarget = true;
	Play(Match.GetMe());
	Follow(Match.GetMe(), Match.GetBall());
}

void AFootballPlayerController::TickLobby(const AMatchState& Match)
{
	if (Match.IsInLobby() && !Lobby)
	{
		OpenLobby(Match);
	}
	else if (!Match.IsInLobby() && Lobby)
	{
		CloseLobby();
		PassControlsOn();
		if (FootballCamera)
		{
			SetViewTarget(FootballCamera);
			FootballCamera->Snap();
		}
	}
	if (Lobby)
	{
		FLobbyView View;
		View.Settings = Match.GetSettings();
		View.Host = Match.GetHost();
		View.Guest = Match.GetGuest();
		View.bHosting = HasAuthority();
		View.Address = View.bHosting ? OwnAddress : FString();
		View.bOnline = UMatchLobbies::Get(this).IsHostingOnline();
		View.bListed = UMatchLobbies::Get(this).IsAdvertisedOnline();
		Lobby->Show(View);
	}
}

void AFootballPlayerController::OpenLobby(const AMatchState& Match)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport || !Match.GetLobbyCamera())
	{
		return;
	}
	RemovePauseMenu();
	CloseFullTime();
	SetViewTarget(Match.GetLobbyCamera());
	OwnAddress = UMatchLobbies::Get(this).IsHostingOnline() ? FString() : UMatchLobbies::GetOwnAddress(*GetWorld());

	FLobbyView View;
	View.Settings = Match.GetSettings();
	View.bHosting = HasAuthority();
	const AFootballMatch* Host = GetWorld()->GetAuthGameMode<AFootballMatch>();
	SAssignNew(Lobby, SLobby)
		.Thumbs(bTouchscreen)
		.View(View)
		.Password(Host ? Host->GetPassword() : FString())
		.OnChanged_UObject(this, &AFootballPlayerController::ChangeLobby)
		.OnStart_UObject(this, &AFootballPlayerController::StartFromLobby)
		.OnLeave_UObject(this, &AFootballPlayerController::LeaveLobby);
	Viewport->AddViewportWidgetContent(Lobby.ToSharedRef());
	HandControlsTo(Lobby);
}

void AFootballPlayerController::CloseLobby()
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (Lobby && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Lobby.ToSharedRef());
	}
	Lobby.Reset();
}

void AFootballPlayerController::ChangeLobby(const FLobbySettings& Settings, const FString& Password)
{
	if (AFootballMatch* Match = GetWorld()->GetAuthGameMode<AFootballMatch>())
	{
		Match->ChangeSettings(Settings, Password);

		// For the next time they host.
		ULobbySave* Save = ULobbySave::Load();
		Save->Settings = AMatchState::In(this)->GetSettings();

		// A lobby that is only called after them should follow them if they change their name.
		FLobbySettings Unnamed;
		Unnamed.Tidy(Save->PlayerName);
		if (Save->Settings.Name == Unnamed.Name)
		{
			Save->Settings.Name.Reset();
		}
		Save->Store();
	}
}

void AFootballPlayerController::StartFromLobby()
{
	if (AFootballMatch* Match = GetWorld()->GetAuthGameMode<AFootballMatch>())
	{
		Match->StartFromLobby();
	}
}

void AFootballPlayerController::ReturnToLobby()
{
	if (AFootballMatch* Match = GetWorld()->GetAuthGameMode<AFootballMatch>())
	{
		Match->ReturnToLobby();
	}
}

void AFootballPlayerController::LeaveLobby()
{
	RemovePauseMenu();
	CloseFullTime();
	CloseLobby();
	UMatchLobbies::Get(this).Leave();
}

void AFootballPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (HasAuthority() && !IsLocalController())
	{
		Link->PassOnControls(DeltaTime);
	}
}

void AFootballPlayerController::Follow(AFootballer* Subject, AMatchBall* Ball)
{
	MatchBall = Ball;
	if (!FootballCamera)
	{
		FootballCamera = GetWorld()->SpawnActor<AFootballCamera>();
	}
	FootballCamera->Follow(Subject, Ball);
	if (!Lobby)
	{
		SetViewTarget(FootballCamera);
	}
}

void AFootballPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	const AMatchState* Match = AMatchState::In(this);
	if (Match && Match->IsOnline() && Match->IsSetUp())
	{
		if (Footballer != Match->GetMe() && !HasAuthority())
		{
			JoinIn(*Match);
		}
		TickLobby(*Match);
	}
	if (Match && Match->IsSetUp())
	{
		TickFullTime(*Match);
	}
	if (bPausePressed)
	{
		bPausePressed = false;
		OpenPauseMenu();
	}
	const bool bPaused = PauseMenu && GetNetMode() == NM_Standalone;
	if (bPaused || Lobby || !Footballer || !Input)
	{
		return;
	}

	FitTouchscreen();
	DragMouse();
	const FFootballerIntent Intent = ReadIntent();
	Footballer->SetIntent(Intent);
	if (!HasAuthority())
	{
		Footballer->SetEasy(bTouchscreen);
		Link->Say(*Footballer, Intent, bTouchscreen, DeltaTime);
	}
}

FFootballerIntent AFootballPlayerController::ReadIntent()
{
	if (Script)
	{
		return Script();
	}
	if (PauseMenu)
	{
		// The match goes on without them, so they stand still.
		FFootballerIntent Nothing;
		Nothing.AimPoint = Footballer->GetIntent().AimPoint;
		return Nothing;
	}
	return bTouchscreen ? ReadThumbs() : ReadKeys();
}

FFootballerIntent AFootballPlayerController::ReadKeys()
{
	FFootballerIntent Intent;
	Intent.Move = ReadMove(FVector2D::ZeroVector);
	Intent.AimPoint = ReadAim();
	Intent.bStrikeHeld = IsHeld(Input->Strike);
	Intent.bJumpHeld = IsHeld(Input->Jump);
	const bool bRightHeld = IsHeld(Input->Lunge);
	const bool bCanPass = Footballer->CanPass() && MatchBall.IsValid();
	if (bCanPass)
	{
		Claim.Read(Football::See(*Footballer, *MatchBall), UJustFootballSettings::Get());
	}
	if (bRightHeld && !bRightWasHeld)
	{
		bRightPasses = bCanPass && Claim.IsToPass();
	}
	bRightWasHeld = bRightHeld;
	Intent.bPassHeld = bRightHeld && bRightPasses;
	Intent.bLungeHeld = bRightHeld && !bRightPasses;
	Intent.bSprint = IsHeld(Input->Sprint) || bDashing;
	Intent.bCloseControl = IsHeld(Input->CloseControl);
	Intent.Skill = SkillKeys.Read(IsHeld(Input->Skill), ReadMoveKeys(), Intent.bStrikeHeld, Intent.bCloseControl, GetWorld()->GetTimeSeconds());
	return Intent;
}

FFootballerIntent AFootballPlayerController::ReadThumbs()
{
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	const AMatchState* Match = AMatchState::In(this);
	if (!Match || !MatchBall.IsValid())
	{
		return FFootballerIntent();
	}

	FThumbReading Thumbs = Touchscreen.Read(Settings.Touchscreen);
	const FVector2D Move = ReadMove(Thumbs.Move);

	// On a computer there is only one finger, so WASD can be the stick and space the small button.
	Thumbs.bSprint |= Thumbs.Move.IsZero() && !Move.IsZero();
	if (IsHeld(Input->Jump))
	{
		Thumbs.Hold(EThumbButton::Second);
	}
	return ThumbPlay.Think(Football::See(*Footballer, *MatchBall), Thumbs, Move, Settings);
}

bool AFootballPlayerController::IsHeld(const UInputAction* Action) const
{
	return CastChecked<UEnhancedInputComponent>(InputComponent)->GetBoundActionValue(Action).Get<bool>();
}

FVector2D AFootballPlayerController::ReadMoveKeys() const
{
	return CastChecked<UEnhancedInputComponent>(InputComponent)->GetBoundActionValue(Input->Move).Get<FVector2D>().GetSafeNormal();
}

FVector2D AFootballPlayerController::ReadMove(const FVector2D& Stick)
{
	constexpr double DoubleTapTime = 0.28;
	constexpr double SameDirection = 0.7;

	const FVector2D Keys = ReadMoveKeys();

	if (Keys.IsNearlyZero())
	{
		bDashing = false;
	}
	else if (LastMove.IsNearlyZero())
	{
		const double Now = GetWorld()->GetRealTimeSeconds();
		bDashing = Now - LastTapTime < DoubleTapTime && FVector2D::DotProduct(Keys, LastTapDirection) > SameDirection;
		LastTapTime = Now;
		LastTapDirection = Keys;
	}
	LastMove = Keys;

	const double Yaw = FootballCamera ? FootballCamera->GetActorRotation().Yaw : 0.0;
	const FVector2D Push = Stick.IsZero() ? Keys : Stick;
	return FVector2D(Push.Y, Push.X).GetRotated(Yaw);
}

FVector AFootballPlayerController::ReadAim() const
{
	FVector Origin;
	FVector Direction;
	if (DeprojectMousePositionToWorld(Origin, Direction))
	{
		LastAim = CursorAim::PointFromRay(Origin, Direction, MatchBall.IsValid() ? MatchBall->GetArena() : UJustFootballSettings::Get().Arena);
	}
	return LastAim;
}

void AFootballPlayerController::FitTouchscreen()
{
	int32 Width = 0;
	int32 Height = 0;
	GetViewportSize(Width, Height);
	if (Width > 0 && Height > 0)
	{
		TouchscreenScale = Height / FTouchscreen::Height;
		Touchscreen.SetWidth(Width / TouchscreenScale);

		FMargin Safe;
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().GetSafeZoneSize(Safe, FVector2f(Width, Height));
		}
		Touchscreen.SetSafeArea(Safe.Left / TouchscreenScale, Safe.Right / TouchscreenScale);
	}
	Touchscreen.SetPassing(Footballer->CanPass());
}

void AFootballPlayerController::UseTouchscreen(bool bUse)
{
	bTouchscreen = bUse;
	ThumbPlay.Reset();
	Touchscreen.LiftAll();
	CurrentMouseCursor = bUse ? EMouseCursor::Hand : EMouseCursor::Crosshairs;
}

bool AFootballPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	// Slate can turn the mouse into a finger too, but CommonInput switches that off as soon as it sees a touch.
	if (Params.Key == EKeys::LeftMouseButton)
	{
		FVector2D Pixel;
		if (Params.Event == IE_Released)
		{
			Touchscreen.Lift(MouseFinger);
		}
		else if (bTouchscreen && GetMousePosition(Pixel.X, Pixel.Y))
		{
			PressFinger(MouseFinger, Pixel);
			return true;
		}
	}
	return Super::InputKey(Params);
}

bool AFootballPlayerController::InputTouch(const FTouchId TouchId, const ETouchType::Type Type, const FVector2D& TouchLocation, const float Force, const uint64 Timestamp)
{
	const int32 Finger = static_cast<int32>(TouchId.GetIndex());
	if (Type == ETouchType::Ended)
	{
		Touchscreen.Lift(Finger);
	}
	else if (bTouchscreen && Type == ETouchType::Began)
	{
		PressFinger(Finger, TouchLocation);
	}
	else if (bTouchscreen)
	{
		DragFinger(Finger, TouchLocation);
	}
	return Super::InputTouch(TouchId, Type, TouchLocation, Force, Timestamp);
}

void AFootballPlayerController::PressFinger(int32 Finger, const FVector2D& Pixel)
{
	const TOptional<EThumbButton> Button = Touchscreen.Press(Finger, Pixel / TouchscreenScale);
	if (Button == EThumbButton::Help)
	{
		OnToggleHelp();
	}
	else if (Button == EThumbButton::Pause)
	{
		bPausePressed = true;
	}
	else if (Button.IsSet())
	{
		// Whoever is playing has read it. A thumb that only waits for the kickoff may not have.
		const AMatchState* Match = AMatchState::In(this);
		bHelpVisible &= Match && Match->GetRules().GetPhase() == EMatchPhase::Kickoff;
	}
}

void AFootballPlayerController::DragFinger(int32 Finger, const FVector2D& Pixel)
{
	Touchscreen.Drag(Finger, Pixel / TouchscreenScale, UJustFootballSettings::Get().Touchscreen);
}

void AFootballPlayerController::DragMouse()
{
	FVector2D Pixel;
	if (GetMousePosition(Pixel.X, Pixel.Y))
	{
		DragFinger(MouseFinger, Pixel);
	}
}

void AFootballPlayerController::FlushPressedKeys()
{
	Super::FlushPressedKeys();

	// The window lost focus, so nobody will say when the fingers lift.
	Touchscreen.LiftAll();
}

void AFootballPlayerController::OnToggleTouchscreen()
{
	UseTouchscreen(!bTouchscreen);
}

void AFootballPlayerController::OnCycleCamera()
{
	if (FootballCamera)
	{
		FootballCamera->CycleMode();
	}
}

void AFootballPlayerController::OnZoom(const FInputActionValue& Value)
{
	constexpr double ZoomStep = 0.08;
	if (FootballCamera)
	{
		FootballCamera->AddZoom(-Value.Get<float>() * ZoomStep);
	}
}

void AFootballPlayerController::OnToggleHelp()
{
	bHelpVisible = !bHelpVisible;
}

void AFootballPlayerController::OnRematch()
{
	if (const AMatchState* State = AMatchState::In(this); State && State->GetTutorial())
	{
		if (State->GetRules().GetPhase() == EMatchPhase::Finished)
		{
			GoToMatch();
		}
		return;
	}
	if (AFootballMatch* Match = GetWorld()->GetAuthGameMode<AFootballMatch>())
	{
		Match->AskForRematch(true);
	}
	else if (GetNetMode() == NM_Client)
	{
		Link->AskForRematch();
	}
}
