#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"

/** Tricks on a keyboard. There is one button, and whatever else is held as it goes down says which trick it does. */
class FOOTBALLGAME_API FSkillKeys
{
public:
	/**
	 * The trick being asked for, for as long as the button is down.
	 * Keys is the way the move keys point: X is to the right, Y up the pitch.
	 */
	ESkill Read(bool bHeld, const FVector2D& Keys, bool bStrikeHeld, bool bCloseControl, double Now);
	void Reset() { *this = FSkillKeys(); }

private:
	ESkill Pick(const FVector2D& Keys, bool bStrikeHeld, bool bCloseControl, double Now) const;

	ESkill Doing = ESkill::None;
	bool bWasHeld = false;

	/** When the last step-over was asked for. Another press soon after makes it an elastico. */
	double SteppedOverAt = -1.0;
};
