#include "AI/FootballAIController.h"
#include "AI/FootballView.h"
#include "Ball/MatchBall.h"
#include "Player/Footballer.h"

AFootballAIController::AFootballAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AFootballAIController::Setup(AFootballer* InSelf, AFootballer* InRival, AMatchBall* InBall, int32 Seed)
{
	Self = InSelf;
	Rival = InRival;
	Ball = InBall;
	Brain = FFootballBrain(Seed);
}

void AFootballAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!Self || !Rival || !Ball)
	{
		return;
	}

	FBrainView View = Football::See(*Self, *Rival, *Ball);
	View.Skill = Skill;
	Self->SetIntent(Brain.Think(View, UJustFootballSettings::Get()));
}
