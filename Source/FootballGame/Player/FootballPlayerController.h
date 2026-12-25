#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "GameFramework/PlayerController.h"
#include "Player/ThumbPlay.h"
#include "Player/Touchscreen.h"
#include "FootballPlayerController.generated.h"

class AFootballCamera;
class AFootballer;
class AMatchBall;
class SPauseMenu;
class UFootballInput;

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

	/** Watches Subject, and controls them too if they are the pawn. */
	void Follow(AFootballer* Subject, AMatchBall* Ball);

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

	/** Stops the match and offers the way back to the main menu. */
	void OpenPauseMenu();

	/** Null unless it is open. */
	TSharedPtr<SPauseMenu> GetPauseMenu() const { return PauseMenu; }

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** Keyboard, mouse and touches go to the match. */
	void TakeControls();
	void RemovePauseMenu();
	void Resume();
	void GoToMainMenu();

	FVector2D ReadMove(const FVector2D& Stick);
	FVector ReadAim() const;
	FFootballerIntent ReadKeys();
	FFootballerIntent ReadThumbs(const AFootballer& Footballer);

	/** Keeps the on-screen controls the shape of the window. */
	void FitTouchscreen();
	void PressFinger(int32 Finger, const FVector2D& Pixel);
	void DragFinger(int32 Finger, const FVector2D& Pixel);
	void DragMouse();
	void RematchOnTap();
	bool IsHeld(const class UInputAction* Action) const;

	void OnCycleCamera();
	void OnZoom(const struct FInputActionValue& Value);
	void OnToggleHelp();
	void OnRematch();
	void OnToggleTouchscreen();

	UPROPERTY() TObjectPtr<UFootballInput> Input;
	UPROPERTY() TObjectPtr<AFootballCamera> FootballCamera;
	TWeakObjectPtr<AMatchBall> MatchBall;

	mutable FVector LastAim = FVector::ZeroVector;
	bool bHelpVisible = true;

	TSharedPtr<SPauseMenu> PauseMenu;

	/** Opened on the next tick, because the viewport takes the focus back once it has dealt with a touch. */
	bool bPausePressed = false;

	bool bTouchscreen = false;
	FTouchscreen Touchscreen;
	FThumbPlay ThumbPlay;

	/** Window pixels to one of the touchscreen's. */
	double TouchscreenScale = 1.0;

	/** Double-tapping a direction sprints until it is released. */
	bool bDashing = false;
	FVector2D LastMove = FVector2D::ZeroVector;
	FVector2D LastTapDirection = FVector2D::ZeroVector;
	double LastTapTime = -1.0;
};
