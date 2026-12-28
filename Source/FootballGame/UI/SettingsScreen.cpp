#include "UI/SettingsScreen.h"
#include "Brushes/SlateColorBrush.h"
#include "UI/OnlineLook.h"
#include "UI/StickerPainter.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	constexpr int32 TitleText = 84;

	struct FSettingsSizes
	{
		float Width;
		float Height;
		float Gap;
		int32 Text;
	};
	constexpr FSettingsSizes ForMouse = {640.f, 104.f, 22.f, 34};
	constexpr FSettingsSizes ForThumbs = {860.f, 140.f, 24.f, 46};
}

void SSettings::Construct(const FArguments& Args)
{
	static const FSlateColorBrush Shade(StickerLook::Ink.CopyWithNewOpacity(0.6f));
	const FSettingsSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	const auto Add = [this, &Sizes](ESettingsButton Button, const FText& Label, const FStickerPaint& Paint, EMenuSound Sound, const FSimpleDelegate& OnChosen)
	{
		const TSharedRef<SWidget> Widget = SNew(SStickerButton).Label(Label).Paint(Paint).FontSize(Sizes.Text).Sound(Sound).OnChosen(OnChosen);
		Buttons.Add(Button, Widget);
		return SNew(SBox).HeightOverride(Sizes.Height)[Widget];
	};

	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			StickerLook::Lettering(LOCTEXT("Settings", "Settings"), TitleText, FLinearColor::White)
		];
	const auto AddBelow = [&Column, &Sizes](const TSharedRef<SWidget>& Row)
	{
		Column->AddSlot().AutoHeight().Padding(0.f, Sizes.Gap, 0.f, 0.f)[Row];
	};
	AddBelow(SAssignNew(Dials, SVolumeDials).Thumbs(Args._Thumbs).Volumes(Args._Volumes).OnChanged(Args._OnVolumes));
	if (Args._OnReminders.IsBound())
	{
		const FLockerSizes& Widgets = FLockerSizes::For(Args._Thumbs);
		const TSharedRef<SWidget> Switch = LockerLook::Switch(Widgets, Args._Reminders,
			FSimpleDelegate::CreateLambda([Reminders = Args._Reminders, OnReminders = Args._OnReminders]() { OnReminders.Execute(!Reminders.Get()); }));
		Buttons.Add(ESettingsButton::Reminders, Switch);
		AddBelow(LockerLook::Panel(LockerLook::Paper, Args._Thumbs ? FMargin(34.f, 10.f) : FMargin(26.f, 14.f), SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				OnlineLook::Words(LOCTEXT("DailyReminder", "Daily reminder"), Widgets.PurseText)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(Widgets.Toggle.X).HeightOverride(Widgets.Toggle.Y)[Switch]
			]));
	}
	AddBelow(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			Add(ESettingsButton::Tutorial, LOCTEXT("Tutorial", "Tutorial"), HudLook::Green, EMenuSound::Press, Args._OnTutorial)
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(Sizes.Gap, 0.f, 0.f, 0.f)
		[
			Add(ESettingsButton::Privacy, LOCTEXT("Privacy", "Privacy"), OnlineLook::Blue, EMenuSound::Press, Args._OnPrivacy)
		]);
	AddBelow(Add(ESettingsButton::Back, LOCTEXT("Back", "Back"), OnlineLook::Gold, EMenuSound::Back, Args._OnBack));

	ChildSlot
	[
		SNew(SBorder).BorderImage(&Shade).Padding(0.f)
		[
			OnlineLook::Fit(SNew(SBox).WidthOverride(Sizes.Width)[Column])
		]
	];
}

#undef LOCTEXT_NAMESPACE
