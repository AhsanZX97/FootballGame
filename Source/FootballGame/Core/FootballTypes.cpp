#include "Core/FootballTypes.h"

#define LOCTEXT_NAMESPACE "JustFootball"

FText Football::StyleMoveName(EStyleMove Move)
{
	switch (Move)
	{
	case EStyleMove::Flick: return LOCTEXT("MoveFlick", "Flick");
	case EStyleMove::WallPass: return LOCTEXT("MoveWallPass", "Wall Pass");
	case EStyleMove::Curl: return LOCTEXT("MoveCurl", "Curl");
	case EStyleMove::Knuckle: return LOCTEXT("MoveKnuckle", "Knuckleball");
	case EStyleMove::Volley: return LOCTEXT("MoveVolley", "Volley");
	case EStyleMove::Header: return LOCTEXT("MoveHeader", "Header");
	case EStyleMove::BicycleKick: return LOCTEXT("MoveBicycle", "Bicycle Kick");
	case EStyleMove::Nutmeg: return LOCTEXT("MoveNutmeg", "Nutmeg");
	case EStyleMove::StepOver: return LOCTEXT("MoveStepOver", "Step-over");
	case EStyleMove::Elastico: return LOCTEXT("MoveElastico", "Elastico");
	case EStyleMove::BallRoll: return LOCTEXT("MoveBallRoll", "Ball Roll");
	case EStyleMove::DragBack: return LOCTEXT("MoveDragBack", "Drag-back");
	case EStyleMove::Roulette: return LOCTEXT("MoveRoulette", "Roulette");
	case EStyleMove::FakeShot: return LOCTEXT("MoveFakeShot", "Fake Shot");
	}
	return FText::GetEmpty();
}

EStyleMove Football::StyleMoveFor(ESkill Skill)
{
	switch (Skill)
	{
	case ESkill::StepOver: return EStyleMove::StepOver;
	case ESkill::Elastico: return EStyleMove::Elastico;
	case ESkill::BallRoll: return EStyleMove::BallRoll;
	case ESkill::DragBack: return EStyleMove::DragBack;
	case ESkill::Roulette: return EStyleMove::Roulette;
	case ESkill::FakeShot: return EStyleMove::FakeShot;
	default: return EStyleMove::Flick;
	}
}

FText Football::TouchName(ETouchKind Kind)
{
	switch (Kind)
	{
	case ETouchKind::Body: return LOCTEXT("TouchBody", "Block");
	case ETouchKind::Dribble: return LOCTEXT("TouchDribble", "Dribble");
	case ETouchKind::Pass: return LOCTEXT("TouchPass", "Touch");
	case ETouchKind::Shot: return LOCTEXT("TouchShot", "Shot");
	case ETouchKind::Flick: return LOCTEXT("TouchFlick", "Flick");
	case ETouchKind::Volley: return LOCTEXT("TouchVolley", "Volley");
	case ETouchKind::Header: return LOCTEXT("TouchHeader", "Header");
	case ETouchKind::BicycleKick: return LOCTEXT("TouchBicycle", "Bicycle Kick");
	case ETouchKind::Slide: return LOCTEXT("TouchSlide", "Tackle");
	case ETouchKind::Save: return LOCTEXT("TouchSave", "Save");
	}
	return FText::GetEmpty();
}

EPowerUpTarget Football::PowerUpTarget(EPowerUp Kind)
{
	switch (Kind)
	{
	case EPowerUp::Freeze:
	case EPowerUp::Shrink:
		return EPowerUpTarget::Rival;
	case EPowerUp::Dizzy:
	case EPowerUp::BeachBall:
	case EPowerUp::MoonGravity:
		return EPowerUpTarget::Everyone;
	default:
		return EPowerUpTarget::Finder;
	}
}

FText Football::PowerUpName(EPowerUp Kind)
{
	switch (Kind)
	{
	case EPowerUp::Giant: return LOCTEXT("PowerGiant", "Mega Mode");
	case EPowerUp::Turbo: return LOCTEXT("PowerTurbo", "Turbo Boots");
	case EPowerUp::Fireball: return LOCTEXT("PowerFireball", "Fireball");
	case EPowerUp::Magnet: return LOCTEXT("PowerMagnet", "Ball Magnet");
	case EPowerUp::Freeze: return LOCTEXT("PowerFreeze", "Deep Freeze");
	case EPowerUp::Shrink: return LOCTEXT("PowerShrink", "Shrink Ray");
	case EPowerUp::Dizzy: return LOCTEXT("PowerDizzy", "Dizzy Spell");
	case EPowerUp::BeachBall: return LOCTEXT("PowerBeachBall", "Beach Ball");
	case EPowerUp::MoonGravity: return LOCTEXT("PowerMoon", "Moon Gravity");
	}
	return FText::GetEmpty();
}

FText Football::PowerUpBlurb(EPowerUp Kind, bool bGood)
{
	switch (Kind)
	{
	case EPowerUp::Giant: return bGood ? LOCTEXT("GiantGood", "Huge! Run into your rival to flatten them") : LOCTEXT("GiantBad", "They are huge. Do not get stepped on");
	case EPowerUp::Turbo: return bGood ? LOCTEXT("TurboGood", "Ridiculous speed, endless stamina") : LOCTEXT("TurboBad", "Good luck catching them");
	case EPowerUp::Fireball: return bGood ? LOCTEXT("FireGood", "Your shots blast straight through people") : LOCTEXT("FireBad", "Dive for their shots or get blasted");
	case EPowerUp::Magnet: return bGood ? LOCTEXT("MagnetGood", "The ball comes to you") : LOCTEXT("MagnetBad", "The ball likes them better");
	case EPowerUp::Freeze: return bGood ? LOCTEXT("FreezeGood", "Your rival and the ball are frozen. Get in close") : LOCTEXT("FreezeBad", "You and the ball are frozen solid");
	case EPowerUp::Shrink: return bGood ? LOCTEXT("ShrinkGood", "Your rival is tiny. Squash them") : LOCTEXT("ShrinkBad", "You are tiny. Mind the boots");
	case EPowerUp::Dizzy: return LOCTEXT("DizzyAll", "Everybody is running backwards");
	case EPowerUp::BeachBall: return LOCTEXT("BeachBallAll", "The ball is enormous");
	case EPowerUp::MoonGravity: return LOCTEXT("MoonAll", "Everybody floats. Jump!");
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
