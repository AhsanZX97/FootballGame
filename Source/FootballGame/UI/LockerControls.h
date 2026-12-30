#pragma once

#include "CoreMinimal.h"
#include "Locker/LockerSession.h"
#include "Locker/Wallet.h"
#include "UI/LockerPictures.h"
#include "UObject/StrongObjectPtr.h"

class SVerticalBox;
class SWidget;
class UMaterialInstanceDynamic;
struct FLockerSizes;

/** Finds one part of a look, to read it or change it. */
template <typename T>
using TLookPart = TFunction<T&(FAppearance&)>;

/** Colours worth having to hand. */
enum class ESwatches : uint8
{
	Skin,
	Hair,
	Any
};

/** Builds the rows on the locker's pages. Each one shows a part of the look and changes it through the session. */
class FLockerControls : public TSharedFromThis<FLockerControls>
{
public:
	/** The wallet decides which cards have a price on, and has to outlive this. */
	FLockerControls(const TSharedRef<FLockerSession>& InSession, const FWallet& InWallet, ILockerPictures* InPictures, const FLockerSizes& InSizes)
		: Session(InSession), Wallet(InWallet), Pictures(InPictures), Sizes(InSizes)
	{
	}

	/** Rows are added to this until the next page is begun. */
	void BeginPage(const TSharedRef<SVerticalBox>& InPage) { Page = InPage; }

	/** Any row can be hidden for as long as IsNeeded says it is no use. */
	void Heading(const FText& Text, TFunction<bool()> IsNeeded = nullptr);

	/** A card for each item of a kind, and one for none if it can be left off. OnChosen is told what was picked, after it is on. */
	void Cards(EWardrobe Kind, const TLookPart<FName>& Style, TFunction<void(FName)> OnChosen = nullptr);

	/** The same for something worn in a slot, which comes in its own colours. */
	void ItemCards(EWardrobe Kind, const TLookPart<FWornItem>& Slot, TFunction<void(FName)> OnChosen);

	/** A card for each of the things that are simply on or off, which any number of can be on. */
	void ExtraCards();

	/** Shows its colours and sliders when it is opened. */
	void Colour(const FText& Label, const TLookPart<FColor>& Part, ESwatches Swatches, bool bOpen = false, TFunction<bool()> IsNeeded = nullptr);
	void Slider(const FText& Label, const TLookPart<float>& Part, float Lowest = -1.f, float Highest = 1.f, TFunction<bool()> IsNeeded = nullptr);
	void Toggle(const FText& Label, const TLookPart<bool>& Part, TFunction<bool()> IsNeeded = nullptr);
	void Sides(const FText& Label, const TLookPart<ESides>& Part, TFunction<bool()> IsNeeded);
	void Number(const FText& Label, const TLookPart<int32>& Part, int32 Highest);

	/** Adds a row made elsewhere. */
	void Row(const TSharedRef<SWidget>& Widget, TFunction<bool()> IsNeeded = nullptr);

	/** Sliders under a button that shows them and one that puts them all back. */
	void FaceFit(const TLookPart<FFacePart>& Part, bool bPair, const FText& Spacing, TFunction<bool()> IsWorn);
	void ItemFit(const TLookPart<FWornItem>& Slot, TFunction<bool()> IsWorn);

	/** A small button with words on it. */
	TSharedRef<SWidget> Action(FName Name, const TAttribute<FText>& Label, FSimpleDelegate OnChosen, TAttribute<bool> bPicked = false, TAttribute<bool> bEnabled = true);

	/** A big picture of a whole look, with a line of text under it. */
	TSharedRef<SWidget> LookCard(FName Name, const TSharedRef<SWidget>& Picture, const TAttribute<FText>& Label, TAttribute<bool> bPicked, FSimpleDelegate OnChosen);

	/** How many of those fit across the panel. */
	static constexpr int32 LooksAcross = 3;

	/** A picture that is always up to date, of the current look with something done to it. */
	TSharedRef<SWidget> Picture(FName Name, EPictureOf Of, TFunction<void(FAppearance&)> With, float Size);
	TSharedRef<SWidget> FaceIcon(int32 Cell, TFunction<TPair<FColor, FColor>()> Colours, const FLinearColor& View, FVector2D Size);

	/** Pictures follow the look once it has stopped changing for a moment, so that dragging a slider stays smooth. */
	void Tick(double Now);

	const FAppearance& Look() const { return Session->Get(); }

	/** Widgets worth finding again, by name. A row goes by its label. */
	void Remember(FName Name, const TSharedRef<SWidget>& Widget) { Named.Add(Name, Widget); }
	TSharedPtr<SWidget> Find(FName Name) const;

private:
	template <typename T>
	T Read(const TLookPart<T>& Part) const
	{
		return Part(const_cast<FAppearance&>(Session->Get()));
	}

	/** Lays cards out four to a row. */
	void Grid(const TArray<TSharedRef<SWidget>>& Cards);

	/** Has a price on it until the item is theirs, but can be tried on all the same. */
	TSharedRef<SWidget> Card(EWardrobe Kind, FName Item, const FText& Label, const TSharedRef<SWidget>& Picture, TAttribute<bool> bPicked, FSimpleDelegate OnChosen);
	TSharedRef<SWidget> CardPicture(EWardrobe Kind, FName Item, TFunction<void(FAppearance&)> With);
	void Sliders(TFunctionRef<void(TFunction<bool()>)> Build, FSimpleDelegate OnReset, TFunction<bool()> IsNeeded);

	/** A new name for each row, so that a run of changes from one row undoes as one. */
	FName NewTag();

	TSharedRef<FLockerSession> Session;
	const FWallet& Wallet;
	ILockerPictures* Pictures;
	const FLockerSizes& Sizes;
	TSharedPtr<SVerticalBox> Page;
	TMap<FName, TWeakPtr<SWidget>> Named;
	int32 Tags = 0;

	/** The look the pictures show, and when it last changed. */
	FAppearance Pictured = Session->Get();
	uint32 SeenRevision = 0;
	double SeenAt = 0.0;

	TArray<TStrongObjectPtr<UMaterialInstanceDynamic>> Inks;
};
