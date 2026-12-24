#include "Player/FootballerStyling.h"
#include "Locker/Wardrobe.h"

namespace
{
	/** Turns a slider into how many times bigger. All the way up undoes all the way down. */
	double Scale(float Slider, double Most)
	{
		return FMath::Pow(Most, static_cast<double>(Slider));
	}

	/** Where part of the face goes on a face nobody has touched. */
	struct FRest
	{
		double Apart;
		double Height;
		double Size;
	};
	constexpr FRest EyeRest{9.2, 119.6, 13.0};
	constexpr FRest BrowRest{9.4, 129.4, 14.0};
	constexpr FRest MouthRest{0.0, 108.8, 18.0};
	constexpr FRest CheekRest{12.0, 112.0, 24.0};

	FFaceMark Mark(const FFacePart& Part, EWardrobe Kind, const FRest& Rest)
	{
		constexpr double Reach = 8.0;
		constexpr double SpacingReach = 5.0;
		constexpr double MostTilt = 40.0;
		constexpr double MostStretch = 1.8;

		const FWardrobeItem* Style = Wardrobe::Find(Kind, Part.Style);
		FFaceMark Made;
		Made.Apart = Rest.Apart + (Rest.Apart > 0.0 ? Part.Fit.Spacing * SpacingReach : 0.0);
		Made.Height = Rest.Height + Part.Fit.Up * Reach;
		Made.Tilt = FMath::DegreesToRadians(Part.Fit.Tilt * MostTilt);
		Made.Across = Part.Fit.Across * Reach;
		Made.Size = FVector2D(Scale(Part.Fit.Width, MostStretch), Scale(Part.Fit.Height, MostStretch)) * Rest.Size;
		Made.Size.X *= Part.bFlip ? -1.0 : 1.0;
		Made.Cell = Style ? Style->Index : 0;
		Made.bShown = Style != nullptr;
		return Made;
	}

	int32 CellOf(EWardrobe Kind, FName Style)
	{
		const FWardrobeItem* Item = Wardrobe::Find(Kind, Style);
		check(Item);
		return Item->Index;
	}
}

FFaceDrawing FootballerStyling::Face(const FAppearance& Look, const FExpression& Expression)
{
	constexpr double Enough = 0.5;
	constexpr double BlinkHeight = 0.12;
	constexpr double FocusTilt = 0.30;
	constexpr double SadTilt = 0.32;

	FFaceDrawing Drawn;
	Drawn.Eyes = Mark(Look.Eyes, EWardrobe::Eyes, EyeRest);
	Drawn.Brows = Mark(Look.Brows, EWardrobe::Brows, BrowRest);
	Drawn.Mouth = Mark(Look.Mouth, EWardrobe::Mouth, MouthRest);
	Drawn.Cheeks = Mark(Look.Cheeks, EWardrobe::Cheeks, CheekRest);

	if (Expression.Happy > Enough)
	{
		Drawn.Eyes.Cell = CellOf(EWardrobe::Eyes, "Happy");
		Drawn.Mouth.Cell = CellOf(EWardrobe::Mouth, "Laugh");
	}
	else if (Expression.Sad > Enough)
	{
		Drawn.Mouth.Cell = CellOf(EWardrobe::Mouth, "Frown");
	}
	else if (Expression.Strain > Enough)
	{
		Drawn.Mouth.Cell = CellOf(EWardrobe::Mouth, "Gritted");
	}

	// Outer ends up looks determined, and down looks sorry.
	Drawn.Brows.Tilt += FocusTilt * Expression.Focus - SadTilt * Expression.Sad;
	Drawn.Brows.Height += 2.0 * Expression.Happy - 1.6 * Expression.Focus;
	Drawn.Eyes.Size.Y *= Expression.bBlinking && Expression.Happy <= Enough ? BlinkHeight : 1.0 - 0.18 * Expression.Focus;
	return Drawn;
}

FPhysique FootballerStyling::Physique(const FAppearance& Look)
{
	// Kept small, so that nobody looks as though they should have reached a ball they could not.
	constexpr double MostHeight = 1.10;
	constexpr double MostBuild = 1.22;

	return {Scale(Look.Height, MostHeight), Scale(Look.Build, MostBuild)};
}

FTransform FootballerStyling::Place(const FItemFit& Fit, bool bFlip, const FVector& Centre)
{
	constexpr double Reach = 16.0;
	constexpr double MostSize = 1.8;
	constexpr double MostStretch = 1.7;

	const FVector Side(bFlip ? -1.0 : 1.0, 1.0, 1.0);
	const FVector Stretch = FVector(Scale(Fit.Width, MostStretch), Scale(Fit.Depth, MostStretch), Scale(Fit.Height, MostStretch)) * Scale(Fit.Size, MostSize) * Side;
	const FQuat Turned = FQuat(FVector::UpVector, FMath::DegreesToRadians(Fit.Turn * 180.0)) * FQuat(FVector::RightVector, FMath::DegreesToRadians(Fit.Tilt * 90.0)) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Fit.Roll * 90.0));
	const FVector Moved = Centre * Side + FVector(Fit.Across, Fit.Out, Fit.Up) * Reach;
	return FTransform(Turned, Moved - Turned.RotateVector(Stretch * Centre), Stretch);
}

FTransform FootballerStyling::PlaceNose(const FFacePart& Nose, const FVector& Centre)
{
	FItemFit Fit;
	Fit.Across = Nose.Fit.Across * 0.5f;
	Fit.Up = Nose.Fit.Up * 0.5f;
	Fit.Tilt = Nose.Fit.Tilt * 0.5f;
	Fit.Width = Nose.Fit.Width;
	Fit.Height = Nose.Fit.Height;
	Fit.Depth = Nose.Fit.Spacing;
	return Place(Fit, Nose.bFlip, Centre);
}
