#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"

/** Where the joiner's own player and the ball were on the joiner's screen, as one of their frames began. */
struct FPastMoment
{
	/** The FControlFrame that was about to be played. */
	uint32 Number = 0;

	/** By the joiner's own clock. */
	double Time = 0.0;
	FVector Player = FVector::ZeroVector;
	FVector Ball = FVector::ZeroVector;
	FVector BallVelocity = FVector::ZeroVector;

	/** The seat of whoever touched it last. */
	int32 Toucher = Football::NoSeat;
};

/**
 * The joiner plays on without waiting for the host, so what the host says is always a little out of date. This
 * remembers the last second, so that old news can be compared with how things were then.
 */
struct FOOTBALLGAME_API FPastMoments
{
	/** Newest last. */
	void Add(const FPastMoment& Moment);

	/** For a kickoff, when everybody is moved. News from before it no longer means anything. */
	void Clear() { Moments.Reset(); }

	/** The joiner's time when the host had played Age seconds of a frame. Unset if that is not remembered. */
	TOptional<double> TimeOf(uint32 Number, double Age) const;
	double Now() const { return Moments.IsEmpty() ? 0.0 : Moments.Last().Time; }

	/** How things were then, or as near to then as is remembered. */
	FPastMoment At(double Time) const;

	/**
	 * Whether the ball was then where the host says it was, give or take a frame. Loosely is for a ball being dribbled.
	 * Toucher is a seat.
	 */
	bool AgreesOnBall(double Time, const FVector& Position, const FVector& Velocity, int32 Toucher, bool bLoosely) const;

	void MovePlayer(const FVector& By);
	void MoveBall(const FVector& By);

	/** Goes through every moment since Time in order, to change what the ball did. Told how long it was after the one before. */
	void ReplayBall(double Time, TFunctionRef<void(FPastMoment&, double Elapsed)> Change);

private:
	TArray<FPastMoment> Moments;
};

/** Hides a correction. Whatever has moved is drawn where it was, and glides to where it should be. */
struct FOOTBALLGAME_API FGlide
{
	void Begin(const FVector& Shown, const FVector& Actual);
	void Tick(double DeltaTime);

	/** From where it is to where it is drawn. */
	FVector Offset = FVector::ZeroVector;
};
