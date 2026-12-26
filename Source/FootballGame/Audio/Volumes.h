#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Volumes.generated.h"

/** The things that can be turned up and down apart from each other. */
enum class EVolume : uint8
{
	Music,
	Sounds
};

/** How far up each slider is, from 0 to 1. */
USTRUCT()
struct FOOTBALLGAME_API FVolumes
{
	GENERATED_BODY()

	UPROPERTY() float Music = 0.8f;
	UPROPERTY() float Sounds = 1.f;

	float& Of(EVolume Which) { return Which == EVolume::Music ? Music : Sounds; }
	float Of(EVolume Which) const { return Which == EVolume::Music ? Music : Sounds; }
	bool operator==(const FVolumes& Other) const = default;

	/** What to multiply a sound by. Ears hear halfway as much less than half, so a slider that just multiplied would do nearly all its work at the bottom. */
	static double Gain(float Level) { return static_cast<double>(Level) * Level; }
};

/** The volumes, on disk. */
UCLASS()
class FOOTBALLGAME_API UVolumeSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Never null. */
	static UVolumeSave* Load();

	/** False if it could not be written. */
	bool Store() const;
	static void Forget();

	UPROPERTY() FVolumes Volumes;

private:
	/** Tests, and copies of the game started with -JFSave=Two, have a file of their own. */
	static FString FileName();
};
