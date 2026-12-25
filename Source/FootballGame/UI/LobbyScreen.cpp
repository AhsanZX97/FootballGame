#include "UI/LobbyScreen.h"
#include "Core/FootballLook.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/OnlineLook.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

using namespace OnlineLook;

void SLobby::Construct(const FArguments& Args)
{
	Sizes = &FOnlineSizes::For(Args._Thumbs);
	View = Args._View;
	Password = Args._Password;
	OnChanged = Args._OnChanged;
	OnStart = Args._OnStart;
	OnLeave = Args._OnLeave;
	SetCursor(EMouseCursor::Default);

	const TSharedRef<SVerticalBox> Page = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[MakePeople()]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Sizes->Gap * 1.5f, 0.f, 0.f)[View.bHosting ? MakeRules() : MakeSummary()];
	if (View.bHosting)
	{
		const auto Where = TAttribute<FText>::CreateLambda([this]()
		{
			if (View.bOnline)
			{
				return View.bListed ? LOCTEXT("WhereOnline", "Anybody online can find this lobby.") : LOCTEXT("GoingOnline", "Putting this lobby online...");
			}
			return View.Address.IsEmpty()
				? LOCTEXT("NoNetwork", "This computer is not on a network, so nobody can join.")
				: FText::Format(LOCTEXT("Where", "Anybody on your network can see this lobby. Your address is {0}"), FText::FromString(View.Address));
		});
		Page->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, Sizes->Gap, 0.f, 0.f)
		[
			Note(Where, Sizes->SmallText, Sizes->LobbyWidth - 92.f, ETextJustify::Center)
		];
	}

	ChildSlot
	[
		Fit(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 20.f)
			[
				StickerLook::Lettering(LOCTEXT("LobbyTitle", "Lobby"), Sizes->TitleText, FLinearColor::White)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(Sizes->LobbyWidth)[LockerLook::Panel(LockerLook::Paper, FMargin(34.f, 26.f), Page)]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 22.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(Sizes->LobbyWidth)[MakeButtons()]
			])
	];
}

TSharedRef<SWidget> SLobby::Remember(FName Name, const TSharedRef<SWidget>& Widget)
{
	Named.Add(Name, Widget);
	return Widget;
}

TSharedRef<SWidget> SLobby::MakePeople()
{
	const auto NameOf = [this](EFootballTeam Team)
	{
		return TAttribute<FText>::CreateLambda([this, Team]()
		{
			const FLobbyPlayer& Person = Team == EFootballTeam::Home ? View.Host : View.Guest;
			return Person.bHere ? FText::FromString(Person.Name) : LOCTEXT("Nobody", "Waiting...");
		});
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right)[Name(NameOf(EFootballTeam::Home), Sizes->HeadingText, FootballLook::TeamColour(EFootballTeam::Home))]
		+ SHorizontalBox::Slot().AutoWidth().Padding(22.f, 0.f)[Words(LOCTEXT("Vs", "vs"), Sizes->HeadingText)]
		+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Left)[Name(NameOf(EFootballTeam::Away), Sizes->HeadingText, FootballLook::TeamColour(EFootballTeam::Away))];
}

TSharedRef<SWidget> SLobby::Row(const FText& Label, const TSharedRef<SWidget>& Content)
{
	return SNew(SBox)
		.HeightOverride(Sizes->FieldHeight)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.42f).VAlign(VAlign_Center)[Words(Label, Sizes->FieldText)]
			+ SHorizontalBox::Slot().FillWidth(1.f)[Content]
		];
}

TSharedRef<SWidget> SLobby::MakeRules()
{
	NameBox = Field(View.Settings.Name, FText::GetEmpty(), Lobby::LongestLobbyName, Sizes->FieldText, FOnTextCommitted::CreateLambda([this](const FText& Typed, ETextCommit::Type)
	{
		Change([&Typed](FLobbySettings& Settings) { Settings.Name = Typed.ToString(); });
	}));
	const TSharedRef<SWidget> PasswordBox = Field(Password, LOCTEXT("NoPassword", "None, so anybody can join"), Lobby::LongestPassword, Sizes->FieldText, FOnTextCommitted::CreateLambda([this](const FText& Typed, ETextCommit::Type)
	{
		Password = Typed.ToString();
		Change([](FLobbySettings&) {});
	}));

	const TSharedRef<SHorizontalBox> Goals = SNew(SHorizontalBox);
	for (const int32 BestOf : Lobby::BestOfChoices)
	{
		Goals->AddSlot().FillWidth(1.f).Padding(Goals->NumSlots() > 0 ? 10.f : 0.f, 0.f, 0.f, 0.f)
		[
			Remember(*FString::Printf(TEXT("BestOf%d"), BestOf), Choice(FText::AsNumber(BestOf), Sizes->FieldText,
				TAttribute<bool>::CreateLambda([this, BestOf]() { return View.Settings.BestOf == BestOf; }),
				FSimpleDelegate::CreateLambda([this, BestOf]() { Change([BestOf](FLobbySettings& Settings) { Settings.BestOf = BestOf; }); })))
		];
	}
	const auto PowerUps = [this](FName Name, const FText& Label, bool bOn)
	{
		return Remember(Name, Choice(Label, Sizes->FieldText,
			TAttribute<bool>::CreateLambda([this, bOn]() { return View.Settings.bPowerUps == bOn; }),
			FSimpleDelegate::CreateLambda([this, bOn]() { Change([bOn](FLobbySettings& Settings) { Settings.bPowerUps = bOn; }); })));
	};

	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	const auto Add = [this, &Rows](const FText& Label, const TSharedRef<SWidget>& Content)
	{
		Rows->AddSlot().AutoHeight().Padding(0.f, Rows->NumSlots() > 0 ? Sizes->Gap : 0.f, 0.f, 0.f)[Row(Label, Content)];
	};
	Add(LOCTEXT("LobbyName", "Name"), Remember("Name", NameBox.ToSharedRef()));
	Add(LOCTEXT("LobbyBestOf", "Best of"), Goals);
	Add(LOCTEXT("LobbyPowerUpsRow", "Power-ups"), SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[PowerUps("PowerUpsOn", LOCTEXT("On", "On"), true)]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(10.f, 0.f, 0.f, 0.f)[PowerUps("PowerUpsOff", LOCTEXT("Off", "Off"), false)]);
	Add(LOCTEXT("LobbyPassword", "Password"), Remember("Password", PasswordBox));
	return Rows;
}

TSharedRef<SWidget> SLobby::MakeSummary()
{
	const auto Rules = TAttribute<FText>::CreateLambda([this]()
	{
		return FText::Format(LOCTEXT("Rules", "Best of {0}, {1}"), View.Settings.BestOf, View.Settings.bPowerUps ? LOCTEXT("WithPowerUps", "with power-ups") : LOCTEXT("WithoutPowerUps", "no power-ups"));
	});
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Name(TAttribute<FText>::CreateLambda([this]() { return FText::FromString(View.Settings.Name); }), Sizes->HeadingText)]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, Sizes->Gap, 0.f, 0.f)[Words(Rules, Sizes->FieldText)];
}

TSharedRef<SWidget> SLobby::MakeButtons()
{
	const auto ShowIf = [this](bool bReady)
	{
		return TAttribute<EVisibility>::CreateLambda([this, bReady]() { return CanStart() == bReady ? EVisibility::Visible : EVisibility::Hidden; });
	};
	const auto Waiting = TAttribute<FText>::CreateLambda([this]()
	{
		return View.bHosting ? LOCTEXT("WaitingGuest", "Waiting for somebody to join") : LOCTEXT("WaitingHost", "Waiting for the host to start");
	});
	return SNew(SBox).HeightOverride(Sizes->ButtonHeight)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.6f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SBox).Visibility(ShowIf(true))
					[
						Remember("Start", SNew(SStickerButton).Label(LOCTEXT("Start", "Start")).Paint(Gold).FontSize(Sizes->ButtonText).OnChosen(OnStart))
					]
				]
				+ SOverlay::Slot().VAlign(VAlign_Center).HAlign(HAlign_Center)
				[
					SNew(SBox).Visibility(ShowIf(false))
					[
						LockerLook::Panel(LockerLook::PaleGold, FMargin(26.f, 14.f), Words(Waiting, Sizes->FieldText))
					]
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(16.f, 0.f, 0.f, 0.f)
			[
				Remember("Leave", SNew(SStickerButton).Label(LOCTEXT("Leave", "Leave")).Paint(Blue).FontSize(Sizes->SmallButtonText).OnChosen(OnLeave))
			]
		];
}

void SLobby::Change(TFunctionRef<void(FLobbySettings&)> Edit)
{
	FLobbySettings Settings = View.Settings;
	Edit(Settings);
	OnChanged.ExecuteIfBound(Settings, Password);
}

void SLobby::Show(const FLobbyView& NewView)
{
	const bool bRenamed = View.Settings.Name != NewView.Settings.Name;
	const bool bCouldStart = CanStart();
	View = NewView;
	if (CanStart() && !bCouldStart && HasKeyboardFocus())
	{
		FSlateApplication::Get().SetKeyboardFocus(Find("Start"));
	}

	// What was typed may have been tidied up since.
	if (NameBox && (bRenamed || !NameBox->HasKeyboardFocus()) && NameBox->GetText().ToString() != View.Settings.Name)
	{
		NameBox->SetText(FText::FromString(View.Settings.Name));
	}
}

FReply SLobby::OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event)
{
	// Not to Leave, or whoever presses Enter as somebody joins would walk out on them.
	return CanStart() ? FReply::Handled().SetUserFocus(Find("Start").ToSharedRef()) : FReply::Handled();
}

FReply SLobby::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SLobby::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() != EKeys::Escape && Event.GetKey() != EKeys::Android_Back)
	{
		return FReply::Unhandled();
	}
	OnLeave.ExecuteIfBound();
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
