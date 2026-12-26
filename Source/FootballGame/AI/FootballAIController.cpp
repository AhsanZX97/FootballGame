#include "AI/FootballAIController.h"
#include "AI/FootballView.h"
#include "Ball/MatchBall.h"
#include "Player/Footballer.h"

AFootballAIController::AFootballAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AFootballAIController::Setup(AFootballer* InSelf, AMatchBall* InBall, int32 Seed)
{
	Self = InSelf;
	Ball = InBall;
	Brain = FFootballBrain(Seed);
}

void AFootballAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsValid(Self) || !Ball)
	{
		return;
	}

	FBrainView View = Football::See(*Self, *Ball);
	View.Skill = Skill;

	// A bigger pitch has further to shoot.
	View.Skill.ShootingRange *= View.Arena.HalfLength / UJustFootballSettings::Get().Arena.HalfLength;
	Self->SetIntent(Brain.Think(View, UJustFootballSettings::Get()));
}
