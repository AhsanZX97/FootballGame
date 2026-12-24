#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuMode.generated.h"

class AMainMenuStage;
class SMainMenu;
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

	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void PlayMatch();
	void ExitGame();

	UPROPERTY() TObjectPtr<UTexture2D> Logo;
	UPROPERTY() TObjectPtr<AMainMenuStage> Stage;
	TSharedPtr<SMainMenu> Menu;
};

/**
 * Shows the main menu on the arena map instead of a match. The game does not start here yet: open the map
 * with ?game=Menu to see it. To make it the first thing players see, set GlobalDefaultGameMode in
 * Config/DefaultEngine.ini to this class.
 */
UCLASS()
class FOOTBALLGAME_API AMainMenuMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMainMenuMode();

	virtual void StartPlay() override;
};
