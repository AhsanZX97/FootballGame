#include "Player/SkillKeys.h"

ESkill FSkillKeys::Read(bool bHeld, const FVector2D& Keys, bool bStrikeHeld, bool bCloseControl, double Now)
{
	if (bHeld && !bWasHeld)
	{
		Doing = Pick(Keys, bStrikeHeld, bCloseControl, Now);
		SteppedOverAt = Doing == ESkill::StepOver ? Now : -1.0;
	}
	bWasHeld = bHeld;
	return bHeld ? Doing : ESkill::None;
}

ESkill FSkillKeys::Pick(const FVector2D& Keys, bool bStrikeHeld, bool bCloseControl, double Now) const
{
	constexpr double Pointing = 0.3;
	constexpr double DoubleTap = 0.35;

	if (bStrikeHeld)
	{
		return ESkill::FakeShot;
	}
	if (Keys.Y < -Pointing)
	{
		return ESkill::DragBack;
	}
	if (FMath::Abs(Keys.X) > Pointing)
	{
		if (bCloseControl)
		{
			return ESkill::BallRoll;
		}
		return SteppedOverAt >= 0.0 && Now - SteppedOverAt < DoubleTap ? ESkill::Elastico : ESkill::StepOver;
	}
	return Keys.Y > Pointing ? ESkill::Roulette : ESkill::Flick;
}
