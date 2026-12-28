#pragma once

#include "CoreMinimal.h"

/**
 * Finds out from Google Play whether there is a newer version of the game than this one. Only a copy that came from Google Play gets
 * an answer. Without one, such as when offline, nobody is kept from playing.
 */
namespace Updates
{
	// What Google Play answers, as in its UpdateAvailability. Anything else says nothing either way.
	constexpr int32 UpToDate = 1;
	constexpr int32 Newer = 2;

	/** Asks Google Play, which answers a moment later. Does nothing on a computer. */
	FOOTBALLGAME_API void Check();

	/** Takes the answer, on any thread. */
	FOOTBALLGAME_API void Hear(int32 Answer);

	/** They have to update before they play on. */
	FOOTBALLGAME_API bool IsNeeded();

	/** Opens the game's page on Google Play. */
	FOOTBALLGAME_API void OpenStore();
}
