#include "Player/ChargeMeter.h"

FChargeReading ChargeMeter::Read(double HeldSeconds, const FChargeTuning& Tuning)
{
	constexpr double OverchargeFade = 0.3;

	FChargeReading Reading;
	Reading.bTap = HeldSeconds < Tuning.TapTime;

	const double PastFull = HeldSeconds - Tuning.FillTime;
	if (PastFull <= 0.0)
	{
		Reading.Power = FMath::Clamp(HeldSeconds / Tuning.FillTime, static_cast<double>(Tuning.MinPower), 1.0);
	}
	else if (PastFull <= Tuning.PerfectWindow)
	{
		Reading.Power = 1.0;
		Reading.bPerfect = true;
	}
	else
	{
		const double Fade = FMath::Min(1.0, (PastFull - Tuning.PerfectWindow) / OverchargeFade);
		Reading.Power = FMath::Lerp(1.0, static_cast<double>(Tuning.OverchargedPower), Fade);
	}
	return Reading;
}
