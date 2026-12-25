#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EpicLogin.generated.h"

class FEpicLobbies;
class IEOSPlatformHandle;

enum class EEpicLogin : uint8
{
	SignedOut,
	SigningIn,
	SignedIn,
	Failed,
};

/**
 * Signs in to Epic Online Services, which finds lobbies anywhere and connects the players in them. Nobody needs an account:
 * Epic makes an ID for the device and knows the player by that.
 *
 * The keys come from Config/EpicKeys.ini when the game is built. That file is not in the repo, and without it there is only
 * the local network.
 */
UCLASS()
class FOOTBALLGAME_API UEpicLogin : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UEpicLogin& Get(const UObject* Context);

	virtual void Deinitialize() override;

	/** Whether this copy of the game was built with the keys. */
	static bool HasKeys();

	/** Does nothing if they already are, or it is under way. After a failure it tries again. */
	void SignIn();
	EEpicLogin GetState() const { return State; }

	/** Whether they are signed in, or may be in a moment. */
	bool IsHopeful() const { return State == EEpicLogin::SignedIn || State == EEpicLogin::SigningIn; }

	/** Calls back once it is known whether they are signed in, which is at once if it already is. */
	void WhenSettled(TFunction<void()> Then);

	/** The lobbies online. Null unless they are signed in. */
	FEpicLobbies* GetLobbies() const { return Lobbies.Get(); }

private:
	void ForgetDevice();
	void MakeDeviceId();
	void LogIn();
	void Fail(const FString& Why);
	void Settle(EEpicLogin NewState);

	EEpicLogin State = EEpicLogin::SignedOut;

	/** Epic's SDK, which shuts down as soon as nobody holds on to this. */
	TSharedPtr<IEOSPlatformHandle, ESPMode::ThreadSafe> Platform;
	TSharedPtr<FEpicLobbies> Lobbies;
	TArray<TFunction<void()>> Waiting;
	FTSTicker::FDelegateHandle Patience;
};
