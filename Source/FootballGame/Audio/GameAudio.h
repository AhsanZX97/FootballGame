#pragma once

#include "Audio/MenuSound.h"
#include "Audio/MusicMix.h"
#include "Audio/Volumes.h"
#include "CoreMinimal.h"
#include "Match/MatchCue.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "GameAudio.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/** Every take of one sound. */
USTRUCT()
struct FSoundTakes
{
	GENERATED_BODY()

	UPROPERTY() TArray<TObjectPtr<USoundBase>> Takes;

	/** Which was played last, as the same one twice running is what gives them away. */
	int32 Last = 0;
};

/**
 * Plays everything there is to hear, at the volumes the player has set, so nothing else may play a sound for itself. The music looks after
 * itself by watching the match. It lasts as long as the game does, so the music carries on while a map loads.
 */
UCLASS()
class FOOTBALLGAME_API UGameAudio : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	/** Null outside of a game. */
	static UGameAudio* In(const UObject* Context);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Heard from Location, or from nowhere in particular if that is zero. */
	void Play(EMatchSound Sound, double Volume, double Pitch, const FVector& Location);

	const FVolumes& GetVolumes() const { return Volumes; }

	/** Straight away, and saved once they have been left alone for a moment. */
	void SetVolumes(const FVolumes& NewVolumes);
	const FMusicMix& GetMusic() const { return Mix; }

	virtual void Tick(float DeltaTime) override;
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Always; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }
	virtual TStatId GetStatId() const override;

private:
	void PlayMenu(EMenuSound Sound);
	EMusicMood ReadMood() const;
	void StartTrack(EMusicTrack Track);
	void TickVolumes(double DeltaTime);
	void StoreVolumes();

	UPROPERTY() TMap<EMatchSound, FSoundTakes> MatchSounds;
	UPROPERTY() TMap<EMenuSound, TObjectPtr<USoundBase>> MenuSounds;

	/** From the left or the right, but never fainter for being further away. */
	UPROPERTY() TObjectPtr<USoundAttenuation> OnPitch;
	UPROPERTY() TObjectPtr<UAudioComponent> Player;

	FMusicMix Mix;
	FVolumes Volumes;
	FDelegateHandle Listening;

	/** Real seconds since the volumes were changed. Unset once they are saved. */
	TOptional<double> SinceChange;

	/** The sounds have been turned up or down, so play one to show how loud they are now. */
	bool bTryOut = false;
};
