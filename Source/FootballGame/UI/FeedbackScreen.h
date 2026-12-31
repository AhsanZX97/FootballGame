#pragma once

#include "Community/Feedback.h"
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SMoodPicker;
class SMultiLineEditableTextBox;
class SWidgetSwitcher;

DECLARE_DELEGATE_TwoParams(FOnFeedback, EMood, const FString& /*Comment*/);

enum class EFeedbackButton : uint8
{
	Send,
	Cancel,

	/** Once it has been sent. */
	Done
};

/** Asks what somebody thinks of the game: a face, and a line or two if they feel like it. Goes over whatever it was opened from, and only reports what was written. */
class FOOTBALLGAME_API SFeedback : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFeedback)
		: _Thumbs(false)
		, _Bare(false)
	{
	}
		/** Bigger, for a phone. */
		SLATE_ARGUMENT(bool, Thumbs)

		/** Only the panel, for a screen that has a place for it. Otherwise it is in the middle, and darkens everything behind it. */
		SLATE_ARGUMENT(bool, Bare)
		SLATE_EVENT(FOnFeedback, OnSend)

		/** Sent or not, they are done with it. */
		SLATE_EVENT(FSimpleDelegate, OnClosed)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	/** Starts afresh, with a face picked already if they have pressed one somewhere else. */
	void Start(const TOptional<EMood>& NewMood);

	bool HasSent() const { return bSent; }
	TSharedRef<SWidget> GetFace(EMood Which) const;
	TSharedRef<SWidget> GetButton(EFeedbackButton Button) const { return Buttons[Button].ToSharedRef(); }
	void SetComment(const FString& Text);

	// Nothing gets through to what is behind it.
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakeQuestions(const struct FFeedbackSizes& Sizes);
	TSharedRef<SWidget> MakeThanks(const FFeedbackSizes& Sizes);
	void Send();

	FOnFeedback OnSend;
	FSimpleDelegate OnClosed;
	TOptional<EMood> Mood;
	bool bSent = false;
	TSharedPtr<SWidgetSwitcher> Pages;
	TSharedPtr<SMoodPicker> Faces;
	TSharedPtr<SMultiLineEditableTextBox> Comment;
	TMap<EFeedbackButton, TSharedPtr<SWidget>> Buttons;
};
