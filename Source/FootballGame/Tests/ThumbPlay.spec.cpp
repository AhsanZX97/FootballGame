#include "Ball/BallPhysics.h"
#include "Misc/AutomationTest.h"
#include "Player/SkillMoves.h"
#include "Player/ThumbPlay.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FThumbPlaySpec, "JustFootball.ThumbPlay",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static constexpr double Frame = 1.0 / 60.0;

	/** What came of a stretch of play. */
	struct FOutcome
	{
		/** Seconds from the start, or -1 if it never happened. */
		double Struck = -1.0;
		double Leapt = -1.0;
		double Lunged = -1.0;

		/** As the strike was let go. */
		FFootballerIntent Strike;
		FVector Ball = FVector::ZeroVector;
		FVector Feet = FVector::ZeroVector;
		FVector Facing = FVector::ForwardVector;
	};

	const UJustFootballSettings& Settings() const { return UJustFootballSettings::Get(); }

	/** A Home player (attacks +X) at the halfway line with the ball at their feet and the rival out of it. */
	FBrainView OnTheBall() const
	{
		FBrainView View;
		View.Team = EFootballTeam::Home;
		View.Self.Feet = FVector(0, 0, 0);
		View.Rival.Feet = FVector(1300, 700, 0);
		View.Ball.Position = FVector(58, 0, 18);
		View.Possession = EFootballTeam::Home;
		View.Self.bDribbling = true;
		View.Now = 10.0;
		return View;
	}

	/** The rival has given it away, and it is rolling to the player. */
	FBrainView GivenAway() const
	{
		FBrainView View = OnTheBall();
		View.Self.bDribbling = false;
		View.Rival.Feet = FVector(900, 300, 0);
		View.Ball.Position = FVector(350, 0, 18);
		View.Ball.Velocity = FVector(-700, 0, 0);
		View.Possession = EFootballTeam::Away;
		return View;
	}

	/** The ball has just been popped up in front of them. */
	FBrainView Popped() const
	{
		FBrainView View = OnTheBall();
		View.Ball.Velocity = BallPhysics::SolveLaunch(View.Ball, View.Ball.Position + FVector(120, 0, 0), Settings().Touch.FlickHighTime, View.BallTuning);
		return View;
	}

	FBrainView RivalOnTheBall(double Gap) const
	{
		FBrainView View = OnTheBall();
		View.Self.bDribbling = false;
		View.Rival.bDribbling = true;
		View.Rival.Feet = FVector(Gap + 58.0, 0, 0);
		View.Ball.Position = FVector(Gap, 0, 18);
		View.Possession = EFootballTeam::Away;
		return View;
	}

	FBrainView ShotComing(double Across) const
	{
		FBrainView View = OnTheBall();
		View.Self.bDribbling = false;
		View.Self.Feet = FVector(-1350, 0, 0);
		View.Rival.Feet = FVector(-200, 0, 0);
		View.Ball.Position = FVector(-300, 0, 40);
		View.Ball.Velocity = FVector(-1800, 1800.0 * Across / 1050.0, 200);
		View.Possession = EFootballTeam::Away;
		return View;
	}

	/** The rival has the ball in front of goal and one foot in the air. */
	FBrainView AboutToShoot() const
	{
		FBrainView View = OnTheBall();
		View.Self.bDribbling = false;
		View.Self.Feet = FVector(-1100, 300, 0);
		View.Rival.bDribbling = true;
		View.Rival.Feet = FVector(-542, 0, 0);
		View.Rival.bWindingUp = true;
		View.Ball.Position = FVector(-600, 0, 18);
		View.Possession = EFootballTeam::Away;
		return View;
	}

	static FThumbReading Holding(EThumbButton Button)
	{
		FThumbReading Thumbs;
		Thumbs.Hold(Button);
		return Thumbs;
	}

	/** Runs the ball and a rough player forward, holding the button for the first HoldTime seconds. */
	FOutcome Play(FBrainView View, EThumbButton Button, double HoldTime, double Seconds, const FVector2D& Stick = FVector2D::ZeroVector, TOptional<FVector2D> Aim = {})
	{
		constexpr double Gravity = 1470.0;
		constexpr double TurnRate = 14.0;

		FThumbPlay Thumbs;
		FOutcome Outcome;
		FFootballerIntent Last;
		FVector Facing = FVector::ForwardVector;
		double Rise = 0.0;
		for (double Time = 0.0; Time < Seconds; Time += Frame)
		{
			FThumbReading Reading = Time < HoldTime ? Holding(Button) : FThumbReading();
			if (Time < HoldTime)
			{
				Reading.Aim = Aim;
			}
			const FFootballerIntent Intent = Thumbs.Think(View, Reading, Stick, Settings());
			if (Last.bStrikeHeld && !Intent.bStrikeHeld && Outcome.Struck < 0.0)
			{
				Outcome.Struck = Time;
				Outcome.Strike = Intent;
				Outcome.Ball = View.Ball.Position;
				Outcome.Feet = View.Self.Feet;
				Outcome.Facing = Facing;
			}
			if (Last.bJumpHeld && !Intent.bJumpHeld && !View.Self.bAirborne)
			{
				Outcome.Leapt = Time;
				Rise = Settings().Footballer.HopSpeed;
			}
			if (!Last.bLungeHeld && Intent.bLungeHeld && Outcome.Lunged < 0.0)
			{
				Outcome.Lunged = Time;
			}
			Last = Intent;

			const double Speed = Intent.bCloseControl ? Settings().Footballer.CloseControlSpeed : Intent.bSprint ? Settings().Footballer.SprintSpeed : Settings().Footballer.JogSpeed;
			View.Self.Feet += FVector(Intent.Move, 0.0) * Speed * (Intent.bStrikeHeld ? Settings().Footballer.ChargingSpeedScale : 1.0) * Frame;
			View.Self.Feet.Z += Rise * Frame;
			Rise = View.Self.Feet.Z > 0.0 ? Rise - Gravity * Frame : 0.0;
			View.Self.Feet.Z = FMath::Max(0.0, View.Self.Feet.Z);
			View.Self.bAirborne = View.Self.Feet.Z > 0.0;
			if (!View.Self.bAirborne)
			{
				const FVector Wanted = Intent.bCloseControl ? (Intent.AimPoint - View.Self.Feet).GetSafeNormal2D() : FVector(Intent.Move, 0.0);
				if (!Wanted.IsNearlyZero())
				{
					Facing = FMath::RInterpTo(Facing.Rotation(), Wanted.Rotation(), Frame, TurnRate).Vector();
				}
			}
			BallPhysics::Advance(View.Ball, Frame, View.BallTuning, Settings().Arena);
			View.Now += Frame;
		}
		return Outcome;
	}

	EThumbMove MainFor(const FBrainView& View)
	{
		FThumbPlay Thumbs;
		Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings());
		return Thumbs.GetMain();
	}

	EThumbMove SecondFor(const FBrainView& View)
	{
		FThumbPlay Thumbs;
		Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings());
		return Thumbs.GetSecond();
	}

	bool IsInTheGoal(const FVector& Aim, double Attack) const
	{
		const FArenaTuning& Arena = Settings().Arena;
		return FMath::IsNearlyEqual(Aim.X, Attack * Arena.HalfLength, 1.0) && FMath::Abs(Aim.Y) < Arena.GoalHalfWidth - 20.0 && Aim.Z > 0.0 && Aim.Z < Arena.GoalHeight - 20.0;
	}
END_DEFINE_SPEC(FThumbPlaySpec)

void FThumbPlaySpec::Define()
{
	Describe("the buttons", [this]()
	{
		It("shoot and do tricks on the ball", [this]()
		{
			TestTrue("shoot", MainFor(OnTheBall()) == EThumbMove::Shoot);
			TestTrue("trick", SecondFor(OnTheBall()) == EThumbMove::Trick);
		});

		It("tackle and jump when the rival has it", [this]()
		{
			TestTrue("tackle", MainFor(RivalOnTheBall(250.0)) == EThumbMove::Tackle);
			TestTrue("jump", SecondFor(RivalOnTheBall(250.0)) == EThumbMove::Jump);
		});

		It("smash a ball in the air, even one the rival put there", [this]()
		{
			TestTrue("mine", MainFor(Popped()) == EThumbMove::Smash);
			FBrainView Theirs = Popped();
			Theirs.Possession = EFootballTeam::Away;
			TestTrue("theirs", MainFor(Theirs) == EThumbMove::Smash);
		});

		It("save when a shot is on its way", [this]()
		{
			TestTrue("save", MainFor(ShotComing(120.0)) == EThumbMove::Save);
		});

		It("warn of a shot while the rival is still swinging back", [this]()
		{
			TestTrue("save", MainFor(AboutToShoot()) == EThumbMove::Save);
			FBrainView Close = AboutToShoot();
			Close.Self.Feet = Close.Ball.Position - FVector(200, 0, 0);
			TestTrue("close enough to stop it with a tackle", MainFor(Close) == EThumbMove::Tackle);
			FBrainView Miles = RivalOnTheBall(900.0);
			Miles.Rival.bWindingUp = true;
			TestTrue("too far from goal to worry", MainFor(Miles) == EThumbMove::Tackle);
		});

		It("go for a loose ball with whatever the nearer player would want", [this]()
		{
			FBrainView View = OnTheBall();
			View.Possession.Reset();
			View.Ball.Position = FVector(300, 0, 18);
			TestTrue("mine to hit", MainFor(View) == EThumbMove::Shoot);
			View.Rival.Feet = FVector(420, 0, 0);
			TestTrue("theirs to lose", MainFor(View) == EThumbMove::Tackle);
		});

		It("get ready to attack before a ball that is sure to come arrives", [this]()
		{
			TestTrue("shoot", MainFor(GivenAway()) == EThumbMove::Shoot);
			TestTrue("trick", SecondFor(GivenAway()) == EThumbMove::Trick);
		});

		It("leave the jump on until the ball is nearly there, and low enough", [this]()
		{
			FBrainView Far = GivenAway();
			Far.Rival.Feet = FVector(1400, 800, 0);
			Far.Ball.Position = FVector(-900, -300, 18);
			Far.Ball.Velocity = FVector::ZeroVector;
			TestTrue("theirs to go and hit", MainFor(Far) == EThumbMove::Shoot);
			TestTrue("a long run away", SecondFor(Far) == EThumbMove::Jump);
		});

		It("do not flicker over a ball that either could get to", [this]()
		{
			FBrainView Even = GivenAway();
			Even.Ball.Velocity = FVector::ZeroVector;
			Even.Rival.Feet = FVector(760, 0, 0);
			for (const FBrainView& Before : {OnTheBall(), RivalOnTheBall(300.0)})
			{
				FThumbPlay Thumbs;
				Thumbs.Think(Before, FThumbReading(), FVector2D::ZeroVector, Settings());
				const EThumbMove Was = Thumbs.GetMain();
				for (const double Nudge : {-30.0, 30.0, -20.0, 20.0})
				{
					FBrainView View = Even;
					View.Rival.Feet.X += Nudge;
					Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings());
					TestTrue("as it was", Thumbs.GetMain() == Was);
				}
			}
		});

		It("still save a shot that is coming straight at them", [this]()
		{
			TestTrue("save", MainFor(ShotComing(0.0)) == EThumbMove::Save);
		});

		It("do not mistake a hard ball going wide for a shot", [this]()
		{
			FBrainView Wide = ShotComing(0.0);
			Wide.Self.Feet = FVector(-1200, 600, 0);
			Wide.Ball.Velocity = FVector(-1300, 900, 0);
			TestTrue("no save", MainFor(Wide) != EThumbMove::Save);
		});

		It("do what they said a moment ago when pressed just as they change", [this]()
		{
			const auto Press = [this](const FBrainView& Before, const FBrainView& After, EThumbButton Button, double Late)
			{
				FThumbPlay Thumbs;
				FBrainView View = Before;
				Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings());
				View = After;
				View.Now += 1.0;
				Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings());
				View.Now += Late;
				Thumbs.Think(View, Holding(Button), FVector2D::ZeroVector, Settings());
				return Thumbs;
			};
			const double Grace = Settings().Touchscreen.Grace;
			TestTrue("no shot from somebody going in for a tackle", Press(RivalOnTheBall(300.0), GivenAway(), EThumbButton::Main, Grace * 0.5).GetMain() == EThumbMove::Tackle);
			TestTrue("a shot after that", Press(RivalOnTheBall(300.0), GivenAway(), EThumbButton::Main, Grace * 1.5).GetMain() == EThumbMove::Shoot);
			TestTrue("a jump", Press(RivalOnTheBall(300.0), GivenAway(), EThumbButton::Second, Grace * 0.5).GetSecond() == EThumbMove::Jump);
			TestTrue("a trick after that", Press(RivalOnTheBall(300.0), GivenAway(), EThumbButton::Second, Grace * 1.5).GetSecond() == EThumbMove::Trick);
			TestTrue("a shot at goal cannot wait", Press(RivalOnTheBall(300.0), ShotComing(120.0), EThumbButton::Main, Grace * 0.5).GetMain() == EThumbMove::Save);
		});

		It("do not change their minds while held", [this]()
		{
			FThumbPlay Thumbs;
			Thumbs.Think(OnTheBall(), Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings());
			Thumbs.Think(RivalOnTheBall(200.0), Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings());
			TestTrue("still a shot", Thumbs.GetMain() == EThumbMove::Shoot);
		});
	});

	Describe("shooting", [this]()
	{
		It("puts a tap in the goal, away from the rival", [this]()
		{
			for (const double RivalSide : {1.0, -1.0})
			{
				FBrainView View = OnTheBall();
				View.Self.Feet.X = 700.0;
				View.Ball.Position.X = 758.0;
				View.Rival.Feet = FVector(1300, 90.0 * RivalSide, 0);
				const FOutcome Shot = Play(View, EThumbButton::Main, Frame, 0.3);
				TestTrue("at once", Shot.Struck >= 0.0 && Shot.Struck < 0.05);
				TestTrue("on target", IsInTheGoal(Shot.Strike.AimPoint, 1.0));
				TestTrue("the open side", Shot.Strike.AimPoint.Y * RivalSide < -120.0);
			}
		});

		It("attacks the other end for the other team", [this]()
		{
			FBrainView View = OnTheBall();
			View.Team = EFootballTeam::Away;
			View.Possession = EFootballTeam::Away;
			View.Ball.Position.X = -58.0;
			View.Rival.Feet.X = -1300.0;
			TestTrue("on target", IsInTheGoal(Play(View, EThumbButton::Main, Frame, 0.3).Strike.AimPoint, -1.0));
		});

		It("charges for as long as it is held", [this]()
		{
			TestEqual("let go with the thumb", Play(OnTheBall(), EThumbButton::Main, 0.6, 1.0).Struck, 0.6, 0.05);
		});

		It("goes where the thumb slides, and stays there as it lifts", [this]()
		{
			const FVector Left = Play(OnTheBall(), EThumbButton::Main, 0.4, 1.0, FVector2D::ZeroVector, FVector2D(-1, 0)).Strike.AimPoint;
			const FVector RightAndUp = Play(OnTheBall(), EThumbButton::Main, 0.4, 1.0, FVector2D::ZeroVector, FVector2D(1, 1)).Strike.AimPoint;
			TestTrue("left", IsInTheGoal(Left, 1.0) && Left.Y < -140.0);
			TestTrue("right", IsInTheGoal(RightAndUp, 1.0) && RightAndUp.Y > 140.0);
			TestTrue("higher", RightAndUp.Z > Left.Z + 50.0);
		});

		It("is easier to save from a long way out", [this]()
		{
			FBrainView Near = OnTheBall();
			Near.Self.Feet.X = 700.0;
			Near.Ball.Position.X = 758.0;
			FBrainView Far = OnTheBall();
			Far.Self.Feet.X = -900.0;
			Far.Ball.Position.X = -842.0;
			const double NearWidth = FMath::Abs(Play(Near, EThumbButton::Main, Frame, 0.3).Strike.AimPoint.Y);
			const double FarWidth = FMath::Abs(Play(Far, EThumbButton::Main, Frame, 0.3).Strike.AimPoint.Y);
			TestTrue("nearer the middle", FarWidth < NearWidth * 0.7);
		});

		It("goes over a rival standing in front", [this]()
		{
			FBrainView View = OnTheBall();
			View.Rival.Feet = FVector(200, 0, 0);
			TestTrue("high", Play(View, EThumbButton::Main, Frame, 0.3).Strike.AimPoint.Z > 150.0);
		});

		It("waits for a ball that is on its way", [this]()
		{
			FBrainView View = OnTheBall();
			View.Ball.Position = FVector(450, 0, 18);
			View.Ball.Velocity = FVector(-500, 0, 0);
			const FOutcome Shot = Play(View, EThumbButton::Main, Frame, 1.0);
			TestTrue("struck", Shot.Struck > 0.1);
			TestTrue("when it arrived", FVector::Dist2D(Shot.Ball, Shot.Feet) < Settings().Footballer.StrikeReach * 1.2);
		});

		It("does not wait for ever", [this]()
		{
			FBrainView View = OnTheBall();
			View.Ball.Position = FVector(1400, 800, 18);
			View.Rival.Feet = FVector(-1300, -700, 0);
			TestTrue("gave up", Play(View, EThumbButton::Main, Frame, 2.0).Struck > 0.0);
		});

		It("never wobbles off target because the thumb was pulling back", [this]()
		{
			const FOutcome Shot = Play(OnTheBall(), EThumbButton::Main, 0.3, 1.0, FVector2D(-1, 0));
			TestTrue("not away from goal", Shot.Struck > 0.0 && Shot.Strike.Move.X > -0.3);
		});
	});

	Describe("smashing", [this]()
	{
		It("leaps, meets the ball in the air and sends it at the goal, all from one tap", [this]()
		{
			const FOutcome Smash = Play(Popped(), EThumbButton::Main, Frame, 2.0);
			TestTrue("leapt", Smash.Leapt > 0.0);
			TestTrue("then struck", Smash.Struck > Smash.Leapt);
			TestTrue("off the ground", Smash.Feet.Z > 20.0);
			const FVector Middle = Smash.Feet + FVector(0, 0, Settings().Footballer.BodyHeight * 0.5);
			TestTrue("within reach", FVector::Dist(Smash.Ball, Middle) < Settings().Footballer.AirReach);
			TestTrue("on target", IsInTheGoal(Smash.Strike.AimPoint, 1.0));
		});

		It("turns round for a bicycle kick when there is time", [this]()
		{
			const FOutcome Smash = Play(Popped(), EThumbButton::Main, Frame, 2.0);
			TestTrue("back to goal", Smash.Struck > 0.0 && Smash.Facing.X < -0.5);
		});

		It("runs on to one that is dropping further away", [this]()
		{
			FBrainView View = Popped();
			View.Ball.Velocity = BallPhysics::SolveLaunch(View.Ball, FVector(620, 60, 18), Settings().Touch.FlickHighTime, View.BallTuning);
			const FOutcome Smash = Play(View, EThumbButton::Main, Frame, 2.0);
			TestTrue("struck", Smash.Struck > 0.0);
			TestTrue("in the air", Smash.Feet.Z > 20.0);
			TestTrue("within reach", FVector::Dist(Smash.Ball, Smash.Feet + FVector(0, 0, 75)) < Settings().Footballer.AirReach);
		});

		It("goes round a rival in the way", [this]()
		{
			FBrainView View = Popped();
			View.Ball.Velocity = BallPhysics::SolveLaunch(View.Ball, FVector(440, 0, 18), Settings().Touch.FlickHighTime, View.BallTuning);
			View.Rival.Feet = FVector(150, 0, 0);
			FThumbPlay Thumbs;
			Thumbs.Think(View, Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings());
			const FVector2D Move = Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings()).Move;
			TestTrue("to one side", FMath::Abs(Move.Y) > 0.4 && Move.X > 0.0);
		});

		It("gives up if somebody else gets there first", [this]()
		{
			FBrainView View = Popped();
			FThumbPlay Thumbs;
			Thumbs.Think(View, Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings());
			TestTrue("on its way", Thumbs.IsSmashing());
			View.Ball.Position = FVector(900, 0, 18);
			View.Ball.Velocity = FVector::ZeroVector;
			View.Now += Frame;
			Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings());
			TestFalse("dropped", Thumbs.IsSmashing());
		});

		It("leaves a ball on the ground, or miles away, alone", [this]()
		{
			TestFalse("on the ground", FThumbPlay::FindSmash(OnTheBall(), Settings()).IsSet());
			FBrainView Frozen = OnTheBall();
			Frozen.Ball.Position.Z = 170.0;
			Frozen.Ball.bIced = true;
			TestFalse("in a block of ice", FThumbPlay::FindSmash(Frozen, Settings()).IsSet());
			FBrainView Far = Popped();
			Far.Self.Feet = FVector(-1400, 800, 0);
			TestFalse("too far", FThumbPlay::FindSmash(Far, Settings()).IsSet());
		});
	});

	Describe("defending", [this]()
	{
		It("slides straight in from close range", [this]()
		{
			const FOutcome Tackle = Play(RivalOnTheBall(220.0), EThumbButton::Main, Frame, 0.5);
			TestTrue("at once", Tackle.Lunged >= 0.0 && Tackle.Lunged < 0.05);
		});

		It("goes round to the side the ball is on for as long as the button is held", [this]()
		{
			// Running away with it at half pace, right in the way.
			FBrainView View = RivalOnTheBall(200.0);
			View.Rival.Feet = FVector(130, 0, 0);
			View.Rival.Velocity = View.Ball.Velocity = FVector(465, 0, 0);
			TestTrue("shielded", View.IsShielded());

			FThumbPlay Thumbs;
			double Lunged = -1.0;
			for (double Time = 0.0; Time < 2.0 && Lunged < 0.0; Time += Frame, View.Now += Frame)
			{
				const FFootballerIntent Intent = Thumbs.Think(View, Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings());
				if (Intent.bLungeHeld)
				{
					Lunged = Time;
					TestFalse("a clean way in", View.IsShielded());
				}
				View.Self.Feet += FVector(Intent.Move, 0.0) * Settings().Footballer.SprintSpeed * Frame;
				View.Rival.Feet += View.Rival.Velocity * Frame;
				View.Ball.Position += View.Ball.Velocity * Frame;
			}
			TestTrue("before long", Lunged > 0.0 && Lunged < 1.0);
		});

		It("goes straight through them on a tap", [this]()
		{
			FBrainView View = RivalOnTheBall(200.0);
			View.Rival.Feet = FVector(130, 0, 0);
			const FOutcome Tackle = Play(View, EThumbButton::Main, Frame, 0.5);
			TestTrue("at once", Tackle.Lunged >= 0.0 && Tackle.Lunged < 0.05);
		});

		It("knocks the ball out wide, away from the rival, not straight into an empty net", [this]()
		{
			FThumbPlay Thumbs;
			for (const double RivalSide : {1.0, -1.0})
			{
				FBrainView View = RivalOnTheBall(150.0);
				View.Rival.Feet.Y = 40.0 * RivalSide;
				View.Self.bBusy = true;
				const FVector Way = (Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings()).AimPoint - View.Ball.Position).GetSafeNormal2D();
				TestTrue("forward", Way.X > 0.5);
				TestTrue("and away from them", Way.Y * RivalSide < -0.5);
			}
		});

		It("runs in first when it is too far to slide", [this]()
		{
			const FOutcome Tackle = Play(RivalOnTheBall(700.0), EThumbButton::Main, 2.0, 1.5);
			TestTrue("later", Tackle.Lunged > 0.2);
		});

		It("does not throw itself at nothing", [this]()
		{
			TestTrue("stayed up", Play(RivalOnTheBall(1400.0), EThumbButton::Main, Frame, 1.5).Lunged < 0.0);
		});

		It("does not go to ground when it is too tired to get up", [this]()
		{
			FBrainView View = RivalOnTheBall(220.0);
			View.Self.Stamina = Settings().Footballer.LungeCost - 5.0;
			TestFalse("says so", FThumbPlay::CanLunge(View.Self, Settings()));
			TestTrue("stayed up", Play(View, EThumbButton::Main, 0.5, 1.0).Lunged < 0.0);
		});

		It("waits for a frozen ball to thaw before going to ground", [this]()
		{
			FThumbPlay Thumbs;
			FBrainView View = RivalOnTheBall(120.0);
			View.Ball.bIced = true;
			for (double Time = 0.0; Time < 1.0; Time += Frame, View.Now += Frame)
			{
				TestFalse("not yet", Thumbs.Think(View, Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings()).bLungeHeld);
			}
			View.Ball.bIced = false;
			TestTrue("now", Thumbs.Think(View, Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings()).bLungeHeld);
		});

		It("runs the right way for somebody dizzy, but leaves the stick for them to work out", [this]()
		{
			FThumbPlay Thumbs;
			FBrainView View = RivalOnTheBall(700.0);
			View.Self.bDizzy = true;
			const FVector2D Stick(0.0, 1.0);
			TestTrue("their own run", Thumbs.Think(View, FThumbReading(), Stick, Settings()).Move.Y > 0.9);
			TestTrue("a chase, which their legs turn round", Thumbs.Think(View, Holding(EThumbButton::Main), Stick, Settings()).Move.X < -0.9);
		});

		It("dives for a shot in time to reach it", [this]()
		{
			const FOutcome Dive = Play(ShotComing(160.0), EThumbButton::Main, Frame, 0.8);
			TestTrue("dived", Dive.Lunged >= 0.0 && Dive.Lunged < 0.5);
		});

		It("gets in front of the goal for a shot that is coming, and dives once it is hit", [this]()
		{
			FThumbPlay Thumbs;
			FBrainView View = AboutToShoot();
			FFootballerIntent Intent = Thumbs.Think(View, Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings());
			TestTrue("back toward the middle", Intent.Move.Y < -0.5);
			for (double Time = 0.0; Time < 0.5; Time += Frame, View.Now += Frame)
			{
				Intent = Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings());
				TestFalse("not yet", Intent.bLungeHeld);
			}
			View.Self.Feet = FVector(-1300, 0, 0);
			View.Rival.bWindingUp = false;
			View.Ball.Velocity = FVector(-2000, 350, 250);
			TestTrue("now", Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings()).bLungeHeld);
		});
	});

	Describe("flicks", [this]()
	{
		/** Where the ball is flicked to by keeping hold of the small button. */
		const auto Flick = [this](const FBrainView& Start) -> TOptional<FVector>
		{
			FThumbPlay Thumbs;
			FBrainView View = Start;
			bool bHeld = false;
			for (double Time = 0.0; Time < 1.0; Time += Frame, View.Now += Frame)
			{
				const FFootballerIntent Intent = Thumbs.Think(View, Holding(EThumbButton::Second), FVector2D::ZeroVector, Settings());
				if (bHeld && Intent.Skill == ESkill::None)
				{
					return Intent.AimPoint;
				}
				bHeld = Intent.Skill == ESkill::Flick;
			}
			return {};
		};

		It("pops the ball up just in front", [this, Flick]()
		{
			const TOptional<FVector> At = Flick(OnTheBall());
			TestTrue("flicked", At.IsSet());
			TestTrue("a little way ahead", At.IsSet() && At->X > 100.0 && At->X < 350.0 && FMath::Abs(At->Y) < 60.0);
		});

		It("goes over a rival in the way and lands behind them", [this, Flick]()
		{
			FBrainView View = OnTheBall();
			View.Rival.Feet = FVector(380, 0, 0);
			const TOptional<FVector> At = Flick(View);
			TestTrue("beyond them", At.IsSet() && At->X > View.Rival.Feet.X + 120.0);
		});

		It("keeps it on the pitch", [this, Flick]()
		{
			FBrainView View = OnTheBall();
			View.Self.Feet = FVector(1380, 0, 0);
			View.Self.Velocity = FVector(900, 0, 0);
			View.Ball.Position = FVector(1430, 0, 18);
			const TOptional<FVector> At = Flick(View);
			TestTrue("short of the line", At.IsSet() && At->X < Settings().Arena.HalfLength - 50.0);
		});

		It("sets up a smash", [this, Flick]()
		{
			FBrainView View = OnTheBall();
			const TOptional<FVector> At = Flick(View);
			if (TestTrue("flicked", At.IsSet()))
			{
				View.Ball.Velocity = BallPhysics::SolveLaunch(View.Ball, FVector(At->X, At->Y, 18.0), Settings().Touch.FlickHighTime, View.BallTuning);
				TestTrue("smash", MainFor(View) == EThumbMove::Smash);
			}
		});
	});

	Describe("tricks", [this]()
	{
		const FVector2D Forward(1.0, 0.0);
		const FVector2D Back(-1.0, 0.0);

		const auto FaceToFace = [this]()
		{
			FBrainView View = OnTheBall();
			View.Rival.Feet = FVector(200, 0, 0);
			return View;
		};

		/** Taps the small button, and says what it asked for. */
		const auto Tap = [this](FThumbPlay& Thumbs, FBrainView& View, const FVector2D& Stick)
		{
			const FFootballerIntent Intent = Thumbs.Think(View, Holding(EThumbButton::Second), Stick, Settings());
			for (int32 Later = 0; Later < 30; ++Later)
			{
				View.Now += Frame;
				Thumbs.Think(View, FThumbReading(), Stick, Settings());
			}
			return Intent;
		};

		It("always offers a proper one, wherever the rival is", [this, Forward, FaceToFace, Tap]()
		{
			FBrainView Chased = OnTheBall();
			Chased.Rival.Feet = FVector(-200, 0, 0);
			for (FBrainView View : {OnTheBall(), FaceToFace(), Chased})
			{
				FThumbPlay Thumbs;
				for (int32 Time = 0; Time < 4; ++Time)
				{
					Thumbs.Think(View, FThumbReading(), Forward, Settings());
					TestTrue("on the button", Skills::IsGroundMove(Thumbs.GetTrick()));
					TestTrue("and when it is tapped", Skills::IsGroundMove(Tap(Thumbs, View, Forward).Skill));
				}
			}
		});

		It("waits for a ball that is on its way", [this, Back]()
		{
			FThumbPlay Thumbs;
			FBrainView View = GivenAway();
			Thumbs.Think(View, FThumbReading(), Back, Settings());
			const ESkill Promised = Thumbs.GetTrick();
			for (int32 Frames = 0; Frames < 12; ++Frames)
			{
				View.Now += Frame;
				BallPhysics::Advance(View.Ball, Frame, View.BallTuning, View.Arena);
				const FFootballerIntent Intent = Thumbs.Think(View, Frames < 3 ? Holding(EThumbButton::Second) : FThumbReading(), Back, Settings());
				TestEqual("not yet", Intent.Skill, ESkill::None);
				TestTrue("lets it come, as it would be too fast to trap at a run", Intent.Move.Size() < 0.1);
				TestTrue("the button says so", Thumbs.GetSecond() == EThumbMove::Trick);
			}
			View.Self.bDribbling = true;
			View.Possession = EFootballTeam::Home;
			View.Ball.Position = FVector(58, 0, 18);
			const FFootballerIntent Intent = Thumbs.Think(View, FThumbReading(), Back, Settings());
			TestEqual("now", Intent.Skill, Promised);
			TestTrue("the way the stick points by then", Intent.Move.X < -0.9);
			View.Now += Frame;
			TestEqual("once", Thumbs.Think(View, FThumbReading(), Back, Settings()).Skill, ESkill::None);
		});

		It("goes to a ball that will not get to them by itself", [this, Back]()
		{
			const auto Way = [this, Back](const FVector& Ball, const FVector& Velocity)
			{
				FThumbPlay Thumbs;
				FBrainView View = GivenAway();
				View.Ball.Position = Ball;
				View.Ball.Velocity = Velocity;
				Thumbs.Think(View, FThumbReading(), Back, Settings());
				View.Now += 1.0;
				return Thumbs.Think(View, Holding(EThumbButton::Second), Back, Settings()).Move;
			};
			TestTrue("one lying still", Way(FVector(250, 0, 18), FVector::ZeroVector).X > 0.9);
			TestTrue("one going past", Way(FVector(250, 150, 18), FVector(-700, 0, 0)).Y > 0.9);
		});

		It("forgets about it if a rival gets there after all", [this, Forward]()
		{
			FThumbPlay Thumbs;
			FBrainView View = GivenAway();
			Thumbs.Think(View, FThumbReading(), Forward, Settings());
			View.Now += 1.0;
			Thumbs.Think(View, Holding(EThumbButton::Second), Forward, Settings());
			for (const FBrainView& Later : {RivalOnTheBall(200.0), OnTheBall()})
			{
				const double Now = View.Now + Frame;
				View = Later;
				View.Now = Now;
				TestEqual("no trick", Thumbs.Think(View, FThumbReading(), Forward, Settings()).Skill, ESkill::None);
			}
		});

		It("lifts the ball only if the button is still held once the trick is over", [this, Forward]()
		{
			const auto Flicks = [this, Forward](double HoldTime)
			{
				FThumbPlay Thumbs;
				FBrainView View = OnTheBall();
				double FlickedAt = -1.0;
				for (double Time = 0.0; Time < 1.5; Time += Frame, View.Now += Frame)
				{
					const FThumbReading Reading = Time < HoldTime ? Holding(EThumbButton::Second) : FThumbReading();
					if (Thumbs.Think(View, Reading, Forward, Settings()).Skill == ESkill::Flick && FlickedAt < 0.0)
					{
						FlickedAt = Time;
					}
				}
				return FlickedAt;
			};
			TestTrue("not for a slow tap", Flicks(0.4) < 0.0);
			TestTrue("after the longest of them", Flicks(1.4) > Settings().Skills.RouletteTime);
		});

		It("does what the button said it would, once", [this, Forward, FaceToFace]()
		{
			FThumbPlay Thumbs;
			FBrainView View = FaceToFace();
			Thumbs.Think(View, FThumbReading(), Forward, Settings());
			const ESkill Promised = Thumbs.GetTrick();
			const FFootballerIntent Intent = Thumbs.Think(View, Holding(EThumbButton::Second), Forward, Settings());
			TestEqual("that trick", Intent.Skill, Promised);
			TestTrue("toward the goal", Intent.Move.X > 0.9);
			for (int32 Later = 0; Later < 24; ++Later)
			{
				View.Now += Frame;
				TestEqual("no more until the next press", Thumbs.Think(View, Holding(EThumbButton::Second), Forward, Settings()).Skill, ESkill::None);
			}
		});

		It("has a different one for them every time", [this, Forward, FaceToFace, Tap]()
		{
			FThumbPlay Thumbs;
			FBrainView View = FaceToFace();
			TSet<ESkill> Seen;
			for (int32 Time = 0; Time < 3; ++Time)
			{
				Seen.Add(Tap(Thumbs, View, Forward).Skill);
			}
			TestEqual("three in a row", Seen.Num(), 3);
		});

		It("goes the way the stick points, and toward goal if it is let go", [this, FaceToFace, Tap]()
		{
			FBrainView View = FaceToFace();
			FThumbPlay Thumbs;
			TestTrue("to the side", Tap(Thumbs, View, FVector2D(0, 1)).Move.Y > 0.9);
			TestTrue("toward goal", Tap(Thumbs, View, FVector2D::ZeroVector).Move.X > 0.9);
		});

		It("drags the ball back when they pull away", [this, Back, FaceToFace, Tap]()
		{
			FBrainView View = FaceToFace();
			FThumbPlay Thumbs;
			const FFootballerIntent Intent = Tap(Thumbs, View, Back);
			TestEqual("drag-back", Intent.Skill, ESkill::DragBack);
			TestTrue("that way", Intent.Move.X < -0.9);
		});

		It("pulls out of a shot that is being held, and does not take it after all", [this, Forward]()
		{
			FThumbPlay Thumbs;
			FBrainView View = OnTheBall();
			FThumbReading Both = Holding(EThumbButton::Main);
			TestTrue("winding up", Thumbs.Think(View, Both, Forward, Settings()).bStrikeHeld);
			Thumbs.Think(View, Both, Forward, Settings());
			TestEqual("the button says so", Thumbs.GetTrick(), ESkill::FakeShot);

			Both.Hold(EThumbButton::Second);
			TestEqual("fakes", Thumbs.Think(View, Both, Forward, Settings()).Skill, ESkill::FakeShot);
			for (int32 Later = 0; Later < 30; ++Later)
			{
				View.Now += Frame;
				TestFalse("no shot", Thumbs.Think(View, Both, Forward, Settings()).bStrikeHeld);
			}
		});
	});

	It("jumps for as long as the button is held, so a big jump can be charged", [this]()
	{
		FThumbPlay Thumbs;
		const FBrainView View = RivalOnTheBall(500.0);
		TestTrue("pressed", Thumbs.Think(View, Holding(EThumbButton::Second), FVector2D::ZeroVector, Settings()).bJumpHeld);
		TestTrue("held", Thumbs.Think(View, Holding(EThumbButton::Second), FVector2D::ZeroVector, Settings()).bJumpHeld);
		TestFalse("let go", Thumbs.Think(View, FThumbReading(), FVector2D::ZeroVector, Settings()).bJumpHeld);
	});

	Describe("running", [this]()
	{
		const auto Run = [this](const FBrainView& View, const FVector2D& Stick)
		{
			FThumbPlay Thumbs;
			return Thumbs.Think(View, FThumbReading(), Stick, Settings()).Move;
		};

		It("bends toward a loose ball it is nearly pointing at", [this, Run]()
		{
			FBrainView View = OnTheBall();
			View.Possession.Reset();
			View.Ball.Position = FVector(400, 150, 18);
			const FVector2D Move = Run(View, FVector2D(1, 0));
			TestTrue("toward it", Move.Y > 0.1);
			TestTrue("just as fast", FMath::IsNearlyEqual(Move.Size(), 1.0, 0.01));
		});

		It("bends toward a power-up", [this, Run]()
		{
			FBrainView View = OnTheBall();
			View.PowerUp = FVector(250, -90, 0);
			TestTrue("toward it", Run(View, FVector2D(1, 0)).Y < -0.1);
		});

		It("goes exactly where it is told otherwise", [this, Run]()
		{
			FBrainView View = OnTheBall();
			View.Possession.Reset();
			View.Ball.Position = FVector(400, 150, 18);
			TestTrue("away", Run(View, FVector2D(-1, 0)).Equals(FVector2D(-1, 0), 0.001));
			TestTrue("nowhere", Run(View, FVector2D::ZeroVector).IsZero());
		});
	});

	Describe("passing", [this]()
	{
		const auto WithMate = [this]()
		{
			FBrainView View = OnTheBall();
			View.Arena = Settings().GetArena(EMatchMode::TwoVsTwo);
			View.Mates.AddDefaulted_GetRef().Feet = FVector(500, 600, 0);
			View.Mates[0].Seat = 2;
			View.OtherRivals.AddDefaulted_GetRef().Feet = FVector(900, -300, 0);
			return View;
		};

		It("plays it for as long as the button is held, and does nothing in a 1v1", [this, WithMate]()
		{
			FThumbPlay Thumbs;
			TestTrue("passes", Thumbs.Think(WithMate(), Holding(EThumbButton::Pass), FVector2D::ZeroVector, Settings()).bPassHeld);
			FBrainView Tutorial = OnTheBall();
			Tutorial.bPassSpot = true;
			TestTrue("to a spot in the tutorial", Thumbs.Think(Tutorial, Holding(EThumbButton::Pass), FVector2D::ZeroVector, Settings()).bPassHeld);
			TestFalse("nobody to pass to", Thumbs.Think(OnTheBall(), Holding(EThumbButton::Pass), FVector2D::ZeroVector, Settings()).bPassHeld);
		});

		It("offers what the tutorial is about, with no rival to call for it", [this]()
		{
			FBrainView Drill = OnTheBall();
			Drill.Drill = EDrill::Tackle;
			FThumbPlay Thumbs;
			const FFootballerIntent Intent = Thumbs.Think(Drill, Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings());
			TestTrue("tackle", Thumbs.GetMain() == EThumbMove::Tackle);
			TestTrue("goes in", Intent.bLungeHeld);

			Drill.Drill = EDrill::Jump;
			Thumbs.Reset();
			TestTrue("jumps", Thumbs.Think(Drill, Holding(EThumbButton::Second), FVector2D::ZeroVector, Settings()).bJumpHeld);
			TestTrue("jump", Thumbs.GetSecond() == EThumbMove::Jump);
		});

		It("pulls out of a shot that is being held", [this, WithMate]()
		{
			FThumbPlay Thumbs;
			TestTrue("winding up", Thumbs.Think(WithMate(), Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings()).bStrikeHeld);
			FThumbReading Both = Holding(EThumbButton::Main);
			Both.Hold(EThumbButton::Pass);
			const FFootballerIntent Intent = Thumbs.Think(WithMate(), Both, FVector2D::ZeroVector, Settings());
			TestTrue("passes", Intent.bPassHeld);
			TestFalse("no shot", Intent.bStrikeHeld);
		});

		It("gets out of the way of a teammate who has the ball", [this, WithMate]()
		{
			FBrainView View = WithMate();
			View.Self.Feet = FVector(-400, 500, 0);
			View.Ball.Position = FVector(-100, 500, 18);
			View.Mates[0].Feet = FVector(-60, 500, 0);
			FThumbPlay Thumbs;
			const FVector2D Way(FVector2D(1.0, 0.18).GetSafeNormal());
			TestTrue("goes where the thumb says, not to the ball", Thumbs.Think(View, FThumbReading(), Way, Settings()).Move.Equals(Way, 0.001));
			TestTrue("and gets ready to shoot, not to tackle them", Thumbs.GetMain() == EThumbMove::Shoot);
		});
	});

	It("does nothing while they are on the floor, and carries on when they are up", [this]()
	{
		FThumbPlay Thumbs;
		FBrainView View = OnTheBall();
		View.Self.bBusy = true;
		TestFalse("down", Thumbs.Think(View, Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings()).bStrikeHeld);
		View.Self.bBusy = false;
		TestTrue("up, with the thumb still there", Thumbs.Think(View, Holding(EThumbButton::Main), FVector2D::ZeroVector, Settings()).bStrikeHeld);
	});

	It("is given a kinder set of numbers", [this]()
	{
		const FFootballerTuning Easy = Settings().Easy.Apply(Settings().Footballer);
		TestEqual("never out of breath", Easy.SprintDrain, 0.f);
		TestTrue("a stickier ball", Easy.SprintDribbleGrip > Settings().Footballer.SprintDribbleGrip);
		TestTrue("longer legs", Easy.StrikeReach > Settings().Footballer.StrikeReach && Easy.SlideReach > Settings().Footballer.SlideReach);
		TestEqual("no faster than the rival", Easy.SprintSpeed, Settings().Footballer.SprintSpeed);
		TestTrue("shots that can be saved", Settings().Easy.Apply(Settings().Touch).MaxShotSpeed < Settings().Touch.MaxShotSpeed);
		TestTrue("a slower rival", Settings().Easy.Rival.ReactionTime > Settings().Opponent.ReactionTime);
	});
}

#endif
