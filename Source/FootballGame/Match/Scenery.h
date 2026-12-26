#pragma once

#include "CoreMinimal.h"
#include "Match/Venue.h"

struct FArenaTuning;
class UStaticMesh;

/** One kind of thing that stands around the pitch, and everywhere it stands. */
struct FScenery
{
	/** A model in /Game/Venues, without the SM_, or one of the engine's shapes. */
	FString Mesh;
	TArray<FTransform> Places;

	/** For each place, or empty to leave them all as they are painted. */
	TArray<FLinearColor> Tints;
	float Glow = 0.f;
	float Roughness = 0.85f;
	bool bShadow = true;
};

/** Things that follow each other from one place to another, over and over. */
struct FOOTBALLGAME_API FTraffic
{
	FString Mesh;
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;

	/** In cm a second. */
	double Speed = 100.0;
	int32 Count = 1;
	double Scale = 1.0;

	/** How high they bounce as they go, and how far each bounce takes them. */
	double Hop = 0.0;
	double HopLength = 100.0;

	/** Above zero they roll along, and this is their radius. */
	double Roll = 0.0;

	/** Where one of them is after this many seconds. */
	FTransform At(int32 Index, double Time) const;
};

struct FSurroundings
{
	TArray<FScenery> Things;
	TArray<FTraffic> Traffic;
};

namespace Venues
{
	/**
	 * The same every time, so that both players online see the same place. The rooftop has none: its city is built with
	 * the cage. Round a bigger pitch it is the same place, with everything moved out of the way.
	 */
	FOOTBALLGAME_API FSurroundings Surroundings(EVenue Venue, const FArenaTuning& Arena);

	/**
	 * How high something can be at this spot without coming between any of the cameras and the pitch. The cameras hang
	 * back behind either goal and over either touchline, and have to see over whatever is there.
	 */
	FOOTBALLGAME_API double Headroom(const FVector& Spot, const FArenaTuning& Arena);

	/** Null if there is no such model. */
	FOOTBALLGAME_API UStaticMesh* LoadModel(const FString& Mesh);
}
