#include "Player/FootballerClips.h"
#include "Animation/AnimSequence.h"
#include "Core/FootballTypes.h"
#include "Engine/SkeletalMesh.h"
#include "Player/DribbleFoot.h"

namespace
{
	const TCHAR* Folder = TEXT("/Game/Characters/Footballer/");

	/** Moves made with one foot have a clip for each. */
	const TCHAR* FootedClip(EAvatarAction Action)
	{
		switch (Action)
		{
		case EAvatarAction::Kick: return TEXT("Kick");
		case EAvatarAction::Pass: return TEXT("Pass");
		case EAvatarAction::Volley: return TEXT("Volley");
		case EAvatarAction::BicycleKick: return TEXT("Bicycle");
		case EAvatarAction::Flick: return TEXT("Flick");
		case EAvatarAction::Slide: return TEXT("Slide");
		default: return nullptr;
		}
	}
}

TConstArrayView<FName> FootballerClips::Stances()
{
	static const FName Names[] = {
		"Idle", "Walk_Fwd", "Walk_Bwd", "Walk_Left", "Walk_Right", "Jog_Fwd", "Jog_Bwd", "Jog_Left", "Jog_Right", "Sprint",
		"Guard", "Rise", "Fall", "Land", "JumpCharge", "WindUp_L", "WindUp_R", "Overhead_L", "Overhead_R"};
	return Names;
}

FName FootballerClips::ForAction(EAvatarAction Action, double Foot)
{
	if (const TCHAR* Footed = FootedClip(Action))
	{
		return FName(FString(Footed) + (Foot == DribbleFoot::Left ? TEXT("_L") : TEXT("_R")));
	}
	switch (Action)
	{
	case EAvatarAction::Header: return "Header";
	case EAvatarAction::Dive: return "Dive";
	case EAvatarAction::Stumble: return "Stumble";
	case EAvatarAction::Celebrate: return "Celebrate";
	case EAvatarAction::Despair: return "Despair";
	default: return NAME_None;
	}
}

UAnimSequence* FootballerClips::Load(FName Clip)
{
	return Clip.IsNone() ? nullptr : LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%sA_%s.A_%s"), Folder, *Clip.ToString(), *Clip.ToString()));
}

USkeletalMesh* FootballerClips::LoadBody(EFootballTeam Team)
{
	const TCHAR* Name = Team == EFootballTeam::Home ? TEXT("SKM_Footballer_Home") : TEXT("SKM_Footballer_Away");
	return LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("%s%s.%s"), Folder, Name, Name));
}
