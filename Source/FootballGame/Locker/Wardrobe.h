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
	Knees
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
};

/**
 * Every hairstyle, hat and boot there is. All of it is there for everybody. To add something, sculpt it in
 * Art/Footballer/scripts/wardrobe.py, import it, and give it a line in Wardrobe.cpp.
 */
namespace Wardrobe
{
	inline const EWardrobe Kinds[] = {EWardrobe::Jaw, EWardrobe::Ears, EWardrobe::Eyes, EWardrobe::Brows, EWardrobe::Nose, EWardrobe::Mouth, EWardrobe::Cheeks, EWardrobe::Hair, EWardrobe::Beard,
		EWardrobe::HeadItem, EWardrobe::FaceItem, EWardrobe::BodyItem, EWardrobe::Pattern, EWardrobe::Shirt, EWardrobe::Shorts, EWardrobe::Socks, EWardrobe::Boots, EWardrobe::Knees};

	FOOTBALLGAME_API TConstArrayView<FWardrobeItem> Items(EWardrobe Kind);

	/** Null for none, or an id it has never heard of. */
	FOOTBALLGAME_API const FWardrobeItem* Find(EWardrobe Kind, FName Id);

	/** Whether it is possible to go without. */
	FOOTBALLGAME_API bool IsOptional(EWardrobe Kind);

	/** The model of something that hangs from a bone. Null for anything drawn or worn on the body. */
	FOOTBALLGAME_API UStaticMesh* LoadPiece(EWardrobe Kind, FName Id, FName Jaw = NAME_None);

	/** The model of something that bends with the body: shirts, shorts, socks, boots and knee pads. */
	FOOTBALLGAME_API USkeletalMesh* LoadPart(EWardrobe Kind, FName Id);

	/** The ones there is no choice of: Body, Gloves and Armband. */
	FOOTBALLGAME_API USkeletalMesh* LoadPart(const TCHAR* Name);
}
