#pragma once

#include "CoreMinimal.h"
#include "Online/Lobby.h"
#include "Widgets/SCompoundWidget.h"

class SEditableTextBox;
class SScrollBox;
struct FOnlineSizes;

DECLARE_DELEGATE_OneParam(FOnPlayerNamed, const FString&);
DECLARE_DELEGATE_TwoParams(FOnLobbyJoined, const FString& /*Address*/, const FString& /*Password*/);

/** Where to find somebody to play: host a lobby, pick one nearby, or type in where one is. It only reports what was chosen. */
class FOOTBALLGAME_API SVersus : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SVersus)
		: _Thumbs(false)
	{
	}
		/** Laid out for a phone. */
		SLATE_ARGUMENT(bool, Thumbs)
		SLATE_ARGUMENT(FString, PlayerName)

		/** The last one joined, to save typing it again. */
		SLATE_ARGUMENT(FString, Address)

		/** What went wrong last time, if anything did. */
		SLATE_ARGUMENT(FText, Message)
		SLATE_EVENT(FOnPlayerNamed, OnNamed)
		SLATE_EVENT(FSimpleDelegate, OnHost)
		SLATE_EVENT(FOnLobbyJoined, OnJoin)

		/** They have given up waiting to get in. */
		SLATE_EVENT(FSimpleDelegate, OnStopJoining)
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	void ShowLobbies(const TArray<FFoundLobby>& Found);
	void ShowJoining(bool bJoining);

	/** Whether lobbies come from anywhere. If so, nobody needs an address. */
	void ShowOnline(bool bNowOnline) { bOnline = bNowOnline; }

	/** For a lobby that has turned out to be locked. */
	void AskPassword(const FString& Address);
	bool IsAsking() const { return !Asking.IsEmpty(); }

	/** A button or a box by name: Name, Host, Back, Address, Join, Lobby0 and up, Password, Enter, Cancel, Stop. */
	TSharedPtr<SWidget> Find(FName Name) const { return Named.FindRef(Name).Pin(); }

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakeOwnSide(const FArguments& Args);
	TSharedRef<SWidget> MakeOtherSide(const FArguments& Args);
	TSharedRef<SWidget> MakeEntry(const FFoundLobby& Lobby, int32 Index);
	TSharedRef<SWidget> MakePasswordQuestion();
	TSharedRef<SWidget> MakeJoining();
	TSharedRef<SWidget> Remember(FName Name, const TSharedRef<SWidget>& Widget);
	float GetListWidth() const;
	void JoinTyped();
	void EnterPassword();
	void StopAsking();

	const FOnlineSizes* Sizes = nullptr;
	FOnPlayerNamed OnNamed;
	FSimpleDelegate OnHost;
	FOnLobbyJoined OnJoin;
	FSimpleDelegate OnStopJoining;
	FSimpleDelegate OnBack;

	TMap<FName, TWeakPtr<SWidget>> Named;
	TSharedPtr<SEditableTextBox> AddressBox;
	TSharedPtr<SEditableTextBox> PasswordBox;
	TSharedPtr<SScrollBox> List;

	/** Unset until there has been something to show. */
	TOptional<TArray<FFoundLobby>> Lobbies;
	FText Message;

	/** The address of the lobby whose password is being asked for. */
	FString Asking;
	bool bJoining = false;
	bool bOnline = false;
};
