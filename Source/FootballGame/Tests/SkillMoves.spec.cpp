#include "Misc/AutomationTest.h"
#include "Player/DribbleFoot.h"
#include "Player/SkillKeys.h"
#include "Player/SkillMoves.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr ESkill GroundMoves[] = {ESkill::StepOver, ESkill::Elastico, ESkill::BallRoll, ESkill::DragBack, ESkill::Roulette, ESkill::FakeShot};

	/** The ones for getting to the other side of somebody. */
	constexpr ESkill Beaters[] = {ESkill::StepOver, ESkill::Elastico, ESkill::Roulette, ESkill::FakeShot};

	FString NameOf(ESkill Skill)
	{
		return UEnum::GetValueAsString(Skill);
	}
}

BEGIN_DEFINE_SPEC(FSkillMovesSpec, "JustFootball.SkillMoves",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FSkillTuning Tuning;
	FFootballerTuning Body;

	/** Running up the pitch, +X, with the ball. */
	FSkillContext Running(double Speed = 620.0) const
	{
		FSkillContext Context;
		Context.Facing = FVector::ForwardVector;
		Context.Velocity = FVector::ForwardVector * Speed;
		Context.Way = FVector2D(1.0, 0.0);
		return Context;
	}

	FSkillMoment EndOf(const FSkillMove& Move) const
	{
		return Skills::At(Move, Move.Duration, Tuning, Body);
	}

	/** Calls Visit with where they have run to by each moment. */
	void Follow(const FSkillMove& Move, TFunctionRef<void(double Time, const FVector& Feet, const FSkillMoment& Moment)> Visit) const
	{
		constexpr double Slice = 1.0 / 240.0;

		FVector Feet = FVector::ZeroVector;
		for (double Time = 0.0; Time < Move.Duration; Time += Slice)
		{
			const FSkillMoment Moment = Skills::At(Move, Time, Tuning, Body);
			Feet += Moment.Velocity * Slice;
			Visit(Time, Feet, Moment);
		}
	}
END_DEFINE_SPEC(FSkillMovesSpec)

void FSkillMovesSpec::Define()
{
	It("does everything but the flick on the ground", [this]()
	{
		TestFalse("nothing", Skills::IsGroundMove(ESkill::None));
		TestFalse("a flick", Skills::IsGroundMove(ESkill::Flick));
		for (const ESkill Skill : GroundMoves)
		{
			TestTrue(NameOf(Skill), Skills::IsGroundMove(Skill));
			TestTrue("and takes some time over it", Skills::Begin(Skill, Running(), Tuning).Duration > 0.2);
		}
	});

	It("comes out the way they asked, quickly", [this]()
	{
		for (const ESkill Skill : Beaters)
		{
			for (const FVector2D& Way : {FVector2D(1, 0), FVector2D(1, 1).GetSafeNormal(), FVector2D(1, -1).GetSafeNormal(), FVector2D(0, 1), FVector2D(0, -1)})
			{
				FSkillContext Context = Running();
				Context.Way = Way;
				const FSkillMoment End = EndOf(Skills::Begin(Skill, Context, Tuning));
				TestTrue(NameOf(Skill) + " the right way", FVector2D::DotProduct(FVector2D(End.Velocity).GetSafeNormal(), Way) > 0.99);
				TestTrue(NameOf(Skill) + " facing it", FVector2D::DotProduct(FVector2D(End.Facing), Way) > 0.99);
				TestTrue(NameOf(Skill) + " at a sprint", End.Velocity.Size() >= Body.SprintSpeed);
			}
		}
	});

	It("starts at the pace they were running at", [this]()
	{
		for (const ESkill Skill : GroundMoves)
		{
			const FSkillMoment Start = Skills::At(Skills::Begin(Skill, Running(), Tuning), 0.0, Tuning, Body);
			TestEqual(NameOf(Skill), Start.Velocity, FVector(620, 0, 0), 1.0);
			TestEqual(NameOf(Skill) + " facing", Start.Facing, FVector::ForwardVector, 0.01f);
		}
	});

	It("goes round somebody in the way, without running into them", [this]()
	{
		for (const ESkill Skill : Beaters)
		{
			for (const double Away : {150.0, 180.0, 220.0, 260.0})
			{
				for (const double Speed : {0.0, 400.0, 620.0, 900.0})
				{
					for (const double Across : {-30.0, 0.0, 30.0})
					{
						FSkillContext Context = Running(Speed);
						Context.Rival = FVector(Away, Across, 0.0);
						double Nearest = TNumericLimits<double>::Max();
						FVector Last = FVector::ZeroVector;
						Follow(Skills::Begin(Skill, Context, Tuning), [&](double, const FVector& Feet, const FSkillMoment&)
						{
							Nearest = FMath::Min(Nearest, FVector::Dist2D(Feet, *Context.Rival));
							Last = Feet;
						});
						const FString Case = FString::Printf(TEXT("%s from %.0f at %.0f, %.0f across"), *NameOf(Skill), Away, Speed, Across);
						TestTrue(Case + FString::Printf(TEXT(" keeps clear, %.0f"), Nearest), Nearest > Body.BodyRadius * 2.0);
						TestTrue(Case + " moves up the pitch", Last.X > 60.0);
						if (Across != 0.0)
						{
							TestTrue(Case + " takes the open side", Last.Y * Across < 0.0);
						}
					}
				}
			}
		}
	});

	It("goes to the side they prefer when there is nothing in it", [this]()
	{
		for (const double Side : {DribbleFoot::Left, DribbleFoot::Right})
		{
			FSkillContext Context = Running();
			Context.Rival = FVector(200, 0, 0);
			Context.Prefer = Side;
			TestTrue("that side", EndOf(Skills::Begin(ESkill::StepOver, Context, Tuning)).Velocity.Y * Side > 100.0);
		}
	});

	It("ignores a rival who is not in the way", [this]()
	{
		for (const FVector& Rival : {FVector(-150, 0, 0), FVector(150, 200, 0), FVector(900, 0, 0)})
		{
			FSkillContext Context = Running();
			Context.Rival = Rival;
			TestEqual("straight on", EndOf(Skills::Begin(ESkill::Roulette, Context, Tuning)).Velocity.GetSafeNormal(), FVector::ForwardVector, 0.01f);
		}
	});

	It("never lets the ball out of reach, and hands it over where it is dribbled", [this]()
	{
		for (const ESkill Skill : GroundMoves)
		{
			for (const FVector2D& Way : {FVector2D(1, 0), FVector2D(0, 1), FVector2D(0, -1), FVector2D(-1, 0)})
			{
				FSkillContext Context = Running();
				Context.Way = Way;
				const FSkillMove Move = Skills::Begin(Skill, Context, Tuning);
				double Furthest = 0.0;
				Follow(Move, [&Furthest](double, const FVector&, const FSkillMoment& Moment) { Furthest = FMath::Max(Furthest, Moment.Ball.Size2D()); });
				TestTrue(NameOf(Skill) + " in reach", Furthest < Body.ControlRadius * 0.85);

				const FSkillMoment End = EndOf(Move);
				TestEqual(NameOf(Skill) + " handed over", End.Ball, DribbleFoot::CarrySpot(FVector::ZeroVector, End.Facing, Move.Side, Body), 1.0);
			}
		}
	});

	It("pulls a drag-back away from where they were going", [this]()
	{
		FSkillContext Context = Running();
		Context.Way = FVector2D(-1, 0);
		const FSkillMove Move = Skills::Begin(ESkill::DragBack, Context, Tuning);
		const FSkillMoment End = EndOf(Move);
		TestTrue("going back", End.Velocity.X < -300.0);
		TestTrue("facing back", End.Facing.X < -0.99);
		TestTrue("ball that side too", End.Ball.X < -30.0);

		double Closest = TNumericLimits<double>::Max();
		Follow(Move, [&Closest](double, const FVector&, const FSkillMoment& Moment) { Closest = FMath::Min(Closest, Moment.Ball.Size2D()); });
		TestTrue("under the sole on the way", Closest < 25.0);
	});

	It("drags back from wherever they face if no way was asked for", [this]()
	{
		FSkillContext Context = Running();
		Context.Way = FVector2D::ZeroVector;
		TestTrue("turned round", EndOf(Skills::Begin(ESkill::DragBack, Context, Tuning)).Velocity.X < -300.0);
	});

	It("pushes an elastico the wrong way first", [this]()
	{
		for (const double Side : {-1.0, 1.0})
		{
			FSkillContext Context = Running();
			Context.Way = FVector2D(1.0, Side).GetSafeNormal();
			double Wrong = 0.0;
			const FSkillMove Move = Skills::Begin(ESkill::Elastico, Context, Tuning);
			Follow(Move, [&](double, const FVector&, const FSkillMoment& Moment) { Wrong = FMath::Min(Wrong, Moment.Ball.Y * Side); });
			TestTrue("out to the other side", Wrong < -40.0);
			TestTrue("then away", EndOf(Move).Velocity.Y * Side > 300.0);
		}
	});

	It("rolls the ball sideways without turning", [this]()
	{
		FSkillContext Context = Running(300.0);
		Context.Way = FVector2D(0, 1);
		const FSkillMove Move = Skills::Begin(ESkill::BallRoll, Context, Tuning);
		FVector Last = FVector::ZeroVector;
		Follow(Move, [&](double, const FVector& Feet, const FSkillMoment& Moment)
		{
			TestEqual("still facing up the pitch", Moment.Facing, FVector::ForwardVector, 0.01f);
			Last = Feet;
		});
		TestTrue("a good step across", Last.Y > 100.0);
		TestTrue("from one foot to the other", Skills::At(Move, 0.0, Tuning, Body).Ball.Y < 0.0 && EndOf(Move).Ball.Y > 0.0);
	});

	It("falls for a fake shot from further off than the others", [this]()
	{
		TestEqual("a step-over", Skills::FoolRange(ESkill::StepOver, Tuning), static_cast<double>(Tuning.FoolRange));
		TestTrue("a fake shot", Skills::FoolRange(ESkill::FakeShot, Tuning) > Tuning.FoolRange);
	});
}

BEGIN_DEFINE_SPEC(FSkillKeysSpec, "JustFootball.SkillKeys",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FSkillKeys Keys;
	const FVector2D None = FVector2D::ZeroVector;
	const FVector2D Up = FVector2D(0, 1);
	const FVector2D Down = FVector2D(0, -1);
	const FVector2D Left = FVector2D(-1, 0);
	const FVector2D Right = FVector2D(1, 0);

	/** Taps the button, and says what it did. */
	ESkill Tap(const FVector2D& Held, double Now, bool bStrike = false, bool bClose = false)
	{
		const ESkill Skill = Keys.Read(true, Held, bStrike, bClose, Now);
		Keys.Read(false, Held, bStrike, bClose, Now + 0.05);
		return Skill;
	}
END_DEFINE_SPEC(FSkillKeysSpec)

void FSkillKeysSpec::Define()
{
	BeforeEach([this]() { Keys.Reset(); });

	It("asks for nothing until it is pressed", [this]()
	{
		TestEqual("nothing", Keys.Read(false, Up, false, false, 0.0), ESkill::None);
	});

	It("picks the trick by the keys that are held", [this]()
	{
		TestEqual("on its own", Tap(None, 1.0), ESkill::Flick);
		TestEqual("up the pitch", Tap(Up, 2.0), ESkill::Roulette);
		TestEqual("back", Tap(Down, 3.0), ESkill::DragBack);
		TestEqual("left", Tap(Left, 4.0), ESkill::StepOver);
		TestEqual("right", Tap(Right, 5.0), ESkill::StepOver);
	});

	It("goes to the side when they are running up the pitch as well, and back when they are not", [this]()
	{
		TestEqual("forward and across", Tap((Up + Right).GetSafeNormal(), 1.0), ESkill::StepOver);
		TestEqual("back and across", Tap((Down + Left).GetSafeNormal(), 2.0), ESkill::DragBack);
	});

	It("makes an elastico of two quick step-overs", [this]()
	{
		TestEqual("first", Tap(Left, 1.0), ESkill::StepOver);
		TestEqual("second", Tap(Left, 1.2), ESkill::Elastico);
		TestEqual("a third starts again", Tap(Left, 1.4), ESkill::StepOver);
		TestEqual("too slow", Tap(Left, 3.0), ESkill::StepOver);
	});

	It("rolls the ball in close control", [this]()
	{
		TestEqual("across", Tap(Right, 1.0, false, true), ESkill::BallRoll);
		TestEqual("the rest are the same", Tap(Down, 2.0, false, true), ESkill::DragBack);
	});

	It("fakes a shot that is being charged, whatever else is held", [this]()
	{
		TestEqual("standing", Tap(None, 1.0, true), ESkill::FakeShot);
		TestEqual("running", Tap(Up, 2.0, true), ESkill::FakeShot);
	});

	It("keeps to one trick for as long as the button is down", [this]()
	{
		TestEqual("pressed", Keys.Read(true, None, false, false, 1.0), ESkill::Flick);
		TestEqual("then ran", Keys.Read(true, Left, false, false, 1.1), ESkill::Flick);
		TestEqual("then shot", Keys.Read(true, Left, true, false, 1.2), ESkill::Flick);
		TestEqual("let go", Keys.Read(false, Left, true, false, 1.3), ESkill::None);
	});
}

#endif
