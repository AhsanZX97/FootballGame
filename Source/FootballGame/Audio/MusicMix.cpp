#include "Audio/MusicMix.h"
#include "Core/JustFootballSettings.h"
#include "Match/MatchRules.h"

namespace
{
	/** As high as anybody can hear. */
	constexpr double Open = 20000.0;

	struct FMusicLevel
	{
		double Volume;
		double Cutoff;
	};

	FMusicLevel LevelFor(EMusicMood Mood, const FMusicTuning& Tuning)
	{
		switch (Mood)
		{
		case EMusicMood::Playing:
			return {Tuning.PlayVolume, Tuning.PlayCutoff};
		case EMusicMood::MatchPoint:
			return {Tuning.MatchPointVolume, Open};
		case EMusicMood::Hushed:
			return {Tuning.HushedVolume, Tuning.PlayCutoff};
		case EMusicMood::Paused:
			return {Tuning.PausedVolume, Tuning.PausedCutoff};
		default:
			return {Tuning.MenuVolume, Open};
		}
	}
}

EMusicMood Music::MoodOf(const FMatchRules& Rules, const FMatchTuning& Match, const FMusicTuning& Tuning)
{
	if (Rules.GetPhase() == EMatchPhase::GoalScored)
	{
		return EMusicMood::Hushed;
	}
	if (Rules.GetPhase() == EMatchPhase::Finished)
	{
		return Rules.GetPhaseTime() < Tuning.JingleTime ? EMusicMood::Hushed : EMusicMood::Playing;
	}
	const int32 Best = FMath::Max(Rules.GetScore(EFootballTeam::Home), Rules.GetScore(EFootballTeam::Away));
	return Best >= Match.GoalsToWin() - 1 ? EMusicMood::MatchPoint : EMusicMood::Playing;
}

EMusicTrack Music::TrackFor(EMusicMood Mood)
{
	return Mood == EMusicMood::Menu ? EMusicTrack::Menu : EMusicTrack::Match;
}

bool FMusicMix::Tick(double DeltaTime, EMusicMood Mood, const FMusicTuning& Tuning)
{
	constexpr double Silence = 0.02;

	const FMusicLevel Level = LevelFor(Mood, Tuning);
	const EMusicTrack Wanted = Music::TrackFor(Mood);
	const bool bChange = Track != Wanted;
	if (bChange && (!Track || Volume < Silence))
	{
		Track = Wanted;
		Volume = 0.0;
		Cutoff = Level.Cutoff;
		return true;
	}

	const double Loudness = bChange ? 0.0 : Level.Volume;
	const double Time = Loudness < Volume ? Tuning.DipTime : Tuning.SwellTime;
	const double Share = 1.0 - FMath::Exp(-DeltaTime / FMath::Max<double>(Time, UE_KINDA_SMALL_NUMBER));
	Volume = FMath::Lerp(Volume, Loudness, Share);
	if (!bChange)
	{
		// By octaves, which is how it is heard.
		Cutoff *= FMath::Pow(Level.Cutoff / Cutoff, Share);
	}
	return false;
}
