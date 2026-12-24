#pragma once

#include "CoreMinimal.h"
#include "Core/JustFootballSettings.h"

struct FChargeReading
{
	/** 0..1. */
	double Power = 0.0;
	bool bTap = false;
	bool bPerfect = false;
};

/** Hold to fill, release on the flash. */
namespace ChargeMeter
{
	FOOTBALLGAME_API FChargeReading Read(double HeldSeconds, const FChargeTuning& Tuning);
}
