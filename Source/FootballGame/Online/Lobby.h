#pragma once

#include "Core/FootballTypes.h"
#include "CoreMinimal.h"
#include "Lobby.generated.h"

/** What a host can choose about a match. */
USTRUCT()
struct FOOTBALLGAME_API FLobbySettings
{
	GENERATED_BODY()

	/** Empty until the host names it, and then it is called after them. */
	UPROPERTY() FString Name;
	UPROPERTY() int32 BestOf = 3;
	UPROPERTY() bool bPowerUps = true;

	/** Whether it takes a password to get in. The password itself never leaves the host. */
	UPROPERTY() bool bLocked = false;

	UPROPERTY() EMatchMode Mode = EMatchMode::OneVsOne;

	/** On the same side as each other, with computers for rivals. Otherwise they each have a computer for a teammate. Only means anything when there are teams. */
	UPROPERTY() bool bTogether = true;

	bool AreTogether() const { return bTogether && Football::PerSide(Mode) > 1; }

	/** The host is always the first home player, and this is where the guest goes. */
	int32 GetGuestSeat() const { return AreTogether() ? Football::SeatOf(EFootballTeam::Home, 1) : Football::SeatOf(EFootballTeam::Away); }

	/** Puts right anything that is not on offer. */
	void Tidy(const FString& HostName);

	/** Changes how many play, and with it how many goals it takes. */
	void SetMode(EMatchMode NewMode);

	bool operator==(const FLobbySettings& Other) const = default;
};

/** Somebody in a lobby, as the other player sees them. */
USTRUCT()
struct FLobbyPlayer
{
	GENERATED_BODY()

	UPROPERTY() bool bHere = false;
	UPROPERTY() FString Name;

	/** Their FAppearance as a LookCode. */
	UPROPERTY() FString Look;

	/** They have asked for a rematch. */
	UPROPERTY() bool bAgain = false;
};

/** A lobby that somebody nearby is hosting. */
struct FFoundLobby
{
	FLobbySettings Settings;
	FString Host;
	FString Address;

	bool operator==(const FFoundLobby& Other) const = default;
};

/** The small print of hosting and joining. */
namespace Lobby
{
	constexpr int32 LongestName = 18;
	constexpr int32 LongestLobbyName = 28;
	constexpr int32 LongestPassword = 24;

	inline const TArray<int32> BestOfChoices = {1, 3, 5, 7};

	// Why a host turned somebody away, as it is sent.
	inline const TCHAR* WrongPassword = TEXT("WrongPassword");
	inline const TCHAR* Full = TEXT("Server full.");
	inline const TCHAR* HostLeft = TEXT("HostLeft");
	inline const TCHAR* OtherVersion = TEXT("OtherVersion");

	FOOTBALLGAME_API FString TidyName(const FString& Typed, const FString& Otherwise, int32 Longest = LongestName);

	/**
	 * What is sent in place of a password, as addresses cannot hold every letter and are written to logs.
	 * It only keeps strangers out of a game of football: anybody listening in could send the same thing.
	 */
	FOOTBALLGAME_API FString Scramble(const FString& Password);
	FOOTBALLGAME_API bool IsPassword(const FString& Password, const FString& Scrambled);

	/** Unset if it is not the address of a computer. */
	FOOTBALLGAME_API TOptional<FString> TidyAddress(const FString& Typed);

	/** Which of a host's addresses to try, for a computer with the addresses in Mine. A PC often has several, and most lead nowhere. */
	FOOTBALLGAME_API FString NearestAddress(TConstArrayView<FString> Theirs, TConstArrayView<FString> Mine);

	/** Reason is what the host or the engine gave. */
	FOOTBALLGAME_API FText Explain(const FString& Reason);
}
