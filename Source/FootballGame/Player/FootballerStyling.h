#pragma once

#include "CoreMinimal.h"
#include "Locker/Appearance.h"

/** What the face is up to. Each runs from 0 to 1. */
struct FExpression
{
	double Happy = 0.0;
	double Sad = 0.0;
	double Focus = 0.0;
	double Strain = 0.0;
	bool bBlinking = false;
};

/** One part of the face, the way the face material draws it. Lengths are in cm. */
struct FFaceMark
{
	/** From the middle of the face to the middle of the mark, for a pair. */
	double Apart = 0.0;
	double Height = 0.0;
	double Tilt = 0.0;
	double Across = 0.0;
	FVector2D Size = FVector2D::ZeroVector;

	/** Which picture it is in T_Face. */
	int32 Cell = 0;
	bool bShown = true;
};

struct FFaceDrawing
{
	FFaceMark Eyes;
	FFaceMark Brows;
	FFaceMark Mouth;
	FFaceMark Cheeks;
};

/** How much longer and wider the body is than it was modelled. */
struct FPhysique
{
	double Height = 1.0;
	double Build = 1.0;
};

/** Turns the choices and sliders of a look into places, sizes and angles. */
namespace FootballerStyling
{
	FOOTBALLGAME_API FFaceDrawing Face(const FAppearance& Look, const FExpression& Expression);

	FOOTBALLGAME_API FPhysique Physique(const FAppearance& Look);

	/**
	 * Moves a model from where it was made to where it is worn, in the space of the body: +X is the footballer's
	 * left, +Y ahead and +Z up. It turns and stretches about its own centre, and flips over to the other side of the body.
	 */
	FOOTBALLGAME_API FTransform Place(const FItemFit& Fit, bool bFlip, const FVector& Centre);

	/** The same for the nose, which has the sliders of a face. */
	FOOTBALLGAME_API FTransform PlaceNose(const FFacePart& Nose, const FVector& Centre);
}
