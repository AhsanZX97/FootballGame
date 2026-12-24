#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"

class UMaterialInstanceDynamic;
class UStaticMesh;

/** Colours and basic-shape lookups shared by everything that is drawn. */
namespace FootballLook
{
	inline const FLinearColor HomeColour(0.02f, 0.30f, 0.95f);
	inline const FLinearColor AwayColour(0.95f, 0.10f, 0.06f);
	inline const FLinearColor GoldColour(1.0f, 0.62f, 0.05f);

	inline FLinearColor TeamColour(EFootballTeam Team)
	{
		return Team == EFootballTeam::Home ? HomeColour : AwayColour;
	}

	enum class EShape : uint8
	{
		Sphere,
		Cube,
		Cylinder
	};

	FOOTBALLGAME_API UStaticMesh* Shape(EShape Shape);

	/** Opaque painted surface. Glow above zero makes it emissive. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Paint(UObject* Outer, const FLinearColor& Colour, float Glow = 0.f, float Roughness = 0.75f);

	/** Skin, hair and kit for the footballers. Stripes only show on the shirt, and only when a stripe colour is given. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Cloth(UObject* Outer, const FLinearColor& Colour, float Roughness, TOptional<FLinearColor> Stripe = {});

	/** See-through surface for the cage walls. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Glass(UObject* Outer, const FLinearColor& Colour, float Opacity);
}
