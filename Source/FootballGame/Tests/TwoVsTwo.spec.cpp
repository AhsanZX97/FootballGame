#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Locker/Appearance.h"
#include "Match/Formation.h"
#include "Misc/AutomationTest.h"
#include "Player/TouchSolver.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FMatchModeSpec, "JustFootball.MatchMode",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static const UJustFootballSettings& Settings() { return UJustFootballSettings::Get(); }
	static constexpr EMatchMode Modes[] = {EMatchMode::OneVsOne, EMatchMode::TwoVsTwo};
END_DEFINE_SPEC(FMatchModeSpec)

void FMatchModeSpec::Define()
{
	It("plays to three goals between four people, and to two between two", [this]()
	{
		FMatchTuning Match = Settings().Match;
		Match.BestOf = Settings().GetBestOf(EMatchMode::OneVsOne);
		TestEqual("1v1 is best of three", Match.BestOf, 3);
		TestEqual("first to two", Match.GoalsToWin(), 2);
		Match.BestOf = Settings().GetBestOf(EMatchMode::TwoVsTwo);
		TestEqual("2v2 is best of five", Match.BestOf, 5);
		TestEqual("first to three", Match.GoalsToWin(), 3);
	});

	It("has a slightly bigger pitch for four, with the same goals", [this]()
	{
		const FArenaTuning& Small = Settings().GetArena(EMatchMode::OneVsOne);
		const FArenaTuning& Big = Settings().GetArena(EMatchMode::TwoVsTwo);
		TestEqual("1v1 is as it always was", Small.HalfLength, 1500.f);
		TestTrue("longer", Big.HalfLength > Small.HalfLength * 1.1f && Big.HalfLength < Small.HalfLength * 1.35f);
		TestTrue("wider", Big.HalfWidth > Small.HalfWidth * 1.1f && Big.HalfWidth < Small.HalfWidth * 1.35f);
		TestEqual("goals", Big.GoalHalfWidth, Small.GoalHalfWidth);
	});

	It("can be asked for by name", [this]()
	{
		TestTrue("2v2", Football::ModeNamed(TEXT("2v2")) == EMatchMode::TwoVsTwo);
		TestTrue("1v1", Football::ModeNamed(TEXT("1v1")) == EMatchMode::OneVsOne);
		TestFalse("nonsense", Football::ModeNamed(TEXT("eleven")).IsSet());
	});

	It("gives everybody a seat, home and away in turn", [this]()
	{
		TestEqual("two of them", Football::SeatCount(EMatchMode::OneVsOne), 2);
		TestEqual("four of them", Football::SeatCount(EMatchMode::TwoVsTwo), 4);
		for (int32 Seat = 0; Seat < 6; ++Seat)
		{
			TestEqual("there and back", Football::SeatOf(Football::TeamOf(Seat), Seat / 2), Seat);
		}
	});

	It("stands everybody in their own half for a kickoff, apart from each other and on the pitch", [this]()
	{
		for (const EMatchMode Mode : Modes)
		{
			const FArenaTuning& Arena = Settings().GetArena(Mode);
			for (const EFootballTeam Taker : {EFootballTeam::Home, EFootballTeam::Away})
			{
				TArray<FVector> Spots;
				for (int32 Seat = 0; Seat < Football::SeatCount(Mode); ++Seat)
				{
					const FVector Spot = Formation::KickoffSpot(Seat, Mode, Taker, Arena);
					TestTrue("own half", Spot.X * Football::AttackSign(Football::TeamOf(Seat)) < -200.0);
					TestTrue("on the pitch", FMath::Abs(Spot.X) < Arena.HalfLength - 150.0 && FMath::Abs(Spot.Y) < Arena.HalfWidth - 150.0);
					for (const FVector& Other : Spots)
					{
						TestTrue("room between them", FVector::Dist2D(Spot, Other) > 300.0);
					}
					Spots.Add(Spot);
				}
				const FVector Ball = Formation::BallSpot(Taker);
				TestTrue("the first of them has the ball in front", FVector::Dist2D(Spots[Football::SeatOf(Taker)], Ball) < 200.0);
			}
		}
	});

	It("starts a 1v1 exactly where it always has", [this]()
	{
		const FArenaTuning& Arena = Settings().GetArena(EMatchMode::OneVsOne);
		TestTrue("the taker", Formation::KickoffSpot(0, EMatchMode::OneVsOne, EFootballTeam::Home, Arena).Equals(FVector(-400, 0, 0)));
		TestTrue("the other", Formation::KickoffSpot(1, EMatchMode::OneVsOne, EFootballTeam::Home, Arena).Equals(FVector(950, 0, 0)));
	});

	It("dresses home in blue and away in red, and leaves the rest of them alone", [this]()
	{
		FRandomStream Dice(3);
		const FAppearance Look = Looks::Random(Dice);
		const FAppearance Blue = Looks::InTeamKit(Look, EFootballTeam::Home);
		const FAppearance Red = Looks::InTeamKit(Look, EFootballTeam::Away);
		TestTrue("blue", Blue.ShirtColour.B > 200 && Blue.ShirtColour.R < 80);
		TestTrue("red", Red.ShirtColour.R > 200 && Red.ShirtColour.B < 80);
		TestEqual("socks too", Blue.SockLeft, Blue.ShirtColour);
		TestEqual("hair", Blue.Hair, Look.Hair);
		TestEqual("boots", Red.BootLeft, Look.BootLeft);
		TestEqual("pattern", Red.Pattern, Look.Pattern);
		TestEqual("number", Red.Number, Look.Number);
	});

	It("has a different person in every seat the computer plays, the same each time", [this]()
	{
		for (int32 Seat = 1; Seat < Football::SeatCount(EMatchMode::TwoVsTwo); ++Seat)
		{
			TestTrue("the same", Looks::OfComputer(Seat) == Looks::OfComputer(Seat));
			TestFalse("somebody else", Looks::OfComputer(Seat) == Looks::InTeamKit(Looks::OfComputer(Seat - 1), Football::TeamOf(Seat)));
		}
	});
}

BEGIN_DEFINE_SPEC(FPassSpec, "JustFootball.Pass",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FTouchTuning Touch;
	FBallTuning Ball;
	const FArenaTuning Arena = FTwoVsTwoTuning().Arena;

	FTouchContext AtFeet(const FVector& At = FVector(0, 0, 18)) const
	{
		FTouchContext Context;
		Context.Ball.Position = At;
		Context.BallHeight = At.Z;
		return Context;
	}

	/** The nearest the ball gets to somebody who keeps running, and when. How fast it is going past them is Pace. */
	double NearestTo(const FTouchResult& Pass, const FReceiver& To, double& When, double& Pace, const FVector& From = FVector(0, 0, 18)) const
	{
		constexpr double Slice = 1.0 / 120.0;
		FBallState State;
		State.Position = From;
		State.Velocity = Pass.Velocity;
		State.Spin = Pass.Spin;
		double Nearest = TNumericLimits<double>::Max();
		for (double Time = 0.0; Time < 3.0; Time += Slice)
		{
			const double Gap = FVector::Dist(State.Position, To.Feet + To.Velocity * Time + FVector(0, 0, Ball.Radius));
			if (Gap < Nearest)
			{
				Nearest = Gap;
				When = Time;
				Pace = State.Velocity.Size2D();
			}
			BallPhysics::Advance(State, Slice, Ball, Arena);
		}
		return Nearest;
	}
END_DEFINE_SPEC(FPassSpec)

void FPassSpec::Define()
{
	It("rolls to the feet of somebody standing still, at a pace they can take", [this]()
	{
		const FReceiver Mate{FVector(900, 300, 0)};
		const FTouchResult Pass = TouchSolver::Pass(AtFeet(), Mate, {}, Touch, Ball, Arena);
		double When = 0.0;
		double Pace = 0.0;
		TestTrue("to them", NearestTo(Pass, Mate, When, Pace) < 20.0);
		TestTrue("along the ground", Pass.Velocity.Z < 1.0);
		TestTrue("briskly", When < 1.2);
		TestTrue("but not too fast", Pace < 900.0);
		TestTrue("a pass", Pass.Kind == ETouchKind::Pass);
	});

	It("plays it ahead of somebody on the run, so that they meet it", [this]()
	{
		for (const FVector& Run : {FVector(600, 0, 0), FVector(0, -600, 0), FVector(-300, 300, 0)})
		{
			const FReceiver Mate{FVector(300, 600, 0), Run};
			double When = 0.0;
			double Pace = 0.0;
			const double Gap = NearestTo(TouchSolver::Pass(AtFeet(), Mate, {}, Touch, Ball, Arena), Mate, When, Pace);
			TestTrue(FString::Printf(TEXT("within reach, %.0f cm"), Gap), Gap < 70.0);
		}
	});

	It("does not lead them into a wall", [this]()
	{
		const FReceiver Mate{FVector(1650, 900, 0), FVector(900, 500, 0)};
		const FTouchResult Pass = TouchSolver::Pass(AtFeet(), Mate, {}, Touch, Ball, Arena);
		const double Along = (Arena.HalfWidth - 60.0) / Pass.Velocity.Y;
		TestTrue("stays off the side", Pass.Velocity.X * Along > Arena.HalfLength - 200.0 || Pass.Velocity.Y * (Arena.HalfLength - 60.0) / Pass.Velocity.X < Arena.HalfWidth);
	});

	It("chips it over a rival standing in the way, wherever along it they are", [this]()
	{
		const FReceiver Mate{FVector(1100, 0, 0)};
		for (const double Along : {250.0, 550.0, 850.0})
		{
			const FVector Rival(Along, 20, 0);
			const FTouchResult Pass = TouchSolver::Pass(AtFeet(), Mate, {Rival}, Touch, Ball, Arena);
			TestTrue("goes up", Pass.Velocity.Z > 300.0);

			FBallState State;
			State.Position = FVector(0, 0, 18);
			State.Velocity = Pass.Velocity;
			while (State.Position.X < Along)
			{
				BallPhysics::Advance(State, 1.0 / 120.0, Ball, Arena);
			}
			TestTrue(FString::Printf(TEXT("over their head at %.0f, %.0f cm up"), Along, State.Position.Z), State.Position.Z > 150.0);

			double When = 0.0;
			double Pace = 0.0;
			TestTrue("and down to them", NearestTo(Pass, Mate, When, Pace) < 40.0);
		}
	});

	It("keeps it on the ground past a rival who is not in the way", [this]()
	{
		const FReceiver Mate{FVector(900, 0, 0)};
		TestTrue("beside it", TouchSolver::Pass(AtFeet(), Mate, {FVector(450, 260, 0)}, Touch, Ball, Arena).Velocity.Z < 1.0);
		TestTrue("behind the passer", TouchSolver::Pass(AtFeet(), Mate, {FVector(-200, 0, 0)}, Touch, Ball, Arena).Velocity.Z < 1.0);
		TestTrue("beyond them", TouchSolver::Pass(AtFeet(), Mate, {FVector(1200, 0, 0)}, Touch, Ball, Arena).Velocity.Z < 1.0);
	});

	It("is played with the head if it is up there", [this]()
	{
		const FReceiver Mate{FVector(500, 0, 0)};
		TestTrue("header", TouchSolver::Pass(AtFeet(FVector(0, 0, 170)), Mate, {}, Touch, Ball, Arena).Kind == ETouchKind::Header);
	});
}

#endif
