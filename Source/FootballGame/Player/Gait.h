#pragma once

#include "CoreMinimal.h"

/** How much of each running clip to mix, and how fast to play the mix so the boots grip the ground. */
struct FGaitBlend
{
	/** These four add up to 1. */
	double Idle = 1.0;
	double Walk = 0.0;
	double Jog = 0.0;
	double Sprint = 0.0;

	/** Which way the legs are running compared with the chest. These also add up to 1. */
	double Forward = 1.0;
	double Back = 0.0;
	double Left = 0.0;
	double Right = 0.0;

	/** Full left-right strides per second. */
	double Cadence = 0.0;
};

/** Running and looking, worked out from numbers alone. */
namespace Gait
{
	/** Ground covered by one full stride of each clip, in cm. Measured from the clips themselves. */
	constexpr double WalkStride = 147.0;
	constexpr double JogStride = 225.0;
	constexpr double SprintStride = 288.0;

	/** LocalVelocity is relative to the chest: X forward, Y right. */
	FOOTBALLGAME_API FGaitBlend Blend(const FVector& LocalVelocity);

	/** Where to turn the head to watch something, as yaw and pitch from straight ahead. Looks ahead once it is out of sight. */
	FOOTBALLGAME_API FRotator LookAt(const FVector& LocalTarget);
}
