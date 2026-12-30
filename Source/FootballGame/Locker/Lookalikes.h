#pragma once

#include "CoreMinimal.h"

struct FAppearance;

/**
 * Whole looks to buy at once, of footballers everybody will recognise. They are only lookalikes, so nothing in the game says who they
 * are meant to be. Their names and prices are in Wardrobe.cpp, under EWardrobe::Lookalike.
 */
namespace Lookalikes
{
	/** How one of them comes. The default look if there is no such person. */
	FOOTBALLGAME_API FAppearance LookOf(FName Id);

	/** Whose skin, hair and beard these are, whatever else is on. So a lookalike in another kit is still that lookalike. None if they are nobody's. */
	FOOTBALLGAME_API FName Behind(const FAppearance& Look);
}
