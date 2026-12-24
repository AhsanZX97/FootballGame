#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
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

	/** The colour a power-up is known by, everywhere it is drawn. */
	FOOTBALLGAME_API FLinearColor PowerUpColour(EPowerUp Kind);

	/** A bright colour for each point from 0 to 1 round the rainbow. */
	FOOTBALLGAME_API FLinearColor Rainbow(double Around);

	enum class EShape : uint8
	{
		Sphere,
		Cube,
		Cylinder,
		Cone
	};

	FOOTBALLGAME_API UStaticMesh* Shape(EShape Shape);

	/** Opaque painted surface. Glow above zero makes it emissive. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Paint(UObject* Outer, const FLinearColor& Colour, float Glow = 0.f, float Roughness = 0.75f);

	/** Skin, hair and kit for the footballers. Stripes only show on the shirt, and only when a stripe colour is given. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Cloth(UObject* Outer, const FLinearColor& Colour, float Roughness, TOptional<FLinearColor> Stripe = {});

	/** See-through surface for the cage walls. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Glass(UObject* Outer, const FLinearColor& Colour, float Opacity);

	/** Glowing skin for people, bubbles and beams. Fill is how solid the middle is, Rim how much more the edges are. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Aura(UObject* Outer, const FLinearColor& Colour, float Glow, float Fill, float Rim);

	/** Goes on a slightly bigger copy of a solid shape to draw a dark outline round it. */
	FOOTBALLGAME_API UMaterialInterface* Outline();

	/** A dark line round the edge of a see-through ball. */
	FOOTBALLGAME_API UMaterialInterface* Rim();

	/** Soft glowing blobs, coloured one by one. */
	FOOTBALLGAME_API UMaterialInterface* Spark();
}
