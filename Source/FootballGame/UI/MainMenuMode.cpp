#include "UI/MainMenuMode.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Locker/LockerSave.h"
#include "Locker/LockerSession.h"
#include "Match/FootballMatch.h"
#include "UI/Locker.h"
#include "UI/MainMenu.h"
#include "UI/MainMenuStage.h"
#include "UI/PictureBooth.h"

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
		.OnCustomize_UObject(this, &AMainMenuController::OpenLocker)
		.OnExit_UObject(this, &AMainMenuController::ExitGame);
	ShowOnScreen(Menu.ToSharedRef());
}

void AMainMenuController::ShowOnScreen(const TSharedRef<SWidget>& Widget)
{
	GetWorld()->GetGameViewport()->AddViewportWidgetContent(Widget);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Widget);
	SetInputMode(InputMode);
}

void AMainMenuController::OpenLocker()
{
	ULockerSave* Save = ULockerSave::Load();
	Session = MakeShared<FLockerSession>(Save->Worn);
	DressedFor = Session->GetRevision();
	if (!Booth)
	{
		Booth = GetWorld()->SpawnActor<APictureBooth>();
	}

	GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Menu.ToSharedRef());
	SAssignNew(Locker, SLocker)
		.Session(Session)
		.Save(Save)
		.Pictures(Booth)
		.OnView_UObject(Stage.Get(), &AMainMenuStage::Show)
		.OnTurn_UObject(Stage.Get(), &AMainMenuStage::Turn)
		.OnZoom_UObject(Stage.Get(), &AMainMenuStage::Zoom)
		.OnSpin_UObject(Stage.Get(), &AMainMenuStage::SetSpinning)
		.OnClosed_UObject(this, &AMainMenuController::CloseLocker);
	ShowOnScreen(Locker.ToSharedRef());
}

void AMainMenuController::CloseLocker()
{
	GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Locker.ToSharedRef());
	Locker.Reset();
	Session.Reset();

	Stage->Show(EStageView::Menu);
	Stage->Dress(ULockerSave::Load()->Worn);
	ShowOnScreen(Menu.ToSharedRef());
}

void AMainMenuController::EndPlay(const EEndPlayReason::Type Reason)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	for (const TSharedPtr<SWidget>& Widget : {TSharedPtr<SWidget>(Menu), TSharedPtr<SWidget>(Locker)})
	{
		if (Widget && Viewport)
		{
			Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
	}
	Menu.Reset();
	Locker.Reset();
	Super::EndPlay(Reason);
}

void AMainMenuController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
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
