#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "Appearance.generated.h"

enum class EWardrobe : uint8;
struct FWallet;

/** Which feet or knees something is worn on. */
UENUM()
enum class ESides : uint8
{
	Both,
	Left,
	Right
};

/** How a part of the face has been nudged. Everything runs from -1 to 1, and 0 is how it comes. */
USTRUCT()
struct FFaceFit
{
	GENERATED_BODY()

	UPROPERTY() float Width = 0.f;
	UPROPERTY() float Height = 0.f;
	UPROPERTY() float Up = 0.f;
	UPROPERTY() float Across = 0.f;

	/** How far apart a pair is. */
	UPROPERTY() float Spacing = 0.f;
	UPROPERTY() float Tilt = 0.f;
};

/** Eyes, brows, nose, mouth or cheeks. The style is one from the wardrobe, or none. */
USTRUCT()
struct FFacePart
{
	GENERATED_BODY()

	UPROPERTY() FName Style;
	UPROPERTY() FColor Colour = FColor::Black;

	/** The iris of an eye, or the tongue in a mouth. */
	UPROPERTY() FColor Second = FColor::White;
	UPROPERTY() FFaceFit Fit;
	UPROPERTY() bool bFlip = false;
};

/** How something worn has been moved, turned and stretched. Everything runs from -1 to 1, and 0 is how it comes. */
USTRUCT()
struct FItemFit
{
	GENERATED_BODY()

	UPROPERTY() float Across = 0.f;
	UPROPERTY() float Up = 0.f;
	UPROPERTY() float Out = 0.f;
	UPROPERTY() float Tilt = 0.f;
	UPROPERTY() float Turn = 0.f;
	UPROPERTY() float Roll = 0.f;
	UPROPERTY() float Size = 0.f;
	UPROPERTY() float Width = 0.f;
	UPROPERTY() float Height = 0.f;
	UPROPERTY() float Depth = 0.f;
};

/** A hat, glasses, wings and so on, in one of the slots for them. */
USTRUCT()
struct FWornItem
{
	GENERATED_BODY()

	UPROPERTY() FName Item;
	UPROPERTY() FColor First = FColor::White;
	UPROPERTY() FColor Second = FColor::White;
	UPROPERTY() FItemFit Fit;
	UPROPERTY() bool bFlip = false;

	/** Takes the hair off altogether, for a hat it will not fit under. */
	UPROPERTY() bool bHideHair = false;
};

/**
 * Everything about how a footballer looks. It never affects the rules. The names are ids from the wardrobe.
 * Codes and saves leave out whatever matches the values here, so changing one would change looks people already have.
 */
USTRUCT()
struct FOOTBALLGAME_API FAppearance
{
	GENERATED_BODY()

	/** How many hats, face items and body items can be worn at once, of each. */
	static constexpr int32 SlotCount = 3;
	static constexpr int32 HighestNumber = 99;

	// Body. Height and build run from -1 to 1.
	UPROPERTY() FColor Skin = FColor::White;
	UPROPERTY() FName Jaw;
	UPROPERTY() FName Ears;
	UPROPERTY() float Height = 0.f;
	UPROPERTY() float Build = 0.f;

	// Face
	UPROPERTY() FFacePart Eyes;
	UPROPERTY() FFacePart Brows;
	UPROPERTY() FFacePart Nose;
	UPROPERTY() FFacePart Mouth;
	UPROPERTY() FFacePart Cheeks;

	// Hair. Where the tips fade in, and how gradually, both run from 0 to 1.
	UPROPERTY() FName Hair;
	UPROPERTY() FColor HairColour = FColor::Black;
	UPROPERTY() FColor HairTips = FColor::White;
	UPROPERTY() bool bHairFades = false;
	UPROPERTY() float FadeAt = 0.5f;
	UPROPERTY() float FadeSoftness = 0.3f;
	UPROPERTY() bool bFlipHair = false;
	UPROPERTY() FName Beard;
	UPROPERTY() FColor BeardColour = FColor::Black;

	// Accessories
	UPROPERTY() FWornItem HeadItems[SlotCount];
	UPROPERTY() FWornItem FaceItems[SlotCount];
	UPROPERTY() FWornItem BodyItems[SlotCount];

	// Kit
	UPROPERTY() int32 Number = 10;
	UPROPERTY() bool bNumberOnFront = false;
	UPROPERTY() FColor NumberColour = FColor::White;
	UPROPERTY() FName Pattern;
	UPROPERTY() FName Shirt;
	UPROPERTY() FColor ShirtColour = FColor::Blue;
	UPROPERTY() FColor ShirtSecond = FColor::White;
	UPROPERTY() FColor ShirtTrim = FColor::White;
	UPROPERTY() FName Shorts;
	UPROPERTY() FColor ShortsColour = FColor::White;
	UPROPERTY() bool bShortsStripe = false;
	UPROPERTY() FColor ShortsStripe = FColor::Blue;
	UPROPERTY() FName Socks;
	UPROPERTY() ESides SocksOn = ESides::Both;
	UPROPERTY() FColor SockLeft = FColor::Blue;
	UPROPERTY() FColor SockRight = FColor::Blue;
	UPROPERTY() FColor SockTrim = FColor::White;
	UPROPERTY() FName Boots;
	UPROPERTY() FColor BootLeft = FColor::Black;
	UPROPERTY() FColor BootRight = FColor::Black;
	UPROPERTY() FColor BootTrim = FColor::White;
	UPROPERTY() FColor Soles = FColor::White;
	UPROPERTY() FName Knees;
	UPROPERTY() ESides KneesOn = ESides::Both;
	UPROPERTY() FColor KneeColour = FColor::Black;
	UPROPERTY() bool bGloves = false;
	UPROPERTY() FColor GloveColour = FColor::Black;
	UPROPERTY() FColor GloveTrim = FColor::White;
	UPROPERTY() bool bArmband = false;
	UPROPERTY() FColor ArmbandColour = FColor::Yellow;

	bool operator==(const FAppearance& Other) const;

	/** Pulls every number back into range, and swaps anything the wardrobe has never heard of for something it has. */
	void Tidy();

	/** Shows Visit each thing chosen from the wardrobe, which it can swap. None for anything left off. Extras are apart, in GetExtra. */
	void ForEachStyle(TFunctionRef<void(EWardrobe Kind, FName& Style)> Visit);

	/** Whether an EWardrobe::Extra is on. */
	bool& GetExtra(FName Id);
};

/** Looks worth having ready. */
namespace Looks
{
	/** How a team's player looks until somebody changes them. */
	FOOTBALLGAME_API FAppearance Default(EFootballTeam Team);

	/** The rival's look, in a kit that cannot be mistaken for the player's. */
	FOOTBALLGAME_API FAppearance RivalOf(const FAppearance& Player);

	/** Somebody's own look, changed into another kit only if it could be mistaken for Other's. */
	FOOTBALLGAME_API FAppearance InAwayKit(const FAppearance& Look, const FAppearance& Other);

	/** Somebody's own look in their team's colours: blue at home and red away, down to the socks. Pattern, number, boots and the rest stay theirs. */
	FOOTBALLGAME_API FAppearance InTeamKit(const FAppearance& Look, EFootballTeam Team);

	/** For somebody the computer plays, when there is more than one on a side. A different person for each seat, and the same ones on every computer. */
	FOOTBALLGAME_API FAppearance OfComputer(int32 Seat);

	/** Puts an item in a slot the way it comes, or empties the slot if there is no such item. */
	FOOTBALLGAME_API void PutOn(FWornItem& Slot, EWardrobe Kind, FName Item);

	/** Something different, and usually sensible. With a wallet, only out of what is theirs. */
	FOOTBALLGAME_API FAppearance Random(FRandomStream& Dice, const FWallet* Wallet = nullptr);
}

/** Turns a look into a line of text that can be sent to a friend, and back. */
namespace LookCode
{
	FOOTBALLGAME_API FString Write(const FAppearance& Look);

	/** Unset if the text is not a whole, undamaged code. */
	FOOTBALLGAME_API TOptional<FAppearance> Read(const FString& Code);
}
