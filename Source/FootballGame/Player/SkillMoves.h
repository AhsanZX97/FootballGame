#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "Core/JustFootballSettings.h"

/** How things are as somebody starts a trick. */
struct FSkillContext
{
	FVector Feet = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FVector Facing = FVector::ForwardVector;

	/** The way they want to come out of it. Zero is straight on, or straight back for a drag-back. */
	FVector2D Way = FVector2D::ZeroVector;

	/** Somebody to get round, if there is anybody, and how far to keep from the middle of them. */
	TOptional<FVector> Rival;
	double Clearance = 100.0;

	/** The side to go when neither is better: DribbleFoot::Left or DribbleFoot::Right. */
	double Prefer = 1.0;
};

/** A trick under way. Nothing in it changes until it is over. */
struct FSkillMove
{
	ESkill Skill = ESkill::None;

	/** The way they faced and how they were moving when it started, and the way they come out of it. */
	FVector Front = FVector::ForwardVector;
	FVector Run = FVector::ZeroVector;
	FVector Exit = FVector::ForwardVector;

	/** The side it goes to, and the foot that has the ball afterwards. */
	double Side = 1.0;
	double Duration = 0.0;

	/** The foot that does the work. */
	double GetFoot() const { return Skill == ESkill::DragBack ? Side : -Side; }
};

/** Where a trick has got to. */
struct FSkillMoment
{
	FVector Velocity = FVector::ZeroVector;
	FVector Facing = FVector::ForwardVector;

	/** The ball, from their feet. */
	FVector Ball = FVector::ZeroVector;
};

/** Tricks on the ground: how each one moves the player and the ball. */
namespace Skills
{
	/** Whether it is one of these. A flick is a touch, and is up to TouchSolver. */
	FOOTBALLGAME_API bool IsGroundMove(ESkill Skill);

	FOOTBALLGAME_API FSkillMove Begin(ESkill Skill, const FSkillContext& Context, const FSkillTuning& Tuning);

	FOOTBALLGAME_API FSkillMoment At(const FSkillMove& Move, double Time, const FSkillTuning& Tuning, const FFootballerTuning& Body);

	/** How close somebody has to be to fall for it. */
	FOOTBALLGAME_API double FoolRange(ESkill Skill, const FSkillTuning& Tuning);
}
