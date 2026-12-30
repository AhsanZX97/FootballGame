#pragma once

#include "Audio/MenuSound.h"
#include "Core/FootballTypes.h"
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UI/FeedbackScreen.h"
#include "UI/SettingsScreen.h"
#include "Widgets/SCompoundWidget.h"

class SWidgetSwitcher;
class UTexture2D;

enum class EMainMenuButton : uint8
{
	Play,
	Customize,
	Shop,
	Exit,
	Settings,
	Feedback,

	// Behind Play.
	VsComputer,
	VsComputers,
	VsHuman,
	Back
};

DECLARE_DELEGATE_OneParam(FOnMatchChosen, EMatchMode);

/** The main menu: the logo over a few buttons. Play asks who against, and how many a side, and Settings has whatever is not worth a button here. It only reports what was chosen. */
class FOOTBALLGAME_API SMainMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMainMenu)
		: _Logo(nullptr)
		, _Thumbs(false)
		, _Newcomer(false)
		, _Coins(0)
		, _Reminders(false)
	{
	}
		/** Slate does not keep this alive, so the owner has to. */
		SLATE_ARGUMENT(UTexture2D*, Logo)

		/** Laid out for a phone: bigger buttons, and none to exit, as phones have their own way out. */
		SLATE_ARGUMENT(bool, Thumbs)

		/** Has never played, so Play Now is the tutorial, just this once. */
		SLATE_ARGUMENT(bool, Newcomer)

		/** How many they have to spend. */
		SLATE_ATTRIBUTE(int32, Coins)
		SLATE_ATTRIBUTE(FVolumes, Volumes)
		SLATE_EVENT(FOnVolumesChanged, OnVolumes)
		SLATE_EVENT(FOnMatchChosen, OnVsComputer)
		SLATE_EVENT(FSimpleDelegate, OnVsHuman)
		SLATE_EVENT(FSimpleDelegate, OnCustomize)
		SLATE_EVENT(FSimpleDelegate, OnShop)
		SLATE_EVENT(FSimpleDelegate, OnPrivacy)
		SLATE_EVENT(FSimpleDelegate, OnTutorial)
		SLATE_ATTRIBUTE(bool, Reminders)

		/** The switch for them is only there when this is bound. */
		SLATE_EVENT(FOnRemindersFlipped, OnReminders)
		SLATE_EVENT(FOnFeedback, OnFeedback)
		SLATE_EVENT(FSimpleDelegate, OnExit)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	/** Whether it is asking who to play. */
	bool IsChoosingRival() const { return Page == EPage::Rivals; }
	bool IsShowingSettings() const { return Page == EPage::Settings; }
	bool IsShowingFeedback() const { return Page == EPage::Feedback; }

	bool HasButton(EMainMenuButton Button) const { return Buttons.Contains(Button); }
	TSharedRef<SWidget> GetButton(EMainMenuButton Button) const { return Buttons[Button].ToSharedRef(); }
	TSharedRef<SSettings> GetSettings() const { return Settings.ToSharedRef(); }
	TSharedRef<SFeedback> GetFeedback() const { return Feedback.ToSharedRef(); }

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;

	// Clicking the background lands here, and the menu hands focus back to a button.
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	/** The first two are below the logo, in the order they were made. The others have the screen to themselves. */
	enum class EPage : uint8
	{
		Front,
		Rivals,
		Settings,
		Feedback
	};

	TSharedRef<SWidget> MakeFront(const FArguments& Args);
	TSharedRef<SWidget> MakeLogo() const;
	TSharedRef<SWidget> MakeButtons(const FArguments& Args);
	TSharedRef<SWidget> MakeRivals(const FArguments& Args);
	TSharedRef<SWidget> Add(EMainMenuButton Button, const FText& Label, const struct FStickerPaint& Paint, int32 FontSize, const FSimpleDelegate& OnChosen, EMenuSound Sound = EMenuSound::Press);
	void Open(EPage NewPage);
	TAttribute<EVisibility> OnlyOn(EPage Which) const;

	/** What the keyboard starts on. */
	TSharedRef<SWidget> GetFirst() const;

	/** Pops in, then sways. */
	TOptional<FSlateRenderTransform> PlaceLogo() const;
	TOptional<FSlateRenderTransform> PlaceButtons() const;

	FSlateBrush Logo;
	FSimpleDelegate OnExit;
	TSharedPtr<SWidgetSwitcher> Pages;
	EPage Page = EPage::Front;
	TSharedPtr<SSettings> Settings;
	TSharedPtr<SFeedback> Feedback;
	TMap<EMainMenuButton, TSharedPtr<SWidget>> Buttons;

	/** Seconds since the menu opened. */
	double Age = 0.0;
};
