#include "UI/VolumeDials.h"
#include "UI/LockerWidgets.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

void SVolumeDials::Construct(const FArguments& Args)
{
	const FMargin Padding = Args._Thumbs ? FMargin(34.f, 8.f) : FMargin(26.f, 14.f);
	const float LabelWidth = Args._Thumbs ? 190.f : 128.f;
	const FLockerSizes& Sizes = FLockerSizes::For(Args._Thumbs);

	Volumes = Args._Volumes;
	OnChanged = Args._OnChanged;

	const auto Row = [&](EVolume Which, const FText& Label)
	{
		const TSharedRef<SWidget> Dial = SNew(SDial)
			.Sizes(&Sizes)
			.Value_Lambda([this, Which]() { return Volumes.Get().Of(Which); })
			.OnMoved_Lambda([this, Which](float To)
			{
				FVolumes Changed = Volumes.Get();
				Changed.Of(Which) = To;
				OnChanged.ExecuteIfBound(Changed);
			});
		Dials.Add(Which, Dial);
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(LabelWidth)
				[
					SNew(STextBlock).Text(Label).Font(LockerLook::Font(Sizes.PurseText)).ColorAndOpacity(StickerLook::Ink)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Dial];
	};

	ChildSlot
	[
		LockerLook::Panel(LockerLook::Paper, Padding, SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Row(EVolume::Music, LOCTEXT("MusicVolume", "Music"))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, Args._Thumbs ? 0.f : 6.f, 0.f, 0.f)[Row(EVolume::Sounds, LOCTEXT("SoundsVolume", "Sounds"))])
	];
}

#undef LOCTEXT_NAMESPACE
