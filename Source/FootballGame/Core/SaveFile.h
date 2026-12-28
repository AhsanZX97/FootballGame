#pragma once

#include "CoreMinimal.h"

namespace SaveFile
{
	/** What a save is called on disk. Tests, and copies of the game started with -JFSave=Two, have a file of their own. */
	FOOTBALLGAME_API FString NameOf(const TCHAR* What);
}
