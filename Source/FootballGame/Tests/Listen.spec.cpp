#include "Audio/GameAudio.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Ball/MatchBall.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FootballGame.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Match/FootballMatch.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Records what the game plays, from the menu to the end of a match that is won, and logs a LISTEN line with the second at which each thing
 * happened. With -JFSound=C:/some/folder it is saved there as listen.wav. Run it with -DeterministicAudio, which makes the sound without playing it aloud.
 */
namespace
{
	class FListen : public IAutomationLatentCommand
	{
	public:
		explicit FListen(FAutomationTestBase& InTest)
			: Test(InTest)
		{
		}

		virtual bool Update() override
		{
			constexpr double MenuTime = 7.0;
			constexpr double PlayTime = 5.0;
			constexpr double PauseTime = 2.0;
			constexpr double AfterTime = 8.0;
			constexpr double Patience = 90.0;

			UWorld* World = AutomationCommon::GetAnyGameWorld();
			UGameAudio* Audio = UGameAudio::In(World);
			if (Stopped)
			{
				return IsWritten();
			}
			if (!World || !World->HasBegunPlay() || !Audio)
			{
				return false;
			}
			if (Seconds == 0.0)
			{
				UAudioMixerBlueprintLibrary::StartRecordingOutput(World, Patience);
			}
			const double DeltaTime = FApp::GetDeltaTime();
			Seconds += DeltaTime;
			Since += DeltaTime;

			AFootballMatch* Match = World->GetAuthGameMode<AFootballMatch>();
			if (!Match)
			{
				if (!bClicked && Since > MenuTime - 2.0)
				{
					bClicked = true;
					Note(TEXT("click"));
					MenuSound::Play(EMenuSound::Press);
				}
				if (Since > MenuTime && !bOpened)
				{
					bOpened = true;
					Note(TEXT("opening the match"));
					GEngine->Exec(World, TEXT("open /Game/Maps/Arena1v1?game=Match?Venue=Rooftop?NoPowerUps"));
				}
				return false;
			}

			if (const EMatchPhase Now = Match->GetRules().GetPhase(); !Phase || *Phase != Now)
			{
				Phase = Now;
				Since = 0.0;
				Note(*UEnum::GetValueAsString(Now));
			}
			if (*Phase == EMatchPhase::Playing && Kicks < 2 && Since > PlayTime - 2.0 + Kicks)
			{
				// One on each touchline. The camera looks along +X, so the first is on its left.
				const double Side = Kicks++ == 0 ? -1.0 : 1.0;
				Note(Side < 0.0 ? TEXT("a kick on the left") : TEXT("a kick on the right"));
				Audio->Play(EMatchSound::Kick, 1.0, 1.0, FVector(0.0, Side * Match->GetBall()->GetArena().HalfWidth, 0.0));
			}
			if (*Phase == EMatchPhase::Playing && Since > PlayTime)
			{
				if (!bPaused)
				{
					bPaused = true;
					Note(TEXT("paused"));
					UGameplayStatics::SetGamePaused(World, true);
				}
				else if (Since > PlayTime + PauseTime)
				{
					if (World->IsPaused())
					{
						Note(TEXT("carrying on"));
						UGameplayStatics::SetGamePaused(World, false);
					}
					constexpr double PastTheLine = 60.0;
					if (Since > PlayTime + PauseTime * 2.0)
					{
						Match->GetBall()->PlaceAt(FVector(Match->GetBall()->GetArena().HalfLength + PastTheLine, 0.0, 0.0));
					}
				}
			}
			const bool bOver = *Phase == EMatchPhase::Finished && Since > AfterTime;
			if (bOver || Seconds > Patience)
			{
				Test.TestTrue("the match was played to the end", bOver);
				Test.TestTrue("its music is on", Audio->GetMusic().GetTrack() == EMusicTrack::Match);
				FString Folder;
				if (!FParse::Value(FCommandLine::Get(), TEXT("JFSound="), Folder))
				{
					return true;
				}
				File = Folder / TEXT("listen.wav");
				IFileManager::Get().Delete(*File);
				UAudioMixerBlueprintLibrary::StopRecordingOutputToAnyPath(World, EAudioRecordingExportType::WavFile, TEXT("listen"), Folder);
				Stopped = FPlatformTime::Seconds();
			}
			return false;
		}

	private:
		/** It is written in the background, and quitting the game would stop that. */
		bool IsWritten()
		{
			constexpr double Settled = 1.0;
			constexpr double Patience = 20.0;

			const double Now = FPlatformTime::Seconds();
			const int64 Size = IFileManager::Get().FileSize(*File);
			if (Size != LastSize)
			{
				LastSize = Size;
				SizedAt = Now;
			}
			const bool bWritten = Size > 0 && Now - SizedAt > Settled;
			const bool bGivenUp = Now - *Stopped > Patience;
			if (bGivenUp && !bWritten)
			{
				Test.AddError(TEXT("the recording was never written"));
			}
			return bWritten || bGivenUp;
		}

		void Note(const TCHAR* What) const
		{
			UE_LOG(LogJustFootball, Log, TEXT("LISTEN %.2f %s"), Seconds, What);
		}

		FAutomationTestBase& Test;
		double Seconds = 0.0;

		/** Since the last thing happened. */
		double Since = 0.0;
		TOptional<EMatchPhase> Phase;
		bool bClicked = false;
		bool bOpened = false;
		bool bPaused = false;
		int32 Kicks = 0;

		FString File;
		TOptional<double> Stopped;
		int64 LastSize = -1;
		double SizedAt = 0.0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FListenTest, "JustFootball.Listen", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FListenTest::RunTest(const FString&)
{
	GEngine->Exec(AutomationCommon::GetAnyGameWorld(), TEXT("open /Game/Maps/Arena1v1"));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FListen(*this)));
	return true;
}

#endif
