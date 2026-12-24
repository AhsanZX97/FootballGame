#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "GameFramework/PlayerController.h"
#include "FootballPlayerController.generated.h"

class AFootballCamera;
class AFootballer;
class AMatchBall;
class UFootballInput;

/** Turns keyboard and mouse into a footballer's intent. The cursor is the aim. */
UCLASS()
class FOOTBALLGAME_API AFootballPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AFootballPlayerController();

	/** Watches Subject, and controls them too if they are the pawn. */
	void Follow(AFootballer* Subject, AMatchBall* Ball);

	virtual void PlayerTick(float DeltaTime) override;

	AFootballCamera* GetFootballCamera() const { return FootballCamera; }
	bool IsHelpVisible() const { return bHelpVisible; }

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	FVector2D ReadMove();
	FVector ReadAim() const;
	bool IsHeld(const class UInputAction* Action) const;

	void OnCycleCamera();
	void OnZoom(const struct FInputActionValue& Value);
	void OnToggleHelp();
	void OnRematch();

	UPROPERTY() TObjectPtr<UFootballInput> Input;
	UPROPERTY() TObjectPtr<AFootballCamera> FootballCamera;
	TWeakObjectPtr<AFootballer> Watched;

	mutable FVector LastAim = FVector::ZeroVector;
	bool bHelpVisible = true;

	/** Double-tapping a direction sprints until it is released. */
	bool bDashing = false;
	FVector2D LastMove = FVector2D::ZeroVector;
	FVector2D LastTapDirection = FVector2D::ZeroVector;
	double LastTapTime = -1.0;
};
