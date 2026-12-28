#pragma once

#include "CoreMinimal.h"
#include "Layout/ArrangedChildren.h"
#include "Widgets/SWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Lays a screen out as a window of some size would, without needing the window. */
namespace ScreenLayout
{
	inline void Walk(const FArrangedWidget& Parent, TArray<FArrangedWidget>& Found)
	{
		FArrangedChildren Children(EVisibility::Visible);
		Parent.Widget->ArrangeChildren(Parent.Geometry, Children);
		for (int32 Index = 0; Index < Children.Num(); ++Index)
		{
			Found.Add(Children[Index]);
			Walk(Children[Index], Found);
		}
	}

	/** Everything that is showing, and where. */
	inline TArray<FArrangedWidget> Arrange(const TSharedRef<SWidget>& Screen, const FVector2D& Window)
	{
		Screen->SlatePrepass(1.f);
		TArray<FArrangedWidget> Found;
		Walk(FArrangedWidget(Screen, FGeometry::MakeRoot(Window, FSlateLayoutTransform())), Found);
		return Found;
	}

	/** Whether pressing the middle of something gets to it, rather than to something over it. Found is everything there is. */
	inline bool IsWithinReach(const FArrangedWidget& Target, const TArray<FArrangedWidget>& Found)
	{
		const FVector2f Middle = Target.Geometry.GetAbsolutePositionAtCoordinates(FVector2f(0.5f, 0.5f));
		TArray<FArrangedWidget> OfTarget = {Target};
		Walk(Target, OfTarget);

		// Whatever is found last is on top.
		const int32 Top = Found.FindLastByPredicate([&Middle](const FArrangedWidget& Other)
		{
			return Other.Widget->GetVisibility().IsHitTestVisible() && Other.Geometry.IsUnderLocation(Middle);
		});
		return Top != INDEX_NONE && OfTarget.ContainsByPredicate([&](const FArrangedWidget& Part) { return Part.Widget == Found[Top].Widget; });
	}

	inline bool IsForPressing(const SWidget& Widget)
	{
		const FName Type = Widget.GetType();
		return Type == "SPlate" || Type == "SDial" || Type == "SStickerButton";
	}
}

#endif
