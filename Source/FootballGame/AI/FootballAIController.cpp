#include "AI/FootballAIController.h"
#include "Ball/MatchBall.h"
#include "Engine/World.h"
#include "Player/Footballer.h"

namespace
{
	FBrainPlayer Observe(const AFootballer& Player)
	{
		FBrainPlayer Seen;
		Seen.Feet = Player.GetFeet();
		Seen.Velocity = Player.GetVelocity();
		Seen.bAirborne = Player.IsAirborne();
		Seen.bBusy = Player.IsBusy();
		Seen.Stamina = Player.GetStamina();
		return Seen;
	}
}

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

	FBrainView View;
	View.Team = Self->GetTeam();
	View.Self = Observe(*Self);
	View.Rival = Observe(*Rival);
	View.Ball = Ball->GetState();
	View.Now = GetWorld()->GetTimeSeconds();
	if (const AFootballer* Toucher = Ball->GetLastToucher())
	{
		View.Possession = Toucher->GetTeam();
	}
	Self->SetIntent(Brain.Think(View, UJustFootballSettings::Get()));
}
