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
		Seen.bDribbling = Player.IsDribbling();
		Seen.bDizzy = Player.GetPowers().bDizzy;
		Seen.bWindingUp = Player.GetStrikeCharge().IsSet();
		Seen.Stamina = Player.GetStamina();
		Seen.Size = Player.GetSize();
		Seen.Speed = Player.GetPowers().Speed;
		Seen.Seat = Player.GetSeat();
		Seen.bCalling = Player.IsCalling();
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

FBrainView Football::See(const AFootballer& Self, const AMatchBall& Ball)
{
	FBrainView View;
	View.Team = Self.GetTeam();
	View.Self = Observe(Self);
	View.Ball = Ball.GetState();
	View.BallTuning = Ball.GetTuning();
	View.Arena = Ball.GetArena();
	View.PowerUp = FindPowerUp(Self);
	View.Now = Self.GetWorld()->GetTimeSeconds();
	if (const AFootballer* Toucher = Ball.GetLastToucher())
	{
		View.Possession = Toucher->GetTeam();
	}

	View.bPassedTo = Ball.GetMeantFor() == &Self;
	View.bPassSpot = Self.GetPassSpot().IsSet();
	View.Drill = Self.GetDrill();
	TArray<FBrainPlayer> Rivals;
	for (const TWeakObjectPtr<AFootballer>& Player : Ball.GetPlayers())
	{
		if (Player.IsValid() && Player.Get() != &Self)
		{
			(Player->IsMateOf(Self) ? View.Mates : Rivals).Add(Observe(*Player));
		}
	}

	// With the ball it is whoever is closing them down that matters most, and without it whoever is nearest to that.
	const FVector Focus = View.Possession == Self.GetTeam() ? View.Self.Feet : View.Ball.Position;
	Rivals.Sort([&Focus](const FBrainPlayer& A, const FBrainPlayer& B) { return FVector::DistSquared2D(A.Feet, Focus) < FVector::DistSquared2D(B.Feet, Focus); });
	if (!Rivals.IsEmpty())
	{
		View.Rival = Rivals[0];
		Rivals.RemoveAt(0);
		View.OtherRivals = MoveTemp(Rivals);
	}
	else
	{
		// Nobody is there in the tutorial, so put them a long way behind, where they are never in the way or nearer the ball.
		constexpr double Nowhere = 100000.0;
		View.Rival.Feet = FVector(-Football::AttackSign(View.Team) * Nowhere, 0.0, 0.0);
	}
	return View;
}
