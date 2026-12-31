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
DECLARE_DELEGATE_OneParam(FOnMenuTapped, const FVector2D& /*Across and down the screen, 0..1*/);

/**
 * The main menu: a column of buttons on the left, the logo in the middle, and room on the right for the player's footballer, who is not part of it.
 * Whatever a button opens takes the place of the column: Play asks who against, and how many a side, and Settings has whatever is not worth a button here.
 * It only reports what was chosen.
 */
class FOOTBALLGAME_API SMainMenu : public SCompoundWidget
{
public:
	/** Where the footballer goes: how far the middle of them is from the right edge, and how much room they have to either side. In 1080p pixels. */
	static constexpr double PlayerFromRight = 270.0;
	static constexpr double PlayerHalfWidth = 190.0;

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

		/** Laid out for a phone: bigger buttons, as wide as the screen is, and none to exit, as phones have their own way out. */
		SLATE_ARGUMENT(bool, Thumbs)

		/** Has never played, so Play is the tutorial, just this once. */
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

		/** Anywhere that is not a button, such as the footballer. */
		SLATE_EVENT(FOnMenuTapped, OnTapped)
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
	TSharedRef<SWidget> GetLogo() const { return LogoBox.ToSharedRef(); }

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;

	// Clicking the background lands here, and the menu hands focus back to a button.
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	/** What the left of the screen has on it. The first two leave the logo where it is. */
	enum class EPage : uint8
	{
		Front,
		Rivals,
		Settings,
		Feedback
	};

	/** One button of a column. */
	struct FEntry
	{
		EMainMenuButton Button;
		FText Label;
		FSimpleDelegate OnChosen;
		EMenuSound Sound = EMenuSound::Press;
	};

	TSharedRef<SWidget> MakeLogo();
	TSharedRef<SWidget> MakeFront(const FArguments& Args);
	TSharedRef<SWidget> MakeRivals(const FArguments& Args);

	/** The first is the one most people want, and bigger. Every column starts at the same height, however many buttons it has. */
	TSharedRef<SWidget> MakeColumn(const FArguments& Args, TConstArrayView<FEntry> Entries);

	/** Has something slide in from the left whenever its page opens, a moment after the ones before it. */
	TSharedRef<SWidget> Sliding(const TSharedRef<SWidget>& Content, int32 Order = 0);
	void Open(EPage NewPage);

	/** What the keyboard starts on. */
	TSharedRef<SWidget> GetFirst() const;

	/** Pops in, then sways. */
	TOptional<FSlateRenderTransform> PlaceLogo() const;

	FSlateBrush Logo;
	FSimpleDelegate OnExit;
	FOnMenuTapped OnTapped;
	TSharedPtr<SWidget> LogoBox;
	TSharedPtr<SWidgetSwitcher> Pages;
	EPage Page = EPage::Front;
	TSharedPtr<SSettings> Settings;
	TSharedPtr<SFeedback> Feedback;
	TMap<EMainMenuButton, TSharedPtr<SWidget>> Buttons;

	/** Seconds since the menu opened, and since the page did. */
	double Age = 0.0;
	double PageAge = 0.0;
};
