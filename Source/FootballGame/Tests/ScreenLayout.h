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

	inline bool IsForPressing(const SWidget& Widget)
	{
		const FName Type = Widget.GetType();
		return Type == "SPlate" || Type == "SDial" || Type == "SStickerButton";
	}
}

#endif
