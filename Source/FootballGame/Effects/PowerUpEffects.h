#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Match/PowerUps.h"
#include "PowerUpEffects.generated.h"

class AFootballCamera;
class AFootballer;
class AMatchState;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPoseableMeshComponent;
class USparkField;
class UStaticMeshComponent;
struct FBallStep;

/** A fading copy of a player, left behind when they are moving at turbo speed. */
USTRUCT()
struct FAfterimage
{
	GENERATED_BODY()

	/** One for each part of them that bends, and one for each thing they have on. */
	UPROPERTY() TArray<TObjectPtr<UPoseableMeshComponent>> Bodies;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Paint;
	double Age = 10.0;
};

/** A block of ice round a player or the ball, which shatters when it goes. */
USTRUCT()
struct FIceBlock
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Block;
	bool bWasThere = false;
	double Age = 0.0;
};

/** Everything one player wears because of the power-ups acting on them. */
USTRUCT()
struct FPowerUpOutfit
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<AFootballer> Player;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Aura;
	UPROPERTY() FIceBlock Ice;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Stars;
	UPROPERTY() TArray<FAfterimage> Afterimages;

	double SinceAfterimage = 0.0;

	/** Ground covered since a giant's last footstep. */
	double Stepped = 0.0;
	FVector LastFeet = FVector::ZeroVector;
};

/**
 * Flames, ice, dizzy stars, afterimages and explosions. Watches the match and draws what the
 * power-ups are doing. Like the avatars, it never affects the rules.
 */
UCLASS()
class FOOTBALLGAME_API APowerUpEffects : public AActor
{
	GENERATED_BODY()

public:
	APowerUpEffects();

	void Watch(const AMatchState* InMatch);
	virtual void Tick(float DeltaTime) override;

	/** An explosion of colour. Strength 1 is a power-up being taken. */
	void Burst(const FVector& Location, const FLinearColor& Colour, double Strength = 1.0);

	/** Rings of dust thrown out along the ground. */
	void Shockwave(const FVector& Ground, const FLinearColor& Colour, double Radius);

private:
	void Dress(FPowerUpOutfit& Outfit, AFootballer* Player);
	void MakeAfterimage(FAfterimage& Image, const AFootballer& Player);

	void TickPlayer(FPowerUpOutfit& Outfit, double DeltaTime);
	void TickAura(FPowerUpOutfit& Outfit);
	void MakeIce(FIceBlock& Ice);

	/** Base is the middle of the underside, and Size is in cm. */
	void TickIce(FIceBlock& Ice, bool bIced, const FVector& Base, double Yaw, const FVector& Size, double DeltaTime);
	void TickStars(FPowerUpOutfit& Outfit);
	void TickAfterimages(FPowerUpOutfit& Outfit, double DeltaTime);
	void TickFootsteps(FPowerUpOutfit& Outfit);
	void TickBall(double DeltaTime);
	void TickPitch(double DeltaTime);

	/** Flames streaming off something that has moved from one point to another. */
	void Burn(const FVector& From, const FVector& To, const FVector& Velocity, double Width, double PerSecond, double DeltaTime);

	/** How many to make this frame to average PerSecond at any frame rate. */
	static int32 Due(double PerSecond, double DeltaTime);

	void OnBallBounced(const FBallStep& Step);
	void SetMood() const;
	AFootballCamera* GetCamera() const;

	UPROPERTY() TObjectPtr<const AMatchState> Match;
	UPROPERTY() TObjectPtr<USparkField> Sparks;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Fireball;
	UPROPERTY() TObjectPtr<UPointLightComponent> FireLight;
	UPROPERTY() TArray<FPowerUpOutfit> Outfits;
	UPROPERTY() FIceBlock BallIce;

	FVector LastBall = FVector::ZeroVector;
};
