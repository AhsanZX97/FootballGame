#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Online/Lobby.h"
#include "LobbySave.generated.h"

/** What somebody last typed in to play online, on disk. Never the password. */
UCLASS()
class FOOTBALLGAME_API ULobbySave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Never null. The first time, it makes up a name for them and keeps it. */
	static ULobbySave* Load();

	/** False if it could not be written. */
	bool Store() const;
	static void Forget();

	UPROPERTY() FString PlayerName;
	UPROPERTY() FLobbySettings Settings;

	/** The last one typed in. */
	UPROPERTY() FString Address;

private:
	/**
	 * Tests use a file of their own, so that running them never touches the player's. So does a copy of the game
	 * started with -JFSave=Two, for trying two on one computer.
	 */
	static FString FileName();
};
