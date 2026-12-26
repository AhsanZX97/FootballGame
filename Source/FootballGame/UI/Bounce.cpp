#include "UI/Bounce.h"

double Bounce::Pop(double T)
{
	constexpr double Settling = 9.0;
	constexpr double Swinging = 14.0;
	return T <= 0.0 ? 0.0 : 1.0 - FMath::Exp(-Settling * T) * FMath::Cos(Swinging * T);
}

double Bounce::Drop(double T)
{
	constexpr double Time = 0.65;

	// Four arcs, each lower than the last: how long the first takes, then the middle and the height of the rest.
	constexpr double First = 1.0 / 2.75;
	constexpr double Steepness = 1.0 / (First * First);
	constexpr double Middles[] = {1.5 * First, 2.25 * First, 2.625 * First};
	constexpr double Heights[] = {0.25, 0.0625, 0.015625};

	const double Through = FMath::Clamp(T / Time, 0.0, 1.0);
	if (Through < First)
	{
		return 1.0 - Steepness * FMath::Square(Through);
	}
	const int32 Arc = Through < 2.0 * First ? 0 : Through < 2.5 * First ? 1 : 2;
	return FMath::Max(0.0, Heights[Arc] - Steepness * FMath::Square(Through - Middles[Arc]));
}

double Bounce::Slam(double T)
{
	constexpr double Settling = 10.0;
	constexpr double Swinging = 16.0;
	return T <= 0.0 ? 1.0 : FMath::Exp(-Settling * T) * FMath::Cos(Swinging * T);
}

double Bounce::Shake(double T, double Time)
{
	constexpr double Settling = 4.0;
	constexpr double Swings = 5.0;
	return T < 0.0 ? 0.0 : FMath::Exp(-Settling * T / Time) * FMath::Cos(UE_DOUBLE_TWO_PI * Swings * T / Time);
}

double Bounce::Ramp(double T, double Start, double Time)
{
	return FMath::Clamp((T - Start) / Time, 0.0, 1.0);
}

double Bounce::Chance(uint32 Seed)
{
	// Stirred well, as seeds next to each other have to come out nothing like each other.
	uint32 Mixed = Seed + 0x9E3779B9u;
	Mixed = (Mixed ^ (Mixed >> 16)) * 0x85EBCA6Bu;
	Mixed = (Mixed ^ (Mixed >> 13)) * 0xC2B2AE35u;
	return static_cast<double>(Mixed ^ (Mixed >> 16)) / MAX_uint32;
}

namespace
{
	/** Another number for the same piece of paper. */
	double Roll(int32 Index, uint32 Which)
	{
		return Bounce::Chance(static_cast<uint32>(Index) * 16u + Which);
	}
}

FConfettiBit Confetti::Bit(int32 Index, double T, double Width)
{
	constexpr double Outside = 20.0;
	constexpr double Bottom = 1100.0;
	constexpr double Drag = 2.2;
	constexpr double Sway = 34.0;

	const bool bFromLeft = Index % 2 == 0;
	const double Inward = Width * FMath::Lerp(0.26, 1.5, Roll(Index, 0));
	const double Upward = FMath::Lerp(2000.0, 3800.0, Roll(Index, 1));

	/** Paper soon falls no faster than this. */
	const double Falling = FMath::Lerp(400.0, 560.0, Roll(Index, 2));
	const double Spent = (1.0 - FMath::Exp(-Drag * T)) / Drag;
	const double Phase = UE_DOUBLE_TWO_PI * Roll(Index, 3);

	FConfettiBit Bit;
	const double Across = -Outside + Inward * Spent + Sway * (FMath::Sin(3.0 * T + Phase) - FMath::Sin(Phase));
	Bit.At.X = bFromLeft ? Across : Width - Across;
	Bit.At.Y = Bottom + Falling * T - (Upward + Falling) * Spent;
	Bit.Turn = FMath::RadiansToDegrees(Phase) + 220.0 * T * (Roll(Index, 4) - 0.5) * 2.0;
	Bit.Face = FMath::Cos(Phase + T * FMath::Lerp(5.0, 11.0, Roll(Index, 5)));
	Bit.Size = FMath::Lerp(0.7, 1.3, Roll(Index, 6));
	Bit.Shade = Roll(Index, 7);
	return Bit;
}

FConfettiBit Confetti::Drop(int32 Index, double T, double Width)
{
	constexpr double Above = 110.0;
	constexpr double Way = 1300.0;

	const double Speed = FMath::Lerp(900.0, 1300.0, Roll(Index, 8));
	FConfettiBit Drop;
	Drop.At.X = Width * Roll(Index, 9);
	Drop.At.Y = FMath::Frac(Roll(Index, 10) + T * Speed / Way) * Way - Above;
	Drop.Size = FMath::Lerp(0.6, 1.4, Roll(Index, 11));
	Drop.Shade = Roll(Index, 12);
	return Drop;
}
