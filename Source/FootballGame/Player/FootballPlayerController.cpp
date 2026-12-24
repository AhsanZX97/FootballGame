#include "Player/FootballPlayerController.h"
#include "Ball/MatchBall.h"
#include "Core/JustFootballSettings.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputActionValue.h"
#include "Match/FootballMatch.h"
#include "Player/CursorAim.h"
#include "Player/FootballCamera.h"
#include "Player/FootballInput.h"
#include "Player/Footballer.h"

AFootballPlayerController::AFootballPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
	bAutoManageActiveCameraTarget = false;
}

void AFootballPlayerController::BeginPlay()
{
	Super::BeginPlay();

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
	SetInputMode(InputMode);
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
	for (const UInputAction* Polled : {Input->Move, Input->Strike, Input->Flick, Input->Jump, Input->Lunge, Input->Sprint, Input->CloseControl})
	{
		Bindings->BindActionValue(Polled);
	}
	Bindings->BindAction(Input->CycleCamera, ETriggerEvent::Started, this, &AFootballPlayerController::OnCycleCamera);
	Bindings->BindAction(Input->Zoom, ETriggerEvent::Triggered, this, &AFootballPlayerController::OnZoom);
	Bindings->BindAction(Input->ToggleHelp, ETriggerEvent::Started, this, &AFootballPlayerController::OnToggleHelp);
	Bindings->BindAction(Input->Rematch, ETriggerEvent::Started, this, &AFootballPlayerController::OnRematch);
}

void AFootballPlayerController::Follow(AFootballer* Subject, AMatchBall* Ball)
{
	Watched = Subject;
	FootballCamera = GetWorld()->SpawnActor<AFootballCamera>();
	FootballCamera->Follow(Subject, Ball);
	SetViewTarget(FootballCamera);
}

void AFootballPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	AFootballer* Footballer = Cast<AFootballer>(GetPawn());
	if (!Footballer || !Input)
	{
		return;
	}

	FFootballerIntent Intent;
	Intent.Move = ReadMove();
	Intent.AimPoint = ReadAim();
	Intent.bStrikeHeld = IsHeld(Input->Strike);
	Intent.bFlickHeld = IsHeld(Input->Flick);
	Intent.bJumpHeld = IsHeld(Input->Jump);
	Intent.bLungeHeld = IsHeld(Input->Lunge);
	Intent.bSprint = IsHeld(Input->Sprint) || bDashing;
	Intent.bCloseControl = IsHeld(Input->CloseControl);
	Footballer->SetIntent(Intent);
}

bool AFootballPlayerController::IsHeld(const UInputAction* Action) const
{
	return CastChecked<UEnhancedInputComponent>(InputComponent)->GetBoundActionValue(Action).Get<bool>();
}

FVector2D AFootballPlayerController::ReadMove()
{
	constexpr double DoubleTapTime = 0.28;
	constexpr double SameDirection = 0.7;

	const FVector2D Keys = CastChecked<UEnhancedInputComponent>(InputComponent)->GetBoundActionValue(Input->Move).Get<FVector2D>().GetSafeNormal();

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
	return FVector2D(Keys.Y, Keys.X).GetRotated(Yaw);
}

FVector AFootballPlayerController::ReadAim() const
{
	FVector Origin;
	FVector Direction;
	if (DeprojectMousePositionToWorld(Origin, Direction))
	{
		LastAim = CursorAim::PointFromRay(Origin, Direction, UJustFootballSettings::Get().Arena);
	}
	return LastAim;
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
	if (AFootballMatch* Match = GetWorld()->GetAuthGameMode<AFootballMatch>())
	{
		Match->Rematch();
	}
}
