#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

enum class EPauseMenuButton : uint8
{
	Resume,
	MainMenu
};

/** What covers a paused match: carry on, or go back to the main menu. It only reports what was chosen. */
class FOOTBALLGAME_API SPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPauseMenu)
		: _Thumbs(false)
	{
	}
		/** Bigger buttons, for a phone. */
		SLATE_ARGUMENT(bool, Thumbs)
		SLATE_EVENT(FSimpleDelegate, OnResume)
		SLATE_EVENT(FSimpleDelegate, OnMainMenu)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	TSharedRef<SWidget> GetButton(EPauseMenuButton Button) const { return Buttons[Button].ToSharedRef(); }

	// Nothing gets through to the match, and focus always ends up on a button.
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	FSimpleDelegate OnResume;
	TMap<EPauseMenuButton, TSharedPtr<SWidget>> Buttons;
};
