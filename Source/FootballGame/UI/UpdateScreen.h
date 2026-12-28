#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/** Says that there is a new version, over the whole main menu. There is no way past it but to update or to leave. It only reports what was chosen. */
class FOOTBALLGAME_API SUpdateScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SUpdateScreen)
		: _Thumbs(false)
	{
	}
		/** Bigger, for a phone. */
		SLATE_ARGUMENT(bool, Thumbs)
		SLATE_EVENT(FSimpleDelegate, OnUpdate)

		/** With a phone's back button. */
		SLATE_EVENT(FSimpleDelegate, OnExit)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	TSharedRef<SWidget> GetButton() const { return Button.ToSharedRef(); }

	// Nothing gets through to what is behind it.
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	FSimpleDelegate OnExit;
	TSharedPtr<SWidget> Button;
};
