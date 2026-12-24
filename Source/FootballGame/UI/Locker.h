#pragma once

#include "CoreMinimal.h"
#include "Locker/LockerSession.h"
#include "UI/MainMenuStage.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class FLockerControls;
class ILockerPictures;
class SBox;
class SScrollBox;
class ULockerSave;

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

/** The screen for changing how your footballer looks. It changes the session and the save. Whoever opens it shows the result. */
class FOOTBALLGAME_API SLocker : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLocker)
		: _Save(nullptr)
		, _Pictures(nullptr)
	{
	}
		SLATE_ARGUMENT(TSharedPtr<FLockerSession>, Session)
		SLATE_ARGUMENT(ULockerSave*, Save)

		/** Has to outlive the screen. Without it the cards only have names. */
		SLATE_ARGUMENT(ILockerPictures*, Pictures)
		SLATE_EVENT(FOnStageView, OnView)

		/** Dragged round, in degrees. */
		SLATE_EVENT(FOnStageMoved, OnTurn)

		/** Notches of the mouse wheel. */
		SLATE_EVENT(FOnStageMoved, OnZoom)
		SLATE_EVENT(FOnStageSpin, OnSpin)
		SLATE_EVENT(FSimpleDelegate, OnClosed)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	void Open(ELockerSection NewSection, int32 NewTab = 0);

	/** Closes, unless there are changes, in which case it asks what to do with them first. */
	void Exit();
	void SaveAndExit();

	static int32 CountTabs(ELockerSection Section);

	/** A button or card on the page that is open, by name: "Undo", "Section.Hair", "HeadItem.Crown". Null if it is not there. */
	TSharedPtr<SWidget> Find(FName Name) const;

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	// Dragging anywhere that is not a panel turns the player round.
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	TSharedRef<SWidget> MakeRail();
	TSharedRef<SWidget> MakeTools();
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
	void UseCode(const FString& Code);

	/** For things that cannot be undone: true the second time in a row it is called with the same name. */
	bool IsSure(FName About);

	TSharedPtr<FLockerSession> Session;
	TStrongObjectPtr<ULockerSave> Save;
	TSharedPtr<FLockerControls> Controls;
	FOnStageView OnView;
	FOnStageMoved OnTurn;
	FOnStageMoved OnZoom;
	FOnStageSpin OnSpin;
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

	/** Shown over everything when there is something to answer. */
	FText Question;
};
