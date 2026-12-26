#pragma once

#include "CoreMinimal.h"

/**
 * How the stickers on screen move: nothing just appears here, it pops, slams or drops in and takes a moment to settle.
 * T is always the seconds since it began, so that nothing has to be remembered and it looks the same at any frame rate.
 */
namespace Bounce
{
	/** Size of something popping up: nothing at first, then a little too big, then 1. */
	FOOTBALLGAME_API double Pop(double T);

	/** Height of something let go of 1 up: down to 0, and a few smaller bounces. */
	FOOTBALLGAME_API double Drop(double T);

	/** How far off something that slides in fast still is: 1 at first, past 0 and back. */
	FOOTBALLGAME_API double Slam(double T);

	/** Dies away from 1 to nothing in about Time, swinging both ways. */
	FOOTBALLGAME_API double Shake(double T, double Time = 0.5);

	/** 0 until Start, and then up to 1 over Time. */
	FOOTBALLGAME_API double Ramp(double T, double Start, double Time);

	/** The same number from 0 to 1 every time for the same Seed, for things that should look thrown on. */
	FOOTBALLGAME_API double Chance(uint32 Seed);
}

/** One piece of paper in the air, in 1080p pixels from the top left. */
struct FConfettiBit
{
	FVector2D At = FVector2D::ZeroVector;
	double Turn = 0.0;

	/** How much of its face is showing as it tumbles, -1 to 1. */
	double Face = 1.0;
	double Size = 1.0;

	/** From 0 to 1, for picking a colour with. */
	double Shade = 0.0;
};

namespace Confetti
{
	/** When the last of it is off the bottom of the screen. */
	constexpr double Life = 5.0;

	/** Shot up from both bottom corners of a screen this wide. */
	FOOTBALLGAME_API FConfettiBit Bit(int32 Index, double T, double Width);

	/** A drop of rain, which never stops. Size is how long it is. */
	FOOTBALLGAME_API FConfettiBit Drop(int32 Index, double T, double Width);
}

/** Counts the seconds since something last changed. */
template <typename FValue>
class TSinceChange
{
public:
	/** AtFirst is how long ago to say it was when nothing has changed yet. */
	explicit TSinceChange(double AtFirst = 1000.0) : Age(AtFirst) {}

	/** Call every frame. */
	void Watch(const FValue& Now, double DeltaTime)
	{
		if (Value.IsSet() && !(*Value == Now))
		{
			Age = 0.0;
		}
		else
		{
			Age += DeltaTime;
		}
		Value = Now;
	}

	double GetAge() const { return Age; }

private:
	TOptional<FValue> Value;
	double Age;
};
