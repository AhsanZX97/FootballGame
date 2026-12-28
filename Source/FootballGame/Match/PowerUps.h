#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "Core/JustFootballSettings.h"
#include "PowerUps.generated.h"

/** What the power-ups in force do to one player. The defaults change nothing. */
struct FOOTBALLGAME_API FPlayerPowers
{
	double Size = 1.0;
	double Speed = 1.0;
	double Strength = 1.0;
	double Gravity = 1.0;

	bool bTireless = false;

	/** Shots set the ball alight. */
	bool bFire = false;

	/** Pulls the ball in from a distance. */
	bool bMagnet = false;

	/** Stuck in a block of ice. */
	bool bIced = false;

	/** Runs the opposite way to the one they want. */
	bool bDizzy = false;

	/** BallSwell is how much bigger than usual the ball's radius is, in cm. */
	FFootballerTuning Apply(const FFootballerTuning& Base, double BallSwell) const;
	FTouchTuning Apply(const FTouchTuning& Base) const;
};

/** What the power-ups in force do to the ball. */
struct FOOTBALLGAME_API FBallPowers
{
	double Size = 1.0;
	double Gravity = 1.0;

	/** Stuck in a block of ice. */
	bool bIced = false;

	FBallTuning Apply(const FBallTuning& Base) const;
};

/** A power-up waiting on the pitch. */
USTRUCT()
struct FPowerUpDrop
{
	GENERATED_BODY()

	UPROPERTY() int32 Id = 0;
	UPROPERTY() EPowerUp Kind = EPowerUp::Giant;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() double Age = 0.0;
};

/** A power-up somebody has taken, until it wears off. */
USTRUCT()
struct FActivePowerUp
{
	GENERATED_BODY()

	UPROPERTY() EPowerUp Kind = EPowerUp::Giant;

	/** The seat of whoever took it. */
	UPROPERTY() int32 Owner = 0;
	UPROPERTY() double TimeLeft = 0.0;
	UPROPERTY() double Duration = 1.0;
};

/** Decides when and where power-ups appear, and keeps track of who has which. */
struct FOOTBALLGAME_API FPowerUps
{
	explicit FPowerUps(int32 Seed = 0) : Random(Seed) {}

	/** Nothing on the pitch and nobody powered up, ready for a kickoff. */
	void Clear();

	/** Runs down the powers people have, and the time left to take the ones waiting. */
	void WearOff(double DeltaTime, const FPowerUpTuning& Tuning);

	/** The same, and brings new ones onto the pitch. For when the ball is in play. Players are where everybody is standing, by seat. */
	void Tick(double DeltaTime, const FPowerUpTuning& Tuning, const FArenaTuning& Arena, TConstArrayView<FVector> Players);

	/** Puts one on the pitch. Returns its id. */
	int32 Drop(EPowerUp Kind, const FVector& Location);

	/** Gives a waiting power-up to whoever is in a seat. False if it has already gone. */
	bool Take(int32 Id, int32 BySeat, const FPowerUpTuning& Tuning);
	void Give(EPowerUp Kind, int32 ToSeat, const FPowerUpTuning& Tuning);

	/** Copies what is happening in a match that is run on another machine. */
	void Mirror(const TArray<FPowerUpDrop>& NewDrops, const TArray<FActivePowerUp>& NewActive);

	const TArray<FPowerUpDrop>& GetDrops() const { return Drops; }
	const TArray<FActivePowerUp>& GetActive() const { return Active; }

	FPlayerPowers PowersOf(int32 Seat, const FPowerUpTuning& Tuning) const;
	FBallPowers PowersOfBall(const FPowerUpTuning& Tuning) const;

private:
	EPowerUp NextKind();
	FVector PickSpot(const FPowerUpTuning& Tuning, const FArenaTuning& Arena, TConstArrayView<FVector> Players);

	FRandomStream Random;
	TArray<FPowerUpDrop> Drops;
	TArray<FActivePowerUp> Active;

	/** Kinds still to come before any is repeated. */
	TArray<EPowerUp> Bag;
	double SinceDrop = 0.0;

	/** How long after the last one the next is due. Not set until there has been one since the kickoff. */
	TOptional<double> Gap;
	int32 LastId = 0;
};

namespace PowerUps
{
	/** Whether a player of this size knocks over one of the other size by running into them. */
	FOOTBALLGAME_API bool Tramples(double Size, double OtherSize, const FPowerUpTuning& Tuning);
}
