#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class UTexture2D;

/** A number of coins, beside a picture of one. */
class SCoins : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCoins)
		: _Coins(0)
		, _FontSize(16)
		, _Plate(false)
	{
	}
		SLATE_ATTRIBUTE(int32, Coins)
		SLATE_ARGUMENT(int32, FontSize)

		/** On a white plate, for where there is something busy behind it. */
		SLATE_ARGUMENT(bool, Plate)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

private:
	TStrongObjectPtr<UTexture2D> Picture;
	FSlateBrush Coin;
};
