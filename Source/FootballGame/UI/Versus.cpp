#include "UI/Versus.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/OnlineLook.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

using namespace OnlineLook;

namespace
{
	/** An address, with room for a port. */
	constexpr int32 LongestAddress = 60;
	constexpr float QuestionWidth = 760.f;
	const FLinearColor Problem = StickerLook::Hex(0xC22A1E);
}

void SVersus::Construct(const FArguments& Args)
{
	Sizes = &FOnlineSizes::For(Args._Thumbs);
	OnNamed = Args._OnNamed;
	OnHost = Args._OnHost;
	OnJoin = Args._OnJoin;
	OnStopJoining = Args._OnStopJoining;
	OnBack = Args._OnBack;
	Message = Args._Message;
	SetCursor(EMouseCursor::Default);

	const auto ShowIf = [](TFunction<bool()> IsNeeded)
	{
		return TAttribute<EVisibility>::CreateLambda([IsNeeded]() { return IsNeeded() ? EVisibility::Visible : EVisibility::Collapsed; });
	};
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			Fit(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 26.f)
				[
					StickerLook::Lettering(LOCTEXT("VersusTitle", "Play vs Human"), Sizes->TitleText, FLinearColor::White)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).WidthOverride(Sizes->VersusWidth)
					[
						LockerLook::Panel(LockerLook::Paper, FMargin(34.f, 28.f), SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 40.f, 0.f)
								[
									SNew(SBox).WidthOverride(Sizes->NameColumn)[MakeOwnSide(Args)]
								]
								+ SHorizontalBox::Slot().FillWidth(1.f)[MakeOtherSide(Args)]
							]
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, Sizes->Gap, 0.f, 0.f)
							[
								Words(TAttribute<FText>::CreateLambda([this]() { return Message; }), Sizes->FieldText, Problem)
							])
					]
				])
		]
		+ SOverlay::Slot()
		[
			SNew(SBox).Visibility(ShowIf([this]() { return IsAsking() && !bJoining; }))[MakePasswordQuestion()]
		]
		+ SOverlay::Slot()
		[
			SNew(SBox).Visibility(ShowIf([this]() { return bJoining; }))[MakeJoining()]
		]
	];
	ShowLobbies({});
}

TSharedRef<SWidget> SVersus::Remember(FName Name, const TSharedRef<SWidget>& Widget)
{
	Named.Add(Name, Widget);
	return Widget;
}

TSharedRef<SWidget> SVersus::MakeOwnSide(const FArguments& Args)
{
	const TSharedRef<SEditableTextBox> NameBox = Field(Args._PlayerName, LOCTEXT("NameHint", "What should they call you?"), Lobby::LongestName, Sizes->FieldText,
		FOnTextCommitted::CreateLambda([this](const FText& Typed, ETextCommit::Type) { OnNamed.ExecuteIfBound(Typed.ToString()); }));
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Words(LOCTEXT("YourName", "Your name"), Sizes->HeadingText)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, Sizes->Gap * 1.5f)
		[
			SNew(SBox).HeightOverride(Sizes->FieldHeight)[Remember("Name", NameBox)]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(Sizes->ButtonHeight)
			[
				Remember("Host", SNew(SStickerButton).Label(LOCTEXT("HostLobby", "Host a Lobby")).Paint(Gold).FontSize(Sizes->ButtonText).OnChosen(OnHost))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Sizes->Gap, 0.f, 0.f)
		[
			Note(LOCTEXT("HostNote", "Choose the goals, the power-ups and a password once you are in."), Sizes->SmallText, Sizes->NameColumn)
		]
		+ SVerticalBox::Slot().FillHeight(1.f).VAlign(VAlign_Bottom).Padding(0.f, Sizes->Gap, 0.f, 0.f)
		[
			SNew(SBox).HeightOverride(Sizes->SmallButtonHeight)
			[
				Remember("Back", SNew(SStickerButton).Label(LOCTEXT("Back", "Back")).Paint(Blue).FontSize(Sizes->SmallButtonText).Sound(EMenuSound::Back).OnChosen(OnBack))
			]
		];
}

TSharedRef<SWidget> SVersus::MakeOtherSide(const FArguments& Args)
{
	AddressBox = Field(Args._Address, LOCTEXT("AddressHint", "Like 192.168.1.20"), LongestAddress, Sizes->FieldText,
		FOnTextCommitted::CreateLambda([this](const FText&, ETextCommit::Type How)
		{
			if (How == ETextCommit::OnEnter)
			{
				JoinTyped();
			}
		}));
	const auto ShowNearby = TAttribute<EVisibility>::CreateLambda([this]() { return bOnline ? EVisibility::Collapsed : EVisibility::Visible; });
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Words(TAttribute<FText>::CreateLambda([this]() { return bOnline ? LOCTEXT("Online", "Lobbies") : LOCTEXT("Nearby", "Lobbies on your network"); }), Sizes->HeadingText)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, Sizes->Gap)
		[
			SNew(SBox).HeightOverride(TAttribute<FOptionalSize>::CreateLambda([this]() { return FOptionalSize(Sizes->ListHeight + (bOnline ? Sizes->FieldHeight : 0.f)); }))
			[
				SAssignNew(List, SScrollBox)
			]
		]
		+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility(ShowNearby)[Words(LOCTEXT("ByAddress", "Or type in the host's address"), Sizes->HeadingText)]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SBox).HeightOverride(Sizes->FieldHeight).Visibility(ShowNearby)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[Remember("Address", AddressBox.ToSharedRef())]
				+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f, 0.f, 0.f)
				[
					SNew(SBox).WidthOverride(150.f)
					[
						Remember("Join", Choice(LOCTEXT("Join", "Join"), Sizes->FieldText, true, FSimpleDelegate::CreateSP(this, &SVersus::JoinTyped)))
					]
				]
			]
		];
}

void SVersus::ShowLobbies(const TArray<FFoundLobby>& Found)
{
	if (Lobbies.IsSet() && Found == *Lobbies)
	{
		return;
	}
	Lobbies = Found;
	List->ClearChildren();
	for (int32 Index = 0; Index < Found.Num(); ++Index)
	{
		List->AddSlot().Padding(0.f, 0.f, 6.f, 10.f)[MakeEntry(Found[Index], Index)];
	}
	if (Found.IsEmpty())
	{
		List->AddSlot().Padding(0.f, 14.f)
		[
			Note(LOCTEXT("NoLobbies", "Looking... Nobody is hosting yet. Lobbies show up here by themselves."), Sizes->SmallText, GetListWidth())
		];
	}
}

float SVersus::GetListWidth() const
{
	/** The panel's own edges, the space between the two sides, and the scroll bar. */
	constexpr float Edges = 200.f;
	return Sizes->VersusWidth - Sizes->NameColumn - Edges;
}

TSharedRef<SWidget> SVersus::MakeEntry(const FFoundLobby& Lobby, int32 Index)
{
	const FText About = FText::Format(LOCTEXT("LobbyAbout", "{0}  -  {1}, best of {2}{3}"), FText::FromString(Lobby.Host), Football::ModeName(Lobby.Settings.Mode), Lobby.Settings.BestOf,
		Lobby.Settings.bPowerUps ? LOCTEXT("LobbyPowerUps", ", power-ups") : FText::GetEmpty());
	const FSimpleDelegate Choose = FSimpleDelegate::CreateSPLambda(this, [this, Lobby]()
	{
		Message = FText::GetEmpty();
		Lobby.Settings.bLocked ? AskPassword(Lobby.Address) : static_cast<void>(OnJoin.ExecuteIfBound(Lobby.Address, FString()));
	});
	const TSharedRef<SWidget> Plate = SNew(SPlate)
		.Padding(FMargin(20.f, 6.f))
		.OnChosen(Choose)
		[
			// SPlate centres what is in it, so this is as wide as the list to keep to the left.
			SNew(SBox).WidthOverride(GetListWidth())
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Name(FText::FromString(Lobby.Settings.Name), Sizes->FieldText)]
					+ SVerticalBox::Slot().AutoHeight()[Name(About, Sizes->SmallText, FSlateColor(StickerLook::Ink.CopyWithNewOpacity(0.7f)))]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					Words(Lobby.Settings.bLocked ? LOCTEXT("Locked", "Password") : FText::GetEmpty(), Sizes->SmallText, LockerLook::DeepBlue)
				]
			]
		];
	return SNew(SBox).HeightOverride(Sizes->EntryHeight)[Remember(*FString::Printf(TEXT("Lobby%d"), Index), Plate)];
}

TSharedRef<SWidget> SVersus::MakePasswordQuestion()
{
	PasswordBox = Field(FString(), LOCTEXT("PasswordHint", "Ask the host for it"), Lobby::LongestPassword, Sizes->FieldText,
		FOnTextCommitted::CreateLambda([this](const FText&, ETextCommit::Type How)
		{
			if (How == ETextCommit::OnEnter)
			{
				EnterPassword();
			}
		}));
	return Question(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(LOCTEXT("AskPassword", "This lobby has a password"), Sizes->HeadingText)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Sizes->Gap, 0.f, 6.f)
		[
			SNew(SBox).HeightOverride(Sizes->FieldHeight)[Remember("Password", PasswordBox.ToSharedRef())]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 6.f)[Words(TAttribute<FText>::CreateLambda([this]() { return Message; }), Sizes->FieldText, Problem)]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(Sizes->SmallButtonHeight)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 14.f, 0.f)
				[
					Remember("Enter", SNew(SStickerButton).Label(LOCTEXT("Enter", "Join")).Paint(Gold).FontSize(Sizes->SmallButtonText).OnChosen(FSimpleDelegate::CreateSP(this, &SVersus::EnterPassword)))
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					Remember("Cancel", SNew(SStickerButton).Label(LOCTEXT("Cancel", "Cancel")).Paint(Blue).FontSize(Sizes->SmallButtonText).Sound(EMenuSound::Back).OnChosen(FSimpleDelegate::CreateSP(this, &SVersus::StopAsking)))
				]
			]
		], QuestionWidth);
}

TSharedRef<SWidget> SVersus::MakeJoining()
{
	return Question(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, Sizes->Gap)[Words(LOCTEXT("Joining", "Joining..."), Sizes->HeadingText)]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(Sizes->SmallButtonHeight)
			[
				Remember("Stop", SNew(SStickerButton).Label(LOCTEXT("Cancel", "Cancel")).Paint(Blue).FontSize(Sizes->SmallButtonText).Sound(EMenuSound::Back).OnChosen(OnStopJoining))
			]
		], QuestionWidth * 0.7f);
}

void SVersus::ShowJoining(bool bNowJoining)
{
	if (bJoining != bNowJoining)
	{
		bJoining = bNowJoining;
		Message = bJoining ? FText::GetEmpty() : Message;
		FSlateApplication::Get().SetKeyboardFocus(Find(bJoining ? "Stop" : "Host"));
	}
}

void SVersus::AskPassword(const FString& Address)
{
	Asking = Address;
	PasswordBox->SetText(FText::GetEmpty());
	FSlateApplication::Get().SetKeyboardFocus(PasswordBox);
}

void SVersus::StopAsking()
{
	Asking.Reset();
	Message = FText::GetEmpty();
	FSlateApplication::Get().SetKeyboardFocus(Find("Host"));
}

void SVersus::EnterPassword()
{
	const FString Address = MoveTemp(Asking);
	Asking.Reset();
	OnJoin.ExecuteIfBound(Address, PasswordBox->GetText().ToString());
}

void SVersus::JoinTyped()
{
	const TOptional<FString> Address = Lobby::TidyAddress(AddressBox->GetText().ToString());
	Message = Address ? FText::GetEmpty() : LOCTEXT("BadAddress", "That is not an address. The host can see theirs in the lobby.");
	if (Address)
	{
		OnJoin.ExecuteIfBound(*Address, FString());
	}
}

FReply SVersus::OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event)
{
	const TSharedPtr<SWidget> First = Find(bJoining ? "Stop" : IsAsking() ? "Password" : "Host");
	return FReply::Handled().SetUserFocus(First.ToSharedRef());
}

FReply SVersus::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SVersus::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() != EKeys::Escape && Event.GetKey() != EKeys::Android_Back)
	{
		return FReply::Unhandled();
	}
	MenuSound::Play(EMenuSound::Back);
	if (bJoining)
	{
		OnStopJoining.ExecuteIfBound();
	}
	else if (IsAsking())
	{
		StopAsking();
	}
	else
	{
		OnBack.ExecuteIfBound();
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
