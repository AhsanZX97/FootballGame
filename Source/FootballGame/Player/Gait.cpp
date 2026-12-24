#include "Player/Gait.h"

namespace
{
	/** Speeds at which each clip is played on its own. */
	constexpr double WalkSpeed = 250.0;
	constexpr double JogSpeed = 600.0;
	constexpr double SprintSpeed = 880.0;

	/** 0 at From, 1 at To. */
	double Along(double Value, double From, double To)
	{
		return FMath::Clamp((Value - From) / (To - From), 0.0, 1.0);
	}
}

FGaitBlend Gait::Blend(const FVector& LocalVelocity)
{
	FGaitBlend Mix;
	const double Speed = LocalVelocity.Size2D();
	if (Speed < UE_KINDA_SMALL_NUMBER)
	{
		return Mix;
	}

	const double Walking = Along(Speed, 0.0, WalkSpeed);
	const double Jogging = Along(Speed, WalkSpeed, JogSpeed);
	const double Sprinting = Along(Speed, JogSpeed, SprintSpeed);
	Mix.Idle = 1.0 - Walking;
	Mix.Walk = Walking * (1.0 - Jogging);
	Mix.Jog = Jogging * (1.0 - Sprinting);
	Mix.Sprint = Sprinting;

	// A diagonal is part ahead (or back) and part sideways.
	const double Sideways = FMath::Atan2(FMath::Abs(LocalVelocity.Y), FMath::Abs(LocalVelocity.X)) / UE_DOUBLE_HALF_PI;
	const double Lengthways = 1.0 - Sideways;
	Mix.Forward = LocalVelocity.X >= 0.0 ? Lengthways : 0.0;
	Mix.Back = LocalVelocity.X >= 0.0 ? 0.0 : Lengthways;
	Mix.Right = LocalVelocity.Y >= 0.0 ? Sideways : 0.0;
	Mix.Left = LocalVelocity.Y >= 0.0 ? 0.0 : Sideways;

	// Below walking pace the steps shrink towards standing still, so count them as part strides.
	Mix.Cadence = Speed / (Walking * (Mix.Walk * WalkStride + Mix.Jog * JogStride + Mix.Sprint * SprintStride) + (1.0 - Walking) * WalkStride);
	return Mix;
}

FRotator Gait::LookAt(const FVector& LocalTarget)
{
	constexpr double MaxYaw = 65.0;
	constexpr double MaxPitch = 40.0;

	/** Past this the player cannot see it, and faces ahead again by the time it is directly behind. */
	constexpr double LosesSight = 110.0;

	const FRotator Direct = LocalTarget.Rotation();
	const double Seen = 1.0 - Along(FMath::Abs(Direct.Yaw), LosesSight, 175.0);
	return FRotator(FMath::Clamp(Direct.Pitch, -MaxPitch, MaxPitch), FMath::Clamp(Direct.Yaw, -MaxYaw, MaxYaw), 0.0) * Seen;
}
