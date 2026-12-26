#pragma once

#include "CoreMinimal.h"
#include "MusicMix.generated.h"

struct FMatchRules;
struct FMatchTuning;
struct FMusicTuning;

UENUM()
enum class EMusicTrack : uint8
{
	Menu,
	Match
};

/** What is going on, as far as the music cares. */
enum class EMusicMood : uint8
{
	Menu,
	Playing,

	/** The next goal could win it. */
	MatchPoint,

	/** Out of the way of a goal, or the end of a match. */
	Hushed,
	Paused
};

namespace Music
{
	/** For a match that is on, and not paused. */
	FOOTBALLGAME_API EMusicMood MoodOf(const FMatchRules& Rules, const FMatchTuning& Match, const FMusicTuning& Tuning);
	FOOTBALLGAME_API EMusicTrack TrackFor(EMusicMood Mood);
}

/**
 * Which track is on, how loud it is and how bright. Moods glide into each other. Any track will do, as nothing here depends on
 * what is in it: it is brought to life by taking its treble away and giving it back.
 */
class FOOTBALLGAME_API FMusicMix
{
public:
	/** Takes real time, so that slow motion does not slow the fades. True if there is another track to start. */
	bool Tick(double DeltaTime, EMusicMood Mood, const FMusicTuning& Tuning);

	/** Unset until the first tick. */
	const TOptional<EMusicTrack>& GetTrack() const { return Track; }
	double GetVolume() const { return Volume; }

	/** Nothing above this many Hz gets through. */
	double GetCutoff() const { return Cutoff; }

private:
	TOptional<EMusicTrack> Track;
	double Volume = 0.0;
	double Cutoff = 0.0;
};
