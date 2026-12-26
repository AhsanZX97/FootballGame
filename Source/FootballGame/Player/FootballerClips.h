#pragma once

#include "CoreMinimal.h"

class UAnimSequence;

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
	StepOver,
	Elastico,
	BallRoll,
	DragBack,
	Roulette,
	FakeShot,
	Celebrate,
	Despair
};

/** Finds the footballers' animation. */
namespace FootballerClips
{
	/** Every clip that is not a one-off move. */
	FOOTBALLGAME_API TConstArrayView<FName> Stances();

	/** One of the tricks on the ground, which is an ESkill too. */
	inline bool IsTrick(EAvatarAction Action) { return Action >= EAvatarAction::StepOver && Action <= EAvatarAction::FakeShot; }

	/** The clip for a move made with the given foot: DribbleFoot::Left or DribbleFoot::Right. */
	FOOTBALLGAME_API FName ForAction(EAvatarAction Action, double Foot);

	FOOTBALLGAME_API UAnimSequence* Load(FName Clip);
}
