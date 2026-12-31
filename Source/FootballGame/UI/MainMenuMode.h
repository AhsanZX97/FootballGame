#pragma once

#include "Core/FootballTypes.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuMode.generated.h"

class AMainMenuStage;
class APictureBooth;
class FLockerSession;
class SLocker;
class SMainMenu;
class SShop;
class SUpdateScreen;
class SVersus;
class ULockerSave;
class UTexture2D;

/** Puts the main menu on screen and carries out what is chosen on it. */
UCLASS()
class FOOTBALLGAME_API AMainMenuController : public APlayerController
{
	GENERATED_BODY()

public:
	AMainMenuController();

	/** With bInThumbs the menus are laid out for a phone. */
	void OpenMenu(AMainMenuStage* InStage, bool bInThumbs);
	TSharedPtr<SMainMenu> GetMenu() const { return Menu; }

	/** Null unless it is open. */
	TSharedPtr<SLocker> GetLocker() const { return Locker; }
	TSharedPtr<SShop> GetShop() const { return Shop; }
	TSharedPtr<SVersus> GetVersus() const { return Versus; }
	TSharedPtr<SUpdateScreen> GetUpdate() const { return Update; }
	AMainMenuStage* GetStage() const { return Stage; }

	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** The menu was tapped somewhere other than a button. */
	void PokePlayer(const FVector2D& Spot);
	void PlayMatch(EMatchMode Mode);
	void PlayTutorial();
	void OpenLocker();
	void CloseLocker();
	void OpenShop();
	void CloseShop();

	/** For the screens where looks are tried on. The menu makes way, and the player on stage wears whatever is tried on. */
	ULockerSave* StartDressing();

	/** Takes one of those off again, and puts the player back in their own look. */
	void StopDressing(const TSharedRef<SWidget>& Screen);
	void OpenVersus();
	void CloseVersus();
	void HostLobby();
	void JoinLobby(const FString& Address, const FString& Password);

	/** Keeps the list of lobbies fresh, and notices when nothing has come of joining one. */
	void TickVersus();

	/** Covers whatever is up for as long as there is a newer version to get. */
	void TickUpdate();
	void ShowOnScreen(const TSharedRef<SWidget>& Widget);
	void TakeKeyboard();
	void ExitGame();

	UPROPERTY() TObjectPtr<UTexture2D> Logo;
	UPROPERTY() TObjectPtr<AMainMenuStage> Stage;
	UPROPERTY() TObjectPtr<APictureBooth> Booth;
	TSharedPtr<SMainMenu> Menu;

	/** Whichever of the screens is up. */
	TWeakPtr<SWidget> Shown;

	TSharedPtr<SUpdateScreen> Update;

	/** What that is over. */
	TWeakPtr<SWidget> Covered;
	FDelegateHandle BackInFront;

	TSharedPtr<SLocker> Locker;
	TSharedPtr<SShop> Shop;
	TSharedPtr<FLockerSession> Session;
	TSharedPtr<SVersus> Versus;

	/** When to look for lobbies again. */
	double NextSearch = 0.0;

	bool bThumbs = false;

	/** How many they had when they were last counted. */
	int32 Coins = 0;

	/** The change to the look that the player on stage was last dressed for. */
	uint32 DressedFor = 0;
};

/**
 * Shows the main menu on the arena map instead of a match. ?Touch on the URL shows it as it is on a phone. The game starts here, because GlobalDefaultGameMode in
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
