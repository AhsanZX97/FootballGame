#include "Audio/MusicMix.h"
#include "Audio/SoundFiles.h"
#include "Audio/Volumes.h"
#include "Core/JustFootballSettings.h"
#include "Match/MatchRules.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundWave.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FMusicSpec, "JustFootball.Music",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FMusicTuning Tuning;
	FMatchTuning Match;
	FMusicMix Mix;

	void Listen(EMusicMood Mood, double Seconds, double FrameRate = 60.0)
	{
		for (int32 Frame = 0; Frame < FMath::RoundToInt32(Seconds * FrameRate); ++Frame)
		{
			Mix.Tick(1.0 / FrameRate, Mood, Tuning);
		}
	}

	/** Kicks off, and lets these teams score one after the other. */
	FMatchRules PlayOn(TConstArrayView<EFootballTeam> Goals)
	{
		FMatchRules Rules;
		Rules.Start(EFootballTeam::Home);
		Rules.Tick(Match.KickoffDelay + 0.1, Match);
		for (const EFootballTeam Team : Goals)
		{
			Rules.ScoreGoal(Team);
			Rules.Tick(Match.CelebrationTime + 0.1, Match);
			Rules.Tick(Match.KickoffDelay + 0.1, Match);
		}
		return Rules;
	}
END_DEFINE_SPEC(FMusicSpec)

void FMusicSpec::Define()
{
	BeforeEach([this]()
	{
		Tuning = FMusicTuning();
		Match = FMatchTuning();
		Match.BestOf = 3;
		Mix = FMusicMix();
	});

	Describe("the mood of a match", [this]()
	{
		It("is calm until the next goal could win it", [this]()
		{
			TestTrue("nil all", Music::MoodOf(PlayOn({}), Match, Tuning) == EMusicMood::Playing);
			TestTrue("one up", Music::MoodOf(PlayOn({EFootballTeam::Home}), Match, Tuning) == EMusicMood::MatchPoint);
			TestTrue("one down", Music::MoodOf(PlayOn({EFootballTeam::Away}), Match, Tuning) == EMusicMood::MatchPoint);
		});

		It("goes by how many goals the match is for", [this]()
		{
			Match.BestOf = 5;
			TestTrue("one up", Music::MoodOf(PlayOn({EFootballTeam::Home}), Match, Tuning) == EMusicMood::Playing);
			TestTrue("two up", Music::MoodOf(PlayOn({EFootballTeam::Home, EFootballTeam::Home}), Match, Tuning) == EMusicMood::MatchPoint);
		});

		It("makes way for a goal", [this]()
		{
			FMatchRules Rules = PlayOn({});
			Rules.ScoreGoal(EFootballTeam::Home);
			TestTrue("hushed", Music::MoodOf(Rules, Match, Tuning) == EMusicMood::Hushed);
		});

		It("makes way for the end of a match, but not for good", [this]()
		{
			FMatchRules Rules = PlayOn({EFootballTeam::Home});
			Rules.ScoreGoal(EFootballTeam::Home);
			Rules.Tick(Match.CelebrationTime + 0.1, Match);
			TestTrue("finished", Rules.GetPhase() == EMatchPhase::Finished);
			TestTrue("hushed", Music::MoodOf(Rules, Match, Tuning) == EMusicMood::Hushed);
			Rules.Tick(Tuning.JingleTime + 0.1, Match);
			TestTrue("then calm", Music::MoodOf(Rules, Match, Tuning) == EMusicMood::Playing);
		});
	});

	Describe("the mix", [this]()
	{
		It("starts from silence", [this]()
		{
			TestTrue("a track to start", Mix.Tick(1.0 / 60.0, EMusicMood::Menu, Tuning));
			TestTrue("the menu's", Mix.GetTrack() == EMusicTrack::Menu);
			TestTrue("quiet at first", Mix.GetVolume() < 0.1);
			Listen(EMusicMood::Menu, 6.0);
			TestNearlyEqual("then as loud as it should be", Mix.GetVolume(), static_cast<double>(Tuning.MenuVolume), 0.02);
		});

		It("fades one track out before it starts the next", [this]()
		{
			Listen(EMusicMood::Menu, 6.0);
			double Before = Mix.GetVolume();
			bool bStarted = false;
			for (int32 Frame = 0; Frame < 600 && !bStarted; ++Frame)
			{
				Before = Mix.GetVolume();
				bStarted = Mix.Tick(1.0 / 60.0, EMusicMood::Playing, Tuning);
			}
			TestTrue("it changed", bStarted && Mix.GetTrack() == EMusicTrack::Match);
			TestTrue("once nobody could hear it", Before < 0.05 && Mix.GetVolume() < 0.05);
		});

		It("is brighter and louder at match point", [this]()
		{
			Listen(EMusicMood::Playing, 6.0);
			const double Volume = Mix.GetVolume();
			const double Cutoff = Mix.GetCutoff();
			Listen(EMusicMood::MatchPoint, 6.0);
			TestTrue("louder", Mix.GetVolume() > Volume * 1.2);
			TestTrue("brighter", Mix.GetCutoff() > Cutoff * 2.0);
		});

		It("gets out of the way faster than it comes back", [this]()
		{
			Listen(EMusicMood::Playing, 6.0);
			const double Usual = Mix.GetVolume();
			Listen(EMusicMood::Hushed, 0.4);
			TestTrue("out of the way", Mix.GetVolume() < Usual * 0.5);
			Listen(EMusicMood::Playing, 0.4);
			TestTrue("still coming back", Mix.GetVolume() < Usual * 0.8);
			Listen(EMusicMood::Playing, 6.0);
			TestNearlyEqual("back", Mix.GetVolume(), Usual, 0.02);
		});

		It("goes on, muffled, while a match is paused", [this]()
		{
			Listen(EMusicMood::Playing, 6.0);
			Listen(EMusicMood::Paused, 3.0);
			TestTrue("the same track", Mix.GetTrack() == EMusicTrack::Match);
			TestTrue("still there", Mix.GetVolume() > 0.0);
			TestNearlyEqual("muffled", Mix.GetCutoff(), static_cast<double>(Tuning.PausedCutoff), 20.0);
		});

		It("sounds the same at any frame rate", [this]()
		{
			Listen(EMusicMood::Playing, 4.0, 30.0);
			Listen(EMusicMood::Hushed, 0.2, 30.0);
			const double Slow = Mix.GetVolume();
			Mix = FMusicMix();
			Listen(EMusicMood::Playing, 4.0, 120.0);
			Listen(EMusicMood::Hushed, 0.2, 120.0);
			TestNearlyEqual("volume", Mix.GetVolume(), Slow, 0.01);
		});
	});
}

BEGIN_DEFINE_SPEC(FVolumesSpec, "JustFootball.Volumes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FVolumesSpec)

void FVolumesSpec::Define()
{
	BeforeEach([]() { UVolumeSave::Forget(); });
	AfterEach([]() { UVolumeSave::Forget(); });

	It("is silent all the way down, and untouched all the way up", [this]()
	{
		TestEqual("down", FVolumes::Gain(0.f), 0.0);
		TestEqual("up", FVolumes::Gain(1.f), 1.0);
	});

	It("spreads the change evenly for the ear, which takes less than half the strength in the middle", [this]()
	{
		TestTrue("in the middle", FVolumes::Gain(0.5f) > 0.1 && FVolumes::Gain(0.5f) < 0.4);
	});

	It("can be heard until somebody says otherwise", [this]()
	{
		const FVolumes Volumes = UVolumeSave::Load()->Volumes;
		TestTrue("music", Volumes.Music > 0.f);
		TestTrue("sounds", Volumes.Sounds > 0.f);
	});

	It("remembers them after closing the game", [this]()
	{
		UVolumeSave* Save = UVolumeSave::Load();
		Save->Volumes.Music = 0.25f;
		Save->Volumes.Sounds = 0.f;
		TestTrue("saved", Save->Store());
		TestEqual("music", UVolumeSave::Load()->Volumes.Music, 0.25f);
		TestEqual("sounds", UVolumeSave::Load()->Volumes.Sounds, 0.f);
	});

	It("takes nothing deafening from a damaged save", [this]()
	{
		UVolumeSave* Save = UVolumeSave::Load();
		Save->Volumes.Music = 50.f;
		Save->Volumes.Sounds = -3.f;
		Save->Store();
		TestEqual("music", UVolumeSave::Load()->Volumes.Music, 1.f);
		TestEqual("sounds", UVolumeSave::Load()->Volumes.Sounds, 0.f);
	});
}

BEGIN_DEFINE_SPEC(FSoundFilesSpec, "JustFootball.SoundFiles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	template <typename T>
	void ForEach(TFunctionRef<void(T, const FString&)> Check)
	{
		for (int32 Index = 0; Index < StaticEnum<T>()->NumEnums() - 1; ++Index)
		{
			Check(static_cast<T>(Index), StaticEnum<T>()->GetNameStringByIndex(Index));
		}
	}
END_DEFINE_SPEC(FSoundFilesSpec)

void FSoundFilesSpec::Define()
{
	It("has every sound of a match, which can be placed on the pitch", [this]()
	{
		ForEach<EMatchSound>([this](EMatchSound Sound, const FString& Name)
		{
			for (const FString& Path : SoundFiles::Of(Sound))
			{
				const USoundWave* Wave = LoadObject<USoundWave>(nullptr, *Path);
				if (TestNotNull(Path, Wave))
				{
					TestEqual(Path + TEXT(": channels"), Wave->NumChannels, 1);
					TestFalse(Path + TEXT(": goes on for ever"), Wave->bLooping);
				}
			}
		});
	});

	It("has more than one take of whatever is heard all the time", [this]()
	{
		for (const EMatchSound Sound : {EMatchSound::Kick, EMatchSound::Bounce, EMatchSound::Wall})
		{
			TestTrue(SoundFiles::Of(Sound)[0], SoundFiles::Of(Sound).Num() >= 3);
		}
	});

	It("has every sound of the menus", [this]()
	{
		ForEach<EMenuSound>([this](EMenuSound Sound, const FString& Name)
		{
			TestNotNull(Name, LoadObject<USoundWave>(nullptr, *SoundFiles::Of(Sound)));
		});
	});

	It("has music that goes round and round, even while it is turned down", [this]()
	{
		ForEach<EMusicTrack>([this](EMusicTrack Track, const FString& Name)
		{
			const USoundWave* Wave = LoadObject<USoundWave>(nullptr, *SoundFiles::Of(Track));
			if (TestNotNull(Name, Wave))
			{
				TestTrue(Name + TEXT(" loops"), Wave->bLooping);
				TestTrue(Name + TEXT(" plays when silent"), Wave->VirtualizationMode == EVirtualizationMode::PlayWhenSilent);
			}
		});
	});
}

#endif
