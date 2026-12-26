#include "Audio/MenuSound.h"

FOnMenuSound& MenuSound::OnPlayed()
{
	static FOnMenuSound Played;
	return Played;
}
