#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Venue.generated.h"

/** Where a match is played. It only changes what there is to see: the pitch and its walls are the same size everywhere. */
UENUM()
enum class EVenue : uint8
{
	Rooftop,
	Park,
	City,
	Desert
};

namespace Venues
{
	constexpr int32 Count = 4;

	/** Where to play after Last. They take turns. */
	FOOTBALLGAME_API EVenue Next(EVenue Last);

	/** What it is called on screen. */
	FOOTBALLGAME_API FText Title(EVenue Venue);

	/** For choosing one by hand. Unset if there is nowhere called that. */
	FOOTBALLGAME_API TOptional<EVenue> Named(const FString& Name);
}

/** Where the last match was, on disk, so that the next one is somewhere else even after closing the game. */
UCLASS()
class FOOTBALLGAME_API UVenueSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Never null. */
	static UVenueSave* Load();
	bool Store() const;
	static void Forget();

	/** Whether there has been a match yet. */
	static bool Exists();

	UPROPERTY() EVenue Last = EVenue::Rooftop;

private:
	/** Tests, and copies of the game started with -JFSave=Two, have a file of their own. */
	static FString FileName();
};
