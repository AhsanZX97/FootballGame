#include "Player/Touchscreen.h"

namespace
{
	/** Left of this fraction of the screen is the stick. */
	constexpr double StickSide = 0.45;
	const FVector2D StickRest(270.0, 790.0);

	/** How far the thumb can go before the stick comes with it, in radiuses. */
	constexpr double StickSlack = 1.25;

	/** Thumbs are not exact, so buttons can be hit from a little outside. */
	constexpr double ButtonReach = 1.2;

	/** Measured from the top right corner of the safe area. */
	struct FPlace
	{
		double Left;
		double Down;
		double Radius;
	};
	constexpr FPlace Places[] = {
		{240.0, 800.0, 150.0},	// Main
		{495.0, 920.0, 95.0},	// Second
		{190.0, 75.0, 42.0},	// Help
		{80.0, 75.0, 42.0},		// Pause
		{195.0, 505.0, 105.0},	// Pass
	};
	static_assert(UE_ARRAY_COUNT(Places) == static_cast<int32>(EThumbButton::Count));
}

TOptional<EThumbButton> FTouchscreen::Press(int32 Finger, const FVector2D& At)
{
	FFinger Pressed;
	Pressed.Start = At;
	Pressed.At = At;
	if (At.X < Width * StickSide)
	{
		// A second finger over here is a palm or a slip.
		Pressed.bStick = !IsStickDown();
	}
	else
	{
		Pressed.Button = EThumbButton::Main;
		for (const EThumbButton Small : {EThumbButton::Second, EThumbButton::Help, EThumbButton::Pause, EThumbButton::Pass})
		{
			if (Small == EThumbButton::Pass && !bPassing)
			{
				continue;
			}
			const FCircle Circle = GetButton(Small);
			if (FVector2D::Distance(At, Circle.Centre) < Circle.Radius * ButtonReach)
			{
				Pressed.Button = Small;
			}
		}
		bTapped[static_cast<int32>(*Pressed.Button)] = true;
	}
	Fingers.Add(Finger, Pressed);
	return Pressed.Button;
}

void FTouchscreen::Drag(int32 Finger, const FVector2D& At, const FTouchscreenTuning& Tuning)
{
	FFinger* Moved = Fingers.Find(Finger);
	if (!Moved)
	{
		return;
	}
	if (Moved->bStick)
	{
		const FVector2D Pull = At - Moved->Start;
		Moved->Start = At - Pull.GetClampedToMaxSize(Tuning.StickRadius * StickSlack);
	}
	Moved->At = At;
}

void FTouchscreen::Lift(int32 Finger)
{
	Fingers.Remove(Finger);
}

void FTouchscreen::LiftAll()
{
	Fingers.Reset();
	for (bool& bTap : bTapped)
	{
		bTap = false;
	}
}

FThumbReading FTouchscreen::Read(const FTouchscreenTuning& Tuning)
{
	FThumbReading Reading;
	if (const FFinger* Stick = FindStick())
	{
		const FVector2D Pull = (Stick->At - Stick->Start) / Tuning.StickRadius;
		const double Push = FMath::GetMappedRangeValueClamped(FVector2D(Tuning.DeadZone, 1.0), FVector2D(0.0, 1.0), Pull.Size());
		Reading.Move = FVector2D(Pull.X, -Pull.Y).GetSafeNormal() * Push;
		Reading.bSprint = Pull.Size() > Tuning.SprintPush;
	}
	if (const FFinger* Thumb = FindButton(EThumbButton::Main))
	{
		// Each way by itself, so that a thumb going across can drift up or down a little.
		const auto Slid = [&Tuning](double By)
		{
			return FMath::Sign(By) * FMath::GetMappedRangeValueClamped(FVector2D(Tuning.SwipeSlip, Tuning.SwipeReach), FVector2D(0.0, 1.0), FMath::Abs(By));
		};
		const FVector2D Slide = Thumb->At - Thumb->Start;
		Reading.Swipe = FVector2D(Slid(Slide.X), Slid(-Slide.Y));
	}
	for (int32 Index = 0; Index < static_cast<int32>(EThumbButton::Count); ++Index)
	{
		Reading.bHeld[Index] = bTapped[Index] || IsDown(static_cast<EThumbButton>(Index));
		bTapped[Index] = false;
	}
	return Reading;
}

FTouchscreen::FCircle FTouchscreen::GetButton(EThumbButton Button) const
{
	const FPlace& Place = Places[static_cast<int32>(Button)];
	return {FVector2D(Width - SafeRight - Place.Left, Place.Down), Place.Radius};
}

FVector2D FTouchscreen::GetStickCentre() const
{
	const FFinger* Stick = FindStick();
	return Stick ? Stick->Start : StickRest + FVector2D(SafeLeft, 0.0);
}

FVector2D FTouchscreen::GetStickThumb() const
{
	const FFinger* Stick = FindStick();
	return Stick ? Stick->At : StickRest + FVector2D(SafeLeft, 0.0);
}

const FTouchscreen::FFinger* FTouchscreen::FindStick() const
{
	for (const TPair<int32, FFinger>& Finger : Fingers)
	{
		if (Finger.Value.bStick)
		{
			return &Finger.Value;
		}
	}
	return nullptr;
}

const FTouchscreen::FFinger* FTouchscreen::FindButton(EThumbButton Button) const
{
	for (const TPair<int32, FFinger>& Finger : Fingers)
	{
		if (Finger.Value.Button == Button)
		{
			return &Finger.Value;
		}
	}
	return nullptr;
}
