#include "Audio/GameAudio.h"
#include "Audio/SoundFiles.h"
#include "Components/AudioComponent.h"
#include "Core/JustFootballSettings.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FootballGame.h"
#include "Kismet/GameplayStatics.h"
#include "Match/MatchState.h"
#include "Misc/App.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

UGameAudio* UGameAudio::In(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<UGameAudio>() : nullptr;
}

void UGameAudio::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Volumes = UVolumeSave::Load()->Volumes;

	for (int32 Index = 0; Index < StaticEnum<EMatchSound>()->NumEnums() - 1; ++Index)
	{
		const EMatchSound Sound = static_cast<EMatchSound>(Index);
		FSoundTakes& Found = MatchSounds.Add(Sound);
		for (const FString& Path : SoundFiles::Of(Sound))
		{
			if (USoundBase* Take = LoadObject<USoundBase>(nullptr, *Path))
			{
				Found.Takes.Add(Take);
			}
		}
	}
	for (int32 Index = 0; Index < StaticEnum<EMenuSound>()->NumEnums() - 1; ++Index)
	{
		const EMenuSound Sound = static_cast<EMenuSound>(Index);
		MenuSounds.Add(Sound, LoadObject<USoundBase>(nullptr, *SoundFiles::Of(Sound)));
	}

	OnPitch = NewObject<USoundAttenuation>(this);
	OnPitch->Attenuation.bAttenuate = false;
	OnPitch->Attenuation.bSpatialize = true;

	// The engine still leaves out anything further away than this.
	OnPitch->Attenuation.FalloffDistance = UE_BIG_NUMBER;

	Listening = MenuSound::OnPlayed().AddUObject(this, &UGameAudio::PlayMenu);
}

void UGameAudio::Deinitialize()
{
	MenuSound::OnPlayed().Remove(Listening);
	StoreVolumes();
	if (Player)
	{
		Player->Stop();
		Player = nullptr;
	}
	Super::Deinitialize();
}

TStatId UGameAudio::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGameAudio, STATGROUP_Tickables);
}

void UGameAudio::Play(EMatchSound Sound, double Volume, double Pitch, const FVector& Location)
{
	/** Either way. Enough that no two are quite the same. */
	constexpr double Waver = 0.05;

	FSoundTakes& Found = MatchSounds.FindOrAdd(Sound);
	const double Gain = Volume * FVolumes::Gain(Volumes.Sounds);
	if (Found.Takes.IsEmpty() || Gain <= 0.0)
	{
		return;
	}
	if (const int32 Count = Found.Takes.Num(); Count > 1)
	{
		Found.Last = (Found.Last + 1 + FMath::RandHelper(Count - 1)) % Count;
		Pitch *= FMath::FRandRange(1.0 - Waver, 1.0 + Waver);
	}
	USoundBase* Take = Found.Takes[Found.Last];
	if (Location.IsZero())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Take, Gain, Pitch);
	}
	else
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), Take, Location, Gain, Pitch, 0.f, OnPitch);
	}
}

void UGameAudio::PlayMenu(EMenuSound Sound)
{
	USoundBase* Found = MenuSounds.FindRef(Sound);
	const double Gain = FVolumes::Gain(Volumes.Sounds);
	if (!Found || Gain <= 0.0)
	{
		return;
	}

	// Pressing a button often opens a map, which would cut its click short.
	constexpr bool bThroughLoading = true;
	if (UAudioComponent* Click = UGameplayStatics::CreateSound2D(GetWorld(), Found, Gain, 1.f, 0.f, nullptr, bThroughLoading))
	{
		Click->bIsUISound = true;
		Click->Play();
	}
}

void UGameAudio::SetVolumes(const FVolumes& NewVolumes)
{
	if (Volumes == NewVolumes)
	{
		return;
	}
	bTryOut |= Volumes.Sounds != NewVolumes.Sounds;
	Volumes = NewVolumes;
	SinceChange = 0.0;
}

void UGameAudio::StoreVolumes()
{
	if (!SinceChange)
	{
		return;
	}
	SinceChange.Reset();
	UVolumeSave* Save = UVolumeSave::Load();
	Save->Volumes = Volumes;
	if (!Save->Store())
	{
		UE_LOG(LogJustFootball, Warning, TEXT("The volumes could not be saved, so they will be back to what they were next time"));
	}
}

void UGameAudio::TickVolumes(double DeltaTime)
{
	/** Longer than the gaps between the moves of a slider that is being dragged. */
	constexpr double Settled = 0.25;

	if (SinceChange && (*SinceChange += DeltaTime) > Settled)
	{
		StoreVolumes();
		if (bTryOut)
		{
			bTryOut = false;
			PlayMenu(EMenuSound::Press);
		}
	}
}

EMusicMood UGameAudio::ReadMood() const
{
	const AMatchState* Match = AMatchState::In(this);
	if (!Match || !Match->IsSetUp() || Match->IsInLobby())
	{
		return EMusicMood::Menu;
	}
	return GetWorld()->IsPaused() ? EMusicMood::Paused : Music::MoodOf(Match->GetRules(), Match->GetTuning(), UJustFootballSettings::Get().Music);
}

void UGameAudio::StartTrack(EMusicTrack Track)
{
	if (Player)
	{
		Player->Stop();
	}

	// Null if the game has been told to make no sound at all.
	constexpr bool bThroughLoading = true;
	constexpr bool bAutoDestroy = false;
	Player = UGameplayStatics::CreateSound2D(GetWorld(), LoadObject<USoundBase>(nullptr, *SoundFiles::Of(Track)), 1.f, 1.f, 0.f, nullptr, bThroughLoading, bAutoDestroy);
	if (Player)
	{
		Player->bIsUISound = true;
		Player->SetLowPassFilterEnabled(true);
	}
}

void UGameAudio::Tick(float DeltaTime)
{
	const UWorld* World = GetWorld();
	if (!World || !World->HasBegunPlay())
	{
		return;
	}
	const double RealTime = FApp::GetDeltaTime();
	TickVolumes(RealTime);
	const bool bNewTrack = Mix.Tick(RealTime, ReadMood(), UJustFootballSettings::Get().Music);
	if (bNewTrack)
	{
		StartTrack(*Mix.GetTrack());
	}
	if (Player)
	{
		Player->SetVolumeMultiplier(Mix.GetVolume() * FVolumes::Gain(Volumes.Music));
		Player->SetLowPassFilterFrequency(Mix.GetCutoff());
		if (bNewTrack)
		{
			Player->Play();
		}
	}
}
