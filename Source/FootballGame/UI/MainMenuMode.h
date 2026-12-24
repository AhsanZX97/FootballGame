#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuMode.generated.h"

class AMainMenuStage;
class APictureBooth;
class FLockerSession;
class SLocker;
class SMainMenu;
class ULockerSave;
class UTexture2D;

/** Puts the main menu on screen and carries out what is chosen on it. */
UCLASS()
class FOOTBALLGAME_API AMainMenuController : public APlayerController
{
	GENERATED_BODY()

public:
	AMainMenuController();

	void OpenMenu(AMainMenuStage* InStage);
	TSharedPtr<SMainMenu> GetMenu() const { return Menu; }

	/** Null unless it is open. */
	TSharedPtr<SLocker> GetLocker() const { return Locker; }
	AMainMenuStage* GetStage() const { return Stage; }

	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void PlayMatch();
	void OpenLocker();
	void CloseLocker();
	void ShowOnScreen(const TSharedRef<SWidget>& Widget);
	void ExitGame();

	UPROPERTY() TObjectPtr<UTexture2D> Logo;
	UPROPERTY() TObjectPtr<AMainMenuStage> Stage;
	UPROPERTY() TObjectPtr<APictureBooth> Booth;
	TSharedPtr<SMainMenu> Menu;

	TSharedPtr<SLocker> Locker;
	TSharedPtr<FLockerSession> Session;

	/** The change to the look that the player on stage was last dressed for. */
	uint32 DressedFor = 0;
};

/**
 * Shows the main menu on the arena map instead of a match. The game starts here, because GlobalDefaultGameMode in
 * Config/DefaultEngine.ini is set to this class.
 */
UCLASS()
class FOOTBALLGAME_API AMainMenuMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMainMenuMode();

	virtual void StartPlay() override;
};
