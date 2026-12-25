#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Online/Lobby.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MatchLobbies.generated.h"

class FOnlineSessionSearch;

/**
 * Hosts lobbies, finds them and joins them. One computer runs the match and the other connects straight to it, so there
 * is no server. Signed in to Epic, a lobby can be found and joined from anywhere. Without that, lobbies on the same
 * network still find each other, and can be joined by address.
 *
 * It outlives the map, because every one of these ends in a new one.
 */
UCLASS()
class FOOTBALLGAME_API UMatchLobbies : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UMatchLobbies& Get(const UObject* Context);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Opens a lobby on this computer, once it is known whether it can be online. With bInThumbs it is laid out for a phone. */
	void Host(bool bInThumbs);

	/** Tells anybody searching about the lobby on this computer, or what has changed about it. */
	void Advertise(const FLobbySettings& Settings, const FString& HostName, bool bFull);
	void StopAdvertising();

	/** Looks for lobbies, which takes a few seconds. */
	void Search();
	bool IsSearching() const { return Searching.IsValid(); }
	TArray<FFoundLobby> GetFound() const;

	void Join(const FString& Address, const FString& Password, bool bInThumbs);
	void StopJoining();
	bool IsJoining() const;

	/** Back to the main menu, which says why if there is a reason to give. */
	void Leave(const FText& Why = FText::GetEmpty());

	/** What the main menu should say, once. */
	FText TakeMessage();

	/** The lobby that has just turned them away for want of a password, once. Empty if none has. */
	FString TakeLockedAddress() { return MoveTemp(LockedAddress); }

	/** Whether whoever is opening the main menu has just been online. Only true once. */
	bool TakeWasOnline();

	bool UsesThumbs() const { return bThumbs; }

	/** Whether the lobby on this computer is one that anybody can find, rather than only those nearby. */
	bool IsHostingOnline() const;

	/** Whether they can. It takes a moment. */
	bool IsAdvertisedOnline() const;

	/** What to tell a friend to type in. Empty if this computer is not on a network. */
	static FString GetOwnAddress(const UWorld& World);

private:
	void OpenLobby();
	void OnSearched(bool bWorked);
	void OnNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Error);
	void OnTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error);

	TSharedPtr<FOnlineSessionSearch> Searching;
	FDelegateHandle SearchHandle;

	/** The ones on this network. */
	TArray<FFoundLobby> Nearby;

	FString JoinedAddress;
	bool bTriedPassword = false;
	FString LockedAddress;
	FText Message;
	bool bWasOnline = false;
	bool bOpening = false;
	bool bThumbs = false;
};
