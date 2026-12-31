#include "UI/ShowOff.h"
#include "Player/FootballerAvatar.h"

namespace
{
	constexpr double FirstRest = 4.0;
	constexpr double Rest = 7.0;

	constexpr double CrouchTime = 0.22;
	constexpr double FlipTime = UFootballerAvatar::TumbleTime;

	/** As high as they can go without their head leaving the screen. */
	constexpr double FlipHeight = 45.0;

	/** As long as the clip. */
	constexpr double CheerTime = 3.5;

	/** After this much of a cheer, a tap goes on to the next thing. */
	constexpr double LeastCheer = 0.8;
}

void FShowOff::Begin()
{
	Act = Next;
	Next = Act == EAct::Flip ? EAct::Cheer : EAct::Flip;
	Since = 0.0;
	bCued = false;
	bHasShown = true;
}

void FShowOff::Stop()
{
	Act = EAct::None;
	Since = 0.0;
}

bool FShowOff::Poke()
{
	if (Act == EAct::Flip || (Act == EAct::Cheer && Since < LeastCheer))
	{
		return false;
	}
	Begin();
	return true;
}

EShowOffCue FShowOff::Tick(double DeltaTime)
{
	Since += DeltaTime;
	if (Act == EAct::None && Since >= (bHasShown ? Rest : FirstRest))
	{
		Begin();
	}

	if (Act == EAct::Cheer)
	{
		if (!bCued)
		{
			bCued = true;
			return EShowOffCue::Cheer;
		}
		if (Since >= CheerTime)
		{
			Stop();
		}
	}
	else if (Act == EAct::Flip)
	{
		if (!bCued && Since >= CrouchTime)
		{
			bCued = true;
			return EShowOffCue::TakeOff;
		}
		if (Since >= CrouchTime + FlipTime)
		{
			Stop();
			return EShowOffCue::Land;
		}
	}
	return EShowOffCue::None;
}

bool FShowOff::IsInAir() const
{
	return Act == EAct::Flip && Since >= CrouchTime;
}

double FShowOff::GetHeight() const
{
	const double Through = FMath::Clamp((Since - CrouchTime) / FlipTime, 0.0, 1.0);
	return IsInAir() ? FlipHeight * 4.0 * Through * (1.0 - Through) : 0.0;
}

TOptional<double> FShowOff::GetCrouch() const
{
	return Act == EAct::Flip && Since < CrouchTime ? Since / CrouchTime : TOptional<double>();
}
