#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Locker/Appearance.h"
#include "Locker/Wallet.h"
#include "LockerSave.generated.h"

/** A look put aside to wear again. It can have things on that are not theirs yet, to save up for. */
USTRUCT()
struct FSavedLook
{
	GENERATED_BODY()

	UPROPERTY() bool bUsed = false;
	UPROPERTY() FAppearance Look;
};

/** What the player is wearing, the looks they have kept, and their coins, on disk. */
UCLASS()
class FOOTBALLGAME_API ULockerSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 PresetCount = 12;

	/** Never null. Starts them off in the default look if there is nothing saved, or it cannot be read. They only ever wear what is theirs. */
	static ULockerSave* Load();

	/** False if it could not be written. */
	bool Store() const;

	/**
	 * Tests use a file of their own, so that running them never touches the player's. So does a copy of the game
	 * started with -JFSave=Two, or two copies on one computer would write over each other's coins.
	 */
	static FString FileName();

	UPROPERTY() FAppearance Worn;
	UPROPERTY() TArray<FSavedLook> Presets;
	UPROPERTY() FWallet Wallet;

private:
	/** False in a file from when everything was free. */
	UPROPERTY() bool bHasPrices = false;
};
