#pragma once

#include "CoreMinimal.h"

struct FAppearance;
struct FSlateBrush;

/** Which part of the footballer a picture is of. */
enum class EPictureOf : uint8
{
	Whole,
	Face,
	Head,
	Chest,
	Back,
	Hips,
	Legs,

	/** From the hair down to the number on the shirt. */
	Bust
};

/** Pictures of footballers in different looks, for the cards in the locker. */
class ILockerPictures
{
public:
	virtual ~ILockerPictures() = default;

	/**
	 * The picture with this name. If it shows a different look from the one given, it is taken again as soon
	 * as there is time, and the same brush shows the new one.
	 */
	virtual const FSlateBrush* Take(FName Name, const FAppearance& Look, EPictureOf Of) = 0;
};
