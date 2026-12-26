#include "AI/FootballView.h"
#include "Ball/MatchBall.h"
#include "Engine/World.h"
#include "Match/MatchState.h"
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
		Seen.bDizzy = Player.GetPowers().bDizzy;
		Seen.bWindingUp = Player.GetStrikeCharge().IsSet();
		Seen.Stamina = Player.GetStamina();
		Seen.Size = Player.GetSize();
		Seen.Speed = Player.GetPowers().Speed;
		return Seen;
	}

	/** The nearest one on the pitch, if there are any. */
	TOptional<FVector> FindPowerUp(const AFootballer& Player)
	{
		TOptional<FVector> Nearest;
		if (const AMatchState* Match = AMatchState::In(&Player))
		{
			for (const FPowerUpDrop& Waiting : Match->GetPowerUps().GetDrops())
			{
				if (!Nearest.IsSet() || FVector::Dist2D(Waiting.Location, Player.GetFeet()) < FVector::Dist2D(*Nearest, Player.GetFeet()))
				{
					Nearest = Waiting.Location;
				}
			}
		}
		return Nearest;
	}
}

FBrainView Football::See(const AFootballer& Self, const AFootballer& Rival, const AMatchBall& Ball)
{
	FBrainView View;
	View.Team = Self.GetTeam();
	View.Self = Observe(Self);
	View.Rival = Observe(Rival);
	View.Ball = Ball.GetState();
	View.BallTuning = Ball.GetTuning();
	View.PowerUp = FindPowerUp(Self);
	View.Now = Self.GetWorld()->GetTimeSeconds();
	if (const AFootballer* Toucher = Ball.GetLastToucher())
	{
		View.Possession = Toucher->GetTeam();
	}
	return View;
}
