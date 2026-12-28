#include "AI/BallClaim.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBallClaimSpec, "JustFootball.BallClaim",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	const UJustFootballSettings& Settings() const { return UJustFootballSettings::Get(); }

	/** The rival has it at their feet, five metres from a Home player. */
	FBrainView Theirs() const
	{
		FBrainView View;
		View.Team = EFootballTeam::Home;
		View.Rival.Feet = FVector(558, 0, 0);
		View.Rival.bDribbling = true;
		View.Ball.Position = FVector(500, 0, 18);
		View.Possession = EFootballTeam::Away;
		return View;
	}

	/** They have given it away, and it is rolling to the player. */
	FBrainView GivenAway() const
	{
		FBrainView View = Theirs();
		View.Rival.bDribbling = false;
		View.Rival.Feet = FVector(900, 300, 0);
		View.Ball.Position = FVector(350, 0, 18);
		View.Ball.Velocity = FVector(-700, 0, 0);
		return View;
	}

	/** Loose and still, with the player and the rival this far from it on either side. */
	FBrainView Between(double Mine, double Rivals) const
	{
		FBrainView View = Theirs();
		View.Rival.bDribbling = false;
		View.Ball.Position = FVector(Mine, 0, 18);
		View.Rival.Feet = FVector(Mine + Rivals, 0, 0);
		return View;
	}

	FBrainView WithMate(FBrainView View, const FVector& Feet) const
	{
		View.Mates.AddDefaulted_GetRef().Feet = Feet;
		return View;
	}

	/** What it says after seeing each of these in turn. */
	FBallClaim After(std::initializer_list<FBrainView> Views) const
	{
		FBallClaim Claim;
		for (const FBrainView& View : Views)
		{
			Claim.Read(View, Settings());
		}
		return Claim;
	}
END_DEFINE_SPEC(FBallClaimSpec)

void FBallClaimSpec::Define()
{
	It("is theirs while they have it", [this]()
	{
		const FBallClaim Claim = After({Theirs()});
		TestFalse("ours", Claim.IsOurs());
		TestFalse("mine", Claim.IsMine());
		TestFalse("to pass", Claim.IsToPass());
	});

	It("is the player's before they have touched it, once it is sure to get to them", [this]()
	{
		const FBallClaim Claim = After({Theirs(), GivenAway()});
		TestTrue("ours", Claim.IsOurs());
		TestTrue("mine", Claim.IsMine());
		TestTrue("to pass on first time", Claim.IsToPass());
	});

	It("does not change for a near thing", [this]()
	{
		const FBrainView Even = Between(400.0, 470.0);
		TestFalse("still theirs", After({Theirs(), Even}).IsOurs());
		TestTrue("still ours", After({GivenAway(), Even}).IsOurs());
	});

	It("is surer of a ball the closer it is", [this]()
	{
		// The same head start each time.
		TestFalse("still a long run", After({Theirs(), Between(700.0, 790.0)}).IsOurs());
		TestTrue("as good as there", After({Theirs(), Between(100.0, 190.0)}).IsOurs());
	});

	It("favours whoever is nearer when both can be there before it comes down", [this]()
	{
		const auto Dropping = [this](double Mine, double Rivals)
		{
			FBrainView View = Between(Mine, Rivals);
			View.Ball.Position.Z = 500.0;
			return View;
		};
		TestTrue("the player", After({Theirs(), Dropping(100.0, 400.0)}).IsOurs());
		TestFalse("the rival", After({GivenAway(), Dropping(400.0, 100.0)}).IsOurs());
	});

	It("is lost again as soon as a rival would get there first", [this]()
	{
		const FBallClaim Claim = After({GivenAway(), Between(500.0, 300.0)});
		TestFalse("ours", Claim.IsOurs());
		TestFalse("mine", Claim.IsMine());
	});

	It("is lost to a rival who takes it off their toes", [this]()
	{
		FBrainView Won = Theirs();
		Won.Ball.Position = FVector(55, 0, 18);
		Won.Rival.Feet = FVector(110, 0, 0);
		TestFalse("ours", After({GivenAway(), Won}).IsOurs());
	});

	It("goes by who is favourite when it has nothing to go by yet", [this]()
	{
		TestTrue("a little nearer", After({Between(300.0, 340.0)}).IsOurs());
		TestFalse("a little further", After({Between(340.0, 300.0)}).IsOurs());
	});

	It("is ours but not at anybody's feet yet when it is a long run away", [this]()
	{
		const FBallClaim Claim = After({Theirs(), Between(900.0, 1500.0)});
		TestTrue("ours", Claim.IsOurs());
		TestFalse("mine", Claim.IsMine());
	});

	It("is not at their feet while it is still up in the air", [this]()
	{
		FBrainView Dropping = GivenAway();
		Dropping.Ball.Position = FVector(20, 0, 125);
		Dropping.Ball.Velocity = FVector(0, 0, 300);
		const FBallClaim Claim = After({Theirs(), Dropping});
		TestTrue("ours", Claim.IsOurs());
		TestFalse("mine", Claim.IsMine());
	});

	It("is not at their feet when it comes too hard to trap", [this]()
	{
		FBrainView Hard = GivenAway();
		Hard.Ball.Velocity = FVector(-1400, 0, 0);
		const FBallClaim Claim = After({Theirs(), Hard});
		TestTrue("ours", Claim.IsOurs());
		TestFalse("mine", Claim.IsMine());
		TestTrue("but to pass on first time", Claim.IsToPass());

		// They know a teammate's pass is coming, so they can take that at more of a pace.
		FBrainView Passed = WithMate(Hard, FVector(700, 0, 0));
		Passed.Possession = EFootballTeam::Home;
		TestTrue("a pass", After({Passed}).IsMine());
	});

	It("counts on a rival who is on the floor taking a while to get up", [this]()
	{
		FBrainView Down = Between(250.0, 230.0);
		TestFalse("on their feet", After({Theirs(), Down}).IsOurs());
		Down.Rival.bBusy = true;
		TestTrue("on the floor", After({Theirs(), Down}).IsOurs());
	});

	It("stays as it was while the ball is frozen", [this]()
	{
		FBrainView Frozen = GivenAway();
		Frozen.Ball.bIced = true;
		TestFalse("theirs", After({Theirs(), Frozen}).IsOurs());
	});

	It("knows a teammate's ball from the player's own", [this]()
	{
		const FBallClaim Claim = After({Theirs(), WithMate(Between(700.0, 700.0), FVector(700, 150, 0))});
		TestTrue("ours", Claim.IsOurs());
		TestFalse("mine", Claim.IsMine());
		TestFalse("nobody can pass it yet, so it can still be won", Claim.IsToPass());
	});

	It("calls for one that a teammate has, and meets one that they have passed", [this]()
	{
		FBrainView Has = WithMate(Between(700.0, 700.0), FVector(650, 0, 0));
		Has.Possession = EFootballTeam::Home;
		TestTrue("has it", After({Has}).IsToPass());

		FBrainView Passed = WithMate(GivenAway(), FVector(700, 0, 0));
		Passed.Possession = EFootballTeam::Home;
		const FBallClaim Claim = After({Has, Passed});
		TestTrue("on its way", Claim.IsMine());
		TestTrue("to be passed on", Claim.IsToPass());
	});

	It("is never at their feet in a drill, which is about being without it", [this]()
	{
		FBrainView Drill = GivenAway();
		Drill.Drill = EDrill::Tackle;
		TestFalse("mine", After({Drill}).IsMine());
		TestFalse("to pass", After({Drill}).IsToPass());
	});
}

#endif
