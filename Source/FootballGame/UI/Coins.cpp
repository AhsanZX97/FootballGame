#include "UI/Coins.h"
#include "Engine/Texture2D.h"
#include "UI/LockerWidgets.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SCoins::Construct(const FArguments& Args)
{
	const float Size = Args._FontSize * 1.6f;
	Picture.Reset(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/T_Coin.T_Coin")));
	Coin.SetResourceObject(Picture.Get());

	static const FSlateRoundedBoxBrush Plate(LockerLook::Paper, StickerLook::Ink, 3.f);
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(Args._Plate ? static_cast<const FSlateBrush*>(&Plate) : FStyleDefaults::GetNoBrush())
		.Padding(Args._Plate ? FMargin(Size * 0.2f, Size * 0.14f, Size * 0.4f, Size * 0.14f) : FMargin(0.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(Size).HeightOverride(Size)[SNew(SImage).Image(&Coin)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Size * 0.2f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Text_Lambda([Coins = Args._Coins]() { return FText::AsNumber(Coins.Get()); })
				.Font(LockerLook::Font(Args._FontSize))
				.ColorAndOpacity(StickerLook::Ink)
			]
		]
	];
}
