#pragma once

#include "CoreMinimal.h"
#include "Locker/LockerSession.h"
#include "Locker/Wallet.h"
#include "UI/MainMenuStage.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class FLockerControls;
class ILockerPictures;
class SBox;
class SScrollBox;
class ULockerSave;
struct FLockerSizes;

enum class ELockerSection : uint8
{
	Face,
	Body,
	Hair,
	Accessories,
	Kit,
	Presets
};

DECLARE_DELEGATE_OneParam(FOnStageView, EStageView);
DECLARE_DELEGATE_OneParam(FOnStageMoved, double);
DECLARE_DELEGATE_OneParam(FOnStageSpin, bool);

/**
 * The screen for changing how your footballer looks. It changes the session and the save. Whoever opens it shows the result.
 * Anything can be tried on, but it cannot be worn out of here until it has been paid for.
 */
class FOOTBALLGAME_API SLocker : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLocker)
		: _Save(nullptr)
		, _Pictures(nullptr)
		, _Thumbs(false)
	{
	}
		SLATE_ARGUMENT(TSharedPtr<FLockerSession>, Session)
		SLATE_ARGUMENT(ULockerSave*, Save)

		/** Has to outlive the screen. Without it the cards only have names. */
		SLATE_ARGUMENT(ILockerPictures*, Pictures)

		/** Laid out for a phone: bigger, and nothing on it needs a keyboard. */
		SLATE_ARGUMENT(bool, Thumbs)
		SLATE_EVENT(FOnStageView, OnView)

		/** Dragged round, in degrees. */
		SLATE_EVENT(FOnStageMoved, OnTurn)

		/** Notches of the mouse wheel, or as much of a pinch as comes to the same. */
		SLATE_EVENT(FOnStageMoved, OnZoom)
		SLATE_EVENT(FOnStageSpin, OnSpin)
		SLATE_EVENT(FSimpleDelegate, OnBought)
		SLATE_EVENT(FSimpleDelegate, OnClosed)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	void Open(ELockerSection NewSection, int32 NewTab = 0);

	/** Closes, unless there are changes, in which case it asks what to do with them first. */
	void Exit();

	/** Asks whether to buy anything that is not theirs yet, or take it off. */
	void SaveAndExit();

	static int32 CountTabs(ELockerSection Section);

	/** A button or card on the page that is open, by name: "Undo", "Section.Hair", "HeadItem.Crown". Null if it is not there. */
	TSharedPtr<SWidget> Find(FName Name) const;

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	// Dragging anywhere that is not a panel turns the player round, and two fingers there zoom.
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	/** Scales a layout to the window. On a phone it reaches both edges, short of any camera cut into the screen. */
	TSharedRef<SWidget> Fit(const TSharedRef<SWidget>& Layout) const;
	TSharedRef<SWidget> MakeRail();
	TSharedRef<SWidget> MakeTools();
	TSharedRef<SWidget> MakeBuyButton();
	TSharedRef<SWidget> MakeExits();
	TSharedRef<SWidget> MakeQuestion();
	TSharedRef<SWidget> MakeTabs();

	void BuildFace();
	void BuildBody();
	void BuildHair();
	void BuildAccessories();
	void BuildKit();
	void BuildPresets();
	TSharedRef<SWidget> MakePresetCard(int32 Index);
	TSharedRef<SWidget> MakeCodeBox();
	void UseCode(const FString& Code);

	/** What they are trying on that is not theirs yet. */
	TArray<FWardrobePick> GetWanted() const;
	bool CanAfford() const;

	/** The name of the only thing they are trying on, or how many there are. */
	static FText Describe(const TArray<FWardrobePick>& Wanted);

	/** What IsSure is asked before buying. It changes with the look, so nobody pays for more than they were shown. */
	FName SureToBuy() const { return FName("Buy", Session->GetRevision()); }

	/** Buys everything they are trying on. False if they cannot, or it could not be saved. */
	bool Buy();

	/** For things that cannot be undone: true the second time in a row it is called with the same name. */
	bool IsSure(FName About);
	void Ask(const FText& About, bool bToPay = false);

	const FLockerSizes* Sizes = nullptr;
	TSharedPtr<FLockerSession> Session;
	TStrongObjectPtr<ULockerSave> Save;
	TSharedPtr<FLockerControls> Controls;
	FOnStageView OnView;
	FOnStageMoved OnTurn;
	FOnStageMoved OnZoom;
	FOnStageSpin OnSpin;
	FSimpleDelegate OnBought;
	FSimpleDelegate OnClosed;

	ELockerSection Section = ELockerSection::Face;
	int32 Tab = 0;
	bool bOpened = false;
	TSharedPtr<SBox> Tabs;
	TSharedPtr<SScrollBox> Page;

	/** Which of the slots for each kind of accessory is being filled. */
	int32 Slots[3] = {};
	int32 Preset = 0;
	FText Message;
	FName AskedAbout;
	bool bSpinning = false;

	/** Where the fingers on the background are, by number. */
	TMap<int32, FVector2D> Fingers;

	/** Shown over everything when there is something to answer. */
	FText Question;

	/** The question is about paying, rather than saving, which has other answers. */
	bool bAskingToPay = false;
};
