#include "Player/SkillMoves.h"
#include "Player/DribbleFoot.h"

namespace
{
	/** A moment in a trick. What happens between two of them is somewhere in between. */
	struct FBeat
	{
		/** 0 is the start and 1 the end. */
		double At;

		/** How much is left of the run they came in with, and how much there is of the one they leave with. */
		double Keep;
		double Go;

		/** How far they have turned to the way they come out. */
		double Turn;

		/** Where the ball is, compared with where it is dribbled: in front, and to the side the trick goes. */
		double Ahead;
		double Across;
	};

	constexpr FBeat StepOver[] = {
		{0.0, 1.0, 0.0, 0.0, 1.0, 0.0},
		{0.35, 0.8, 0.0, 0.0, 1.0, -0.2},
		{0.6, 0.2, 0.8, 0.6, 1.0, 0.6},
		{1.0, 0.0, 1.0, 1.0, 1.0, 1.0},
	};
	constexpr FBeat Elastico[] = {
		{0.0, 1.0, 0.0, 0.0, 1.0, 0.0},
		{0.3, 0.8, 0.0, 0.0, 1.0, -1.2},
		{0.55, 0.3, 0.6, 0.3, 1.0, 0.4},
		{0.75, 0.1, 0.95, 0.8, 1.0, 1.0},
		{1.0, 0.0, 1.0, 1.0, 1.0, 1.0},
	};
	constexpr FBeat BallRoll[] = {
		{0.0, 1.0, 0.0, 0.0, 0.9, -1.0},
		{0.4, 0.3, 0.6, 0.0, 0.8, 0.0},
		{1.0, 0.0, 0.7, 0.0, 1.0, 1.0},
	};
	constexpr FBeat DragBack[] = {
		{0.0, 1.0, 0.0, 0.0, 1.0, 0.0},
		{0.3, 0.5, 0.0, 0.0, 1.0, 0.0},
		{0.5, 0.0, 0.15, 0.3, 0.2, 0.0},
		{0.7, 0.0, 0.5, 0.7, 0.25, 0.1},
		{1.0, 0.0, 0.75, 1.0, 1.0, 1.0},
	};
	constexpr FBeat Roulette[] = {
		{0.0, 1.0, 0.0, 0.0, 1.0, 0.0},
		{0.25, 0.7, 0.1, 0.1, 0.5, 0.0},
		{0.55, 0.3, 0.55, 0.6, 0.45, 0.2},
		{0.8, 0.1, 0.85, 1.0, 0.8, 0.6},
		{1.0, 0.0, 1.0, 1.0, 1.0, 1.0},
	};
	constexpr FBeat FakeShot[] = {
		{0.0, 1.0, 0.0, 0.0, 1.0, 0.0},
		{0.4, 0.35, 0.0, 0.0, 1.0, 0.0},
		{0.65, 0.1, 0.8, 0.5, 1.0, 0.6},
		{1.0, 0.0, 1.0, 1.0, 1.0, 1.0},
	};

	const FVector Flat(1.0, 1.0, 0.0);

	TConstArrayView<FBeat> BeatsOf(ESkill Skill)
	{
		switch (Skill)
		{
		case ESkill::StepOver: return StepOver;
		case ESkill::Elastico: return Elastico;
		case ESkill::BallRoll: return BallRoll;
		case ESkill::DragBack: return DragBack;
		case ESkill::Roulette: return Roulette;
		case ESkill::FakeShot: return FakeShot;
		default: return {};
		}
	}

	double DurationOf(ESkill Skill, const FSkillTuning& Tuning)
	{
		switch (Skill)
		{
		case ESkill::StepOver: return Tuning.StepOverTime;
		case ESkill::Elastico: return Tuning.ElasticoTime;
		case ESkill::BallRoll: return Tuning.BallRollTime;
		case ESkill::DragBack: return Tuning.DragBackTime;
		case ESkill::Roulette: return Tuning.RouletteTime;
		case ESkill::FakeShot: return Tuning.FakeShotTime;
		default: return 0.0;
		}
	}

	FBeat BeatAt(TConstArrayView<FBeat> Beats, double At)
	{
		int32 Next = 1;
		while (Next < Beats.Num() - 1 && Beats[Next].At < At)
		{
			++Next;
		}
		const FBeat& From = Beats[Next - 1];
		const FBeat& To = Beats[Next];
		const double Along = FMath::Clamp((At - From.At) / (To.At - From.At), 0.0, 1.0);
		return {At, FMath::Lerp(From.Keep, To.Keep, Along), FMath::Lerp(From.Go, To.Go, Along), FMath::Lerp(From.Turn, To.Turn, Along),
			FMath::Lerp(From.Ahead, To.Ahead, Along), FMath::Lerp(From.Across, To.Across, Along)};
	}

	/** How much of a trick's time they would have to spend on their old run to get as far as it takes them. */
	double ShareOfRun(TConstArrayView<FBeat> Beats)
	{
		double Share = 0.0;
		for (int32 Index = 1; Index < Beats.Num(); ++Index)
		{
			Share += (Beats[Index].At - Beats[Index - 1].At) * (Beats[Index].Keep + Beats[Index - 1].Keep) * 0.5;
		}
		return Share;
	}

	/** Radians from one to the other. Positive is to the right. */
	double AngleBetween(const FVector& From, const FVector& To)
	{
		return FMath::Atan2(FVector::CrossProduct(From, To).Z, FVector::DotProduct(From, To));
	}

	FVector Turned(const FVector& Direction, double Angle)
	{
		return Direction.RotateAngleAxisRad(Angle, FVector::UpVector);
	}

	/** Bends Move round Context.Rival, and checks its run if there is not the room for it. */
	void GoRound(const FSkillContext& Context, FSkillMove& Move, double RunTime)
	{
		/** Nobody further off than this is in the way yet. */
		constexpr double LookAhead = 450.0;

		/** The sharpest cut they make round somebody, as the sine of it. */
		constexpr double SharpestCut = 0.87;
		constexpr double NothingInIt = 0.1;

		const FVector Gap = (*Context.Rival - Context.Feet) * Flat;
		if (Gap.Size() > LookAhead || FVector::DotProduct(Gap, Move.Exit) <= 0.0)
		{
			return;
		}
		const FVector Toward = Gap.GetSafeNormal();
		const double Into = FVector::DotProduct(Move.Run, Toward) * RunTime;
		const double Room = FMath::Max(0.0, Gap.Size() - Context.Clearance / SharpestCut);
		if (Into > Room)
		{
			Move.Run -= Toward * (Into - Room) / RunTime;
		}

		const FVector Left = Gap - Move.Run * RunTime;
		const double Needed = FMath::Asin(FMath::Min(1.0, Context.Clearance / FMath::Max(1.0, Left.Size())));
		const double Off = AngleBetween(Left.GetSafeNormal(), Move.Exit);
		if (FMath::Abs(Off) < Needed)
		{
			const double Side = FMath::Abs(Off) > NothingInIt ? FMath::Sign(Off) : Context.Prefer;
			Move.Exit = Turned(Left.GetSafeNormal(), Side * Needed);
		}
	}
}

bool Skills::IsGroundMove(ESkill Skill)
{
	return !BeatsOf(Skill).IsEmpty();
}

FSkillMove Skills::Begin(ESkill Skill, const FSkillContext& Context, const FSkillTuning& Tuning)
{
	/** Sine of the angle within which straight on, or straight back, is neither left nor right. */
	constexpr double NeitherSide = 0.2;

	FSkillMove Move;
	Move.Skill = Skill;
	Move.Duration = DurationOf(Skill, Tuning);
	Move.Front = Context.Facing.GetSafeNormal2D();
	Move.Run = Context.Velocity * Flat;

	const FVector Way = FVector(Context.Way, 0.0).GetSafeNormal();
	Move.Exit = !Way.IsNearlyZero() ? Way : Skill == ESkill::DragBack ? -Move.Front : Move.Front;
	if (Context.Rival.IsSet() && Skill != ESkill::DragBack && Skill != ESkill::BallRoll)
	{
		GoRound(Context, Move, Move.Duration * ShareOfRun(BeatsOf(Skill)));
	}

	const double Sideways = FMath::Sin(AngleBetween(Move.Front, Move.Exit));
	Move.Side = FMath::Abs(Sideways) > NeitherSide ? FMath::Sign(Sideways) : Context.Prefer;
	return Move;
}

FSkillMoment Skills::At(const FSkillMove& Move, double Time, const FSkillTuning& Tuning, const FFootballerTuning& Body)
{
	/** Turning further than this, they go round by the side the trick goes to. */
	constexpr double AboutTurn = 2.8;

	const FBeat Beat = BeatAt(BeatsOf(Move.Skill), Time / Move.Duration);
	double Angle = AngleBetween(Move.Front, Move.Exit);
	if (FMath::Abs(Angle) > AboutTurn)
	{
		Angle = FMath::Abs(Angle) * Move.Side;
	}

	FSkillMoment Moment;
	Moment.Velocity = Move.Run * Beat.Keep + Move.Exit * (Beat.Go * Tuning.Burst * Body.SprintSpeed);
	Moment.Facing = Turned(Move.Front, Angle * Beat.Turn);
	Moment.Ball = Moment.Facing * (Beat.Ahead * Body.DribbleDistance)
		+ FVector::CrossProduct(FVector::UpVector, Moment.Facing) * (Beat.Across * Move.Side * Body.DribbleWidth);
	return Moment;
}

double Skills::FoolRange(ESkill Skill, const FSkillTuning& Tuning)
{
	return Skill == ESkill::FakeShot ? Tuning.FakeShotRange : Tuning.FoolRange;
}
