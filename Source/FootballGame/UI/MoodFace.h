#pragma once

#include "Community/Feedback.h"
#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

DECLARE_DELEGATE_OneParam(FOnMoodPicked, EMood);

/** A round face that looks as somebody feels about the game. */
class SMoodFace : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMoodFace)
		: _Mood(EMood::Okay)
		, _Size(80.f)
	{
	}
		SLATE_ARGUMENT(EMood, Mood)
		SLATE_ARGUMENT(float, Size)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float Scale) const override { return FVector2D(Size); }

private:
	EMood Mood = EMood::Okay;
	float Size = 0.f;
};

/** All three of them side by side, to pick from. */
class SMoodPicker : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMoodPicker)
		: _FaceSize(80.f)
		, _Height(120.f)
		, _Gap(14.f)
	{
	}
		SLATE_ARGUMENT(float, FaceSize)
		SLATE_ARGUMENT(float, Height)
		SLATE_ARGUMENT(float, Gap)
		SLATE_ATTRIBUTE(TOptional<EMood>, Picked)
		SLATE_EVENT(FOnMoodPicked, OnPicked)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	TSharedRef<SWidget> GetButton(EMood Mood) const { return Buttons[Mood].ToSharedRef(); }

private:
	TMap<EMood, TSharedPtr<SWidget>> Buttons;
};
