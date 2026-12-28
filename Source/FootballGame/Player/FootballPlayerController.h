#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "GameFramework/PlayerController.h"
#include "Player/SkillKeys.h"
#include "Player/ThumbPlay.h"
#include "Player/Touchscreen.h"
#include "FootballPlayerController.generated.h"

class AFootballCamera;
class AFootballer;
class AMatchBall;
class AMatchState;
class SFullTime;
class SLobby;
class SPauseMenu;
class UFootballInput;
class UMatchLink;

/**
 * Turns keyboard and mouse into a footballer's intent, with the cursor as the aim. On a touchscreen
 * FThumbPlay does it instead. That can be tried on a computer, with the mouse as a finger and WASD as the stick.
 */
UCLASS()
class FOOTBALLGAME_API AFootballPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AFootballPlayerController();

	/** Controls this player from here on. */
	void Play(AFootballer* InFootballer);

	/** Null if they are only watching. */
	AFootballer* GetFootballer() const { return Footballer; }

	/** Watches Subject. */
	void Follow(AFootballer* Subject, AMatchBall* Ball);

	/** Carries what the two of them do between the computers when playing somebody else. */
	UMatchLink* GetLink() const { return Link; }

	virtual void Tick(float DeltaTime) override;

	virtual void PlayerTick(float DeltaTime) override;

	using Super::InputKey;
	using Super::InputTouch;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
	virtual bool InputTouch(const FTouchId TouchId, const ETouchType::Type Type, const FVector2D& TouchLocation, const float Force, const uint64 Timestamp) override;
	virtual void FlushPressedKeys() override;

	/** Whether this is a phone, or pretending to be. */
	static bool HasTouchscreen();
	void UseTouchscreen(bool bUse);
	bool IsUsingTouchscreen() const { return bTouchscreen; }
	const FTouchscreen& GetTouchscreen() const { return Touchscreen; }
	const FThumbPlay& GetThumbPlay() const { return ThumbPlay; }

	AFootballCamera* GetFootballCamera() const { return FootballCamera; }
	bool IsHelpVisible() const { return bHelpVisible; }
	void PutHelpAway() { bHelpVisible = false; }

	/** Stops the match and offers the way back to the main menu. */
	void OpenPauseMenu();

	/** Null unless it is open. */
	TSharedPtr<SPauseMenu> GetPauseMenu() const { return PauseMenu; }
	TSharedPtr<SLobby> GetLobby() const { return Lobby; }
	TSharedPtr<SFullTime> GetFullTime() const { return FullTime; }

	/** For testing: does what this returns in place of what the keys say. */
	TFunction<FFootballerIntent()> Script;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** Keyboard, mouse and touches go to the match, or to this screen. */
	void TakeControls();
	void HandControlsTo(const TSharedPtr<SWidget>& Screen);

	/** Gives them to whatever is on top now that a screen has gone. */
	void PassControlsOn();
	void RemovePauseMenu();
	void Resume();
	void GoToMainMenu();

	/** On from the tutorial to a real match. */
	void GoToMatch();

	/** Whether the menus are a phone's. Not what T has switched on: a computer's stay laid out for the mouse. */
	bool HasPhoneMenus() const;

	/** Somebody joining has to find their player once the match has arrived, and again if the lobby moves them to the other team. */
	void JoinIn(const AMatchState& Match);

	/** Offers a rematch once the result has been up for a moment, and tidies up when the next match starts. */
	void TickFullTime(const AMatchState& Match);
	void OpenFullTime();
	void CloseFullTime();

	/** Shows the lobby for as long as the match is in it. */
	void TickLobby(const AMatchState& Match);
	void OpenLobby(const AMatchState& Match);
	void CloseLobby();
	void ChangeLobby(const struct FLobbySettings& Settings, const FString& Password);
	void StartFromLobby();
	void ReturnToLobby();
	void LeaveLobby();

	/** The way the move keys point: X is to the right of the screen, Y up the pitch. */
	FVector2D ReadMoveKeys() const;
	FVector2D ReadMove(const FVector2D& Stick);
	FVector ReadAim() const;
	FFootballerIntent ReadIntent();
	FFootballerIntent ReadKeys();
	FFootballerIntent ReadThumbs();

	/** Keeps the on-screen controls the shape of the window. */
	void FitTouchscreen();
	void PressFinger(int32 Finger, const FVector2D& Pixel);
	void DragFinger(int32 Finger, const FVector2D& Pixel);
	void DragMouse();
	bool IsHeld(const class UInputAction* Action) const;

	void OnCycleCamera();
	void OnZoom(const struct FInputActionValue& Value);
	void OnToggleHelp();
	void OnRematch();
	void OnToggleTouchscreen();

	UPROPERTY(VisibleAnywhere, Category = "Football") TObjectPtr<UMatchLink> Link;
	UPROPERTY() TObjectPtr<AFootballer> Footballer;
	UPROPERTY() TObjectPtr<UFootballInput> Input;
	UPROPERTY() TObjectPtr<AFootballCamera> FootballCamera;
	TWeakObjectPtr<AMatchBall> MatchBall;

	mutable FVector LastAim = FVector::ZeroVector;
	bool bHelpVisible = true;

	/** Whether the help has made way for a match that is well under way. */
	bool bHelpTidied = false;

	TSharedPtr<SPauseMenu> PauseMenu;
	TSharedPtr<SLobby> Lobby;
	TSharedPtr<SFullTime> FullTime;

	/** What the lobby tells the host to give to a friend. */
	FString OwnAddress;

	/** Opened on the next tick, because the viewport takes the focus back once it has dealt with a touch. */
	bool bPausePressed = false;

	bool bTouchscreen = false;
	FTouchscreen Touchscreen;
	FThumbPlay ThumbPlay;

	/** Window pixels to one of the touchscreen's. */
	double TouchscreenScale = 1.0;

	FSkillKeys SkillKeys;

	/** The right mouse button passes or tackles, whichever made sense when it was pressed. */
	FBallClaim Claim;
	bool bRightWasHeld = false;
	bool bRightPasses = false;

	/** Double-tapping a direction sprints until it is released. */
	bool bDashing = false;
	FVector2D LastMove = FVector2D::ZeroVector;
	FVector2D LastTapDirection = FVector2D::ZeroVector;
	double LastTapTime = -1.0;
};
