#include "Ball/MatchBall.h"
#include "Core/JustFootballSettings.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Match/FootballMatch.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Player/Footballer.h"
#include "Player/FootballerAvatar.h"
#include "Player/FootballPlayerController.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Plays the real map through the real controls. Run with -game, for example:
 *   -game -RenderOffScreen -ExecCmds="Automation RunTests JustFootball.Play;Quit" -JFShots=C:/some/folder
 * With -JFShots it also saves a screenshot at each interesting moment.
 */
namespace
{
	AFootballMatch* FindMatch()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		return World ? World->GetAuthGameMode<AFootballMatch>() : nullptr;
	}

	bool IsLive()
	{
		const AFootballMatch* Match = FindMatch();
		return Match && Match->GetRules().GetPhase() == EMatchPhase::Playing;
	}

	void Capture(const FString& Name)
	{
		FString Folder;
		if (FParse::Value(FCommandLine::Get(), TEXT("JFShots="), Folder))
		{
			FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false);
		}
	}

	/** Steps run one after another, each after a wait in game time. */
	class FPlayScript : public IAutomationLatentCommand
	{
	public:
		using FStep = TFunction<void(AFootballMatch&, AFootballPlayerController&)>;

		FPlayScript& Then(double Seconds, FStep Step)
		{
			Steps.Add({Seconds, MoveTemp(Step)});
			return *this;
		}

		/** Runs the step on the first frame Ready holds, or after Patience seconds regardless. */
		FPlayScript& When(TFunction<bool(const AFootballMatch&)> Ready, double Patience, FStep Step)
		{
			Conditions.Add(Steps.Num(), MoveTemp(Ready));
			return Then(Patience, MoveTemp(Step));
		}

		virtual bool Update() override
		{
			AFootballMatch* Match = FindMatch();
			if (!Match || Next >= Steps.Num())
			{
				return true;
			}
			const double Now = Match->GetWorld()->GetTimeSeconds();
			if (LastTime < 0.0)
			{
				LastTime = Now;
			}
			const TFunction<bool(const AFootballMatch&)>* Ready = Conditions.Find(Next);
			if (Now - LastTime >= Steps[Next].Key || (Ready && (*Ready)(*Match)))
			{
				LastTime = Now;
				AFootballPlayerController* Controller = Cast<AFootballPlayerController>(Match->GetWorld()->GetFirstPlayerController());
				Steps[Next++].Value(*Match, *Controller);
			}
			return Next >= Steps.Num();
		}

	private:
		TArray<TPair<double, FStep>> Steps;
		TMap<int32, TFunction<bool(const AFootballMatch&)>> Conditions;
		int32 Next = 0;
		double LastTime = -1.0;
	};

	void Press(AFootballPlayerController& Controller, const FKey& Key)
	{
		Controller.InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
	}

	void Release(AFootballPlayerController& Controller, const FKey& Key)
	{
		Controller.InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
	}

	void PointAt(AFootballPlayerController& Controller, const FVector& Target)
	{
		FVector2D Screen;
		if (Controller.ProjectWorldLocationToScreen(Target, Screen))
		{
			Controller.SetMouseLocation(FMath::RoundToInt32(Screen.X), FMath::RoundToInt32(Screen.Y));
		}
	}

	/** Parks the rival in a corner and gives the player the ball in the middle of the pitch. */
	void ClearPitch(AFootballMatch& Match)
	{
		AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		Rival->ResetAt(FVector(1400, -800, 0), FRotator(0, 180, 0));
		Rival->SetFrozen(true);
		Player->ResetAt(FVector(-200, 0, 0), FRotator::ZeroRotator);
		Match.GetBall()->PlaceAt(FVector(-130, 0, 0));
	}

	FVector BoneAt(const AFootballMatch& Match, FName Bone)
	{
		return Match.GetPlayer(EFootballTeam::Home)->GetAvatar()->GetBoneLocation(Bone);
	}

	/** How far in front of the player's middle a bone is. */
	double Ahead(const AFootballMatch& Match, FName Bone)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		return FVector::DotProduct(BoneAt(Match, Bone) - Player->GetActorLocation(), Player->GetActorForwardVector());
	}

	constexpr EAutomationTestFlags PlayFlags = EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
	const TCHAR* Arena = TEXT("/Game/Maps/Arena1v1?game=Match");

	/** Power-ups only appear when the test drops them. */
	const TCHAR* PlainArena = TEXT("/Game/Maps/Arena1v1?game=Match?NoPowerUps");

	/** Straight into the player's hands. */
	void GiveToPlayer(AFootballMatch& Match, EPowerUp Kind)
	{
		Match.DropPowerUp(Kind, Match.GetPlayer(EFootballTeam::Home)->GetFeet());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayShootTest, "JustFootball.Play.dribbles and scores with a perfect shot", PlayFlags)
bool FPlayShootTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		ClearPitch(Match);
		Press(Controller, EKeys::W);
	})
	.Then(0.6, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("W runs up the pitch", Player->GetFeet().X > 0.0);
		TestTrue("the ball stays at their feet", Player->IsDribbling());

		// Seen from behind, the ball has to stick out past the body or the player loses sight of it.
		const FVector Right = Controller.PlayerCameraManager->GetCameraRotation().RotateVector(FVector::RightVector);
		const double Beside = FMath::Abs(FVector::DotProduct(Match.GetBall()->GetState().Position - Player->GetActorLocation(), Right));
		TestTrue("the ball can be seen beside the body", Beside > UJustFootballSettings::Get().Footballer.BodyRadius);
		Capture(TEXT("01_dribble"));
		PointAt(Controller, FVector(1500, 140, 150));
		Press(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.35, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("holding click charges", Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().IsSet());
		Release(Controller, EKeys::W);
		PointAt(Controller, FVector(1500, 140, 150));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().Get(FChargeReading()).bPerfect; }, 1.0,
		[this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("the meter is on the perfect flash", Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().Get(FChargeReading()).bPerfect);
		TestTrue("the cursor aims at the goal", Match.GetPlayer(EFootballTeam::Home)->GetIntent().AimPoint.X > 1490.0);
		Capture(TEXT("02_perfect_charge"));
	})
	.Then(0.03, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::LeftMouseButton); })
	.Then(0.08, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("the shot is struck hard", Match.GetBall()->GetState().Velocity.Size() > 2400.0);
		TestTrue("a boot has swung through", FMath::Max(Ahead(Match, "foot_l"), Ahead(Match, "foot_r")) > 25.0);
		Capture(TEXT("03_shot"));
	})
	.Then(0.75, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestEqual("it goes in", Match.GetRules().GetScore(EFootballTeam::Home), 1);
		Capture(TEXT("04_goal"));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayFlickTest, "JustFootball.Play.flicks the ball up, jumps and strikes it in the air", PlayFlags)
bool FPlayFlickTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&) { ClearPitch(Match); })
	.Then(0.7, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		PointAt(Controller, Match.GetPlayer(EFootballTeam::Home)->GetFeet() + FVector(110, 0, 0));
	})
	.Then(0.05, [](AFootballMatch&, AFootballPlayerController& Controller) { Press(Controller, EKeys::E); })
	.Then(0.05, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::E); })
	.Then(0.12, [](AFootballMatch&, AFootballPlayerController& Controller) { Press(Controller, EKeys::SpaceBar); })
	.Then(0.32, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("E lifts the ball", Match.GetBall()->GetState().Position.Z > 150.0);
		Capture(TEXT("05_flick_and_jump_charge"));
		Release(Controller, EKeys::SpaceBar);
		PointAt(Controller, FVector(1500, -100, 120));
		Press(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.34, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("space jumps", Match.GetPlayer(EFootballTeam::Home)->IsAirborne());
		Release(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.07, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		Capture(TEXT("06_air_strike"));
		const TArray<EStyleMove>& Moves = Match.GetStyle().GetMoves();
		TestTrue("the flick counts as style", Moves.Contains(EStyleMove::Flick));
		TestTrue("so does the strike in the air", Moves.Contains(EStyleMove::Volley) || Moves.Contains(EStyleMove::Header));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayBicycleTest, "JustFootball.Play.turns its back to goal for a bicycle kick", PlayFlags)
bool FPlayBicycleTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		ClearPitch(Match);
		Press(Controller, EKeys::S);
	})
	.Then(0.45, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::S); })
	.Then(0.9, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// The camera has settled, so the cursor stays where it is put.
		PointAt(Controller, Match.GetPlayer(EFootballTeam::Home)->GetFeet() + FVector(-110, 0, 0));
	})
	.Then(0.05, [](AFootballMatch&, AFootballPlayerController& Controller) { Press(Controller, EKeys::E); })
	.Then(0.05, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::E); })
	.Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// The flick turned the player to face the cursor, which is behind them: back to goal.
		Press(Controller, EKeys::SpaceBar);
	})
	.Then(0.3, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::SpaceBar);
		PointAt(Controller, FVector(1500, 100, 120));
		Press(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.32, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::LeftMouseButton); })
	.Then(0.12, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		Capture(TEXT("07_bicycle_kick"));
		TestTrue("the player is upside down", FMath::Max(BoneAt(Match, "foot_l").Z, BoneAt(Match, "foot_r").Z) > BoneAt(Match, "head").Z);
		TestTrue("bicycle kick", Match.GetStyle().GetMoves().Contains(EStyleMove::BicycleKick));
		TestTrue("the ball flies at goal", Match.GetBall()->GetState().Velocity.X > 1000.0);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayNutmegTest, "JustFootball.Play.nutmegs with a pass but not by running into the rival", PlayFlags)
bool FPlayNutmegTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	// The rival stands still in the ball's path, legs open and facing the player.
	const auto StandInTheWay = [](AFootballMatch& Match)
	{
		ClearPitch(Match);
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		Rival->ResetAt(FVector(200, Match.GetBall()->GetState().Position.Y, 0), FRotator(0, 180, 0));
		Rival->SetFrozen(true);
	};

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [StandInTheWay](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		StandInTheWay(Match);
		PointAt(Controller, FVector(1500, 0, 20));
		Press(Controller, EKeys::W);
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->IsDribbling(); }, 0.5, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		// Line the rival's legs up with the foot carrying the ball.
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		const double Side = UJustFootballSettings::Get().Footballer.DribbleWidth;
		Rival->ResetAt(FVector(250, Match.GetPlayer(EFootballTeam::Home)->GetFeet().Y + Side, 0), FRotator(0, 180, 0));
		Rival->SetFrozen(true);
	})
	.Then(0.9, [this, StandInTheWay](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestFalse("running into them is no trick", Match.GetStyle().GetMoves().Contains(EStyleMove::Nutmeg));
		Release(Controller, EKeys::W);
		StandInTheWay(Match);
	})
	.Then(0.8, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// Aim along the line from the ball through the rival's feet.
		const FVector Ball = Match.GetBall()->GetState().Position;
		const FVector Legs = Match.GetPlayer(EFootballTeam::Away)->GetFeet();
		PointAt(Controller, Ball + (Legs - Ball).GetSafeNormal2D() * 700.0);
		Press(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.05, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::LeftMouseButton); })
	.Then(0.6, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("a pass through the legs is", Match.GetStyle().GetMoves().Contains(EStyleMove::Nutmeg));
		Capture(TEXT("09_nutmeg"));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlaySlideTest, "JustFootball.Play.slides in to win the ball", PlayFlags)
bool FPlaySlideTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		ClearPitch(Match);
		Match.GetPlayer(EFootballTeam::Away)->ResetAt(FVector(230, 0, 0), FRotator(0, 180, 0));
		Match.GetBall()->PlaceAt(FVector(160, 0, 0));
		Press(Controller, EKeys::RightMouseButton);
	})
	.Then(0.32, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::RightMouseButton);
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("committed to the slide", Player->IsBusy());
		TestTrue("the slide covers ground at any frame rate", Player->GetFeet().X > 60.0);
		TestTrue("won the ball", Match.GetBall()->GetLastToucher() == Player);
		Capture(TEXT("08_slide"));
	})
	.Then(1.0, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestFalse("gets back up", Match.GetPlayer(EFootballTeam::Home)->IsBusy());
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

/** Follows the boots for a while as the player runs. */
class FWatchBoots : public IAutomationLatentCommand
{
public:
	explicit FWatchBoots(FAutomationTestBase* InTest) : Test(InTest) {}

	virtual bool Update() override
	{
		constexpr double Settle = 0.5;
		constexpr double Watch = 1.2;

		const AFootballMatch* Match = FindMatch();
		if (!Match)
		{
			return true;
		}
		const double Now = Match->GetWorld()->GetTimeSeconds();
		Start = Start < 0.0 ? Now : Start;
		const double Floor = Match->GetPlayer(EFootballTeam::Home)->GetFeet().Z;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FVector Toe = BoneAt(*Match, Side == 0 ? FName("ball_l") : FName("ball_r")) - FVector(0, 0, Floor);
			if (Now - Start > Settle && Now > Last)
			{
				Lowest = FMath::Min(Lowest, Toe.Z);
				Highest = FMath::Max(Highest, Toe.Z);
				const double Speed = FVector::Dist2D(Toe, Before[Side]) / (Now - Last);
				if (Toe.Z < Planted && Before[Side].Z < Planted)
				{
					Slips.Add(Speed);
				}
			}
			Before[Side] = Toe;
		}
		Last = Now;
		if (Now - Start < Settle + Watch)
		{
			return false;
		}
		Slips.Sort();
		const double Slip = Slips.IsEmpty() ? 1.e6 : Slips[Slips.Num() / 2];
		const double Travel = Match->GetPlayer(EFootballTeam::Home)->GetVelocity().Size2D();
		Test->AddInfo(FString::Printf(TEXT("toes %.1f to %.1f, planted boots slip at %.0f of %.0f cm/s over %d samples"), Lowest, Highest, Slip, Travel, Slips.Num()));
		Test->TestTrue("the player is running", Travel > 400.0);
		Test->TestTrue("the boots reach the ground without sinking in", Lowest > -3.0 && Lowest < 5.0);
		Test->TestTrue("the feet are picked up", Highest > 15.0);
		Test->TestTrue("planted boots grip", Slip < Travel * 0.35);
		return true;
	}

private:
	static constexpr double Planted = 5.0;

	FAutomationTestBase* Test;
	double Start = -1.0;
	double Last = -1.0;
	double Lowest = 1.e6;
	double Highest = -1.e6;
	FVector Before[2] = {FVector::ZeroVector, FVector::ZeroVector};
	TArray<double> Slips;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayRunTest, "JustFootball.Play.runs with boots that grip the ground", PlayFlags)
bool FPlayRunTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		ClearPitch(Match);
		Match.GetPlayer(EFootballTeam::Home)->ResetAt(FVector(-1200, 0, 0), FRotator::ZeroRotator);
		Match.GetBall()->PlaceAt(FVector(1200, 700, 0));
		Press(Controller, EKeys::W);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	ADD_LATENT_AUTOMATION_COMMAND(FWatchBoots(this));
	return true;
}

/** Watches two AIs until someone scores, checking nothing ever leaves the cage. */
class FWatchUntilGoal : public IAutomationLatentCommand
{
public:
	explicit FWatchUntilGoal(FAutomationTestBase* InTest) : Test(InTest) {}

	virtual bool Update() override
	{
		constexpr double Patience = 60.0;
		constexpr double ShotEvery = 1.7;
		constexpr int32 MaxShots = 8;

		const AFootballMatch* Match = FindMatch();
		if (!Match || !Match->GetBall())
		{
			return false;
		}
		const FArenaTuning& Cage = UJustFootballSettings::Get().Arena;
		const double Now = Match->GetWorld()->GetTimeSeconds();
		for (const EFootballTeam Team : {EFootballTeam::Home, EFootballTeam::Away})
		{
			const FVector Feet = Match->GetPlayer(Team)->GetFeet();
			if (FMath::Abs(Feet.X) > Cage.HalfLength || FMath::Abs(Feet.Y) > Cage.HalfWidth || Feet.Z < -5.0)
			{
				Test->AddError(FString::Printf(TEXT("a player left the pitch at %s"), *Feet.ToString()));
				return true;
			}
		}
		if (Now > NextShot && Shots < MaxShots)
		{
			NextShot = Now + ShotEvery;
			Capture(FString::Printf(TEXT("ai_%02d"), Shots++));
		}
		if (Match->GetRules().GetPhase() == EMatchPhase::GoalScored)
		{
			return true;
		}
		if (Now > Patience)
		{
			Test->AddError(TEXT("nobody scored in a minute"));
			return true;
		}
		return false;
	}

private:
	FAutomationTestBase* Test;
	double NextShot = 2.5;
	int32 Shots = 0;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayAIMatchTest, "JustFootball.Play.lets two AIs play until one scores", PlayFlags)
bool FPlayAIMatchTest::RunTest(const FString&)
{
	AutomationOpenMap(FString(Arena) + TEXT("?Autoplay"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FWatchUntilGoal(this)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayGiantTest, "JustFootball.PlayPowerUps.runs into a power-up, grows and flattens the rival", PlayFlags)
bool FPlayGiantTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		ClearPitch(Match);
		Match.GetPlayer(EFootballTeam::Away)->ResetAt(FVector(620, 0, 0), FRotator(0, 180, 0));
		Match.DropPowerUp(EPowerUp::Giant, FVector(180, 0, 0));
	})
	.Then(0.8, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Capture(TEXT("p01_waiting"));
		Press(Controller, EKeys::W);
	})
	.When([](const AFootballMatch& Match) { return Match.GetNotice().IsSet(); }, 1.5, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("running into it takes it", Match.GetNotice().IsSet() && Match.GetNotice()->By == EFootballTeam::Home);
		TestEqual("it leaves the pitch", Match.GetPowerUps().GetDrops().Num(), 0);
	})
	.Then(0.12, [](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("p02_taken")); })
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsBusy(); }, 1.5, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("grown", Player->GetSize() > 1.6);
		TestTrue("feet still on the grass", FMath::Abs(Player->GetFeet().Z) < 6.0);
		TestTrue("the rival is flattened", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
	})
	.Then(0.2, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Capture(TEXT("p03_flattened"));
		Release(Controller, EKeys::W);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayFireballTest, "JustFootball.PlayPowerUps.sets a shot alight and blasts it through the rival", PlayFlags)
bool FPlayFireballTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		ClearPitch(Match);
		Match.GetPlayer(EFootballTeam::Away)->ResetAt(FVector(750, 0, 0), FRotator(0, 180, 0));
		Match.GetPlayer(EFootballTeam::Away)->SetFrozen(true);
		GiveToPlayer(Match, EPowerUp::Fireball);
	})
	.Then(0.8, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Capture(TEXT("p04_fire_boots"));
		PointAt(Controller, FVector(1500, 0, 90));
		Press(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.5, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		PointAt(Controller, FVector(1500, 0, 90));
		Release(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.06, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("the ball is alight", Match.GetBall()->GetState().bOnFire);
		TestTrue("and quick", Match.GetBall()->GetState().Velocity.Size() > 3000.0);
		Capture(TEXT("p05_fireball"));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsBusy(); }, 0.8, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("the rival is blasted", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
		TestTrue("the ball keeps going", Match.GetBall()->GetState().Velocity.X > 2000.0);
	})
	.Then(0.08, [](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("p06_blasted")); })
	.Then(0.6, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestEqual("goal", Match.GetRules().GetScore(EFootballTeam::Home), 1);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayCursesTest, "JustFootball.PlayPowerUps.freezes, shrinks and dizzies the rival", PlayFlags)
bool FPlayCursesTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		ClearPitch(Match);
		Match.GetPlayer(EFootballTeam::Away)->ResetAt(FVector(330, 130, 0), FRotator(0, 180, 0));
		GiveToPlayer(Match, EPowerUp::Freeze);
	})
	.Then(0.6, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		const AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		TestTrue("frozen solid", Rival->GetPowers().bIced && Rival->IsBusy());
		TestTrue("cannot move", Rival->GetVelocity().Size() < 5.0);
		TestFalse("the finder is fine", Match.GetPlayer(EFootballTeam::Home)->IsBusy());
		Capture(TEXT("p07_frozen"));
	})
	.Then(UJustFootballSettings::Get().PowerUps.FreezeTime - 0.5, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestFalse("thaws", Match.GetPlayer(EFootballTeam::Away)->GetPowers().bIced);
		Capture(TEXT("p08_shattered"));
	})
	.Then(0.05, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		Match.GetPlayer(EFootballTeam::Away)->ResetAt(FVector(330, 130, 0), FRotator(0, 180, 0));
		Match.GetPlayer(EFootballTeam::Away)->SetFrozen(true);
		GiveToPlayer(Match, EPowerUp::Shrink);
	})
	.Then(1.0, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		const AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		TestTrue("tiny", Rival->GetSize() < 0.6);
		TestTrue("feet still on the grass", FMath::Abs(Rival->GetFeet().Z) < 6.0);
		Capture(TEXT("p09_shrunk"));
	})
	.Then(0.05, [](AFootballMatch& Match, AFootballPlayerController&) { GiveToPlayer(Match, EPowerUp::Dizzy); })
	.Then(0.9, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("dizzy", Match.GetPlayer(EFootballTeam::Away)->GetPowers().bDizzy);
		Capture(TEXT("p10_dizzy"));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayMagnetTest, "JustFootball.PlayPowerUps.pulls the ball in with a magnet and outruns everyone on turbo", PlayFlags)
bool FPlayMagnetTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		ClearPitch(Match);
		Match.GetBall()->PlaceAt(FVector(250, 450, 0));
		GiveToPlayer(Match, EPowerUp::Magnet);
	})
	.Then(0.35, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("the ball is coming", Match.GetPlayer(EFootballTeam::Home)->IsPullingBall());
		Capture(TEXT("p11_magnet"));
	})
	.Then(1.2, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("caught", Match.GetPlayer(EFootballTeam::Home)->IsDribbling());
		GiveToPlayer(Match, EPowerUp::Turbo);
		Press(Controller, EKeys::LeftControl);
		Press(Controller, EKeys::W);
	})
	.Then(0.75, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("faster than anyone can sprint", Player->GetVelocity().Size2D() > UJustFootballSettings::Get().Footballer.SprintSpeed * 1.3);
		TestTrue("still has the ball", Player->IsDribbling());
		Capture(TEXT("p12_turbo"));
		Release(Controller, EKeys::W);
		Release(Controller, EKeys::LeftControl);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayBeachBallTest, "JustFootball.PlayPowerUps.dribbles a beach ball and leaps in moon gravity", PlayFlags)
bool FPlayBeachBallTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		ClearPitch(Match);
		GiveToPlayer(Match, EPowerUp::BeachBall);
	})
	.Then(0.4, [](AFootballMatch&, AFootballPlayerController& Controller) { Press(Controller, EKeys::W); })
	.Then(0.6, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("the ball is huge", Match.GetBall()->GetSwell() > 25.0);
		TestTrue("and can still be dribbled", Match.GetPlayer(EFootballTeam::Home)->IsDribbling());
		Capture(TEXT("p13_beach_ball"));
	})
	.Then(0.05, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::W);
		GiveToPlayer(Match, EPowerUp::MoonGravity);
		Press(Controller, EKeys::SpaceBar);
	})
	.Then(0.5, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::SpaceBar); })
	.Then(1.1, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("floating high above the pitch", Match.GetPlayer(EFootballTeam::Home)->GetFeet().Z > 350.0);
		Capture(TEXT("p14_moon"));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayGalleryTest, "JustFootball.PlayPowerUps.shows every kind, and clears them away for a kickoff", PlayFlags)
bool FPlayGalleryTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		ClearPitch(Match);
		for (int32 Index = 0; Index < Football::PowerUpCount; ++Index)
		{
			const bool bNear = Index < 5;
			const int32 Column = bNear ? Index : Index - 5;
			Match.DropPowerUp(static_cast<EPowerUp>(Index), FVector(bNear ? 60.0 : 480.0, (Column - (bNear ? 2.0 : 1.5)) * 260.0, 0.0));
		}
	})
	.Then(1.93, [](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("p15_gallery")); })
	.Then(0.2, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		// Over the line at the other end: the pitch is reset for the next kickoff.
		Match.GetBall()->PlaceAt(FVector(1560, 0, 0));
	})
	.Then(UJustFootballSettings::Get().Match.CelebrationTime + 0.5, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("kickoff", Match.GetRules().GetPhase() == EMatchPhase::Kickoff);
		TestEqual("pitch is clear", Match.GetPowerUps().GetDrops().Num(), 0);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

#endif
