#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Online/Lobby.h"
#include "eos_common.h"

class IEOSPlatformHandle;

/** What a host tells everybody about their lobby. */
struct FLobbyNotice
{
	FLobbySettings Settings;
	FString Host;
	bool bFull = false;

	bool operator==(const FLobbyNotice& Other) const = default;
};

/**
 * The list of lobbies that Epic keeps for the whole world. Only the host is ever in one: it is no more than a notice
 * saying who is hosting, and whoever answers it connects to them. Only for somebody who has signed in.
 */
class FEpicLobbies : public TSharedFromThis<FEpicLobbies>
{
public:
	FEpicLobbies(const TSharedRef<IEOSPlatformHandle, ESPMode::ThreadSafe>& InPlatform, EOS_ProductUserId InUser);
	~FEpicLobbies();

	/** Puts up the notice, or changes it. Keeps trying until it is up. */
	void Advertise(const FLobbyNotice& Notice);
	void StopAdvertising();
	bool IsAdvertised() const { return Shown.IsSet(); }

	/** Takes a second or so. Does nothing if it is already looking. */
	void Search();
	const TArray<FFoundLobby>& GetFound() const { return Found; }
	void ForgetFound() { Found.Reset(); }

private:
	/** Takes the next step towards what is Wanted, one at a time. */
	void Step();
	void Create();
	void Change();
	void Remove();
	void Finish(const TCHAR* What, EOS_EResult Result);
	void Listen();
	void ReadResults(struct EOS_LobbySearchHandle* Results);

	TSharedRef<IEOSPlatformHandle, ESPMode::ThreadSafe> Platform;
	EOS_ProductUserId User;

	TOptional<FLobbyNotice> Wanted;
	TOptional<FLobbyNotice> Shown;

	/** Epic's name for the notice. Empty if there is none. */
	FString Id;
	bool bBusy = false;
	FTSTicker::FDelegateHandle Retry;
	EOS_NotificationId Listening = EOS_INVALID_NOTIFICATIONID;
	TUniquePtr<TWeakPtr<FEpicLobbies>> Listener;

	bool bSearching = false;
	TArray<FFoundLobby> Found;
};
