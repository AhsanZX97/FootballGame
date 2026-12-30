#pragma once

#include "CoreMinimal.h"
#include "UI/Locker.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class FLockerControls;
class FLockerSession;
class ILockerPictures;
class ULockerSave;
struct FLockerSizes;
struct FWardrobeItem;

/** Sells whole looks, the lookalikes. Whoever is picked is tried on straight away, and once bought is among Your Looks in the locker. */
class FOOTBALLGAME_API SShop : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SShop)
		: _Save(nullptr)
		, _Pictures(nullptr)
		, _Thumbs(false)
	{
	}
		/** What is tried on, for whoever shows it. */
		SLATE_ARGUMENT(TSharedPtr<FLockerSession>, Session)
		SLATE_ARGUMENT(ULockerSave*, Save)

		/** Without any the cards are left empty. Has to outlive the shop. */
		SLATE_ARGUMENT(ILockerPictures*, Pictures)

		/** Laid out for a phone. */
		SLATE_ARGUMENT(bool, Thumbs)

		/** Degrees to turn the player by, as they are dragged round. */
		SLATE_EVENT(FOnStageMoved, OnTurn)
		SLATE_EVENT(FSimpleDelegate, OnBought)
		SLATE_EVENT(FSimpleDelegate, OnClosed)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	/** Tries somebody on. */
	void Choose(FName Id);
	FName GetChosen() const { return Chosen; }

	/** The line above the cards: what they get, what they are short of, or what has just happened. */
	FText GetMessage() const;

	/** Buy, Wear, Short, Worn, Back, or a card by its key in the wardrobe. */
	TSharedPtr<SWidget> Find(FName Name) const;

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	/** What can be done about whoever is picked. There is a button for each, and only one of them shows. */
	enum class EOffer : uint8
	{
		Buy,
		Short,
		Wear,
		Worn
	};
	EOffer GetOffer() const;

	TSharedRef<SWidget> MakeCards();
	TSharedRef<SWidget> MakeCard(const FWardrobeItem& Person);
	TSharedRef<SWidget> MakeExits();
	void Buy();
	void Wear();

	/** False the first time, and then asks for a second press. */
	bool IsSure();

	/** Writes the save, or says that it could not be. */
	bool Store(const FText& Done);

	const FLockerSizes* Sizes = nullptr;
	TSharedPtr<FLockerSession> Session;
	TStrongObjectPtr<ULockerSave> Save;
	TSharedPtr<FLockerControls> Controls;
	FOnStageMoved OnTurn;
	FSimpleDelegate OnBought;
	FSimpleDelegate OnClosed;

	FName Chosen;
	bool bAsked = false;

	/** What has just happened. Empty once somebody else is picked. */
	FText Happened;
};
