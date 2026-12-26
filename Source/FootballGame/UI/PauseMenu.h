#pragma once

#include "CoreMinimal.h"
#include "UI/VolumeDials.h"
#include "Widgets/SCompoundWidget.h"

enum class EPauseMenuButton : uint8
{
	Resume,
	Lobby,
	MainMenu
};

/** What covers a paused match: carry on, change the volumes, or go back to the main menu. Playing somebody else, the match carries on behind it. It only reports what was chosen. */
class FOOTBALLGAME_API SPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPauseMenu)
		: _Thumbs(false)
		, _Online(false)
	{
	}
		/** Bigger buttons, for a phone. */
		SLATE_ARGUMENT(bool, Thumbs)

		/** Playing somebody else, who cannot be paused. */
		SLATE_ARGUMENT(bool, Online)
		SLATE_ATTRIBUTE(FVolumes, Volumes)
		SLATE_EVENT(FOnVolumesChanged, OnVolumes)
		SLATE_EVENT(FSimpleDelegate, OnResume)

		/** Only offered if it is bound. */
		SLATE_EVENT(FSimpleDelegate, OnLobby)
		SLATE_EVENT(FSimpleDelegate, OnMainMenu)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	bool HasButton(EPauseMenuButton Button) const { return Buttons.Contains(Button); }
	TSharedRef<SWidget> GetButton(EPauseMenuButton Button) const { return Buttons[Button].ToSharedRef(); }
	TSharedRef<SWidget> GetDial(EVolume Which) const { return Dials->GetDial(Which); }

	// Nothing gets through to the match, and focus always ends up on a button.
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	FSimpleDelegate OnResume;
	TMap<EPauseMenuButton, TSharedPtr<SWidget>> Buttons;
	TSharedPtr<SVolumeDials> Dials;
};
