#pragma once

#include "CoreMinimal.h"
#include "MenuSound.generated.h"

UENUM()
enum class EMenuSound : uint8
{
	/** Moving on to a button, and pressing the small flat ones. */
	Pick,
	Press,
	Back,

	/** The till in the locker. */
	Bought
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMenuSound, EMenuSound);

/** For screens, which know nothing of the world they are shown over. They say what they would like to be heard, and UGameAudio plays it. */
namespace MenuSound
{
	FOOTBALLGAME_API FOnMenuSound& OnPlayed();
	inline void Play(EMenuSound Sound) { OnPlayed().Broadcast(Sound); }
}
