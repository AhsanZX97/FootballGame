#pragma once

#include "Core/FootballLook.h"
#include "CoreMinimal.h"

/** One painted shape in a power-up's model. Sizes are in cm. */
struct FIconPart
{
	FootballLook::EShape Shape = FootballLook::EShape::Sphere;
	FVector Location = FVector::ZeroVector;
	FVector Size = FVector(10.0);
	FQuat Rotation = FQuat::Identity;
	FLinearColor Colour = FLinearColor::White;
};

/** The little models that float inside the bubbles, about 90cm tall and facing along X. */
namespace PowerUpIcon
{
	FOOTBALLGAME_API TArray<FIconPart> PartsOf(EPowerUp Kind);
}
