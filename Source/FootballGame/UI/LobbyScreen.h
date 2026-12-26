#pragma once

#include "CoreMinimal.h"
#include "Online/Lobby.h"
#include "Widgets/SCompoundWidget.h"

class SEditableTextBox;
struct FOnlineSizes;

DECLARE_DELEGATE_TwoParams(FOnLobbyChanged, const FLobbySettings&, const FString& /*Password*/);

/** Everything a lobby has to show. */
struct FLobbyView
{
	FLobbySettings Settings;
	FLobbyPlayer Host;
	FLobbyPlayer Guest;

	/** Whether this is the host's own screen, where things can be changed. */
	bool bHosting = false;

	/** Where the host can be found. Only they are shown it. */
	FString Address;

	/** Whether it is one that anybody online can find, and whether they can already. */
	bool bOnline = false;
	bool bListed = false;
};

/** Two people about to play. The host chooses the rules and starts the match, and the guest sees what they have chosen. */
class FOOTBALLGAME_API SLobby : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLobby)
		: _Thumbs(false)
	{
	}
		/** Laid out for a phone. */
		SLATE_ARGUMENT(bool, Thumbs)
		SLATE_ARGUMENT(FLobbyView, View)
		SLATE_ARGUMENT(FString, Password)
		SLATE_EVENT(FOnLobbyChanged, OnChanged)
		SLATE_EVENT(FSimpleDelegate, OnStart)
		SLATE_EVENT(FSimpleDelegate, OnLeave)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	void Show(const FLobbyView& NewView);
	bool CanStart() const { return View.bHosting && View.Guest.bHere; }

	/** A button or a box by name: Name, OneVsOne, Together, Against, BestOf1 and so on, PowerUpsOn, PowerUpsOff, Password, Start, Leave. */
	TSharedPtr<SWidget> Find(FName Name) const { return Named.FindRef(Name).Pin(); }

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakePeople();
	TSharedRef<SWidget> MakeRules();
	TSharedRef<SWidget> MakeSummary();
	TSharedRef<SWidget> MakeButtons();
	TSharedRef<SWidget> Row(const FText& Label, const TSharedRef<SWidget>& Content);
	TSharedRef<SWidget> Remember(FName Name, const TSharedRef<SWidget>& Widget);
	void Change(TFunctionRef<void(FLobbySettings&)> Edit);

	const FOnlineSizes* Sizes = nullptr;
	FLobbyView View;
	FString Password;
	FOnLobbyChanged OnChanged;
	FSimpleDelegate OnStart;
	FSimpleDelegate OnLeave;
	TSharedPtr<SEditableTextBox> NameBox;
	TMap<FName, TWeakPtr<SWidget>> Named;
};
