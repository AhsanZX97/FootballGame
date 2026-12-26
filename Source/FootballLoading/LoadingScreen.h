#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "LoadingBar.h"
#include "Widgets/SLeafWidget.h"
#include <atomic>

class UTexture2D;

/** How far the loading has got. Told by the game thread, and read by the thread that draws the loading screen meanwhile. */
struct FLoadingProgress
{
	std::atomic<float> Reached = 0.f;
	std::atomic<float> Next = 0.f;
};

/** The game's picture over the whole window, with a loading bar at the bottom. Works without the game thread, so it must not touch anything else. */
class FOOTBALLLOADING_API SLoadingScreen : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SLoadingScreen)
		: _Picture(nullptr)
	{
	}
		/** Has to outlive the widget. */
		SLATE_ARGUMENT(UTexture2D*, Picture)
		SLATE_ARGUMENT(TSharedPtr<FLoadingProgress>, Progress)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.0, 1080.0); }

private:
	TSharedPtr<FLoadingProgress> Progress;
	FLoadingBar Bar;

	FSlateBrush Picture;
	FSlateRoundedBoxBrush Shadow{FLinearColor::Black, 0.f};
	FSlateRoundedBoxBrush Edge{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush Track{FLinearColor::Black, 0.f};
	FSlateRoundedBoxBrush Lip{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush Shine{FLinearColor::White, 0.f};
};
