#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Match/PowerUps.h"
#include "PowerUpPickup.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/** A power-up waiting on the pitch: an outlined model in an outlined bubble. Only for show. */
UCLASS()
class FOOTBALLGAME_API APowerUpPickup : public AActor
{
	GENERATED_BODY()

public:
	/** Where the bubble floats, above the spot on the pitch. */
	static constexpr double FloatHeight = 78.0;

	APowerUpPickup();

	void Build(EPowerUp Kind);

	/** Bobs, spins and flashes to match how long it has been waiting out of Lifetime. */
	void Show(double Age, double Lifetime);

private:
	UPROPERTY() TObjectPtr<USceneComponent> Float;
	UPROPERTY() TObjectPtr<USceneComponent> Spinner;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bubble;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Rim;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
};
