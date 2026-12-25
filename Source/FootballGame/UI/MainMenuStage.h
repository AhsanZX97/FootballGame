#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MainMenuStage.generated.h"

class AMatchBall;
class UCameraComponent;
class UFootballerAvatar;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMeshComponent;
struct FAppearance;

/** What the camera on the stage is looking at. All but the first are the player on their own, to the left of the locker's panel. */
enum class EStageView : uint8
{
	Menu,
	Whole,
	Behind,
	Head,
	Face,
	Chest,
	Legs
};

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

	/** Glides the camera over, and turns the player round to suit. */
	void Show(EStageView NewView);
	EStageView GetView() const { return View; }

	/** Changes what the player is wearing. The rival changes too, if they would clash. */
	void Dress(const FAppearance& Look);
	UFootballerAvatar* GetPlayer() const { return Home; }

	/** How far left of the middle the player stands while they are being dressed, where 1 is the edge of a 16:9 screen. */
	void StandAside(double InToTheLeft) { ToTheLeft = InToTheLeft; }

	/** Turns the player round on the spot, in degrees. */
	void Turn(double Degrees);
	void SetSpinning(bool bSpin) { bSpinning = bSpin; }

	/** Each step is one notch of the mouse wheel. Positive is closer. */
	void Zoom(double Steps);

protected:
	virtual void BeginPlay() override;

private:
	UFootballerAvatar* AddFootballer(const TCHAR* Name, double Side);
	void PaintSky();
	void HideGlass();
	void MoveCamera(double DeltaTime);

	/** Shows more above and below in a narrow window, and more to the sides in a wide one, so the players are never cut off. */
	void FitWindow();

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UPointLightComponent> FaceLight;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Sky;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rays;
	UPROPERTY() TObjectPtr<UFootballerAvatar> Home;
	UPROPERTY() TObjectPtr<UFootballerAvatar> Away;

	UPROPERTY() TObjectPtr<AMatchBall> Ball;

	FVector Watched;
	EStageView View = EStageView::Menu;

	/** The player's yaw before they are turned. */
	double Facing = 0.0;

	/** Degrees the player has been turned from facing the camera, now and where it is heading. */
	double Turned = 0.0;
	double TurnTo = 0.0;
	double Closeness = 1.0;
	double ToTheLeft = 0.0;
	bool bSpinning = false;
};
