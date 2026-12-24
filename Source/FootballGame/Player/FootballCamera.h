#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "FootballCamera.generated.h"

class AFootballer;
class AMatchBall;

UENUM()
enum class EFootballCameraMode : uint8
{
	/** Behind the player, pulling back to keep the ball in shot. */
	Dynamic,

	/** Close over the shoulder. */
	Action,

	/** From the stands, like television. */
	Broadcast
};

/** Always looks up the pitch toward the goal being attacked, so "up" on the keyboard never changes. */
UCLASS()
class FOOTBALLGAME_API AFootballCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	AFootballCamera();

	void Follow(AFootballer* InPlayer, AMatchBall* InBall);
	void CycleMode();
	void AddZoom(double Amount);

	/** Kicks the camera. Strength 1 is a big hit. */
	void Shake(double Strength);

	/** Washes the whole picture in a colour. White is back to normal. */
	void SetMood(const FLinearColor& Colour) { Mood = Colour; }

	/** Jumps straight to where the camera wants to be. */
	void Snap();

	virtual void Tick(float DeltaTime) override;

private:
	void GetGoalView(FVector& OutLocation, FRotator& OutRotation) const;

	UPROPERTY() TObjectPtr<AFootballer> Player;
	UPROPERTY() TObjectPtr<AMatchBall> Ball;

	EFootballCameraMode Mode = EFootballCameraMode::Dynamic;
	FVector SmoothLocation = FVector::ZeroVector;
	FRotator SmoothRotation = FRotator::ZeroRotator;
	FLinearColor Mood = FLinearColor::White;
	FLinearColor SmoothMood = FLinearColor::White;
	double Zoom = 1.0;
	double ShakeAmount = 0.0;
	double ShakeTime = 0.0;
};
