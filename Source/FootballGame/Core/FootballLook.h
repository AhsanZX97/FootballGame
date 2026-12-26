#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class UStaticMesh;
struct FVenueFence;
struct FVenueSky;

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
		Cone,

		/** Flat, facing up, and only there from above. */
		Plane
	};

	FOOTBALLGAME_API UStaticMesh* Shape(EShape Shape);

	/** Opaque painted surface. Glow above zero makes it emissive. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Paint(UObject* Outer, const FLinearColor& Colour, float Glow = 0.f, float Roughness = 0.75f);

	/** What the parts of a footballer are painted with. */
	enum class ECoat : uint8
	{
		/** One plain colour, on anything that bends. */
		Plain,

		/** Patterns and numbers. */
		Kit,

		/** Skin with a face drawn on it. */
		Face,

		/** Something worn, which can fade to a second colour. */
		Item,

		/** The same, and can be cut short to fit under a hat. */
		Hair
	};

	/** The paint on one part of a model, by material slot. Puts it on if it is not there yet. Null if there is no such slot. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Coat(UMeshComponent& Mesh, FName Slot, ECoat Coat);

	/** Paints a slot one plain colour. */
	FOOTBALLGAME_API void Dye(UMeshComponent& Mesh, FName Slot, const FLinearColor& Colour, float Roughness);

	/** Draws one of the pictures that faces are made of, for the screen. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* FaceIcon();

	/** See-through surface for the cage walls. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Glass(UObject* Outer, const FLinearColor& Colour, float Opacity);

	/** For the models in /Game/Venues, which bring their own colours. Each instance can be tinted, and Glow lights up all of it. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Scenery(UObject* Outer, float Glow = 0.f, float Roughness = 0.85f);

	/** Netting for the walls of the cage, which cannot be seen from behind. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Fence(UObject* Outer, const FVenueFence& Fence);

	/** For the inside of a huge ball. ToSun is the way to the sun. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Sky(UObject* Outer, const FVenueSky& Sky, const FVector& ToSun);

	/** Glowing skin for people, bubbles and beams. Fill is how solid the middle is, Rim how much more the edges are. */
	FOOTBALLGAME_API UMaterialInstanceDynamic* Aura(UObject* Outer, const FLinearColor& Colour, float Glow, float Fill, float Rim);

	/** Goes on a slightly bigger copy of a solid shape to draw a dark outline round it. */
	FOOTBALLGAME_API UMaterialInterface* Outline();

	/** A dark line round the edge of a see-through ball. */
	FOOTBALLGAME_API UMaterialInterface* Rim();

	/** Soft glowing blobs, coloured one by one. */
	FOOTBALLGAME_API UMaterialInterface* Spark();
}
