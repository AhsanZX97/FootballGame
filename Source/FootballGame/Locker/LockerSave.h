#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Locker/Appearance.h"
#include "LockerSave.generated.h"

/** A look put aside to wear again. */
USTRUCT()
struct FSavedLook
{
	GENERATED_BODY()

	UPROPERTY() bool bUsed = false;
	UPROPERTY() FAppearance Look;
};

/** What the player is wearing and the looks they have kept, on disk. */
UCLASS()
class FOOTBALLGAME_API ULockerSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 PresetCount = 12;

	/** Never null. Starts them off in the default look if there is nothing saved, or it cannot be read. */
	static ULockerSave* Load();

	/** False if it could not be written. */
	bool Store() const;

	/** Tests use a file of their own, so that running them never touches the player's. */
	static FString FileName();

	UPROPERTY() FAppearance Worn;
	UPROPERTY() TArray<FSavedLook> Presets;
};
