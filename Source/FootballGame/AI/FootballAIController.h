#pragma once

#include "CoreMinimal.h"
#include "AI/FootballBrain.h"
#include "GameFramework/Controller.h"
#include "FootballAIController.generated.h"

class AFootballer;
class AMatchBall;

/** Feeds what an AI footballer can see to its brain, and the brain's decision to the footballer. */
UCLASS()
class FOOTBALLGAME_API AFootballAIController : public AController
{
	GENERATED_BODY()

public:
	AFootballAIController();

	void Setup(AFootballer* InSelf, AFootballer* InRival, AMatchBall* InBall, int32 Seed);
	void ResetBrain() { Brain.Reset(); }

	virtual void Tick(float DeltaTime) override;

private:
	/** The nearest one on the pitch, if there are any. */
	TOptional<FVector> FindPowerUp() const;

	UPROPERTY() TObjectPtr<AFootballer> Self;
	UPROPERTY() TObjectPtr<AFootballer> Rival;
	UPROPERTY() TObjectPtr<AMatchBall> Ball;

	FFootballBrain Brain;
};
