#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SCompoundWidget.h"

class UTexture2D;

enum class EMainMenuButton : uint8
{
	Play,
	Customize,
	Exit
};

/** The main menu: the logo over a few buttons. It only reports what was chosen. */
class FOOTBALLGAME_API SMainMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMainMenu)
		: _Logo(nullptr)
		, _Thumbs(false)
	{
	}
		/** Slate does not keep this alive, so the owner has to. */
		SLATE_ARGUMENT(UTexture2D*, Logo)

		/** Laid out for a phone: bigger buttons, and none to exit, as phones have their own way out. */
		SLATE_ARGUMENT(bool, Thumbs)
		SLATE_EVENT(FSimpleDelegate, OnPlay)
		SLATE_EVENT(FSimpleDelegate, OnCustomize)
		SLATE_EVENT(FSimpleDelegate, OnExit)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	bool HasButton(EMainMenuButton Button) const { return Buttons.Contains(Button); }
	TSharedRef<SWidget> GetButton(EMainMenuButton Button) const { return Buttons[Button].ToSharedRef(); }

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;

	// Clicking the background lands here, and the menu hands focus back to a button.
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakeLogo() const;
	TSharedRef<SWidget> MakeButtons(const FArguments& Args);

	/** Pops in, then sways. */
	TOptional<FSlateRenderTransform> PlaceLogo() const;
	TOptional<FSlateRenderTransform> PlaceButtons() const;

	FSlateBrush Logo;
	FSimpleDelegate OnExit;
	TMap<EMainMenuButton, TSharedPtr<SWidget>> Buttons;

	/** Seconds since the menu opened. */
	double Age = 0.0;
};
