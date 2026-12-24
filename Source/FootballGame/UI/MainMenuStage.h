#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MainMenuStage.generated.h"

class UCameraComponent;
class UFootballerAvatar;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/** What you see behind the menu: both footballers on the pitch in front of the goal, watching the cursor, with a sunburst for a sky. */
UCLASS()
class FOOTBALLGAME_API AMainMenuStage : public AActor
{
	GENERATED_BODY()

public:
	AMainMenuStage();

	virtual void Tick(float DeltaTime) override;

	/** The footballers turn their heads toward the cursor. This is the line from the camera through it. */
	void LookAlong(const FVector& Origin, const FVector& Direction);

protected:
	virtual void BeginPlay() override;

private:
	UFootballerAvatar* AddFootballer(const TCHAR* Name, double Side);
	void PaintSky();
	void HideGlass();

	/** Shows more above and below in a narrow window, and more to the sides in a wide one, so the players are never cut off. */
	void FitWindow();

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UPointLightComponent> FaceLight;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Sky;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rays;
	UPROPERTY() TObjectPtr<UFootballerAvatar> Home;
	UPROPERTY() TObjectPtr<UFootballerAvatar> Away;

	FVector Watched;
};
