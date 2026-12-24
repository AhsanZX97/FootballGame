#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Locker/Appearance.h"
#include "Styling/SlateBrush.h"
#include "UI/LockerPictures.h"
#include "PictureBooth.generated.h"

class UFootballerAvatar;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/** One picture, and what it was asked to be of. */
USTRUCT()
struct FLockerPicture
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Film;
	UPROPERTY() FAppearance Look;
	EPictureOf Of = EPictureOf::Whole;

	/** Handed out, so it has to stay where it is. */
	TSharedPtr<FSlateBrush> Brush;
};

/** Somebody to try things on, and a camera pointing at them. */
USTRUCT()
struct FBoothStand
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<USceneComponent> Spot;
	UPROPERTY() TObjectPtr<UFootballerAvatar> Model;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Lens;

	/** The picture being taken, or none. */
	FName Taking;
};

/** Takes the pictures on the locker's cards, out of sight of the menu, a few every frame. */
UCLASS()
class FOOTBALLGAME_API APictureBooth : public AActor, public ILockerPictures
{
	GENERATED_BODY()

public:
	APictureBooth();

	virtual const FSlateBrush* Take(FName Name, const FAppearance& Look, EPictureOf Of) override;
	virtual void Tick(float DeltaTime) override;

	/** True when every picture shows what it was last asked to. */
	bool IsIdle() const;

protected:
	virtual void BeginPlay() override;

private:
	void Pose(FBoothStand& Stand, const FLockerPicture& Picture);

	UPROPERTY() TArray<FBoothStand> Stands;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Backdrop;
	UPROPERTY() TMap<FName, FLockerPicture> Pictures;

	/** The ones waiting to be taken, first come first served. */
	TArray<FName> Queue;
};
