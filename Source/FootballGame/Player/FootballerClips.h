#pragma once

#include "CoreMinimal.h"

class UAnimSequence;
class USkeletalMesh;
enum class EFootballTeam : uint8;

/** One-off moves a footballer can act out. */
enum class EAvatarAction : uint8
{
	None,
	Kick,
	Pass,
	Volley,
	Header,
	BicycleKick,
	Flick,
	Slide,
	Dive,
	Stumble,
	Celebrate,
	Despair
};

/** Finds the footballers' models and animation. */
namespace FootballerClips
{
	/** Every clip that is not a one-off move. */
	FOOTBALLGAME_API TConstArrayView<FName> Stances();

	/** The clip for a move made with the given foot: DribbleFoot::Left or DribbleFoot::Right. */
	FOOTBALLGAME_API FName ForAction(EAvatarAction Action, double Foot);

	FOOTBALLGAME_API UAnimSequence* Load(FName Clip);
	FOOTBALLGAME_API USkeletalMesh* LoadBody(EFootballTeam Team);
}
