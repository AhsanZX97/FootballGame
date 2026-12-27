#pragma once

#include "CoreMinimal.h"
#include "UI/Bounce.h"
#include "Widgets/SLeafWidget.h"

class AFootballer;
class AFootballPlayerController;
class AMatchState;
class FStickerPainter;
class UTexture2D;
enum class ELesson : uint8;
struct FMatchPopup;

/**
 * Everything on screen during a match that does not lie on the pitch: the score, the power-ups, the touch controls and
 * all the shouting, drawn as stickers like the logo's. It only looks at the match and never takes a click. AFootballHUD
 * puts it up, and draws what is on the pitch. The buttons at full time are SFullTime.
 */
class SMatchHUD : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMatchHUD)
		: _Controller(nullptr)
		, _Icons(nullptr)
		, _Coin(nullptr)
	{
	}
		SLATE_ARGUMENT(const AFootballPlayerController*, Controller)
		SLATE_ARGUMENT(const UTexture2D*, Icons)
		SLATE_ARGUMENT(const UTexture2D*, Coin)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;

private:
	/** What every part needs to know to be drawn. */
	struct FScene
	{
		FStickerPainter& Paint;
		const AMatchState& Match;
		const AFootballPlayerController& Controller;
		const AFootballer& Me;
		bool bThumbs;

		/** Kept empty at the sides, for a phone's camera hole. */
		double SafeLeft;
		double SafeRight;
	};

	/** Where something in the world is on the screen. Held at the edge if it is out of view, and then Way is which way it is from there. */
	struct FSpot
	{
		FVector2D At = FVector2D::ZeroVector;
		FVector2D Way = FVector2D::ZeroVector;
		bool bInView = true;
	};

	/** The match being watched, once it is under way. */
	const AMatchState* FindMatch() const;

	TOptional<FVector2D> Project(const FVector& Spot) const;
	FSpot Hold(const FScene& Scene, const FVector& Spot, const FMargin& Margin) const;

	/** Rays, rain and confetti for a goal or the result. Behind all the rest, so that everything can still be read. */
	void PaintBackdrop(const FScene& Scene) const;
	void PaintGlow(const FScene& Scene) const;
	void PaintPickups(const FScene& Scene) const;
	void PaintPeople(const FScene& Scene) const;
	void PaintPopups(const FScene& Scene) const;
	void PaintScore(const FScene& Scene) const;
	void PaintPowerUps(const FScene& Scene) const;
	void PaintNotice(const FScene& Scene) const;
	void PaintStyle(const FScene& Scene) const;
	void PaintStamina(const FScene& Scene) const;
	void PaintThumbs(const FScene& Scene) const;
	void PaintKeys(const FScene& Scene) const;
	void PaintThumbHelp(const FScene& Scene) const;

	/** The lesson they are on, in place of the score, and arrows to what it is about. */
	void PaintTutorial(const FScene& Scene) const;
	void PaintPointers(const FScene& Scene) const;

	/** The two sides slamming together before the first kickoff. */
	bool IsIntroducing(const AMatchState& Match) const;
	void PaintVersus(const FScene& Scene) const;
	void PaintKickoff(const FScene& Scene) const;
	void PaintPlay(const FScene& Scene) const;
	void PaintGoal(const FScene& Scene) const;
	void PaintResult(const FScene& Scene) const;
	void PaintPay(const FScene& Scene) const;

	/** The line under a headline, on a strip of paper. T is since it should appear. */
	void PaintQuip(const FScene& Scene, const FVector2D& Centre, double T) const;

	TWeakObjectPtr<const AFootballPlayerController> Controller;
	TWeakObjectPtr<const UTexture2D> Icons;
	TWeakObjectPtr<const UTexture2D> Coin;

	/** Seconds that do not stop for slow motion, but do for the pause menu. */
	double Clock = 0.0;

	/** Since each of these last changed, by the same clock. */
	TSinceChange<int32> Phase{0.0};
	TSinceChange<int32> Scores[2];
	TSinceChange<int32> Style;
	TSinceChange<bool> Tired;
	TSinceChange<ELesson> Lesson;

	/** Since the last thing worth throwing confetti for. */
	double Cheered = 1000.0;
};
