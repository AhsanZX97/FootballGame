#include "UI/MainMenuMode.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Match/FootballMatch.h"
#include "UI/MainMenu.h"
#include "UI/MainMenuStage.h"

AMainMenuController::AMainMenuController()
{
	bShowMouseCursor = true;
	bAutoManageActiveCameraTarget = false;
}

void AMainMenuController::OpenMenu(AMainMenuStage* InStage)
{
	Stage = InStage;
	SetViewTarget(Stage);

	Logo = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/T_Logo.T_Logo"));
	SAssignNew(Menu, SMainMenu)
		.Logo(Logo)
		.OnPlay_UObject(this, &AMainMenuController::PlayMatch)
		.OnExit_UObject(this, &AMainMenuController::ExitGame);
	GetWorld()->GetGameViewport()->AddViewportWidgetContent(Menu.ToSharedRef());

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Menu);
	SetInputMode(InputMode);
}

void AMainMenuController::EndPlay(const EEndPlayReason::Type Reason)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (Menu && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
	}
	Menu.Reset();
	Super::EndPlay(Reason);
}

void AMainMenuController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	FVector Origin;
	FVector Direction;
	if (Stage && DeprojectMousePositionToWorld(Origin, Direction))
	{
		Stage->LookAlong(Origin, Direction);
	}
}

void AMainMenuController::PlayMatch()
{
	// Gives the keyboard back to the game. The match sets up the mouse for itself.
	SetInputMode(FInputModeGameOnly());

	const FString Match = FString::Printf(TEXT("game=%s"), *AFootballMatch::StaticClass()->GetPathName());
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/Arena1v1"), true, Match);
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
		Controller->OpenMenu(Stage);
	}
}
