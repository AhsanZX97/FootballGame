#pragma once

#include "Audio/MenuSound.h"
#include "Audio/MusicMix.h"
#include "CoreMinimal.h"
#include "Match/MatchCue.h"

/** Where every sound is. Each is called what its enum calls it, after SFX_, UI_ or MUS_, so a new one needs only its name and a file. */
namespace SoundFiles
{
	/** Every take of it. */
	FOOTBALLGAME_API TArray<FString> Of(EMatchSound Sound);
	FOOTBALLGAME_API FString Of(EMenuSound Sound);
	FOOTBALLGAME_API FString Of(EMusicTrack Track);
}
