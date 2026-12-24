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

	It("lunges to stop a shot it cannot reach on foot", [this]()
	{
		FBrainView View = OpenPlay();
		View.Self.Feet = FVector(1350, -150, 0);
		View.Ball.Position = FVector(700, 100, 60);
		View.Ball.Velocity = FVector(2200, 100, 150);
		View.Possession = EFootballTeam::Home;
		TestTrue("lunges", EverDoes(View, 0.5, [](const FFootballerIntent& Intent) { return Intent.bLungeHeld; }));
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

	It("never asks to move faster than full tilt", [this]()
	{
		TestFalse("move is a unit vector at most", EverDoes(OpenPlay(), 2.0, [](const FFootballerIntent& Intent)
		{
			return Intent.Move.Size() > 1.001;
		}));
	});
}

#endif
