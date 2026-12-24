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
	const TCHAR* Arena = TEXT("/Game/Maps/Arena1v1");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayShootTest, "JustFootball.Play.dribbles and scores with a perfect shot", PlayFlags)
bool FPlayShootTest::RunTest(const FString&)
{
	AutomationOpenMap(Arena, true);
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
	AutomationOpenMap(Arena, true);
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
	AutomationOpenMap(Arena, true);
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
		TestTrue("flick plus bicycle kick is a Golazo", Match.GetStyle().IsGolazo(EFootballTeam::Home, UJustFootballSettings::Get().Match));
		TestTrue("the ball flies at goal", Match.GetBall()->GetState().Velocity.X > 1000.0);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayNutmegTest, "JustFootball.Play.nutmegs with a pass but not by running into the rival", PlayFlags)
bool FPlayNutmegTest::RunTest(const FString&)
{
	AutomationOpenMap(Arena, true);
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
	AutomationOpenMap(Arena, true);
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
	AutomationOpenMap(Arena, true);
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

#endif
