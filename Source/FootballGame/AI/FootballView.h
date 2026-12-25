#pragma once

#include "CoreMinimal.h"
#include "AI/FootballBrain.h"

class AFootballer;
class AMatchBall;

namespace Football
{
	/** The game as Self sees it. The AI and the touch controls both decide from this. */
	FBrainView See(const AFootballer& Self, const AFootballer& Rival, const AMatchBall& Ball);
}
