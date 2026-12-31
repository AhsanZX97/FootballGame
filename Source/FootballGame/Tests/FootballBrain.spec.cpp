#include "AI/FootballBrain.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFootballBrainSpec, "JustFootball.Brain",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	/** An Away player (defends +X, attacks -X) with the rival far away and the ball at rest in the middle. */
	FBrainView OpenPlay() const
	{
		FBrainView View;
		View.Team = EFootballTeam::Away;
		View.Self.Feet = FVector(600, 0, 0);
		View.Rival.Feet = FVector(-1300, 600, 0);
		View.Ball.Position = FVector(0, 0, 18);
		return View;
	}

	/** The same with an Away teammate behind it to the right, and another rival a long way off. */
	FBrainView AsAPair() const
	{
		FBrainView View = OpenPlay();
		View.Arena = UJustFootballSettings::Get().GetArena(EMatchMode::TwoVsTwo);
		View.Self.Seat = 1;
		View.Mates.AddDefaulted_GetRef().Feet = FVector(1200, 700, 0);
		View.Mates[0].Seat = 3;
		View.OtherRivals.AddDefaulted_GetRef().Feet = FVector(-1500, -700, 0);
		return View;
	}

	/** What the other one of the pair sees. */
	static FBrainView Swapped(FBrainView View)
	{
		Swap(View.Self, View.Mates[0]);
		return View;
	}

	/** Runs the brain for a while on a frozen view and reports whether it ever held the given control. */
	bool EverDoes(FBrainView View, double Seconds, TFunctionRef<bool(const FFootballerIntent&)> Predicate) const
	{
		FFootballBrain Brain(3);
		for (double Time = 0.0; Time < Seconds; Time += 1.0 / 60.0)
		{
			View.Now = Time;
			if (Predicate(Brain.Think(View, UJustFootballSettings::Get())))
			{
				return true;
			}
		}
		return false;
	}
END_DEFINE_SPEC(FFootballBrainSpec)

void FFootballBrainSpec::Define()
{
	It("runs toward a loose ball", [this]()
	{
		FFootballBrain Brain(1);
		const FFootballerIntent Intent = Brain.Think(OpenPlay(), UJustFootballSettings::Get());
		TestTrue("moves toward it", Intent.Move.X < -0.5);
	});

	It("shoots at the rival's goal when it has a clear sight of it", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(-800, 0, 0);
		View.Ball.Position = FVector(-860, 0, 18);
		View.Possession = EFootballTeam::Away;
		TestTrue("charges a shot at goal", EverDoes(View, 3.0, [](const FFootballerIntent& Intent)
		{
			return Intent.bStrikeHeld && Intent.AimPoint.X < -1400.0;
		}));
	});

	It("plants its feet to strike, so it never curls a shot by accident", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(-800, 0, 0);
		View.Ball.Position = FVector(-860, 0, 18);
		View.Possession = EFootballTeam::Away;

		FFootballBrain Brain(3);
		bool bWasHeld = false;
		bool bReleased = false;
		for (double Time = 0.0; Time < 3.0 && !bReleased; Time += 1.0 / 60.0)
		{
			View.Now = Time;
			const FFootballerIntent Intent = Brain.Think(View, UJustFootballSettings::Get());
			if (bWasHeld && !Intent.bStrikeHeld)
			{
				bReleased = true;
				TestTrue("standing still on release", Intent.Move.IsNearlyZero());
			}
			bWasHeld = Intent.bStrikeHeld;
		}
		TestTrue("took the shot", bReleased);
	});

	It("can be told to stand over the ball for the whole of its swing, as thumbs have to", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(-800, 0, 0);
		View.Self.bDribbling = true;
		View.Ball.Position = FVector(-860, 0, 18);
		View.Possession = EFootballTeam::Away;
		const auto RunsAndSwings = [](const FFootballerIntent& Intent) { return Intent.bStrikeHeld && !Intent.Move.IsNearlyZero(); };
		TestTrue("on the run usually", EverDoes(View, 3.0, RunsAndSwings));
		View.Skill.bPlants = true;
		TestFalse("not any more", EverDoes(View, 3.0, RunsAndSwings));
		TestTrue("but it still shoots", EverDoes(View, 3.0, [](const FFootballerIntent& Intent) { return Intent.bStrikeHeld; }));

		// One that is still dropping has to be run to.
		View.Self.bDribbling = false;
		View.Ball.Position = FVector(-960, 0, 170);
		View.Ball.Velocity = FVector(0, 0, -100);
		TestTrue("a volley is hit on the move", EverDoes(View, 1.0, RunsAndSwings));
	});

	It("lunges to stop a shot it cannot reach on foot", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(1350, -150, 0);
		View.Ball.Position = FVector(700, 100, 60);
		View.Ball.Velocity = FVector(2200, 100, 150);
		View.Possession = EFootballTeam::Home;
		TestTrue("lunges", EverDoes(View, 0.5, [](const FFootballerIntent& Intent) { return Intent.bLungeHeld; }));
	});

	It("is slower to a shot when it is not much of a player", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(1350, -150, 0);
		View.Ball.Position = FVector(700, 100, 60);
		View.Ball.Velocity = FVector(2200, 100, 150);
		View.Possession = EFootballTeam::Home;
		View.Skill.ReactionTime = 0.6f;
		TestFalse("still thinking", EverDoes(View, 0.5, [](const FFootballerIntent& Intent) { return Intent.bLungeHeld; }));
	});

	It("can be told to stand closer to somebody with the ball", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(450, 0, 0);
		View.Rival.Feet = FVector(-60, 0, 0);
		View.Possession = EFootballTeam::Home;
		const auto ClosesIn = [](const FFootballerIntent& Intent) { return Intent.Move.X < -0.5; };
		TestFalse("near enough usually", EverDoes(View, 0.5, ClosesIn));
		View.Skill.StandOff = 0.5f;
		TestTrue("goes in", EverDoes(View, 0.5, ClosesIn));
	});

	It("can be told to drop back to its goal when the rival shapes to shoot from a distance", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(300, 0, 0);
		View.Rival.Feet = FVector(-260, 0, 0);
		View.Rival.Velocity = FVector(600, 0, 0);
		View.Rival.bWindingUp = true;
		View.Ball.Position = FVector(-200, 0, 18);
		View.Possession = EFootballTeam::Home;
		View.Skill.bGuardsGoal = true;
		const auto DropsBack = [](const FFootballerIntent& Intent) { return Intent.Move.X > 0.9 && Intent.bSprint; };
		TestTrue("back to goal", EverDoes(View, 0.1, DropsBack));
		View.Rival.bWindingUp = false;
		TestFalse("not while they only run with it", EverDoes(View, 0.1, DropsBack));
		View.Ball.Position.Z = 200.0;
		TestTrue("a ball in the air is a warning too", EverDoes(View, 0.1, DropsBack));
	});

	It("can be told to knock tackles, saves and pokes out to the side the rival is not on", [this]()
	{
		for (const double RivalSide : {1.0, -1.0})
		{
			const auto GoesWide = [RivalSide](const FFootballerIntent& Intent)
			{
				return Intent.AimPoint.X < -200.0 && Intent.AimPoint.Y * RivalSide < -200.0;
			};
			FBrainView Sliding = OpenPlay();
			Sliding.Self.bBusy = true;
			Sliding.Self.Feet = FVector(120, 0, 0);
			Sliding.Rival.Feet = FVector(-60, 40.0 * RivalSide, 0);
			Sliding.Possession = EFootballTeam::Home;
			FBrainView Poking = Sliding;
			Poking.Self.bBusy = false;
			const auto PokesWide = [GoesWide](const FFootballerIntent& Intent) { return Intent.bStrikeHeld && GoesWide(Intent); };

			TestFalse("straight on otherwise", EverDoes(Sliding, 0.5, GoesWide) || EverDoes(Poking, 1.0, PokesWide));
			Sliding.Skill.bClearsWide = Poking.Skill.bClearsWide = true;
			TestTrue("sliding", EverDoes(Sliding, 0.5, GoesWide));
			TestTrue("poking", EverDoes(Poking, 1.0, PokesWide));
		}
	});

	It("runs after a slow ball rolling at its goal from far out, rather than waiting to save it", [this]()
	{
		// It will be past by the time they get across.
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(300, 500, 0);
		View.Rival.Feet = FVector(-500, 0, 0);
		View.Ball.Position = FVector(150, 0, 18);
		View.Ball.Velocity = FVector(1050, 0, 0);
		View.Possession = EFootballTeam::Home;
		TestTrue("goes with it", EverDoes(View, 0.6, [](const FFootballerIntent& Intent) { return Intent.Move.X > 0.5; }));
		TestFalse("does not only step across", EverDoes(View, 0.6, [](const FFootballerIntent& Intent) { return Intent.Move.X == 0.0 && Intent.Move.Y != 0.0; }));
	});

	It("is quicker to a shot it was set for", [this]()
	{
		// Seconds until it dives, having first watched the rival wind up from this far in front of its goal.
		const auto DivesAfter = [this](double OffTheLine)
		{
			FFootballBrain Brain(3);
			FBrainView View = OpenPlay();
			View.Skill = UJustFootballSettings::Get().Easy.Rival;
			View.Self.Feet = FVector(1500.0 - OffTheLine, 0, 0);
			View.Rival.Feet = FVector(240, 0, 0);
			View.Rival.bWindingUp = true;
			View.Ball.Position = FVector(300, 0, 18);
			View.Possession = EFootballTeam::Home;
			Brain.Think(View, UJustFootballSettings::Get());
			View.Now = 1.0 / 60.0;
			View.Rival.bWindingUp = false;
			View.Ball.Velocity = FVector(2200, 260, 250);
			for (; View.Now < 0.6; View.Now += 1.0 / 60.0)
			{
				if (Brain.Think(View, UJustFootballSettings::Get()).bLungeHeld)
				{
					return View.Now;
				}
			}
			return View.Now;
		};
		TestTrue("sooner", DivesAfter(150.0) < DivesAfter(420.0) - 0.08);
	});

	It("keeps the ball when the rival runs at it head-on", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(200, 0, 0);
		View.Self.Velocity = FVector(-900, 0, 0);
		View.Ball.Position = FVector(142, 54, 18);
		View.Ball.Velocity = View.Self.Velocity;
		View.Rival.Feet = FVector(-150, 0, 0);
		View.Possession = EFootballTeam::Away;
		TestFalse("never runs back toward its own goal", EverDoes(View, 3.0, [](const FFootballerIntent& Intent) { return Intent.Move.X > 0.1; }));
	});

	It("gets back between the ball and its own goal when the rival attacks", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(-900, 500, 0);
		View.Rival.Feet = FVector(0, 0, 0);
		View.Ball.Position = FVector(60, 0, 18);
		View.Possession = EFootballTeam::Home;
		FFootballBrain Brain(1);
		TestTrue("retreats toward +X", Brain.Think(View, UJustFootballSettings::Get()).Move.X > 0.5);
	});

	It("goes for a power-up when it can get there first", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(500, 300, 0);
		View.PowerUp = FVector(500, 600, 0);
		FFootballBrain Brain(1);
		TestTrue("runs to it", Brain.Think(View, UJustFootballSettings::Get()).Move.Y > 0.9);
	});

	It("leaves a power-up alone when its goal is in danger", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(1100, 0, 0);
		View.Rival.Feet = FVector(700, 0, 0);
		View.Ball.Position = FVector(760, 0, 18);
		View.Possession = EFootballTeam::Home;
		View.PowerUp = FVector(1100, 500, 0);
		FFootballBrain Brain(1);
		TestTrue("stays central", FMath::Abs(Brain.Think(View, UJustFootballSettings::Get()).Move.Y) < 0.5);
	});

	It("shoots rather than wandering off for a power-up", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(-800, 0, 0);
		View.Ball.Position = FVector(-860, 0, 18);
		View.Possession = EFootballTeam::Away;
		View.PowerUp = FVector(-800, 400, 0);
		TestTrue("shoots", EverDoes(View, 1.0, [](const FFootballerIntent& Intent) { return Intent.bStrikeHeld; }));
	});

	It("gets by a ball in a block of ice without kicking at it", [this]()
	{
		FBrainView View = OpenPlay();
		View.Ball.bIced = true;
		FFootballBrain Brain(1);
		TestTrue("runs to it", Brain.Think(View, UJustFootballSettings::Get()).Move.X < -0.5);

		const auto Kicks = [](const FFootballerIntent& Intent) { return Intent.bStrikeHeld || Intent.Skill != ESkill::None || Intent.bLungeHeld; };
		for (const EFootballTeam Holder : {EFootballTeam::Home, EFootballTeam::Away})
		{
			View.Possession = Holder;
			View.Rival.Feet = FVector(-60, 0, 0);
			View.Self.Feet = FVector(90, 0, 0);
			TestFalse("leaves it be", EverDoes(View, 3.0, Kicks));
		}
	});

	It("goes in for the tackle when the rival's ball thaws, after a moment to react", [this]()
	{
		FFootballBrain Brain(1);
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(200, 0, 0);
		View.Rival.Feet = FVector(-60, 0, 0);
		View.Possession = EFootballTeam::Home;
		View.Ball.bIced = true;
		Brain.Think(View, UJustFootballSettings::Get());

		View.Ball.bIced = false;
		double Lunged = -1.0;
		for (View.Now = 1.0 / 60.0; View.Now < 1.0 && Lunged < 0.0; View.Now += 1.0 / 60.0)
		{
			Lunged = Brain.Think(View, UJustFootballSettings::Get()).bLungeHeld ? View.Now : -1.0;
		}
		TestTrue("lunges", Lunged > 0.0);
		TestTrue("but not at once", Lunged >= View.Skill.ReactionTime);
	});

	It("slides in for a ball in the open, but not through whoever is shielding it", [this]()
	{
		const auto Lunges = [](const FFootballerIntent& Intent) { return Intent.bLungeHeld; };
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(230, 0, 0);
		View.Rival.Feet = FVector(-60, 0, 0);
		View.Possession = EFootballTeam::Home;
		View.Skill.Aggression = 1.f;
		TestFalse("in the open", View.IsShielded());
		TestTrue("goes in", EverDoes(View, 5.0, Lunges));

		View.Rival.Feet = FVector(60, 10, 0);
		TestTrue("shielded", View.IsShielded());
		TestFalse("stays up", EverDoes(View, 5.0, Lunges));
	});

	It("goes to ground from behind as a last resort, if it can still get there", [this]()
	{
		const auto Lunges = [](const FFootballerIntent& Intent) { return Intent.bLungeHeld; };
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(300, -10, 0);
		View.Rival.Feet = FVector(442, 54, 0);
		View.Ball.Position = FVector(500, 0, 18);
		View.Possession = EFootballTeam::Home;
		View.Skill.Aggression = 1.f;

		View.Rival.Velocity = View.Ball.Velocity = FVector(430, 0, 0);
		TestTrue("somebody slowing down to shoot", EverDoes(View, 5.0, Lunges));
		View.Rival.Velocity = View.Ball.Velocity = FVector(900, 0, 0);
		TestFalse("nobody at a sprint", EverDoes(View, 5.0, Lunges));
	});

	It("runs the wrong way when it goes dizzy, until it gets the hang of it", [this]()
	{
		FFootballBrain Brain(1);
		FBrainView View = OpenPlay();
		View.Self.bDizzy = true;
		TestTrue("backwards, as its legs turn this round", Brain.Think(View, UJustFootballSettings::Get()).Move.X < -0.5);
		View.Now = View.Skill.DizzyLag + 0.1;
		TestTrue("then it steers the other way", Brain.Think(View, UJustFootballSettings::Get()).Move.X > 0.5);
		View.Self.bDizzy = false;
		TestTrue("and back when it wears off", Brain.Think(View, UJustFootballSettings::Get()).Move.X < -0.5);
	});

	Describe("one on one", [this]()
	{
		/** It has the ball in its own half, with the rival right in front of it. */
		const auto FaceToFace = [this]()
		{
			FBrainView View = OpenPlay();
			View.Self.Feet = FVector(700, 0, 0);
			View.Ball.Position = FVector(642, 0, 18);
			View.Rival.Feet = FVector(480, 0, 0);
			View.Possession = EFootballTeam::Away;
			return View;
		};

		It("has several tricks, and never does the same one twice in a row", [this, FaceToFace]()
		{
			FFootballBrain Brain(5);
			FBrainView View = FaceToFace();
			TArray<ESkill> Done;
			ESkill Before = ESkill::None;
			for (View.Now = 0.0; View.Now < 30.0; View.Now += 1.0 / 60.0)
			{
				const FFootballerIntent Intent = Brain.Think(View, UJustFootballSettings::Get());
				if (Intent.Skill != ESkill::None && Before == ESkill::None)
				{
					Done.Add(Intent.Skill);
					TestTrue("toward goal", Intent.Move.X < -0.3);
				}
				Before = Intent.Skill;
			}
			TestTrue("tries plenty", Done.Num() > 8);
			TestTrue("a good few kinds", TSet<ESkill>(Done).Num() >= 4);
			for (int32 Index = 1; Index < Done.Num(); ++Index)
			{
				TestTrue("something else each time", Done[Index] != Done[Index - 1]);
			}
		});

		It("stands its ground against somebody with the ball, if it has the composure", [this]()
		{
			FBrainView View = OpenPlay();
			View.Self.Feet = FVector(700, 0, 0);
			View.Rival.Feet = FVector(400, 0, 0);
			View.Ball.Position = FVector(458, 0, 18);
			View.Possession = EFootballTeam::Home;
			const auto Holds = [](const FFootballerIntent& Intent) { return Intent.bCloseControl; };

			View.Skill.Composure = 1.f;
			TestTrue("every time", EverDoes(View, 2.0, Holds));
			View.Skill.Composure = 0.f;
			TestFalse("never", EverDoes(View, 2.0, Holds));

			View.Skill.Composure = 1.f;
			View.Rival.Feet = FVector(-400, 0, 0);
			View.Ball.Position = FVector(-342, 0, 18);
			TestFalse("not until they are close", EverDoes(View, 2.0, Holds));
		});
	});

	Describe("with a teammate", [this]()
	{
		const auto GoesTo = [this](const FBrainView& View, const FVector& Spot)
		{
			FFootballBrain Brain(1);
			const FFootballerIntent Intent = Brain.Think(View, UJustFootballSettings::Get());
			return FVector2D::DotProduct(Intent.Move.GetSafeNormal(), FVector2D(Spot - View.Self.Feet).GetSafeNormal());
		};
		const auto Passes = [](const FFootballerIntent& Intent) { return Intent.bPassHeld; };

		It("only sends the nearer one after a loose ball", [this, GoesTo]()
		{
			const FBrainView View = AsAPair();
			TestTrue("the nearer goes", GoesTo(View, View.Ball.Position) > 0.95);
			TestTrue("the other finds somewhere else to be", GoesTo(Swapped(View), View.Ball.Position) < 0.97);
		});

		It("closes down the ball with one and covers with the other", [this]()
		{
			FBrainView View = AsAPair();
			View.Possession = EFootballTeam::Home;
			View.Rival.Feet = FVector(-58, 0, 0);
			View.OtherRivals[0].Feet = FVector(200, 600, 0);
			const auto EndsUp = [this](FBrainView Seen)
			{
				FFootballBrain Brain(2);
				for (double Time = 0.0; Time < 2.5; Time += 1.0 / 60.0)
				{
					Seen.Now = Time;
					const FFootballerIntent Intent = Brain.Think(Seen, UJustFootballSettings::Get());
					Seen.Self.Velocity = FVector(Intent.Move, 0.0) * 600.0;
					Seen.Self.Feet += Seen.Self.Velocity / 60.0;
				}
				return Seen.Self.Feet;
			};
			const FVector Press = EndsUp(View);
			const FVector Cover = EndsUp(Swapped(View));
			TestTrue("one stands in front of the ball", FVector::Dist2D(Press, View.Ball.Position) < 550.0 && Press.X > View.Ball.Position.X);
			TestTrue("the other stays goal side", Cover.X > View.OtherRivals[0].Feet.X);
			TestTrue("nearer the free rival than the ball", FVector::Dist2D(Cover, View.OtherRivals[0].Feet) < FVector::Dist2D(Cover, View.Ball.Position));
		});

		It("never goes near the ball while the other has it", [this, GoesTo]()
		{
			FBrainView View = AsAPair();
			View.Possession = EFootballTeam::Away;
			View.Ball.Position = View.Mates[0].Feet - FVector(58, 0, -18);
			TestTrue("somewhere else", GoesTo(View, View.Ball.Position) < 0.9);
			TestFalse("no tackling them either", EverDoes(View, 3.0, [](const FFootballerIntent& Intent) { return Intent.bLungeHeld || Intent.bStrikeHeld; }));
		});

		It("finds space to receive it, with nobody in between", [this]()
		{
			FBrainView View = AsAPair();
			View.Possession = EFootballTeam::Away;
			View.Self.Feet = FVector(200, 0, 0);
			View.Ball.Position = FVector(700, 700, 18);
			View.Mates[0].Feet = FVector(758, 700, 0);
			View.Rival.Feet = FVector(300, 500, 0);
			View.OtherRivals[0].Feet = FVector(-500, -200, 0);
			const UJustFootballSettings& Settings = UJustFootballSettings::Get();
			const FVector Spot = FFootballBrain::FindSupport(View, FVector::ZeroVector, false, Settings);
			TestTrue("free", View.RoomAt(Spot) > 300.0);
			TestTrue("easy to find", View.RoomAlong(View.Ball.Position, Spot) > Settings.Touch.LaneWidth);
			TestTrue("not on top of the ball", FVector::Dist2D(Spot, View.Ball.Position) > 300.0);
			TestTrue("on the pitch", FMath::Abs(Spot.X) < View.Arena.HalfLength && FMath::Abs(Spot.Y) < View.Arena.HalfWidth);
			TestTrue("stays behind the ball if told to", FFootballBrain::FindSupport(View, FVector::ZeroVector, true, Settings).X > View.Ball.Position.X);
		});

		It("goes to meet a pass, even if a rival might be there first", [this, GoesTo]()
		{
			FBrainView View = AsAPair();
			View.Possession = EFootballTeam::Away;
			View.Self.Feet = FVector(300, 0, 0);
			View.Mates[0].Feet = FVector(-500, 0, 0);
			View.Ball.Position = FVector(-100, 0, 18);
			View.Ball.Velocity = FVector(300, 0, 0);
			View.Rival.Feet = FVector(-20, 160, 0);
			TestTrue("leaves it otherwise", GoesTo(View, View.Ball.Position) < 0.9);
			View.bPassedTo = true;
			TestTrue("comes for it", GoesTo(View, View.Ball.Position) > 0.95);
		});

		It("does not wander off for a power-up while a pass is on its way", [this, GoesTo]()
		{
			FBrainView View = AsAPair();
			View.Possession = EFootballTeam::Away;
			View.Self.Feet = FVector(300, 0, 0);
			View.Mates[0].Feet = FVector(-700, 0, 0);
			View.Ball.Position = FVector(-400, 0, 18);
			View.Ball.Velocity = FVector(700, 0, 0);
			View.Rival.Feet = FVector(-1500, 600, 0);
			View.OtherRivals[0].Feet = FVector(-1500, -600, 0);
			View.PowerUp = FVector(300, 500, 0);
			TestTrue("tempting", GoesTo(View, *View.PowerUp) > 0.95);
			View.bPassedTo = true;
			TestTrue("the ball comes first", GoesTo(View, View.Ball.Position) > 0.95);
		});

		It("gives it to somebody who asks", [this, Passes]()
		{
			FBrainView View = AsAPair();
			View.Possession = EFootballTeam::Away;
			View.Ball.Position = View.Self.Feet - FVector(58, 0, -18);
			View.Skill.Teamwork = 0.f;
			TestFalse("keeps it otherwise", EverDoes(View, 3.0, Passes));
			View.Mates[0].bCalling = true;
			TestTrue("passes", EverDoes(View, 1.5, Passes));
		});

		It("sets up a teammate with an open goal", [this, Passes]()
		{
			FBrainView View = AsAPair();
			View.Possession = EFootballTeam::Away;
			View.Self.Feet = FVector(-600, -700, 0);
			View.Ball.Position = View.Self.Feet - FVector(58, 0, -18);
			View.Rival.Feet = FVector(-900, -550, 0);
			View.OtherRivals[0].Feet = FVector(900, 0, 0);
			View.Mates[0].Feet = FVector(-1000, 350, 0);
			TestTrue("passes", EverDoes(View, 2.0, Passes));
		});

		It("leaves goalkeeping to whoever is in goal already", [this]()
		{
			FBrainView View = AsAPair();
			View.Self.Feet = FVector(300, 0, 0);
			View.Rival.Feet = FVector(-260, 0, 0);
			View.Rival.Velocity = FVector(600, 0, 0);
			View.Rival.bWindingUp = true;
			View.Ball.Position = FVector(-200, 0, 18);
			View.Possession = EFootballTeam::Home;
			View.Mates[0].Feet = FVector(1700, 0, 0);
			View.Skill.bGuardsGoal = true;
			const auto RunsHome = [](const FFootballerIntent& Intent) { return Intent.Move.X > 0.9 && Intent.bSprint; };
			TestFalse("stays up", EverDoes(View, 1.0, RunsHome));
		});
	});

	It("never asks to move faster than full tilt", [this]()
	{
		TestFalse("move is a unit vector at most", EverDoes(OpenPlay(), 2.0, [](const FFootballerIntent& Intent)
		{
			return Intent.Move.Size() > 1.001;
		}));
	});
}

#endif
