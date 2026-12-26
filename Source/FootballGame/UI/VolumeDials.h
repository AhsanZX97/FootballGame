#pragma once

#include "Audio/Volumes.h"
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

DECLARE_DELEGATE_OneParam(FOnVolumesChanged, const FVolumes&);

/** A slider for the music and one for everything else, on a panel. It only reports what was chosen. */
class SVolumeDials : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SVolumeDials)
		: _Thumbs(false)
	{
	}
		/** Bigger, for a phone. */
		SLATE_ARGUMENT(bool, Thumbs)
		SLATE_ATTRIBUTE(FVolumes, Volumes)
		SLATE_EVENT(FOnVolumesChanged, OnChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	TSharedRef<SWidget> GetDial(EVolume Which) const { return Dials[Which].ToSharedRef(); }

private:
	TAttribute<FVolumes> Volumes;
	FOnVolumesChanged OnChanged;
	TMap<EVolume, TSharedPtr<SWidget>> Dials;
};
