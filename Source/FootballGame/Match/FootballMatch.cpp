#include "Match/FootballMatch.h"
#include "AI/FootballAIController.h"
#include "Ball/MatchBall.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/World.h"
#include "FootballGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Player/FootballCamera.h"
#include "Player/Footballer.h"
#include "Player/FootballPlayerController.h"
#include "Sound/SoundBase.h"
#include "UI/FootballHUD.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	constexpr double PopupLife = 1.3;
	constexpr double LiveHeadlineTime = 0.7;
}

AFootballMatch::AFootballMatch()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AFootballPlayerController::StaticClass();
	HUDClass = AFootballHUD::StaticClass();
}

void AFootballMatch::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	bAutoplay = UGameplayStatics::HasOption(Options, TEXT("Autoplay"));
}

void AFootballMatch::StartPlay()
{
	Super::StartPlay();
	LoadSounds();

	Ball = GetWorld()->SpawnActor<AMatchBall>();
	Home = SpawnPlayer(EFootballTeam::Home);
	Away = SpawnPlayer(EFootballTeam::Away);
	Home->SetRival(Away);
	Away->SetRival(Home);

	Ball->OnTouched.AddUObject(this, &AFootballMatch::OnBallTouched);
	Ball->OnBounced.AddUObject(this, &AFootballMatch::OnBallBounced);
	Ball->OnNutmeg.AddUObject(this, &AFootballMatch::OnNutmeg);
	Ball->OnGoal.AddUObject(this, &AFootballMatch::OnGoal);

	GiveToAI(Away, Home, FMath::Rand());
	AFootballPlayerController* Human = Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bAutoplay || !Human)
	{
		GiveToAI(Home, Away, FMath::Rand());
	}
	else
	{
		Human->Possess(Home);
	}

	Rules.Start(EFootballTeam::Home);
	EnterPhase();
	if (Human)
	{
		Human->Follow(Home, Ball);
	}
}

AFootballer* AFootballMatch::SpawnPlayer(EFootballTeam Team)
{
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Start(-Football::AttackSign(Team) * 600.0, 0.0, 100.0);

	AFootballer* Player = GetWorld()->SpawnActor<AFootballer>(Start, FRotator::ZeroRotator, Parameters);
	Player->Setup(Team, Ball);
	Player->OnSuperJump.AddUObject(this, &AFootballMatch::OnSuperJump);
	Ball->AddPlayer(Player);
	return Player;
}

void AFootballMatch::GiveToAI(AFootballer* Self, AFootballer* Rival, int32 Seed)
{
	AFootballAIController* Brain = GetWorld()->SpawnActor<AFootballAIController>();
	Brain->Setup(Self, Rival, Ball, Seed);
	Brain->Possess(Self);
	Brains.Add(Brain);
}

void AFootballMatch::LoadSounds()
{
	const auto Load = [](const TCHAR* Name)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name));
	};
	KickSound = Load(TEXT("SFX_Kick"));
	PowerKickSound = Load(TEXT("SFX_PowerKick"));
	BounceSound = Load(TEXT("SFX_Bounce"));
	WallSound = Load(TEXT("SFX_Wall"));
	PostSound = Load(TEXT("SFX_Post"));
	StyleSound = Load(TEXT("SFX_Style"));
	GoalSound = Load(TEXT("SFX_Goal"));
	WhistleSound = Load(TEXT("SFX_Whistle"));
}

void AFootballMatch::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const FMatchTuning& Tuning = UJustFootballSettings::Get().Match;

	if (SlowTimeLeft > 0.0)
	{
		SlowTimeLeft -= FApp::GetDeltaTime();
		if (SlowTimeLeft <= 0.0)
		{
			UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		}
	}

	if (Rules.Tick(DeltaTime, Tuning))
	{
		EnterPhase();
	}
	if (Rules.GetPhase() == EMatchPhase::Playing)
	{
		Style.Tick(DeltaTime, Tuning);
		if (Rules.GetPhaseTime() > LiveHeadlineTime)
		{
			Headline = FText::GetEmpty();
		}
	}
	if (bAutoplay && Rules.GetPhase() == EMatchPhase::Finished && Rules.GetPhaseTime() > Tuning.CelebrationTime)
	{
		Rematch();
	}
	Home->SetStyleChain(Style.ValueFor(EFootballTeam::Home));
	Away->SetStyleChain(Style.ValueFor(EFootballTeam::Away));

	for (FMatchPopup& Popup : Popups)
	{
		Popup.Age += DeltaTime;
	}
	Popups.RemoveAll([](const FMatchPopup& Popup) { return Popup.Age > PopupLife; });
}

void AFootballMatch::EnterPhase()
{
	switch (Rules.GetPhase())
	{
	case EMatchPhase::Kickoff:
		SetUpKickoff();
		Headline = LOCTEXT("Ready", "READY");
		HeadlineColour = FLinearColor::White;
		break;

	case EMatchPhase::Playing:
		Home->SetFrozen(false);
		Away->SetFrozen(false);
		Headline = LOCTEXT("Play", "PLAY!");
		HeadlineColour = FootballLook::GoldColour;
		PlaySfx(WhistleSound, 0.6);
		break;

	case EMatchPhase::Finished:
	{
		const EFootballTeam Winner = Rules.GetWinner(UJustFootballSettings::Get().Match).Get(EFootballTeam::Home);
		Headline = Winner == EFootballTeam::Home ? LOCTEXT("Win", "YOU WIN") : LOCTEXT("Lose", "YOU LOSE");
		HeadlineColour = FootballLook::TeamColour(Winner);
		GetPlayer(Winner)->Celebrate(true);
		GetPlayer(Football::Opponent(Winner))->Celebrate(false);
		PlaySfx(WhistleSound);
		UE_LOG(LogJustFootball, Log, TEXT("Full time: Home %d - %d Away"), Rules.GetScore(EFootballTeam::Home), Rules.GetScore(EFootballTeam::Away));
		break;
	}

	default:
		break;
	}
}

void AFootballMatch::SetUpKickoff()
{
	constexpr double BallOffset = 250.0;
	constexpr double RunUp = 150.0;
	constexpr double RivalDepth = 950.0;

	const EFootballTeam Taker = Rules.GetKickoffTeam();
	Style.Reset();
	Ball->PlaceAt(FVector(-Football::AttackSign(Taker) * BallOffset, 0.0, 0.0));

	for (AFootballer* Player : {Home.Get(), Away.Get()})
	{
		const double Sign = Football::AttackSign(Player->GetTeam());
		const double Depth = Player->GetTeam() == Taker ? BallOffset + RunUp : RivalDepth;
		Player->ResetAt(FVector(-Sign * Depth, 0.0, 0.0), FRotator(0.0, Sign > 0.0 ? 0.0 : 180.0, 0.0));
		Player->SetFrozen(true);
	}
	for (AFootballAIController* Brain : Brains)
	{
		Brain->ResetBrain();
	}
}

void AFootballMatch::Rematch()
{
	if (Rules.GetPhase() == EMatchPhase::Finished)
	{
		Rules.Start(Football::Opponent(Rules.GetKickoffTeam()));
		EnterPhase();
	}
}

void AFootballMatch::AddStyle(EFootballTeam Team, TConstArrayView<EStyleMove> Moves)
{
	constexpr double StackHeight = 34.0;

	const int32 Before = Style.ValueFor(Team);
	TArray<EStyleMove> Known;
	if (Style.GetOwner() == Team)
	{
		Known = Style.GetMoves();
	}
	Style.AddTouch(Team, Moves);

	const FVector BallAt = Ball->GetState().Position;
	int32 Shown = 0;
	for (const EStyleMove Move : Moves)
	{
		if (!Known.Contains(Move))
		{
			AddPopup(Football::StyleMoveName(Move), FootballLook::TeamColour(Team), BallAt + FVector(0.0, 0.0, 60.0 + StackHeight * Shown++));
		}
	}

	const int32 After = Style.ValueFor(Team);
	if (After > Before)
	{
		PlaySfx(StyleSound, 0.6, 0.9 + 0.15 * After);
		if (Before < UJustFootballSettings::Get().Match.GolazoChain && Style.IsGolazo(Team, UJustFootballSettings::Get().Match))
		{
			AddPopup(LOCTEXT("GolazoReady", "GOLAZO ON!"), FootballLook::GoldColour, BallAt + FVector(0.0, 0.0, 60.0 + StackHeight * Shown));
		}
	}
}

void AFootballMatch::AddPopup(const FText& Text, const FLinearColor& Colour, const FVector& Location)
{
	Popups.Add({Text, Colour, Location});
}

void AFootballMatch::PlaySfx(USoundBase* Sound, double Volume, double Pitch) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound, Volume, Pitch);
	}
}

void AFootballMatch::SlowTime(double Scale, double RealSeconds)
{
	UGameplayStatics::SetGlobalTimeDilation(this, Scale);
	SlowTimeLeft = RealSeconds;
}

void AFootballMatch::OnBallTouched(const FBallTouch& Touch)
{
	UE_LOG(LogJustFootball, Verbose, TEXT("%.2fs %s %s, ball at %s moving %s"), Rules.GetPhaseTime(),
		*UEnum::GetValueAsString(Touch.Player->GetTeam()), *UEnum::GetValueAsString(Touch.Kind),
		*Ball->GetState().Position.ToCompactString(), *Ball->GetState().Velocity.ToCompactString());

	if (Rules.GetPhase() != EMatchPhase::Playing || !Touch.Player)
	{
		return;
	}
	const EFootballTeam Team = Touch.Player->GetTeam();

	if (Touch.bDeliberate || Touch.Kind == ETouchKind::Dribble)
	{
		AddStyle(Team, Touch.Moves);
	}
	if (!Touch.bDeliberate)
	{
		return;
	}

	const FVector BallAt = Ball->GetState().Position;
	const double Speed = Ball->GetState().Velocity.Size();
	if (Touch.Kind == ETouchKind::Slide || Touch.Kind == ETouchKind::Save)
	{
		AddPopup(Football::TouchName(Touch.Kind), FootballLook::TeamColour(Team), BallAt + FVector(0.0, 0.0, 60.0));
	}
	PlaySfx(Touch.bPerfect ? PowerKickSound : KickSound, FMath::Clamp(Speed / 2200.0, 0.35, 1.0), FMath::FRandRange(0.94, 1.06));

	if (Touch.bPerfect)
	{
		constexpr double HitStopScale = 0.08;
		constexpr double HitStopTime = 0.07;
		SlowTime(HitStopScale, HitStopTime);
		AddPopup(LOCTEXT("Perfect", "PERFECT"), FootballLook::GoldColour, BallAt + FVector(0.0, 0.0, 20.0));
		if (const AFootballPlayerController* Human = Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			Human->GetFootballCamera()->Shake(0.8);
		}
	}
}

void AFootballMatch::OnBallBounced(const FBallStep& Step)
{
	constexpr double QuietImpact = 120.0;
	constexpr double LoudImpact = 1800.0;
	if (Step.Impact < QuietImpact)
	{
		return;
	}
	const double Volume = FMath::GetMappedRangeValueClamped(FVector2D(QuietImpact, LoudImpact), FVector2D(0.1, 0.9), Step.Impact);
	if (EnumHasAnyFlags(Step.Contacts, EBallContact::Frame))
	{
		PlaySfx(PostSound, Volume);
	}
	else if (EnumHasAnyFlags(Step.Contacts, EBallContact::Wall))
	{
		PlaySfx(WallSound, Volume);
	}
	else if (EnumHasAnyFlags(Step.Contacts, EBallContact::Ground))
	{
		PlaySfx(BounceSound, Volume);
	}
}

void AFootballMatch::OnNutmeg(AFootballer* Attacker, AFootballer* Victim)
{
	if (Rules.GetPhase() == EMatchPhase::Playing)
	{
		UE_LOG(LogJustFootball, Verbose, TEXT("%.2fs nutmeg on %s at %s"), Rules.GetPhaseTime(), *UEnum::GetValueAsString(Victim->GetTeam()), *Victim->GetFeet().ToCompactString());
		AddStyle(Attacker->GetTeam(), {EStyleMove::Nutmeg});
		Victim->Stumble();
	}
}

void AFootballMatch::OnGoal(EFootballTeam Scorer)
{
	constexpr double GoalSlowScale = 0.3;
	constexpr double GoalSlowTime = 0.9;

	const FMatchTuning& Tuning = UJustFootballSettings::Get().Match;
	const bool bGolazo = Style.IsGolazo(Scorer, Tuning);
	const double LiveTime = Rules.GetPhaseTime();
	const int32 Points = Rules.ScoreGoal(Scorer, bGolazo, Tuning);
	if (Points == 0)
	{
		return;
	}

	Headline = bGolazo ? LOCTEXT("Golazo", "GOLAZO!  +2") : LOCTEXT("Goal", "GOAL!");
	HeadlineColour = bGolazo ? FootballLook::GoldColour : FootballLook::TeamColour(Scorer);
	SlowTime(GoalSlowScale, GoalSlowTime);
	PlaySfx(GoalSound);

	Home->SetFrozen(true);
	Away->SetFrozen(true);
	GetPlayer(Scorer)->Celebrate(true);
	GetPlayer(Football::Opponent(Scorer))->Celebrate(false);

	TArray<FString> Moves;
	for (const EStyleMove Move : Style.GetMoves())
	{
		Moves.Add(Football::StyleMoveName(Move).ToString());
	}
	UE_LOG(LogJustFootball, Log, TEXT("Goal for %s (+%d) [%s] after %.1fs. Home %d - %d Away"),
		Scorer == EFootballTeam::Home ? TEXT("Home") : TEXT("Away"), Points,
		Style.GetOwner() == Scorer ? *FString::Join(Moves, TEXT(", ")) : TEXT(""), LiveTime,
		Rules.GetScore(EFootballTeam::Home), Rules.GetScore(EFootballTeam::Away));
}

void AFootballMatch::OnSuperJump(AFootballer* Player)
{
	AddPopup(LOCTEXT("SuperJump", "SKY JUMP"), FootballLook::GoldColour, Player->GetActorLocation() + FVector(0.0, 0.0, 90.0));
	PlaySfx(StyleSound, 0.7, 0.7);
}

#undef LOCTEXT_NAMESPACE
