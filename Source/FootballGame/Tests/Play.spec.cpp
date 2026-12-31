#include "Ball/MatchBall.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Core/JustFootballSettings.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/LockerSave.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "Match/FootballArena.h"
#include "Match/FootballMatch.h"
#include "Match/MatchState.h"
#include "Match/Tutorial.h"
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

	/** Always on the rooftop, so that the pictures can be compared. PlayVenues is the test for the rest. */
	const TCHAR* Arena = TEXT("/Game/Maps/Arena1v1?game=Match?Venue=Rooftop");

	/** Power-ups only appear when the test drops them. */
	const TCHAR* PlainArena = TEXT("/Game/Maps/Arena1v1?game=Match?Venue=Rooftop?NoPowerUps");

	/** Plain again, with the on-screen controls up. */
	const TCHAR* TouchArena = TEXT("/Game/Maps/Arena1v1?game=Match?Venue=Rooftop?NoPowerUps?Touch");

	/** With nobody else on the pitch. */
	const TCHAR* TutorialArena = TEXT("/Game/Maps/Arena1v1?game=Match?Tutorial");

	/** With a teammate, against two rivals. */
	const TCHAR* TeamArena = TEXT("/Game/Maps/Arena1v1?game=Match?Mode=2v2?Venue=Rooftop?NoPowerUps");

	/** For the tests that can play in any mode, -JFMode=2v2 says which. */
	FString AskedMode(const TCHAR* Usual)
	{
		FString Mode(Usual);
		FParse::Value(FCommandLine::Get(), TEXT("JFMode="), Mode);
		return Mode;
	}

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
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		Rival->ResetAt(FVector(230, 0, 0), FRotator(0, 180, 0));
		Rival->SetFrozen(false);
		Match.GetBall()->PlaceAt(FVector(170, 0, 0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsDribbling(); }, 1.0, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// They have the ball, and stand still with it.
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		TestTrue("the rival has the ball", Match.GetBall()->GetLastToucher() == Rival);
		Rival->SetFrozen(true);
		Press(Controller, EKeys::RightMouseButton);
	})
	.Then(0.32, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::RightMouseButton);
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("committed to the slide", Player->IsBusy());
		TestTrue("the slide covers ground at any frame rate", Player->GetFeet().X > 60.0);
		TestTrue("won the ball", Match.GetBall()->GetLastToucher() == Player);
		TestTrue("knocked loose, not hammered up the pitch", Match.GetBall()->GetState().Velocity.Size2D() < 500.0);
		TestTrue("and the rival knocked off balance", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
		Capture(TEXT("08_slide"));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->IsDribbling(); }, 0.6, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestFalse("gets back up", Match.GetPlayer(EFootballTeam::Home)->IsBusy());
		TestTrue("with the ball at their feet", Match.GetPlayer(EFootballTeam::Home)->IsDribbling());
		Capture(TEXT("08_slide_won"));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlaySlidePaceTest, "JustFootball.Play.sends a rival on past the ball when they are sprinting", PlayFlags)
bool FPlaySlidePaceTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const TSharedRef<FVector> Tackled = MakeShared<FVector>(FVector::ZeroVector);
	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		FFootballerIntent Sprinting;
		Sprinting.Move = FVector2D(-1.0, 0.0);
		Sprinting.bSprint = true;
		Sprinting.AimPoint = FVector(-1500, 0, 0);

		ClearPitch(Match);
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		Rival->GetController()->SetActorTickEnabled(false);
		Rival->ResetAt(FVector(1000, 0, 0), FRotator(0, 180, 0));
		Rival->SetFrozen(false);
		Rival->SetIntent(Sprinting);
		Match.GetBall()->PlaceAt(FVector(930, 0, 0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsDribbling() && Match.GetBall()->GetState().Position.X < 380.0; }, 2.0, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("flat out", Match.GetPlayer(EFootballTeam::Away)->GetVelocity().Size2D() > 850.0);
		Press(Controller, EKeys::RightMouseButton);
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsBusy(); }, 0.5, [this, Tackled](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::RightMouseButton);
		TestTrue("won the ball", Match.GetBall()->GetLastToucher() == Match.GetPlayer(EFootballTeam::Home));
		*Tackled = Match.GetPlayer(EFootballTeam::Away)->GetFeet();
	})
	.Then(0.25, [](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("08_slide_past")); })
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->IsDribbling(); }, 0.4, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("the player has the ball", Match.GetPlayer(EFootballTeam::Home)->IsDribbling());
		TestTrue("before the rival is back", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
	})
	.When([](const AFootballMatch& Match) { return !Match.GetPlayer(EFootballTeam::Away)->IsBusy(); }, 1.0, [this, Tackled](AFootballMatch& Match, AFootballPlayerController&)
	{
		const double Past = Tackled->X - Match.GetPlayer(EFootballTeam::Away)->GetFeet().X;
		TestTrue(FString::Printf(TEXT("three or four metres past: %.0f"), Past), Past > 290.0 && Past < 420.0);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayStaggerTest, "JustFootball.Play.sends a rival reeling who was only standing there", PlayFlags)
bool FPlayStaggerTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const TSharedRef<FVector> Tackled = MakeShared<FVector>(FVector::ZeroVector);
	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		FFootballerIntent Standing;
		Standing.AimPoint = FVector(150, -800, 0);

		// Side on, with the ball between them.
		ClearPitch(Match);
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		Rival->GetController()->SetActorTickEnabled(false);
		Rival->ResetAt(FVector(200, 40, 0), FRotator(0, -90, 0));
		Rival->SetFrozen(false);
		Rival->SetIntent(Standing);
		Match.GetBall()->PlaceAt(FVector(170, -30, 0));
	})
	.Then(0.3, [](AFootballMatch&, AFootballPlayerController& Controller) { Press(Controller, EKeys::RightMouseButton); })
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsBusy(); }, 0.8, [this, Tackled](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::RightMouseButton);
		TestTrue("tackled", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
		*Tackled = Match.GetPlayer(EFootballTeam::Away)->GetFeet();
	})
	.Then(0.11, [](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("08b_reel_1")); })
	.Then(0.23, [](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("08b_reel_2")); })
	.Then(0.23, [](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("08b_reel_3")); })
	.When([](const AFootballMatch& Match) { return !Match.GetPlayer(EFootballTeam::Away)->IsBusy(); }, 1.0, [this, Tackled](AFootballMatch& Match, AFootballPlayerController&)
	{
		const FVector Knocked = Match.GetPlayer(EFootballTeam::Away)->GetFeet() - *Tackled;
		TestTrue(FString::Printf(TEXT("knocked away from where they stood: %s"), *Knocked.ToCompactString()), Knocked.Size2D() > 90.0 && Knocked.X > 50.0);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayScrambleTest, "JustFootball.Play.leaves the ball for either of them after a slide through somebody", PlayFlags)
bool FPlayScrambleTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		FFootballerIntent Standing;
		Standing.AimPoint = FVector(1500, 0, 0);

		ClearPitch(Match);
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		Rival->GetController()->SetActorTickEnabled(false);
		Rival->ResetAt(FVector(230, 0, 0), FRotator::ZeroRotator);
		Rival->SetFrozen(false);
		Rival->SetIntent(Standing);
		Match.GetBall()->PlaceAt(FVector(290, 0, 0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsDribbling(); }, 1.0, [](AFootballMatch&, AFootballPlayerController&) {})
	.Then(0.4, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// They stand between the player and the ball.
		const AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		const FVector Way = (Match.GetBall()->GetState().Position - Rival->GetFeet()).GetSafeNormal2D();
		Match.GetPlayer(EFootballTeam::Home)->ResetAt(Rival->GetFeet() - Way * 200.0, Way.Rotation());
		Press(Controller, EKeys::RightMouseButton);
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsBusy(); }, 0.4, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::RightMouseButton);
		TestTrue("got to it", Match.GetBall()->GetLastToucher() == Match.GetPlayer(EFootballTeam::Home));
	})
	.Then(0.4, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("one is still down", Match.GetPlayer(EFootballTeam::Home)->IsBusy());
		TestTrue("and so is the other", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
		Capture(TEXT("08_scramble"));
	})
	.When([](const AFootballMatch& Match) { return !Match.GetPlayer(EFootballTeam::Home)->IsBusy(); }, 0.5, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		const FVector Ball = Match.GetBall()->GetState().Position;
		const double Mine = FVector::Dist2D(Match.GetPlayer(EFootballTeam::Home)->GetFeet(), Ball);
		const double Theirs = FVector::Dist2D(Match.GetPlayer(EFootballTeam::Away)->GetFeet(), Ball);
		TestTrue(FString::Printf(TEXT("about as far for both: %.0f and %.0f"), Mine, Theirs), FMath::Abs(Mine - Theirs) < 50.0);
	})
	.Then(0.05, [this](AFootballMatch& Match, AFootballPlayerController&) { TestFalse("up together", Match.GetPlayer(EFootballTeam::Away)->IsBusy()); });
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayMissTest, "JustFootball.Play.pays for a slide that gets to nothing", PlayFlags)
bool FPlayMissTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		ClearPitch(Match);
		Match.GetBall()->PlaceAt(FVector(1000, 600, 0));
		Press(Controller, EKeys::RightMouseButton);
	})
	.Then(0.95, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::RightMouseButton);
		TestTrue("still on the floor", Match.GetPlayer(EFootballTeam::Home)->IsBusy());
	})
	.Then(0.3, [this](AFootballMatch& Match, AFootballPlayerController&) { TestFalse("then up", Match.GetPlayer(EFootballTeam::Home)->IsBusy()); });
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

namespace
{
	/** What to press for a trick, and what should come of it. */
	struct FTrickKeys
	{
		const TCHAR* Name;
		ESkill Skill;
		TArray<FKey> Held;

		/** Which way they should come out of it. */
		FVector2D Way;
	};

	const TArray<FTrickKeys>& AllTricks()
	{
		static const TArray<FTrickKeys> Tricks = {
			{TEXT("step-over"), ESkill::StepOver, {EKeys::W, EKeys::D}, FVector2D(0.7, 0.7)},
			{TEXT("elastico"), ESkill::Elastico, {EKeys::W, EKeys::A}, FVector2D(0.7, -0.7)},
			{TEXT("ball roll"), ESkill::BallRoll, {EKeys::LeftShift, EKeys::A}, FVector2D(0.0, -1.0)},
			{TEXT("drag-back"), ESkill::DragBack, {EKeys::S}, FVector2D(-1.0, 0.0)},
			{TEXT("roulette"), ESkill::Roulette, {EKeys::W}, FVector2D(1.0, 0.0)},
			{TEXT("fake shot"), ESkill::FakeShot, {EKeys::W, EKeys::LeftMouseButton}, FVector2D(1.0, 0.0)},
		};
		return Tricks;
	}

	/** The player has the ball, and the rival comes at them doing only what Rushing says. */
	void FaceUp(AFootballMatch& Match, const FFootballerIntent& Rushing)
	{
		ClearPitch(Match);
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		Rival->GetController()->SetActorTickEnabled(false);
		Rival->ResetAt(FVector(330, 0, 0), FRotator(0, 180, 0));
		Rival->SetFrozen(false);
		Rival->SetIntent(Rushing);
	}

	double Gap(const AFootballMatch& Match)
	{
		return FVector::Dist2D(Match.GetPlayer(EFootballTeam::Home)->GetFeet(), Match.GetPlayer(EFootballTeam::Away)->GetFeet());
	}
}

/** One for each trick on the ground: the keys do it, and it leaves a rival who is running in standing. */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FPlaySkillTest, "JustFootball.PlaySkills.gets past the rival with a", PlayFlags)
void FPlaySkillTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const FTrickKeys& Trick : AllTricks())
	{
		OutBeautifiedNames.Add(Trick.Name);
		OutTestCommands.Add(Trick.Name);
	}
}

bool FPlaySkillTest::RunTest(const FString& Name)
{
	const FTrickKeys Trick = *AllTricks().FindByPredicate([&Name](const FTrickKeys& Each) { return Name == Each.Name; });
	const FString Picture = FString::Printf(TEXT("s_%s"), *Name.Replace(TEXT(" "), TEXT("_")));
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		FFootballerIntent Rushing;
		Rushing.Move = FVector2D(-0.6, 0.0);
		Rushing.AimPoint = FVector(-1500, 0, 0);
		FaceUp(Match, Rushing);
		PointAt(Controller, FVector(1500, 0, 100));
	})
	.When([](const AFootballMatch& Match) { return Gap(Match) < 270.0; }, 2.0, [this, Trick](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("has the ball", Match.GetPlayer(EFootballTeam::Home)->IsDribbling());
		for (const FKey& Key : Trick.Held)
		{
			Press(Controller, Key);
		}
	})
	.Then(0.05, [](AFootballMatch&, AFootballPlayerController& Controller) { Press(Controller, EKeys::E); })
	.Then(0.05, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::E); })
	.Then(0.04, [Trick](AFootballMatch&, AFootballPlayerController& Controller)
	{
		// The second tap of the two.
		if (Trick.Skill == ESkill::Elastico)
		{
			Press(Controller, EKeys::E);
		}
	})
	.Then(0.03, [this, Trick, Picture](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::E);
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("the keys do it", Player->GetSkill() == Trick.Skill);
		TestTrue("nobody can take the ball off them", Player->IsBallSafe());
		Capture(Picture + TEXT("_1"));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsBusy(); }, 0.5, [this, Trick](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("the rival falls for it", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
		TestTrue("which is stylish", Match.GetStyle().GetMoves().Contains(Football::StyleMoveFor(Trick.Skill)));
	})
	.Then(0.08, [Picture](AFootballMatch&, AFootballPlayerController&) { Capture(Picture + TEXT("_2")); })
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->GetSkill() == ESkill::None; }, 1.0,
		[this, Trick](AFootballMatch& Match, AFootballPlayerController&)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("over soon", Player->GetSkill() == ESkill::None);
		TestTrue("still has the ball", Player->IsDribbling() && Match.GetBall()->GetLastToucher() == Player);
		TestTrue("comes out the way they were pointing", FVector2D::DotProduct(FVector2D(Player->GetVelocity()).GetSafeNormal(), Trick.Way.GetSafeNormal()) > 0.6);
		Capture(FString::Printf(TEXT("s_%s_3"), *FString(Trick.Name).Replace(TEXT(" "), TEXT("_"))));
	})
	.Then(0.35, [this, Trick](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("gets away with it", Player->IsDribbling() && Match.GetBall()->GetLastToucher() == Player);
		TestFalse("no shot comes of a fake", Player->GetStrikeCharge().IsSet());
		for (const FKey& Key : Trick.Held)
		{
			Release(Controller, Key);
		}
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayStandFirmTest, "JustFootball.PlaySkills.fools nobody who stands firm, or has just seen that one", PlayFlags)
bool FPlayStandFirmTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const auto StepOver = [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Press(Controller, EKeys::D);
		Press(Controller, EKeys::E);
	};
	const auto LetGo = [](AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::E);
		Release(Controller, EKeys::D);
	};

	/** Walks up to them. */
	const auto Jockey = [](bool bCareful)
	{
		FFootballerIntent Intent;
		Intent.Move = FVector2D(-0.15, 0.0);
		Intent.AimPoint = FVector(-1500, 0, 0);
		Intent.bCloseControl = bCareful;
		return Intent;
	};

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [Jockey](AFootballMatch& Match, AFootballPlayerController&) { FaceUp(Match, Jockey(true)); })
	.When([](const AFootballMatch& Match) { return Gap(Match) < 240.0; }, 3.0, StepOver)
	.Then(0.35, [this, LetGo](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestFalse("not somebody in close control", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
		TestFalse("so there is no style in it", Match.GetStyle().GetMoves().Contains(EStyleMove::StepOver));
		LetGo(Controller);
	})
	.Then(0.6, [Jockey](AFootballMatch& Match, AFootballPlayerController&) { FaceUp(Match, Jockey(false)); })
	.When([](const AFootballMatch& Match) { return Gap(Match) < 240.0; }, 3.0, StepOver)
	.Then(0.35, [this, LetGo](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		TestTrue("somebody who is not", Rival->IsBusy());
		TestFalse("but only once", Rival->FallFor(ESkill::StepOver));
		TestTrue("and something else can still catch them out", Rival->FallFor(ESkill::Roulette));
		LetGo(Controller);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlaySkillTackleTest, "JustFootball.PlaySkills.leaves a tackler on the floor", PlayFlags)
bool FPlaySkillTackleTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FFootballerIntent Running;
	Running.Move = FVector2D(-0.6, 0.0);
	Running.AimPoint = FVector(-1500, 0, 0);

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [Running](AFootballMatch& Match, AFootballPlayerController&) { FaceUp(Match, Running); })
	.When([](const AFootballMatch& Match) { return Gap(Match) < 280.0; }, 2.0, [Running](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		FFootballerIntent Sliding = Running;
		Sliding.bLungeHeld = true;
		Match.GetPlayer(EFootballTeam::Away)->SetIntent(Sliding);
		Press(Controller, EKeys::W);
		Press(Controller, EKeys::E);
	})
	.Then(0.12, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("the rival goes in", Match.GetPlayer(EFootballTeam::Away)->IsSliding());
		TestTrue("as the player spins", Match.GetPlayer(EFootballTeam::Home)->GetSkill() == ESkill::Roulette);
		Capture(TEXT("s_tackler"));
	})
	.Then(0.7, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("and comes away with it", Player->IsDribbling() && Match.GetBall()->GetLastToucher() == Player);
		Release(Controller, EKeys::E);
		Release(Controller, EKeys::W);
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
		/** They score two or three a minute, so one in ten matches goes a whole minute without. */
		constexpr double Patience = 120.0;
		constexpr double ShotEvery = 1.7;
		constexpr int32 MaxShots = 8;

		const AFootballMatch* Match = FindMatch();
		if (!Match || !Match->GetBall())
		{
			return false;
		}
		const FArenaTuning& Cage = AMatchState::In(Match)->GetArena();
		const double Now = Match->GetWorld()->GetTimeSeconds();
		for (const AFootballer* Player : Match->GetPlayers())
		{
			const FVector Feet = Player->GetFeet();
			if (FMath::Abs(Feet.X) > Cage.HalfLength || FMath::Abs(Feet.Y) > Cage.HalfWidth || Feet.Z < -5.0)
			{
				Test->AddError(FString::Printf(TEXT("a player left the pitch at %s"), *Feet.ToString()));
				return true;
			}
		}
		if (Now > NextShot && Shots < MaxShots)
		{
			NextShot = Now + ShotEvery;
			Capture(FString::Printf(TEXT("ai_%s_%02d"), *Football::ModeName(AMatchState::In(Match)->GetMode()).ToString(), Shots++));
		}
		if (Match->GetRules().GetPhase() == EMatchPhase::GoalScored)
		{
			return true;
		}
		if (Now > Patience)
		{
			Test->AddError(TEXT("nobody scored in two minutes"));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayAITeamsTest, "JustFootball.PlayTeams.lets four AIs play until one scores", PlayFlags)
bool FPlayAITeamsTest::RunTest(const FString&)
{
	AutomationOpenMap(TEXT("/Game/Maps/Arena1v1?game=Match?Mode=2v2?Venue=Rooftop?Autoplay"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FWatchUntilGoal(this)));
	return true;
}

namespace
{
	bool IsIn(const AFootballMatch& Match, EMatchPhase Phase)
	{
		return Match.GetRules().GetPhase() == Phase;
	}

	/** Puts the ball in one goal or the other until somebody has won, which takes two goals in a 1v1. */
	void WinBy(FPlayScript& Script, EFootballTeam Winner, int32 Goals = 2)
	{
		constexpr double Patience = 12.0;
		constexpr double PastTheLine = 60.0;

		for (int32 Goal = 0; Goal < Goals; ++Goal)
		{
			Script.When([](const AFootballMatch& Match) { return IsIn(Match, EMatchPhase::Playing); }, Patience, [Winner](AFootballMatch& Match, AFootballPlayerController&)
			{
				Match.GetBall()->PlaceAt(FVector((AMatchState::In(&Match)->GetArena().HalfLength + PastTheLine) * Football::AttackSign(Winner), 0, 0));
			})
			.When([](const AFootballMatch& Match) { return !IsIn(Match, EMatchPhase::Playing); }, Patience, [](AFootballMatch&, AFootballPlayerController&) {});
		}
		Script.When([](const AFootballMatch& Match) { return IsIn(Match, EMatchPhase::Finished); }, Patience, [](AFootballMatch&, AFootballPlayerController&) {});
	}

	/** Wins a match and then loses the rematch, looking at what each pays. */
	void PlayForMoney(FAutomationTestBase& Test, bool bThumbs)
	{
		const FMoneyTuning& Money = UJustFootballSettings::Get().Money;
		const int32 ForWinning = 2 * (Money.Win + Money.Goal) + Money.FirstWinOfDay;
		const int32 ForBoth = ForWinning + 2 * Money.Loss;

		UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0);
		AutomationOpenMap(bThumbs ? TouchArena : PlainArena, true);
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FUntilCommand([]() { return IsLive(); }, [&Test]() { Test.AddError(TEXT("match never went live")); return true; }, 30.f)));

		FPlayScript* Script = new FPlayScript();
		WinBy(*Script, EFootballTeam::Home);
		Script->Then(2.5, [&Test, bThumbs, ForWinning](AFootballMatch& Match, AFootballPlayerController&)
		{
			const AMatchState& State = *AMatchState::In(&Match);
			Test.TestEqual("a win, two goals and the first win of the day", MatchPay::Total(State.GetPay()), ForWinning);
			Test.TestEqual("shown", State.GetCoins(), ForWinning);
			Test.TestEqual("and saved", ULockerSave::Load()->Wallet.GetCoins(), ForWinning);
			Capture(bThumbs ? TEXT("t10_pay") : TEXT("20_pay"));
		})
		.Then(0.2, [](AFootballMatch&, AFootballPlayerController& Controller)
		{
			Press(Controller, EKeys::R);
			Release(Controller, EKeys::R);
		})
		.When([](const AFootballMatch& Match) { return IsIn(Match, EMatchPhase::Playing); }, 12.0, [&Test](AFootballMatch& Match, AFootballPlayerController&)
		{
			Test.TestTrue("a rematch starts again from nothing", AMatchState::In(&Match)->GetPay().IsEmpty());
		});
		WinBy(*Script, EFootballTeam::Away);
		Script->Then(2.0, [&Test, bThumbs, ForBoth](AFootballMatch& Match, AFootballPlayerController&)
		{
			Test.TestEqual("a little for losing", AMatchState::In(&Match)->GetCoins(), ForBoth);
			Test.TestEqual("saved too", ULockerSave::Load()->Wallet.GetCoins(), ForBoth);
			Capture(bThumbs ? TEXT("t11_pay_lost") : TEXT("21_pay_lost"));
		})
		.Then(0.2, [](AFootballMatch&, AFootballPlayerController&) { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });
		FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayMoneyTest, "JustFootball.Play.pays for a match, more for winning than losing", PlayFlags)
bool FPlayMoneyTest::RunTest(const FString&)
{
	PlayForMoney(*this, false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchMoneyTest, "JustFootball.PlayTouch.pays for a match on a phone", PlayFlags)
bool FPlayTouchMoneyTest::RunTest(const FString&)
{
	PlayForMoney(*this, true);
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
		TestTrue("running into it takes it", Match.GetNotice().IsSet() && Match.GetNotice()->By == 0);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayCursesTest, "JustFootball.PlayPowerUps.freezes and shrinks the rival, and dizzies everybody", PlayFlags)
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
		TestTrue("the rival is dizzy", Match.GetPlayer(EFootballTeam::Away)->GetPowers().bDizzy);
		TestTrue("and so is whoever took it", Match.GetPlayer(EFootballTeam::Home)->GetPowers().bDizzy);
		Capture(TEXT("p10_dizzy"));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayFrozenBallTest, "JustFootball.PlayPowerUps.freezes the ball with the rival, so that it still has to be won", PlayFlags)
bool FPlayFrozenBallTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const TSharedRef<FVector> Froze = MakeShared<FVector>();
	const auto IsRivals = [](const AFootballMatch& Match)
	{
		return Match.GetPlayer(EFootballTeam::Away)->IsDribbling() && Match.GetBall()->GetLastToucher() == Match.GetPlayer(EFootballTeam::Away);
	};

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		Match.GetPlayer(EFootballTeam::Home)->ResetAt(FVector(-200, 0, 0), FRotator::ZeroRotator);
		Match.GetPlayer(EFootballTeam::Away)->ResetAt(FVector(330, 0, 0), FRotator(0, 180, 0));
		Match.GetBall()->PlaceAt(FVector(270, 0, 0));
	})
	.When(IsRivals, 1.0, [](AFootballMatch& Match, AFootballPlayerController&) { GiveToPlayer(Match, EPowerUp::Freeze); })
	.When([](const AFootballMatch& Match) { return Match.GetBall()->IsIced(); }, 0.5, [this, Froze](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("the ball is in ice", Match.GetBall()->IsIced());
		*Froze = Match.GetBall()->GetState().Position;
		PointAt(Controller, *Froze + FVector(300, 0, 0));
		Press(Controller, EKeys::W);
	})
	.When([Froze](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->GetFeet().X > Froze->X - 90.0; }, 1.2, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		// Right up to it, with a shot held ready.
		Release(Controller, EKeys::W);
		Press(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.5, [this, Froze, IsRivals](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("still frozen", Match.GetBall()->IsIced());
		TestEqual("it has not moved", Match.GetBall()->GetState().Position, *Froze);
		TestFalse("no shot can be wound up", Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().IsSet());
		TestTrue("it is still the rival's", IsRivals(Match));
		Capture(TEXT("p07b_frozen_ball"));
	})
	.When([](const AFootballMatch& Match) { return !Match.GetBall()->IsIced(); }, 3.0, [this, IsRivals](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestFalse("they thaw together", Match.GetPlayer(EFootballTeam::Away)->GetPowers().bIced);
		TestTrue("and the rival has the ball", IsRivals(Match));
		Release(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("a tap does not take it off them", Match.GetPlayer(EFootballTeam::Away)->IsDribbling());
		Press(Controller, EKeys::RightMouseButton);
	})
	.Then(0.25, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::RightMouseButton);
		TestTrue("a tackle wins it", Match.GetBall()->GetLastToucher() == Match.GetPlayer(EFootballTeam::Home));
		TestTrue("and knocks them off balance", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
		Capture(TEXT("p07c_tackled"));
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

namespace
{
	constexpr int32 LeftThumb = 0;
	constexpr int32 RightThumb = 1;
	const FVector2D StickSpot(260.0, 780.0);

	/** At is in the touchscreen's own 1080p pixels. */
	void Touch(AFootballPlayerController& Controller, int32 Thumb, ETouchType::Type Type, const FVector2D& At)
	{
		int32 Width = 0;
		int32 Height = 0;
		Controller.GetViewportSize(Width, Height);
		const FTouchId Id(IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), static_cast<ETouchIndex::Type>(Thumb));

		// There is no window at all when nothing is being rendered.
		const double PixelScale = Height > 0 ? Height / FTouchscreen::Height : 1.0;
		Controller.InputTouch(Id, Type, At * PixelScale, Type == ETouchType::Ended ? 0.f : 1.f, 0);
	}

	FVector2D ButtonSpot(const AFootballPlayerController& Controller, EThumbButton Button)
	{
		return Controller.GetTouchscreen().GetButton(Button).Centre;
	}
}

namespace
{
	/** The ball rolls down the pitch from here, off this rival's boot. */
	void GiveAway(AFootballMatch& Match, AFootballer* Rival, const FVector& From)
	{
		FTouchResult Loose;
		Loose.Kind = ETouchKind::Pass;
		Loose.Velocity = FVector(-700, 0, 0);
		Match.GetBall()->PlaceAt(From);
		Match.GetBall()->Strike(Rival, Loose);
	}

	/** The player has the ball with a teammate ahead of them to the right, and both rivals are out of it. */
	void ClearPitchForTwo(AFootballMatch& Match)
	{
		for (const int32 Seat : {1, 3})
		{
			Match.GetPlayer(Seat)->ResetAt(FVector(1700, Seat == 1 ? -950 : -800, 0), FRotator(0, 180, 0));
			Match.GetPlayer(Seat)->SetFrozen(true);
		}
		Match.GetPlayer(2)->ResetAt(FVector(350, 450, 0), FRotator(0, 180, 0));
		Match.GetPlayer(2)->SetFrozen(true);
		Match.GetPlayer(0)->ResetAt(FVector(-400, -200, 0), FRotator::ZeroRotator);
		Match.GetBall()->PlaceAt(FVector(-330, -200, 0));
	}

	/** Passes to the teammate, and then calls for it back. */
	void PassAndCall(FPlayScript& Script, FAutomationTestBase& Test, const TCHAR* Shots, TFunction<void(AFootballPlayerController&)> Down, TFunction<void(AFootballPlayerController&)> Up)
	{
		constexpr double Arrival = 1.6;
		constexpr double Return = 5.0;
		const FString Prefix(Shots);
		Script.Then(0.1, [&Test](AFootballMatch& Match, AFootballPlayerController&)
		{
			const AMatchState& State = *AMatchState::In(&Match);
			if (Test.TestEqual("players", Match.GetPlayers().Num(), 4))
			{
				for (const AFootballer* Player : Match.GetPlayers())
				{
					const FColor Shirt = Player->GetAvatar()->GetWorn().ShirtColour;
					Test.TestTrue("home is blue and away is red", Player->GetTeam() == EFootballTeam::Home ? Shirt.B > 180 && Shirt.R < 90 : Shirt.R > 180 && Shirt.B < 90);
					Test.TestTrue("on the pitch", FMath::Abs(Player->GetFeet().X) < State.GetArena().HalfLength && FMath::Abs(Player->GetFeet().Y) < State.GetArena().HalfWidth);
				}
			}
			Test.TestTrue("on the bigger pitch", Match.GetBall()->GetArena().HalfLength > UJustFootballSettings::Get().Arena.HalfLength);
			ClearPitchForTwo(Match);
		})
		.Then(0.5, [&Test, Prefix, Down](AFootballMatch& Match, AFootballPlayerController& Controller)
		{
			Test.TestTrue("dribbling", Match.GetPlayer(0)->IsDribbling());
			Test.TestTrue("somebody to pass to", Match.GetPlayer(0)->FindReceiver() == Match.GetPlayer(2));
			Capture(Prefix + TEXT("_1_before"));
			Down(Controller);
		})
		.Then(0.1, [&Test, Up](AFootballMatch& Match, AFootballPlayerController& Controller)
		{
			Up(Controller);
			Test.TestTrue("it is meant for them", Match.GetBall()->GetMeantFor() == Match.GetPlayer(2));

			// Nobody can take a ball down while they are frozen.
			Match.GetPlayer(2)->SetFrozen(false);
		})
		.When([](const AFootballMatch& Match) { return Match.GetPlayer(2)->IsDribbling(); }, Arrival, [&Test](AFootballMatch& Match, AFootballPlayerController&)
		{
			Test.TestTrue("the pass gets to them", Match.GetPlayer(2)->IsDribbling());
			Test.TestFalse("without a tackle", Match.GetPlayer(0)->IsBusy());
			Test.TestNull("and then it is theirs, and meant for nobody", Match.GetBall()->GetMeantFor());
		})
		.Then(0.2, [&Test, Down](AFootballMatch& Match, AFootballPlayerController& Controller)
		{
			Test.TestTrue("they have it", Match.GetPlayer(0)->GetMateOnBall() == Match.GetPlayer(2));
			Down(Controller);
		})
		.Then(0.1, [&Test, Prefix, Up](AFootballMatch& Match, AFootballPlayerController& Controller)
		{
			Test.TestTrue("asks for it back", Match.GetPlayer(0)->IsCalling());
			Test.TestFalse("does not slide in on them", Match.GetPlayer(0)->IsBusy());
			Capture(Prefix + TEXT("_2_calling"));
			Up(Controller);
		})
		.When([](const AFootballMatch& Match) { return Match.GetPlayer(0)->IsDribbling(); }, Return, [&Test, Prefix](AFootballMatch& Match, AFootballPlayerController&)
		{
			Test.TestTrue("and gets it", Match.GetPlayer(0)->IsDribbling());
			Capture(Prefix + TEXT("_3_returned"));
		})
		.Then(0.2, [](AFootballMatch&, AFootballPlayerController&) {});
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayPassTest, "JustFootball.PlayTeams.passes with right click and calls for it back", PlayFlags)
bool FPlayPassTest::RunTest(const FString&)
{
	AutomationOpenMap(TeamArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FPlayScript* Script = new FPlayScript();
	PassAndCall(*Script, *this, TEXT("team"), [](AFootballPlayerController& Controller) { Press(Controller, EKeys::RightMouseButton); },
		[](AFootballPlayerController& Controller) { Release(Controller, EKeys::RightMouseButton); });
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchPassTest, "JustFootball.PlayTeams.passes with a thumb and calls for it back", PlayFlags)
bool FPlayTouchPassTest::RunTest(const FString&)
{
	AutomationOpenMap(FString(TeamArena) + TEXT("?Touch"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FPlayScript* Script = new FPlayScript();
	PassAndCall(*Script, *this, TEXT("t_team"), [](AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Pass)); },
		[](AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Pass)); });
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayFirstTimePassTest, "JustFootball.PlayTeams.passes on with right click a ball that a rival has given away", PlayFlags)
bool FPlayFirstTimePassTest::RunTest(const FString&)
{
	AutomationOpenMap(TeamArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		ClearPitchForTwo(Match);
		GiveAway(Match, Match.GetPlayer(1), FVector(200, -200, 0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetBall()->GetState().Position.X < -170.0; }, 1.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("nobody has touched it since", Match.GetBall()->GetLastToucher() == Match.GetPlayer(1));
		Match.GetPlayer(2)->SetFrozen(false);
		Press(Controller, EKeys::RightMouseButton);
	})
	.Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::RightMouseButton);
		TestFalse("no tackle on a ball that is coming to them", Match.GetPlayer(0)->IsSliding());
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(2)->IsDribbling(); }, 2.0, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("it gets to the teammate", Match.GetPlayer(2)->IsDribbling());
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTeamTackleTest, "JustFootball.PlayTeams.still tackles with right click when a rival has the ball", PlayFlags)
bool FPlayTeamTackleTest::RunTest(const FString&)
{
	AutomationOpenMap(TeamArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		ClearPitchForTwo(Match);
		Match.GetPlayer(1)->ResetAt(FVector(0, -200, 0), FRotator(0, 180, 0));
		Match.GetBall()->PlaceAt(FVector(-70, -200, 0));
	})
	.Then(0.4, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		PointAt(Controller, Match.GetBall()->GetState().Position);
		Press(Controller, EKeys::RightMouseButton);
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::RightMouseButton); })
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(0)->IsSliding(); }, 0.3, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("slides in", Match.GetPlayer(0)->IsSliding());
		TestFalse("rather than calling", Match.GetPlayer(0)->IsCalling());
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayFirstToThreeTest, "JustFootball.PlayTeams.is first to three, and pays for each goal", PlayFlags)
bool FPlayFirstToThreeTest::RunTest(const FString&)
{
	UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0);
	AutomationOpenMap(TeamArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FPlayScript* Script = new FPlayScript();
	WinBy(*Script, EFootballTeam::Home, 2);
	Script->Then(0.0, [this](AFootballMatch& Match, AFootballPlayerController&) { TestFalse("not over at two", IsIn(Match, EMatchPhase::Finished)); });
	WinBy(*Script, EFootballTeam::Home, 1);
	Script->Then(2.5, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("over at three", IsIn(Match, EMatchPhase::Finished));
		TestEqual("three", Match.GetRules().GetScore(EFootballTeam::Home), 3);
		TestTrue("paid", AMatchState::In(&Match)->GetCoins() > 0);
		Capture(TEXT("team_4_won"));
	})
	.Then(0.2, [](AFootballMatch&, AFootballPlayerController&) { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

namespace
{
	bool IsOn(const AFootballMatch& Match, ELesson Lesson)
	{
		const FTutorial* Tutorial = AMatchState::In(&Match)->GetTutorial();
		return Tutorial && Tutorial->GetLesson() == Lesson;
	}

	/** After the shot: the goal is the end of it, without any pay. */
	void EndTutorial(FPlayScript& Script, FAutomationTestBase& Test, const FString& Prefix)
	{
		Script.When([](const AFootballMatch& Match) { return Match.GetRules().GetPhase() == EMatchPhase::GoalScored; }, 2.0, [&Test](AFootballMatch& Match, AFootballPlayerController&)
		{
			Test.TestEqual("it goes in", Match.GetRules().GetScore(EFootballTeam::Home), 1);
		})
		.Then(0.6, [Prefix](AFootballMatch&, AFootballPlayerController&) { Capture(Prefix + TEXT("_8_goal")); })
		.When([](const AFootballMatch& Match) { return Match.GetRules().GetPhase() == EMatchPhase::Finished; }, 5.0, [&Test](AFootballMatch& Match, AFootballPlayerController&)
		{
			Test.TestTrue("one goal ends it", Match.GetRules().GetPhase() == EMatchPhase::Finished);
			Test.TestEqual("nobody was beaten, so it does not pay", AMatchState::In(&Match)->GetCoins(), 0);
		})
		.Then(2.6, [&Test, Prefix](AFootballMatch&, AFootballPlayerController& Controller)
		{
			Test.TestTrue("there is a way on", Controller.GetFullTime().IsValid());
			Capture(Prefix + TEXT("_9_over"));
		})
		.Then(0.2, [](AFootballMatch&, AFootballPlayerController&) {});
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTutorialTest, "JustFootball.PlayTutorial.teaches everything up to a goal with nobody else there", PlayFlags)
bool FPlayTutorialTest::RunTest(const FString&)
{
	AutomationOpenMap(TutorialArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("the tutorial never went live")); return true; }, 30.f));

	const TSharedRef<FVector> Spot = MakeShared<FVector>(FVector::ZeroVector);
	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestEqual("players on the pitch", Match.GetPlayers().Num(), 1);
		TestTrue("running comes first", IsOn(Match, ELesson::Run));
		TestFalse("one thing to read at a time", Controller.IsHelpVisible());
		Match.GetBall()->PlaceAt(FVector(-1560, 0, 0));
	})
	.Then(0.2, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("their own goal does not count", IsLive() && Match.GetRules().GetScore(EFootballTeam::Away) == 0);
		TestTrue("the ball is back", FVector::Dist2D(Match.GetBall()->GetState().Position, FTutorial::BallSpot()) < 30.0);
	})
	.Then(0.4, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Capture(TEXT("tutorial_1_run"));
		Press(Controller, EKeys::W);
		Press(Controller, EKeys::D);
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(0)->GetFeet().Y > FTutorial::BallSpot().Y - 40.0; }, 2.0,
		[](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::D); })
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(0)->IsDribbling(); }, 3.0, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::W);
	})
	.Then(0.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("getting to the ball is enough", IsOn(Match, ELesson::Trick));
		Capture(TEXT("tutorial_2_trick"));
		Press(Controller, EKeys::W);
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Press(Controller, EKeys::E); })
	.Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::E);
		TestTrue("so is any trick", IsOn(Match, ELesson::Pass));
	})
	.Then(0.7, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Release(Controller, EKeys::W);
		PointAt(Controller, FVector(1500, 0, 150));
	})
	.Then(0.8, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("there is a ring to pass to", Match.GetPlayer(0)->GetPassSpot().IsSet());
		TestTrue("with the ball", Match.GetPlayer(0)->IsDribbling());
		Capture(TEXT("tutorial_3_pass"));
	})
	.Then(0.1, [Spot](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		*Spot = Match.GetPlayer(0)->GetPassSpot().Get(FVector::ZeroVector);
		Press(Controller, EKeys::RightMouseButton);
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::RightMouseButton); })
	.When([Spot](const AFootballMatch& Match) { return FVector::Dist2D(Match.GetBall()->GetState().Position, *Spot) < 100.0; }, 2.0, [this, Spot](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("so is a pass", IsOn(Match, ELesson::Tackle));
		TestTrue("which gets to the ring", FVector::Dist2D(Match.GetBall()->GetState().Position, *Spot) < 100.0);
		TestFalse("without a tackle", Match.GetPlayer(0)->IsBusy());
		TestFalse("then there is nothing to pass to", Match.GetPlayer(0)->CanPass());
		Match.GetBall()->PlaceAt(Match.GetPlayer(0)->GetFeet() + FVector(60, 0, 0));
	})
	.Then(0.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestFalse("it will not stay at their feet", Match.GetPlayer(0)->IsDribbling());
		Match.GetBall()->PlaceAt(Match.GetPlayer(0)->GetFeet() + FVector(230, 0, 0));
		Capture(TEXT("tutorial_4_tackle"));
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Press(Controller, EKeys::RightMouseButton); })
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::RightMouseButton); })
	.When([](const AFootballMatch& Match) { return IsOn(Match, ELesson::Jump); }, 1.0, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("so is a tackle", IsOn(Match, ELesson::Jump));
	})
	.When([](const AFootballMatch& Match) { return !Match.GetPlayer(0)->IsBusy(); }, 2.0, [](AFootballMatch&, AFootballPlayerController&) {})
	.Then(0.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("a slide is not a jump", IsOn(Match, ELesson::Jump));
		Capture(TEXT("tutorial_5_jump"));
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Press(Controller, EKeys::SpaceBar); })
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::SpaceBar); })
	.Then(0.2, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("off the ground", Match.GetPlayer(0)->IsAirborne());
		TestTrue("so is a jump", IsOn(Match, ELesson::Score));
	})
	.When([](const AFootballMatch& Match) { return !Match.GetPlayer(0)->IsAirborne(); }, 2.0, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		Match.GetBall()->PlaceAt(Match.GetPlayer(0)->GetFeet() + FVector(60, 0, 0));
	})
	.Then(0.6, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Capture(TEXT("tutorial_6_score"));
		PointAt(Controller, FVector(1500, 0, 150));
		Press(Controller, EKeys::LeftMouseButton);
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(0)->GetStrikeCharge().Get(FChargeReading()).bPerfect; }, 1.0,
		[](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("tutorial_7_charge")); })
	.Then(0.03, [](AFootballMatch&, AFootballPlayerController& Controller) { Release(Controller, EKeys::LeftMouseButton); });
	EndTutorial(*Script, *this, TEXT("tutorial"));
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchTutorialTest, "JustFootball.PlayTutorial.teaches the same with thumbs", PlayFlags)
bool FPlayTouchTutorialTest::RunTest(const FString&)
{
	AutomationOpenMap(FString(TutorialArena) + TEXT("?Touch"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("the tutorial never went live")); return true; }, 30.f));

	const TSharedRef<FVector> Spot = MakeShared<FVector>(FVector::ZeroVector);
	FPlayScript* Script = new FPlayScript();
	Script->Then(1.0, [](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("t_tutorial_1_run")); })
	.Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// Up the screen is up the pitch.
		constexpr double Push = 125.0;
		const FVector Way = (FTutorial::BallSpot() - Match.GetPlayer(0)->GetFeet()).GetSafeNormal2D();
		Touch(Controller, LeftThumb, ETouchType::Began, StickSpot);
		Touch(Controller, LeftThumb, ETouchType::Moved, StickSpot + FVector2D(Way.Y, -Way.X) * Push);
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(0)->IsDribbling(); }, 3.0, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Touch(Controller, LeftThumb, ETouchType::Ended, StickSpot);
	})
	.Then(0.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("getting to the ball is enough", IsOn(Match, ELesson::Trick));
		TestTrue("the small button does a trick", Controller.GetThumbPlay().GetSecond() == EThumbMove::Trick);
		Capture(TEXT("t_tutorial_2_trick"));
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Second)); })
	.Then(0.05, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Second)); })
	.Then(0.6, [this](AFootballMatch& Match, AFootballPlayerController&) { TestTrue("so is a tap of it", IsOn(Match, ELesson::Pass)); })
	.Then(0.8, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("there is a ring to pass to", Match.GetPlayer(0)->GetPassSpot().IsSet());
		TestTrue("with the ball", Match.GetPlayer(0)->IsDribbling());
		Capture(TEXT("t_tutorial_3_pass"));
	})
	.Then(0.1, [Spot](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		*Spot = Match.GetPlayer(0)->GetPassSpot().Get(FVector::ZeroVector);
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Pass));
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Pass)); })
	.When([Spot](const AFootballMatch& Match) { return FVector::Dist2D(Match.GetBall()->GetState().Position, *Spot) < 100.0; }, 2.0, [this, Spot](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("so is a pass", IsOn(Match, ELesson::Tackle));
		TestTrue("which gets to the ring", FVector::Dist2D(Match.GetBall()->GetState().Position, *Spot) < 100.0);
		TestFalse("without a tackle", Match.GetPlayer(0)->IsBusy());
		TestFalse("then there is nothing to pass to", Match.GetPlayer(0)->CanPass());
		Match.GetBall()->PlaceAt(Match.GetPlayer(0)->GetFeet() + FVector(60, 0, 0));
	})
	.Then(0.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestFalse("it will not stay at their feet", Match.GetPlayer(0)->IsDribbling());
		TestTrue("the big button tackles", Controller.GetThumbPlay().GetMain() == EThumbMove::Tackle);
		Match.GetBall()->PlaceAt(Match.GetPlayer(0)->GetFeet() + FVector(230, 0, 0));
		Capture(TEXT("t_tutorial_4_tackle"));
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Main)); })
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Main)); })
	.When([](const AFootballMatch& Match) { return IsOn(Match, ELesson::Jump); }, 1.0, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("so is a tackle", IsOn(Match, ELesson::Jump));
	})
	.When([](const AFootballMatch& Match) { return !Match.GetPlayer(0)->IsBusy(); }, 2.0, [](AFootballMatch&, AFootballPlayerController&) {})
	.Then(0.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("a slide is not a jump", IsOn(Match, ELesson::Jump));
		TestTrue("the small button jumps", Controller.GetThumbPlay().GetSecond() == EThumbMove::Jump);
		Capture(TEXT("t_tutorial_5_jump"));
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Second)); })
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Second)); })
	.Then(0.2, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("off the ground", Match.GetPlayer(0)->IsAirborne());
		TestTrue("so is a jump", IsOn(Match, ELesson::Score));
	})
	.When([](const AFootballMatch& Match) { return !Match.GetPlayer(0)->IsAirborne(); }, 2.0, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		Match.GetBall()->PlaceAt(Match.GetPlayer(0)->GetFeet() + FVector(60, 0, 0));
	})
	.Then(0.6, [this](AFootballMatch&, AFootballPlayerController& Controller)
	{
		TestFalse("no button for it in a 1v1", Controller.GetTouchscreen().HasPassing());
		TestTrue("the big button shoots, as there is nobody to tackle", Controller.GetThumbPlay().GetMain() == EThumbMove::Shoot);
		Capture(TEXT("t_tutorial_6_score"));
	})
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Main)); })
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(0)->GetStrikeCharge().Get(FChargeReading()).bPerfect; }, 1.5,
		[](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("t_tutorial_7_charge")); })
	.Then(0.03, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Main)); });
	EndTutorial(*Script, *this, TEXT("t_tutorial"));
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchShootTest, "JustFootball.PlayTouch.runs up the pitch and scores without aiming", PlayFlags)
bool FPlayTouchShootTest::RunTest(const FString&)
{
	AutomationOpenMap(TouchArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		ClearPitch(Match);
		TestTrue("the controls are explained", Controller.IsHelpVisible());
		Capture(TEXT("t00_help"));
		Touch(Controller, LeftThumb, ETouchType::Began, StickSpot);
		Touch(Controller, LeftThumb, ETouchType::Moved, StickSpot - FVector2D(0.0, 125.0));
	})
	.Then(0.6, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("a full push sprints", Player->GetVelocity().X > UJustFootballSettings::Get().Footballer.JogSpeed * 1.2);
		TestTrue("the ball stays at their feet", Player->IsDribbling());
		TestTrue("the big button shoots", Controller.GetThumbPlay().GetMain() == EThumbMove::Shoot);
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Main));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().Get(FChargeReading()).bPerfect; }, 1.0,
		[this](AFootballMatch&, AFootballPlayerController& Controller)
	{
		TestFalse("playing puts the help away", Controller.IsHelpVisible());
		Capture(TEXT("t01_perfect_charge"));
	})
	.Then(0.03, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Main)); })
	.Then(0.08, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("the shot is struck hard", Match.GetBall()->GetState().Velocity.Size() > 2400.0);
	})
	.Then(0.75, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestEqual("it goes in", Match.GetRules().GetScore(EFootballTeam::Home), 1);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchBendTest, "JustFootball.PlayTouch.stops to shoot and bends it into the corner", PlayFlags)
bool FPlayTouchBendTest::RunTest(const FString&)
{
	AutomationOpenMap(TouchArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const TSharedRef<FVector> Before = MakeShared<FVector>(FVector::ZeroVector);
	const TSharedRef<double> PressedAt = MakeShared<double>(0.0);
	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		ClearPitch(Match);
		Touch(Controller, LeftThumb, ETouchType::Began, StickSpot);
		Touch(Controller, LeftThumb, ETouchType::Moved, StickSpot - FVector2D(0.0, 125.0));
	})
	.Then(0.7, [this, PressedAt](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("running", Match.GetPlayer(EFootballTeam::Home)->GetVelocity().Size2D() > 600.0);
		*PressedAt = Match.GetWorld()->GetTimeSeconds();

		// A tap, no more.
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Main));
		Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Main));
	})
	.Then(0.2, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("stopped, though the stick is still up", Player->GetVelocity().Size2D() < 60.0);
		TestTrue("with the ball still there", Player->IsDribbling());
	})
	.When([](const AFootballMatch& Match) { return Match.GetBall()->GetState().Velocity.X > 400.0; }, 1.0, [this, PressedAt](AFootballMatch& Match, AFootballPlayerController&)
	{
		const double Speed = Match.GetBall()->GetState().Velocity.X;
		TestTrue(FString::Printf(TEXT("and is no more than a tap: %.0f"), Speed), Speed > 700.0 && Speed < 1500.0);
		const double Took = Match.GetWorld()->GetTimeSeconds() - *PressedAt;
		TestTrue(FString::Printf(TEXT("a tap takes its time, and no more than that: %.2f s"), Took), Took > 0.27 && Took < 0.4);
	})
	.Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// Again, holding it this time, with the stick over to the right and a swipe to the left.
		ClearPitch(Match);
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Main));
		Touch(Controller, LeftThumb, ETouchType::Moved, StickSpot + FVector2D(85.0, -85.0));
		Touch(Controller, RightThumb, ETouchType::Moved, ButtonSpot(Controller, EThumbButton::Main) - FVector2D(180.0, 0.0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().Get(FChargeReading()).bPerfect; }, 1.0,
		[this, Before](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("the aim is on the right of the goal", Controller.GetThumbPlay().GetAim().Y > 100.0);
		const TArray<FVector> Way = Player->ForeseeStrike(75.0);
		if (TestTrue("the way there is drawn", Way.Num() > 5))
		{
			*Before = Way.Last();
			TestTrue("into the goal", Way.Last().X > Match.GetBall()->GetArena().HalfLength - 80.0 && FMath::Abs(Way.Last().Y) < Match.GetBall()->GetArena().GoalHalfWidth);
		}
		Capture(TEXT("t01b_bend"));
	})
	.Then(0.03, [](AFootballMatch&, AFootballPlayerController& Controller) { Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Main)); })
	.Then(0.2, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		const FBallState& Ball = Match.GetBall()->GetState();
		TestTrue("struck", Ball.Velocity.X > 1500.0);
		TestTrue("spinning the way it was swiped", Ball.Spin.Z > 0.1);
		TestTrue("a curl", Match.GetStyle().GetMoves().Contains(EStyleMove::Curl));
	})
	.When([](const AFootballMatch& Match) { return Match.GetRules().GetScore(EFootballTeam::Home) == 1; }, 1.5, [this, Before](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestEqual("in", Match.GetRules().GetScore(EFootballTeam::Home), 1);
		TestEqual("where the line said", Match.GetBall()->GetState().Position.Y, Before->Y, 45.0);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchRobbedTest, "JustFootball.PlayTouch.can be robbed while standing over a shot", PlayFlags)
bool FPlayTouchRobbedTest::RunTest(const FString&)
{
	AutomationOpenMap(TouchArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const auto Poke = [](AFootballMatch& Match)
	{
		FTouchResult Touch;
		Touch.Kind = ETouchKind::Pass;
		Touch.Velocity = FVector(-150.0, 600.0, 0.0);
		Match.GetBall()->Strike(Match.GetPlayer(EFootballTeam::Away), Touch);
	};
	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		ClearPitch(Match);
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Main));
	})
	.Then(0.2, [this, Poke](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// With the thumb up the shot is about to leave, and the ball is still in reach by then.
		TestTrue("winding up", Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().IsSet());
		Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Main));
		Poke(Match);
	})
	.Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		const FBallState& Ball = Match.GetBall()->GetState();
		TestTrue(FString::Printf(TEXT("the ball gets away from them: %.0f"), Ball.Velocity.Size2D()), Ball.Velocity.Size2D() > 520.0);
	})
	.Then(0.15, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestFalse("it is not at their feet", Player->IsDribbling());
		TestTrue("and nobody swung at it", Match.GetBall()->GetLastToucher() == Match.GetPlayer(EFootballTeam::Away));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchSmashTest, "JustFootball.PlayTouch.pops the ball up and smashes it in", PlayFlags)
bool FPlayTouchSmashTest::RunTest(const FString&)
{
	AutomationOpenMap(TouchArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const auto Tap = [](AFootballPlayerController& Controller, EThumbButton Button)
	{
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, Button));
		Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, Button));
	};

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&) { ClearPitch(Match); })
	.Then(0.7, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Second));
	})
	.When([](const AFootballMatch& Match) { return Match.GetBall()->GetState().Position.Z > 95.0; }, 1.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Second));
		TestTrue("holding the small button lifts the ball", Match.GetBall()->GetState().Position.Z > 90.0);
		TestTrue("the big button becomes a smash", Controller.GetThumbPlay().GetMain() == EThumbMove::Smash);
		Capture(TEXT("t02_smash_ready"));
	})
	.Then(0.05, [Tap](AFootballMatch&, AFootballPlayerController& Controller) { Tap(Controller, EThumbButton::Main); })
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->IsAirborne(); }, 2.0, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("they leap", Match.GetPlayer(EFootballTeam::Home)->IsAirborne());

		// Where it goes is still theirs to say.
		Touch(Controller, LeftThumb, ETouchType::Began, StickSpot);
		Touch(Controller, LeftThumb, ETouchType::Moved, StickSpot + FVector2D(110.0, -40.0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetStyle().GetMoves().Num() > 1; }, 1.0, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("a bicycle kick", Match.GetStyle().GetMoves().Contains(EStyleMove::BicycleKick));
		TestTrue("hit properly", Match.GetBall()->GetState().Velocity.X > 2500.0);
		TestTrue("into the corner the stick picked", Match.GetBall()->GetState().Velocity.Y > 80.0);
	})
	.Then(0.06, [this](AFootballMatch&, AFootballPlayerController&) { Capture(TEXT("t03_smash")); })
	.Then(1.2, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestEqual("it goes in", Match.GetRules().GetScore(EFootballTeam::Home), 1);
		TestEqual("time runs normally again", Match.GetWorld()->GetWorldSettings()->TimeDilation, 1.f, 0.75f);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchSkillTest, "JustFootball.PlayTouch.tricks its way past the rival with one tap", PlayFlags)
bool FPlayTouchSkillTest::RunTest(const FString&)
{
	AutomationOpenMap(TouchArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	constexpr int32 OtherThumb = 2;
	const auto FaceUpAgain = [](AFootballMatch& Match, AFootballPlayerController&)
	{
		FFootballerIntent Rushing;
		Rushing.Move = FVector2D(-0.6, 0.0);
		Rushing.AimPoint = FVector(-1500, 0, 0);
		FaceUp(Match, Rushing);
	};
	const auto IsClose = [](const AFootballMatch& Match) { return Gap(Match) < 260.0; };

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, FaceUpAgain)
	.When(IsClose, 2.0, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("the small button is for tricks", Controller.GetThumbPlay().GetSecond() == EThumbMove::Trick);
		TestTrue("one on the ground", Skills::IsGroundMove(Controller.GetThumbPlay().GetTrick()));
		Capture(TEXT("t05_skill"));
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Second));
		Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Second));
	})
	.Then(0.12, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("they do it", Match.GetPlayer(EFootballTeam::Home)->GetSkill() != ESkill::None);
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsBusy(); }, 0.5, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("the rival falls for it", Match.GetPlayer(EFootballTeam::Away)->IsBusy());
		Capture(TEXT("t06_fooled"));
	})
	.Then(0.5, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("and they are by", Match.GetPlayer(EFootballTeam::Home)->GetFeet().X > Match.GetPlayer(EFootballTeam::Away)->GetFeet().X);
		TestTrue("with the ball", Match.GetPlayer(EFootballTeam::Home)->IsDribbling());
	})
	.Then(0.3, FaceUpAgain)
	.Then(0.1, [](AFootballMatch&, AFootballPlayerController& Controller)
	{
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Main));
	})
	.When(IsClose, 0.25, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("winding up a shot", Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().IsSet());
		TestTrue("the small button pulls out of it", Controller.GetThumbPlay().GetTrick() == ESkill::FakeShot);
		Capture(TEXT("t07_fake_shot"));
		Touch(Controller, OtherThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Second));
		Touch(Controller, OtherThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Second));
	})
	.Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("a fake shot", Match.GetPlayer(EFootballTeam::Home)->GetSkill() == ESkill::FakeShot);
	})
	.Then(0.6, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestFalse("and no shot", Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().IsSet());
		TestTrue("still theirs", Match.GetPlayer(EFootballTeam::Home)->IsDribbling());
		Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Main));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchReadyTest, "JustFootball.PlayTouch.gets the buttons ready before a loose ball arrives", PlayFlags)
bool FPlayTouchReadyTest::RunTest(const FString&)
{
	AutomationOpenMap(TouchArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const TSharedRef<ESkill> Promised = MakeShared<ESkill>(ESkill::None);
	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [](AFootballMatch& Match, AFootballPlayerController&)
	{
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		Rival->ResetAt(FVector(700, 0, 0), FRotator(0, 180, 0));
		Match.GetPlayer(EFootballTeam::Home)->ResetAt(FVector(-600, 0, 0), FRotator::ZeroRotator);
		Match.GetBall()->PlaceAt(FVector(640, 0, 0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsDribbling(); }, 1.0, [](AFootballMatch&, AFootballPlayerController&) {})
	.Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("defending while they have it", Controller.GetThumbPlay().GetMain() == EThumbMove::Tackle && Controller.GetThumbPlay().GetSecond() == EThumbMove::Jump);
		AFootballer* Rival = Match.GetPlayer(EFootballTeam::Away);
		Rival->SetFrozen(true);
		GiveAway(Match, Rival, FVector(0, 0, 0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetBall()->GetState().Position.X < -280.0; }, 1.5, [this, Promised](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("nobody has touched it since", Match.GetBall()->GetLastToucher() == Match.GetPlayer(EFootballTeam::Away));
		TestTrue("a shot", Controller.GetThumbPlay().GetMain() == EThumbMove::Shoot);
		TestTrue("a trick", Controller.GetThumbPlay().GetSecond() == EThumbMove::Trick);
		*Promised = Controller.GetThumbPlay().GetTrick();
		Capture(TEXT("t08_ready"));
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Second));
		Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Second));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->GetSkill() != ESkill::None; }, 1.0, [this, Promised](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("does the trick as the ball gets to them", Match.GetPlayer(EFootballTeam::Home)->GetSkill() == *Promised);
		Capture(TEXT("t09_first_touch_trick"));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchDefendTest, "JustFootball.PlayTouch.runs the rival down and wins the ball back", PlayFlags)
bool FPlayTouchDefendTest::RunTest(const FString&)
{
	AutomationOpenMap(TouchArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	// A rival who does a trick just then beats the tackle, as they should. Put back when the script is done with.
	const TSharedRef<TGuardValue<float>> NoTricks = MakeShared<TGuardValue<float>>(GetMutableDefault<UJustFootballSettings>()->Easy.Rival.Flair, 0.f);

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [NoTricks](AFootballMatch& Match, AFootballPlayerController&)
	{
		// The rival brings the ball at the player from a long way off.
		Match.GetPlayer(EFootballTeam::Home)->ResetAt(FVector(-900, 0, 0), FRotator::ZeroRotator);
		Match.GetPlayer(EFootballTeam::Away)->ResetAt(FVector(300, 0, 0), FRotator(0, 180, 0));
		Match.GetBall()->PlaceAt(FVector(240, 0, 0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Away)->IsDribbling(); }, 1.0, [](AFootballMatch&, AFootballPlayerController&) {})
	.Then(0.3, [this](AFootballMatch&, AFootballPlayerController& Controller)
	{
		// Any sooner and it would still be what the button said before that.
		TestTrue("the big button tackles", Controller.GetThumbPlay().GetMain() == EThumbMove::Tackle);
		TestTrue("the small one jumps", Controller.GetThumbPlay().GetSecond() == EThumbMove::Jump);
		Capture(TEXT("t04_tackle"));

		// Nowhere near the button, which should not matter.
		Touch(Controller, RightThumb, ETouchType::Began, FVector2D(1300.0, 600.0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetPlayer(EFootballTeam::Home)->IsBusy(); }, 2.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("holding it runs in and slides", Match.GetPlayer(EFootballTeam::Home)->IsBusy());
		Touch(Controller, RightThumb, ETouchType::Ended, FVector2D(1300.0, 600.0));
	})
	.When([](const AFootballMatch& Match) { return Match.GetBall()->GetLastToucher() == Match.GetPlayer(EFootballTeam::Home); }, 0.6, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("and wins it", Match.GetBall()->GetLastToucher() == Match.GetPlayer(EFootballTeam::Home));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchCameraHoleTest, "JustFootball.PlayTouch.moves the controls clear of a phone's camera hole", PlayFlags)
bool FPlayTouchCameraHoleTest::RunTest(const FString&)
{
	AutomationOpenMap(TouchArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	// Unreal's own stand-in for a camera hole, which leaves out the same amount on every side.
	constexpr float Clear = 0.9f;
	const auto KeepClear = [](float Ratio) { IConsoleManager::Get().FindConsoleVariable(TEXT("r.DebugSafeZone.TitleRatio"))->Set(Ratio); };
	const TSharedRef<FVector2D> Before = MakeShared<FVector2D>();

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [Before, KeepClear](AFootballMatch&, AFootballPlayerController& Controller)
	{
		*Before = ButtonSpot(Controller, EThumbButton::Main);
		KeepClear(Clear);
	})
	.Then(0.3, [this, Before](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		const double Moved = Controller.GetTouchscreen().GetWidth() * (1.0 - Clear) * 0.5;
		TestEqual("the buttons move in", ButtonSpot(Controller, EThumbButton::Main).X, Before->X - Moved, 1.0);
		Capture(TEXT("t05_camera_hole"));
		ClearPitch(Match);
		Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, EThumbButton::Second));
		Touch(Controller, RightThumb, ETouchType::Ended, ButtonSpot(Controller, EThumbButton::Second));
	})
	.Then(0.15, [this, KeepClear](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("and still work, with nobody about", Match.GetPlayer(EFootballTeam::Home)->GetSkill() != ESkill::None);
		KeepClear(1.f);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTouchMouseTest, "JustFootball.PlayTouch.uses the mouse as a finger after pressing T", PlayFlags)
bool FPlayTouchMouseTest::RunTest(const FString&)
{
	AutomationOpenMap(PlainArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const auto Hover = [](AFootballPlayerController& Controller, EThumbButton Button)
	{
		int32 Width = 0;
		int32 Height = 0;
		Controller.GetViewportSize(Width, Height);
		const FVector2D At = ButtonSpot(Controller, Button) * (Height / FTouchscreen::Height);
		Controller.SetMouseLocation(FMath::RoundToInt32(At.X), FMath::RoundToInt32(At.Y));
	};

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestFalse("a computer starts on keyboard and mouse", Controller.IsUsingTouchscreen());
		ClearPitch(Match);
		Press(Controller, EKeys::T);
		Release(Controller, EKeys::T);
	})
	.Then(0.2, [this, Hover](AFootballMatch&, AFootballPlayerController& Controller)
	{
		TestTrue("T brings up the touch controls", Controller.IsUsingTouchscreen());
		Press(Controller, EKeys::W);
		Hover(Controller, EThumbButton::Main);
	})
	.Then(0.2, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("W is the stick", Match.GetPlayer(EFootballTeam::Home)->GetVelocity().X > 200.0);
		Press(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.4, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("clicking the big button charges", Player->GetStrikeCharge().IsSet());
		TestTrue("aiming at the goal", Player->GetIntent().AimPoint.X > 1490.0);
		Release(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestFalse("letting go of the mouse lets go of the ball", Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().IsSet());
		TestTrue("and shoots", Match.GetBall()->GetState().Velocity.X > 1000.0);
		Release(Controller, EKeys::W);
		Press(Controller, EKeys::T);
		Release(Controller, EKeys::T);
	})
	.Then(0.1, [this](AFootballMatch&, AFootballPlayerController& Controller)
	{
		TestFalse("T goes back", Controller.IsUsingTouchscreen());
		Press(Controller, EKeys::LeftMouseButton);
	})
	.Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("and a click anywhere strikes again", Match.GetPlayer(EFootballTeam::Home)->GetStrikeCharge().IsSet());
		Release(Controller, EKeys::LeftMouseButton);
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

namespace
{
	/** Where the cage is being shown. */
	EVenue ShownVenue(const AFootballMatch& Match)
	{
		TActorIterator<AFootballArena> Cage(Match.GetWorld());
		return Cage->GetVenue();
	}

	/** The match is there, and that is what is on screen. */
	bool IsAt(const AFootballMatch& Match, EVenue Venue)
	{
		return Match.GetWorld()->GetGameState<AMatchState>()->GetVenue() == Venue && ShownVenue(Match) == Venue;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayVenuesInTurnTest, "JustFootball.PlayVenues.plays the next match somewhere else", PlayFlags)
bool FPlayVenuesInTurnTest::RunTest(const FString&)
{
	const TCHAR* const AnyArena = TEXT("/Game/Maps/Arena1v1?game=Match?NoPowerUps");
	UVenueSave::Forget();
	AutomationOpenMap(AnyArena, true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController&) { TestTrue("the first is in the park", IsAt(Match, EVenue::Park)); });
	WinBy(*Script, EFootballTeam::Home);
	Script->Then(0.5, [this](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("still there at the end of it", IsAt(Match, EVenue::Park));
		Press(Controller, EKeys::R);
		Release(Controller, EKeys::R);
	})
	.When([](const AFootballMatch& Match) { return IsIn(Match, EMatchPhase::Playing); }, 12.0, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("a rematch moves on to the city", IsAt(Match, EVenue::City));
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));

	// Starting again from the menu is a new map, so this one is from the save.
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([AnyArena]() { AutomationOpenMap(AnyArena, true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive() && FindMatch()->GetRules().GetScore(EFootballTeam::Home) == 0 && ShownVenue(*FindMatch()) != EVenue::City; },
		[this]() { AddError(TEXT("the next match was not somewhere else")); return true; }, 30.f));
	FPlayScript* Next = new FPlayScript();
	Next->Then(0.1, [this](AFootballMatch& Match, AFootballPlayerController&)
	{
		TestTrue("then the desert", IsAt(Match, EVenue::Desert));
		UVenueSave::Forget();
	});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Next));
	return true;
}

/** One for each venue, for two players or with -JFMode=2v2 for four. With -JFShots they take a picture from each of the cameras, and from the joiner's end. */
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FPlayVenueTest, "JustFootball.PlayVenues.plays at", PlayFlags)
void FPlayVenueTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const TCHAR* Name : {TEXT("Rooftop"), TEXT("Park"), TEXT("City"), TEXT("Desert")})
	{
		OutBeautifiedNames.Add(Name);
		OutTestCommands.Add(Name);
	}
}

bool FPlayVenueTest::RunTest(const FString& Name)
{
	const bool bThumbs = FParse::Param(FCommandLine::Get(), TEXT("JFThumbs"));
	const EVenue Venue = *Venues::Named(Name);
	const FString Mode = AskedMode(TEXT("1v1"));
	AutomationOpenMap(FString::Printf(TEXT("/Game/Maps/Arena1v1?game=Match?NoPowerUps?Venue=%s?Mode=%s%s"), *Name, *Mode, bThumbs ? TEXT("?Touch") : TEXT("")), true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));

	const FString Album = Mode == TEXT("1v1") ? TEXT("venue") : TEXT("venue") + Mode;
	const auto Picture = [Name, Album](const TCHAR* Of) { Capture(FString::Printf(TEXT("%s_%s_%s"), *Album, *Name.ToLower(), Of)); };
	const auto NextCamera = [](AFootballPlayerController& Controller)
	{
		Press(Controller, EKeys::C);
		Release(Controller, EKeys::C);
	};
	FPlayScript* Script = new FPlayScript();
	Script->Then(0.1, [this, Venue](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("shown", IsAt(Match, Venue));
		ClearPitch(Match);
		Press(Controller, EKeys::H);
		Release(Controller, EKeys::H);
		Press(Controller, EKeys::W);
	})
	.Then(0.9, [this, Picture](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		const AFootballer* Player = Match.GetPlayer(EFootballTeam::Home);
		TestTrue("there is ground to run on", Player->GetFeet().X > 150.0 && FMath::Abs(Player->GetFeet().Z) < 5.0);
		TestTrue("with the ball", Player->IsDribbling());
		Release(Controller, EKeys::W);
		Picture(TEXT("1_far"));
	})
	.Then(0.3, [NextCamera](AFootballMatch&, AFootballPlayerController& Controller) { NextCamera(Controller); })
	.Then(1.5, [Picture](AFootballMatch&, AFootballPlayerController&) { Picture(TEXT("2_close")); })
	.Then(0.3, [NextCamera](AFootballMatch&, AFootballPlayerController& Controller) { NextCamera(Controller); })
	.Then(1.5, [Picture](AFootballMatch&, AFootballPlayerController&) { Picture(TEXT("3_side")); })
	.Then(0.3, [NextCamera](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// In front of their own goal, which has the camera looking in from outside.
		NextCamera(Controller);
		Match.GetPlayer(EFootballTeam::Home)->ResetAt(FVector(-1350, 250, 0), FRotator::ZeroRotator);
		Match.GetBall()->PlaceAt(FVector(-1280, 250, 0));
	})
	.Then(1.5, [Picture](AFootballMatch&, AFootballPlayerController&) { Picture(TEXT("4_own_goal")); })
	.Then(0.3, [](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		// What the joiner sees.
		Match.GetPlayer(EFootballTeam::Away)->ResetAt(FVector(300, -200, 0), FRotator(0, 180, 0));
		Match.GetBall()->PlaceAt(FVector(200, -200, 0));
		Controller.Follow(Match.GetPlayer(EFootballTeam::Away), Match.GetBall());
	})
	.Then(1.5, [Picture](AFootballMatch&, AFootballPlayerController&) { Picture(TEXT("5_joiner")); })
	.Then(0.3, [this, Venue](AFootballMatch& Match, AFootballPlayerController& Controller)
	{
		TestTrue("still there", IsAt(Match, Venue));

		// Low down, where the lobby looks from, to see the sky.
		ACameraActor* Low = Match.GetWorld()->SpawnActor<ACameraActor>(FVector(-60, 0, 105), FRotator::ZeroRotator);
		Low->GetCameraComponent()->SetConstraintAspectRatio(false);
		Controller.SetViewTarget(Low);
	})
	.Then(0.5, [Picture](AFootballMatch&, AFootballPlayerController&) { Picture(TEXT("6_low")); })
	.Then(0.2, [](AFootballMatch&, AFootballPlayerController&) {});
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Script));
	return true;
}

namespace
{
	/**
	 * Somebody on the bus: runs at the ball, runs at the goal, presses the button when it looks about right,
	 * and only looks up a few times a second. Everything goes through the touchscreen.
	 * With -JFSpam it only ever runs at the ball and hammers the big button, which should not be a good way to play.
	 */
	class FCasualThumbs : public IAutomationLatentCommand
	{
	public:
		FCasualThumbs(FAutomationTestBase& InTest, int32 InMatches) : Test(InTest), Matches(InMatches) {}

		virtual bool Update() override
		{
			AFootballMatch* Match = FindMatch();
			AFootballPlayerController* Controller = Match ? Cast<AFootballPlayerController>(Match->GetWorld()->GetFirstPlayerController()) : nullptr;
			if (!Controller)
			{
				return true;
			}
			const FMatchRules& Rules = Match->GetRules();
			const double Now = Match->GetWorld()->GetTimeSeconds();
			if (Rules.GetPhase() != Phase)
			{
				Phase = Rules.GetPhase();
				CountGoal(*Match);
				LetGo(*Controller);
			}
			if (Phase == EMatchPhase::Playing)
			{
				PlayedFor += Now - LastTime;
				SlidAt = AMatchState::In(Match)->GetMe()->IsSliding() ? Now : SlidAt;
				Play(*Match, *Controller, Now);
			}
			else if (Phase == EMatchPhase::Finished && Rules.GetPhaseTime() > 1.5)
			{
				(Rules.GetScore(EFootballTeam::Home) > Rules.GetScore(EFootballTeam::Away) ? Won : Lost)++;
				if (Won + Lost >= Matches)
				{
					Report();
					return true;
				}
				Match->Rematch();
			}
			LastTime = Now;
			return false;
		}

	private:
		void Play(AFootballMatch& Match, AFootballPlayerController& Controller, double Now)
		{
			if (bPressing && Now > LiftAt)
			{
				Touch(Controller, RightThumb, ETouchType::Ended, FVector2D::ZeroVector);
				bPressing = false;
				if (bSpam)
				{
					// Pressed again in the same frame, it would never seem to have been let go.
					LooksUpAt = Now + 0.05;
				}
			}
			if (Now < LooksUpAt || (!bSpam && Controller.GetThumbPlay().IsShooting()))
			{
				return;
			}
			LooksUpAt = Now + (bSpam ? 0.05 : FMath::FRandRange(0.25, 0.45));

			const AMatchState& State = *AMatchState::In(&Match);
			const FVector Me = State.GetMe()->GetFeet();
			const FVector Ball = Match.GetBall()->GetState().Position;
			const FVector Goal(State.GetArena().HalfLength, 0.0, 0.0);
			FVector Rival = Match.GetPlayer(EFootballTeam::Away)->GetFeet();
			for (const AFootballer* Player : Match.GetPlayers())
			{
				if (Player->GetTeam() == EFootballTeam::Away && FVector::Dist2D(Player->GetFeet(), Me) < FVector::Dist2D(Rival, Me))
				{
					Rival = Player->GetFeet();
				}
			}
			const AFootballer* Mate = State.HasTeams() ? Match.GetPlayer(2) : nullptr;
			const bool bTheirs = Mate && State.GetMe()->GetMateOnBall() == Mate;
			const double Gap = FVector::Dist2D(Me, Ball);
			const EThumbMove Main = Controller.GetThumbPlay().GetMain();

			const bool bMine = Main == EThumbMove::Shoot && Gap < 190.0;

			// Up the pitch and out to the side the ball is not on, while a teammate has it.
			const FVector Space(FMath::Min(Ball.X + 500.0, Goal.X - 300.0), Ball.Y > 0.0 ? -450.0 : 450.0, 0.0);
			FVector Way = ((bMine ? Goal : bTheirs ? Space : Ball) - Me).GetSafeNormal2D();
			Way = Way.RotateAngleAxis(FMath::FRandRange(-25.0, 25.0), FVector::UpVector);
			RunTo(Controller, Way);

			if (bPressing)
			{
				return;
			}
			if (bSpam)
			{
				PressFor(Controller, EThumbButton::Main, 0.05, Now);
				return;
			}
			const double Dice = FMath::FRand();
			if (bTheirs)
			{
				if (Dice < 0.12)
				{
					PressFor(Controller, EThumbButton::Pass, 0.1, Now);
				}
			}
			else if (Mate && bMine && FVector::Dist2D(Me, Rival) < 420.0 && FMath::FRand() < 0.35)
			{
				PressFor(Controller, EThumbButton::Pass, 0.1, Now);
			}
			else if (bMine && FVector::Dist2D(Me, Goal) < 1200.0 && Dice < 0.6)
			{
				// The stick says where it goes, so over to the side the rival is not on. Roughly.
				const FVector ToGoal = (Goal - Me).GetSafeNormal2D();
				const double Side = FVector::CrossProduct(ToGoal, Rival - Me).Z > 0.0 ? -1.0 : 1.0;
				RunTo(Controller, ToGoal.RotateAngleAxis(Side * 35.0 + FMath::FRandRange(-25.0, 25.0), FVector::UpVector));
				PressFor(Controller, EThumbButton::Main, FMath::FRandRange(0.1, 0.8), Now);
			}
			else if (bMine && FVector::Dist2D(Me, Rival) < 420.0 && Dice < 0.6)
			{
				PressFor(Controller, EThumbButton::Second, 0.1, Now);
			}
			else if ((Main == EThumbMove::Smash || Main == EThumbMove::Save) && Dice < 0.7)
			{
				PressFor(Controller, EThumbButton::Main, 0.1, Now);
			}
			else if (Main == EThumbMove::Tackle && Gap < 450.0 && Dice < 0.5)
			{
				PressFor(Controller, EThumbButton::Main, 0.2, Now);
			}
		}

		void RunTo(AFootballPlayerController& Controller, const FVector& Way)
		{
			if (!bRunning)
			{
				Touch(Controller, LeftThumb, ETouchType::Began, StickSpot);
				bRunning = true;
			}
			Touch(Controller, LeftThumb, ETouchType::Moved, Controller.GetTouchscreen().GetStickCentre() + FVector2D(Way.Y, -Way.X) * 130.0);
		}

		void PressFor(AFootballPlayerController& Controller, EThumbButton Button, double Seconds, double Now)
		{
			Touch(Controller, RightThumb, ETouchType::Began, ButtonSpot(Controller, Button));
			bPressing = true;
			LiftAt = Now + Seconds;
		}

		void LetGo(AFootballPlayerController& Controller)
		{
			Touch(Controller, LeftThumb, ETouchType::Ended, FVector2D::ZeroVector);
			Touch(Controller, RightThumb, ETouchType::Ended, FVector2D::ZeroVector);
			bRunning = bPressing = false;
		}

		void CountGoal(const AFootballMatch& Match)
		{
			const int32 Home = Match.GetRules().GetScore(EFootballTeam::Home);
			const int32 Away = Match.GetRules().GetScore(EFootballTeam::Away);
			const bool bMine = Home > LastHome;
			const bool bGoal = bMine || Away > LastAway;
			LastHome = Home;
			LastAway = Away;
			if (!bGoal)
			{
				return;
			}
			/** A tackle, and then straight in. */
			constexpr double Straight = 1.8;

			(bMine ? Scored : Conceded)++;
			FromTackles += bMine && LastTime - SlidAt < Straight;
			if (bMine && Match.GetStyle().GetOwner() == EFootballTeam::Home)
			{
				const TArray<EStyleMove>& Moves = Match.GetStyle().GetMoves();
				InTheAir += Moves.Contains(EStyleMove::BicycleKick) || Moves.Contains(EStyleMove::Volley) || Moves.Contains(EStyleMove::Header);
			}
		}

		void Report() const
		{
			Test.AddInfo(FString::Printf(TEXT("BALANCE won %d lost %d, scored %d (%d in the air, %d straight from a tackle) conceded %d, %.1f s a goal"),
				Won, Lost, Scored, InTheAir, FromTackles, Conceded, PlayedFor / FMath::Max(1, Scored + Conceded)));
		}

		FAutomationTestBase& Test;
		int32 Matches = 0;
		int32 Won = 0;
		int32 Lost = 0;
		int32 Scored = 0;
		int32 Conceded = 0;
		int32 InTheAir = 0;
		int32 FromTackles = 0;
		int32 LastHome = 0;
		int32 LastAway = 0;
		double PlayedFor = 0.0;
		double LastTime = 0.0;
		double LooksUpAt = 0.0;
		double LiftAt = 0.0;
		double SlidAt = -100.0;
		const bool bSpam = FParse::Param(FCommandLine::Get(), TEXT("JFSpam"));
		bool bRunning = false;
		bool bPressing = false;
		EMatchPhase Phase = EMatchPhase::Kickoff;
	};
}

/**
 * Not a pass or fail: it says how hard the game is for somebody playing casually. Read the BALANCE line in the log.
 * -JFMatches=20 plays that many. Eight are only enough to tell that it works.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThumbBalanceTest, "JustFootball.Balance.casual thumbs against the rival", PlayFlags)
bool FThumbBalanceTest::RunTest(const FString&)
{
	int32 Matches = 8;
	FParse::Value(FCommandLine::Get(), TEXT("JFMatches="), Matches);

	AutomationOpenMap(TEXT("/Game/Maps/Arena1v1?game=Match?Touch"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FCasualThumbs(*this, Matches)));
	return true;
}

/** The same with a teammate. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThumbTeamBalanceTest, "JustFootball.BalanceTeams.casual thumbs and a teammate against two rivals", PlayFlags)
bool FThumbTeamBalanceTest::RunTest(const FString&)
{
	int32 Matches = 4;
	FParse::Value(FCommandLine::Get(), TEXT("JFMatches="), Matches);

	AutomationOpenMap(TEXT("/Game/Maps/Arena1v1?game=Match?Mode=2v2?Touch"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FCasualThumbs(*this, Matches)));
	return true;
}

namespace
{
	/** Counts what four computers do with the ball, to see whether they play as pairs. */
	class FTeamWatch : public IAutomationLatentCommand
	{
	public:
		FTeamWatch(FAutomationTestBase& InTest, double InSeconds) : Test(InTest), Seconds(InSeconds) {}

		virtual bool Update() override
		{
			const AFootballMatch* Match = FindMatch();
			if (!Match || !Match->GetBall())
			{
				return false;
			}
			if (!bListening)
			{
				bListening = true;
				Match->GetBall()->OnTouched.AddRaw(this, &FTeamWatch::OnTouched);
			}
			const FMatchRules& Rules = Match->GetRules();
			if (Rules.GetPhase() != Phase)
			{
				Phase = Rules.GetPhase();
				Goals += Phase == EMatchPhase::GoalScored || Phase == EMatchPhase::Finished;
				Kicker = nullptr;
			}
			const double Now = Match->GetWorld()->GetTimeSeconds();
			if (Phase == EMatchPhase::Playing)
			{
				const double Dt = Now - LastTime;
				Played += Dt;
				for (int32 Seat = 0; Seat + 2 < Match->GetPlayers().Num(); ++Seat)
				{
					const double Apart = FVector::Dist2D(Match->GetPlayer(Seat)->GetFeet(), Match->GetPlayer(Seat + 2)->GetFeet());
					TotalApart += Apart * Dt * 0.5;
					Crowded += Apart < 250.0 ? Dt * 0.5 : 0.0;
				}
			}
			for (const AFootballer* Player : Match->GetPlayers())
			{
				if (Player->GetIntent().bPassHeld)
				{
					AskedToPass[Player->GetSeat()] = Now;
				}
			}
			LastTime = Now;
			if (Played < Seconds)
			{
				return false;
			}
			const double Minutes = Played / 60.0;
			Test.AddInfo(FString::Printf(TEXT("TEAMS a minute: %.1f goals, %.1f shots, %.1f passes meant, of which %.0f%% got there, %.1f balls lost. Mates %.0f cm apart, too close %.0f%% of the time"),
				Goals / Minutes, ShotsTaken / Minutes, Meant / Minutes, 100.0 * Completed / FMath::Max(1, Meant), Lost / Minutes, TotalApart / Played, 100.0 * Crowded / Played));
			Match->GetBall()->OnTouched.RemoveAll(this);
			return true;
		}

	private:
		void OnTouched(const FBallTouch& Touch)
		{
			AFootballer* Toucher = Touch.Player;
			if (Kicker && Toucher != Kicker)
			{
				Completed += bWasPass && Toucher->IsMateOf(*Kicker);
				Lost += !Toucher->IsMateOf(*Kicker);
				bWasPass = false;
			}
			Kicker = Toucher;
			if (Touch.bDeliberate && (Toucher->GetIntent().bPassHeld || LastTime - AskedToPass[Toucher->GetSeat()] < 0.5))
			{
				++Meant;
				bWasPass = true;
			}
			ShotsTaken += Touch.Kind == ETouchKind::Shot;
		}

		FAutomationTestBase& Test;
		double Seconds = 0.0;
		double Played = 0.0;
		double LastTime = 0.0;
		double AskedToPass[4] = {-1.0, -1.0, -1.0, -1.0};
		double TotalApart = 0.0;
		double Crowded = 0.0;
		int32 Goals = 0;
		int32 ShotsTaken = 0;
		int32 Meant = 0;
		int32 Completed = 0;
		int32 Lost = 0;
		AFootballer* Kicker = nullptr;
		bool bWasPass = false;
		bool bListening = false;
		EMatchPhase Phase = EMatchPhase::Kickoff;
	};
}

/** Not a pass or fail either: the TEAMS line says how four computers share the ball. -JFSeconds=600 watches for that long, and -JFMode=1v1 watches two for comparison. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTeamWatchTest, "JustFootball.WatchTeams.computers playing each other", PlayFlags)
bool FTeamWatchTest::RunTest(const FString&)
{
	double Seconds = 120.0;
	FParse::Value(FCommandLine::Get(), TEXT("JFSeconds="), Seconds);

	AutomationOpenMap(TEXT("/Game/Maps/Arena1v1?game=Match?Venue=Rooftop?Autoplay?Mode=") + AskedMode(TEXT("2v2")), true);
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return IsLive(); }, [this]() { AddError(TEXT("match never went live")); return true; }, 30.f));
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(new FTeamWatch(*this, Seconds)));
	return true;
}

#endif
