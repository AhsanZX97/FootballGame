#pragma once

#include "CoreMinimal.h"
#include "Framework/SlateDelegates.h"
#include "UI/FeedbackScreen.h"
#include "Widgets/SCompoundWidget.h"

class SMoodPicker;

enum class EFullTimeButton : uint8
{
	Rematch,
	Lobby,
	Leave
};

/** What to do once a match is over: the buttons along the bottom of the screen. The result itself is drawn by SMatchHUD. */
class SFullTime : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFullTime)
		: _Thumbs(false)
		, _Online(false)
		, _Tutorial(false)
		, _Waiting(false)
		, _RivalReady(false)
		, _AskFeedback(false)
	{
	}
		/** Bigger, for fingers, and without mentioning the keys. */
		SLATE_ARGUMENT(bool, Thumbs)
		SLATE_ARGUMENT(bool, Online)

		/** The end of the tutorial, where it is on to a real match instead of a rematch. */
		SLATE_ARGUMENT(bool, Tutorial)

		/** What whoever is at the other end is called. */
		SLATE_ARGUMENT(FText, Rival)

		/** Whether this player has asked for a rematch and not had an answer, and whether the other one has. */
		SLATE_ATTRIBUTE(bool, Waiting)
		SLATE_ATTRIBUTE(bool, RivalReady)
		SLATE_EVENT(FSimpleDelegate, OnRematch)

		/** Only offered when this is bound. */
		SLATE_EVENT(FSimpleDelegate, OnLobby)
		SLATE_EVENT(FSimpleDelegate, OnLeave)

		/** Whether to ask what they think of the game. It is only a slip in the corner, so whoever does not care can just play on. */
		SLATE_ARGUMENT(bool, AskFeedback)
		SLATE_EVENT(FOnFeedback, OnFeedback)

		/** For the pause button, which has the volume and everything else. */
		SLATE_EVENT(FSimpleDelegate, OnPause)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	bool HasButton(EFullTimeButton Button) const { return Buttons.Contains(Button); }
	TSharedRef<SWidget> GetButton(EFullTimeButton Button) const { return Buttons.FindChecked(Button); }

	/** Null if it is not asking. */
	TSharedPtr<SMoodPicker> GetFaces() const { return Faces; }

	/** What comes up once a face has been pressed, and null until then. */
	TSharedPtr<SFeedback> GetFeedback() const { return bAnswering ? Feedback : nullptr; }

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;

	/** Swallows clicks beside the buttons, which would otherwise go to the match. */
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakeSlip(const FArguments& Args);
	void AskAgain();
	void Answer(EMood Mood);
	void StopAnswering();

	TMap<EFullTimeButton, TSharedRef<SWidget>> Buttons;
	TSharedPtr<SWidget> Row;
	TSharedPtr<SWidget> Slip;
	TSharedPtr<SMoodPicker> Faces;
	TSharedPtr<SFeedback> Feedback;
	bool bAnswering = false;
	TAttribute<bool> bWaiting;
	FSimpleDelegate OnRematch;
	FSimpleDelegate OnPause;
	double Age = 0.0;
};
