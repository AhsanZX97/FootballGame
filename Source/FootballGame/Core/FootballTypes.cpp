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
	}
	return FText::GetEmpty();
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

#undef LOCTEXT_NAMESPACE
