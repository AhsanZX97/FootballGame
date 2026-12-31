#pragma once

#include "CoreMinimal.h"
#include "UI/VolumeDials.h"
#include "Widgets/SCompoundWidget.h"

DECLARE_DELEGATE_OneParam(FOnRemindersFlipped, bool);

enum class ESettingsButton : uint8
{
	Reminders,
	Tutorial,
	Privacy,
	Back
};

/** What is not worth a button of its own on the main menu: the volumes, the reminders to play, the tutorial and the privacy policy. It is no bigger than it has to be, and only reports what was chosen. */
class FOOTBALLGAME_API SSettings : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSettings)
		: _Thumbs(false)
		, _Reminders(false)
	{
	}
		/** Bigger, for a phone. */
		SLATE_ARGUMENT(bool, Thumbs)
		SLATE_ATTRIBUTE(FVolumes, Volumes)
		SLATE_EVENT(FOnVolumesChanged, OnVolumes)
		SLATE_ATTRIBUTE(bool, Reminders)

		/** Only offered if it is bound, as a computer does not send any. */
		SLATE_EVENT(FOnRemindersFlipped, OnReminders)
		SLATE_EVENT(FSimpleDelegate, OnTutorial)
		SLATE_EVENT(FSimpleDelegate, OnPrivacy)
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	bool HasButton(ESettingsButton Button) const { return Buttons.Contains(Button); }
	TSharedRef<SWidget> GetButton(ESettingsButton Button) const { return Buttons[Button].ToSharedRef(); }
	TSharedRef<SWidget> GetDial(EVolume Which) const { return Dials->GetDial(Which); }

private:
	TMap<ESettingsButton, TSharedPtr<SWidget>> Buttons;
	TSharedPtr<SVolumeDials> Dials;
};
