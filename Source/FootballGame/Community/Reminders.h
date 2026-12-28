#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Reminders.generated.h"

struct FReminderTuning;

/** One notification. */
struct FReminder
{
	/** By the phone's own clock. */
	FDateTime When;
	FText Title;
	FText Body;
};

namespace Reminders
{
	/** Everything to put up for somebody who is playing now, in case they do not come back. WinBonus is what the first win of a day pays. */
	FOOTBALLGAME_API TArray<FReminder> Plan(const FDateTime& Now, const FReminderTuning& Tuning, int32 WinBonus);
}

/** Whether they want to be reminded, on disk. */
UCLASS()
class FOOTBALLGAME_API UReminderSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Never null. */
	static UReminderSave* Load();

	/** False if it could not be written. */
	bool Store() const;
	static void Forget();

	UPROPERTY() bool bWanted = true;

	/** The phone has asked them whether the game may send notifications. */
	UPROPERTY() bool bAsked = false;
};

/**
 * Reminds somebody to play, once a day, with notifications that the phone keeps and puts up by itself. So there is no server, and
 * they come whether or not the game is running. Playing puts them all off by a day. On a computer it only remembers what was chosen.
 */
UCLASS()
class FOOTBALLGAME_API UReminders : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Null outside of a game. */
	static UReminders* In(const UObject* Context);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Has the phone ask whether the game may send notifications, the first time the game is ever opened. */
	void AskOnce();

	/** Wanted by them, and allowed by the phone. */
	bool AreOn() const { return bWanted && bAllowed; }
	void TurnOn(bool bOn);

	/** They are playing now, so the next one is not until tomorrow. */
	void PutOff();

private:
	void AskPhone();
	void CheckAllowed();
	void OnBackInFront();

	bool bWanted = true;
	bool bAllowed = false;
	FDelegateHandle BackInFront;
	FDelegateHandle Answered;
};
