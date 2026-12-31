#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UI/ShowOff.h"
#include "MainMenuStage.generated.h"

class AMatchBall;
class UCameraComponent;
class UFootballerAvatar;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMeshComponent;
struct FAppearance;

/** What the camera on the stage is looking at: the player, on the right for the menu, and to the left of the locker's panel for the rest. */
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

/** What you see behind the menu: the player's own footballer on the pitch in front of the goal, watching the cursor and showing off, with a sunburst for a sky. */
UCLASS()
class FOOTBALLGAME_API AMainMenuStage : public AActor
{
	GENERATED_BODY()

public:
	AMainMenuStage();

	virtual void Tick(float DeltaTime) override;

	/** The player turns their head toward the cursor. This is the line from the camera through it. */
	void LookAlong(const FVector& Origin, const FVector& Direction);

	/** Glides the camera over, and turns the player round to suit. */
	void Show(EStageView NewView);
	EStageView GetView() const { return View; }

	/** Changes what the player is wearing. */
	void Dress(const FAppearance& Look);
	UFootballerAvatar* GetPlayer() const { return Player; }

	/** How far left of the middle the player stands while they are being dressed, where 1 is the edge of a 16:9 screen. */
	void StandAside(double InToTheLeft) { ToTheLeft = InToTheLeft; }

	/** How far the middle of the player is from the right edge while the menu is up, in 1080p pixels. The edge is that of a 16:9 screen, unless the menu fills whatever window there is. */
	void StandOnTheRight(double InFromTheRight, bool bInFillsWindow);

	/** Has the player show off, if they are what is along the line from the camera. False if they are not, or are busy. */
	bool Poke(const FVector& Origin, const FVector& Direction);
	const FShowOff& GetShowOff() const { return ShowOff; }

	/** Turns the player round on the spot, in degrees. */
	void Turn(double Degrees);
	void SetSpinning(bool bSpin) { bSpinning = bSpin; }

	/** Each step is one notch of the mouse wheel. Positive is closer. */
	void Zoom(double Steps);

protected:
	virtual void BeginPlay() override;

private:
	void PaintSky();
	void HideGlass();
	void MoveCamera(double DeltaTime);
	void MovePlayer(double DeltaTime);

	/** Shows more above and below in a narrow window, and more to the sides in a wide one, so the player is never cut off. */
	void FitWindow();

	/** How far left of the middle of the screen the player is to be, where 1 is the edge of a 16:9 one. */
	double GetAside() const;

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UPointLightComponent> FaceLight;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Sky;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rays;
	UPROPERTY() TObjectPtr<UFootballerAvatar> Player;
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
	double FromTheRight = 0.0;
	bool bFillsWindow = false;

	/** How wide the window is for its height. */
	double WindowShape = 16.0 / 9.0;
	bool bSpinning = false;

	/** Until the camera has been put in its place it does not glide there. */
	bool bInPlace = false;
	FShowOff ShowOff;
};
