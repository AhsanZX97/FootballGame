#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;
class UStaticMesh;

/** Everything there is a choice of. */
enum class EWardrobe : uint8
{
	Jaw,
	Ears,
	Eyes,
	Brows,
	Nose,
	Mouth,
	Cheeks,
	Hair,
	Beard,
	HeadItem,
	FaceItem,
	BodyItem,
	Pattern,
	Shirt,
	Shorts,
	Socks,
	Boots,
	Knees,

	/** Gloves and the armband, which are simply on or off. */
	Extra,

	/** Somebody's whole look, which Lookalikes has. Buying one brings everything it wears. */
	Lookalike
};

/** What sort of price something has. FMoneyTuning says how many coins that is. */
enum class EPrice : uint8
{
	/** Everybody has it from the start. */
	Free,
	Common,
	Nice,
	Best,

	/** Only for lookalikes, and more for the most famous. */
	Star,
	Legend
};

/** One thing to choose. */
struct FWardrobeItem
{
	/** Names its model too, and is what gets saved, so it can never change. */
	FName Id;
	FText Name;

	/** Its cell in T_Face, or its number in the kit material. */
	int32 Index = 0;

	/** The colours it comes in, which are also how many of its colours can be changed. */
	TArray<FColor> Colours;

	/** The bone it moves with. */
	FName Bone;

	/** A hat that sits on the hairline. Hair above that is cut off so that it does not poke through. */
	bool bCoversHair = false;

	/** Worn on the back, so it is best seen from behind. */
	bool bOnBack = false;

	/** Metal, for crowns and the like. */
	bool bShiny = false;

	/** Reaches down over the jaw, so there is a model for each shape of it. */
	bool bOnJaw = false;

	EPrice Price = EPrice::Common;

	/** See Wardrobe::Key. Filled in for you. */
	FName Key;
};

/**
 * Every hairstyle, hat and boot there is. To add something, sculpt it in Art/Footballer/scripts/wardrobe.py, import it,
 * and give it a line in Wardrobe.cpp. FWallet knows which of it somebody has.
 */
namespace Wardrobe
{
	/** What a look is put together from, so everything but the lookalikes. */
	inline const EWardrobe Kinds[] = {EWardrobe::Jaw, EWardrobe::Ears, EWardrobe::Eyes, EWardrobe::Brows, EWardrobe::Nose, EWardrobe::Mouth, EWardrobe::Cheeks, EWardrobe::Hair, EWardrobe::Beard,
		EWardrobe::HeadItem, EWardrobe::FaceItem, EWardrobe::BodyItem, EWardrobe::Pattern, EWardrobe::Shirt, EWardrobe::Shorts, EWardrobe::Socks, EWardrobe::Boots, EWardrobe::Knees, EWardrobe::Extra};

	FOOTBALLGAME_API TConstArrayView<FWardrobeItem> Items(EWardrobe Kind);

	/** Null for none, or an id it has never heard of. */
	FOOTBALLGAME_API const FWardrobeItem* Find(EWardrobe Kind, FName Id);

	/** The one name that is different for everything: "HeadItem.Crown". It is what gets saved once something is bought, so it can never change. */
	FOOTBALLGAME_API FName Key(EWardrobe Kind, FName Id);

	/** Whether it is possible to go without. */
	FOOTBALLGAME_API bool IsOptional(EWardrobe Kind);

	/** The model of something that hangs from a bone. Null for anything drawn or worn on the body. */
	FOOTBALLGAME_API UStaticMesh* LoadPiece(EWardrobe Kind, FName Id, FName Jaw = NAME_None);

	/** The model of something that bends with the body: shirts, shorts, socks, boots and knee pads. */
	FOOTBALLGAME_API USkeletalMesh* LoadPart(EWardrobe Kind, FName Id);

	/** The ones with no kind of their own: Body, Gloves and Armband. */
	FOOTBALLGAME_API USkeletalMesh* LoadPart(const TCHAR* Name);
}
