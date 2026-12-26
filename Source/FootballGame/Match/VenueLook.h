#pragma once

#include "CoreMinimal.h"
#include "Match/Venue.h"

/** What one part of the pitch or the cage is painted with. */
struct FVenuePaint
{
	FLinearColor Colour = FLinearColor::White;
	float Glow = 0.f;
	float Roughness = 0.75f;
};

/** Netting or a wall of light above the boards, for M_Fence. Lengths are in cm. */
struct FVenueFence
{
	FLinearColor Colour = FLinearColor::White;
	float Opacity = 0.5f;

	/** How solid it is between the lines. */
	float Fill = 0.f;
	float Spacing = 24.f;
	float Width = 1.6f;

	/** Diamonds rather than squares. */
	bool bSlant = true;
};

/** A painted sky, for M_Sky. */
struct FVenueSky
{
	FLinearColor Zenith;
	FLinearColor Horizon;

	/** Below the horizon. */
	FLinearColor Below;
	FLinearColor Sun;

	/** Degrees across. */
	float SunSize = 4.f;
	float Stars = 0.f;
};

struct FVenueLight
{
	FRotator Sun = FRotator::ZeroRotator;
	FLinearColor SunColour = FLinearColor::White;
	float SunStrength = 5.f;

	/** The light that reaches the shade. */
	FLinearColor ShadeColour = FLinearColor::White;
	float ShadeStrength = 1.f;

	/** The same for a phone, which has a fixed picture of a sky to light its shade with. Set by eye to look like a computer. */
	float PhoneShadeStrength = 0.6f;


	FLinearColor HazeColour = FLinearColor::Black;
	float HazeDensity = 0.f;
	float HazeFalloff = 0.02f;
	float HazeStart = 0.f;

	/** Unset for the real one, which phones do not draw. */
	TOptional<FVenueSky> Sky;
};

struct FVenueLook
{
	/** The pitch is in stripes of these two. */
	FVenuePaint Pitch;
	FVenuePaint OtherPitch;
	FVenuePaint Lines;
	FVenuePaint Boards;

	/** Colours for the boards to be split up into, in turn. Empty to leave them in one. */
	TArray<FLinearColor> Panels;
	FVenuePaint Rails;
	FVenuePaint HomeGoal;
	FVenuePaint AwayGoal;
	FVenuePaint Nets;

	/** Unset for glass. */
	TOptional<FVenueFence> Fence;

	/** Unset for the lights as they are in the map. */
	TOptional<FVenueLight> Light;
};

namespace Venues
{
	FOOTBALLGAME_API FVenueLook Look(EVenue Venue);
}
