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
	void SetSkill(const FBrainTuning& NewSkill) { Skill = NewSkill; }

	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY() TObjectPtr<AFootballer> Self;
	UPROPERTY() TObjectPtr<AFootballer> Rival;
	UPROPERTY() TObjectPtr<AMatchBall> Ball;

	FFootballBrain Brain;
	FBrainTuning Skill;
};
