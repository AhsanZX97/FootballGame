#include "Match/FootballMatch.h"
#include "AI/FootballAIController.h"
#include "Ball/MatchBall.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Effects/PowerUpPickup.h"
#include "Engine/World.h"
#include "FootballGame.h"
#include "GameFramework/GameSession.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/LockerSave.h"
#include "Online/MatchLobbies.h"
#include "Online/LobbySave.h"
#include "Online/MatchLink.h"
#include "Player/FootballCamera.h"
#include "Player/Footballer.h"
#include "Player/FootballPlayerController.h"
#include "UI/FootballHUD.h"

#define LOCTEXT_NAMESPACE "JustFootball"

AFootballMatch::AFootballMatch()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	SpectatorClass = nullptr;
	GameStateClass = AMatchState::StaticClass();
	PlayerControllerClass = AFootballPlayerController::StaticClass();
	HUDClass = AFootballHUD::StaticClass();
}

void AFootballMatch::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	bAutoplay = UGameplayStatics::HasOption(Options, TEXT("Autoplay"));
	bNoPowerUps = UGameplayStatics::HasOption(Options, TEXT("NoPowerUps"));
	bTouch = UGameplayStatics::HasOption(Options, TEXT("Touch"));
	bOnline = UGameplayStatics::HasOption(Options, TEXT("Online"));
	FixedVenue = Venues::Named(UGameplayStatics::ParseOption(Options, TEXT("Venue")));
	if (bOnline)
	{
		GameSession->MaxPlayers = 2;
	}
}

void AFootballMatch::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (ErrorMessage.IsEmpty() && !Lobby::IsPassword(Password, UGameplayStatics::ParseOption(Options, TEXT("Password"))))
	{
		ErrorMessage = Lobby::WrongPassword;
	}
}

void AFootballMatch::StartPlay()
{
	State = GetGameState<AMatchState>();
	Super::StartPlay();

	State->SetUp();
	AMatchBall* Ball = GetBall();
	Ball->OnTouched.AddUObject(this, &AFootballMatch::OnBallTouched);
	Ball->OnNutmeg.AddUObject(this, &AFootballMatch::OnNutmeg);
	Ball->OnBlasted.AddUObject(this, &AFootballMatch::OnBlasted);
	Ball->OnGoal.AddUObject(this, &AFootballMatch::OnGoal);
	AFootballer* Home = GetPlayer(EFootballTeam::Home);
	AFootballer* Away = GetPlayer(EFootballTeam::Away);
	for (AFootballer* Player : {Home, Away})
	{
		Player->OnSuperJump.AddUObject(this, &AFootballMatch::OnSuperJump);
		Player->OnTrampled.AddUObject(this, &AFootballMatch::OnTrampled);
		Player->OnFooled.AddUObject(this, &AFootballMatch::OnFooled);
	}

	AFootballPlayerController* Human = Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController());
	if (bAutoplay || !Human)
	{
		GiveToAI(Home, Away, FMath::Rand());
	}
	else
	{
		Human->Play(Home);
		if (bTouch)
		{
			Human->UseTouchscreen(true);
		}
	}
	if (Human)
	{
		Human->Follow(Home, Ball);
	}

	if (bOnline)
	{
		OpenLobby();
		return;
	}
	const FAppearance Look = ULockerSave::Load()->Worn;
	State->Dress(EFootballTeam::Home, Look);
	State->Dress(EFootballTeam::Away, Looks::RivalOf(Look));
	GiveToAI(Away, Home, FMath::Rand());
	ChooseVenue();
	KickOff();
	if (Human)
	{
		Human->GetFootballCamera()->Snap();
	}
}

void AFootballMatch::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bOnline)
	{
		UMatchLobbies::Get(this).StopAdvertising();
	}
	Super::EndPlay(Reason);
}

void AFootballMatch::ChooseVenue()
{
	State->SetVenue(FixedVenue.Get(Venues::Next(UVenueSave::Load()->Last)));
	UE_LOG(LogJustFootball, Log, TEXT("Playing at %s"), *UEnum::GetValueAsString(State->GetVenue()));
}

void AFootballMatch::NoteVenue() const
{
	if (!FixedVenue)
	{
		UVenueSave* Save = UVenueSave::Load();
		Save->Last = State->GetVenue();
		if (!Save->Store())
		{
			UE_LOG(LogJustFootball, Warning, TEXT("Where this match is could not be saved, so the next will be in the same place"));
		}
	}
}

void AFootballMatch::KickOff()
{
	NoteVenue();
	State->SetPlaying(true);
	State->Rules.Start(EFootballTeam::Home);
	EnterPhase();
}

void AFootballMatch::OpenLobby()
{
	UMatchLobbies& Lobbies = UMatchLobbies::Get(this);
	if (GetNetMode() != NM_ListenServer)
	{
		Lobbies.Leave(LOCTEXT("CannotHost", "Could not host a lobby"));
		return;
	}
	const ULobbySave* Save = ULobbySave::Load();
	State->SetPerson(EFootballTeam::Home, {true, Save->PlayerName, LookCode::Write(ULockerSave::Load()->Worn)});
	ChooseVenue();
	State->ShowLobby();
	ChangeSettings(Save->Settings, FString());
}

void AFootballMatch::ChangeSettings(FLobbySettings Settings, const FString& NewPassword)
{
	if (!State->IsInLobby())
	{
		return;
	}
	Password = NewPassword.Left(Lobby::LongestPassword);
	Settings.bLocked = !Password.IsEmpty();
	Settings.Tidy(State->GetPerson(EFootballTeam::Home).Name);
	State->SetSettings(Settings);
	UMatchLobbies::Get(this).Advertise(Settings, State->GetPerson(EFootballTeam::Home).Name, Visitor != nullptr);
}

void AFootballMatch::Welcome(AFootballPlayerController* Joiner, const FString& Name, const FString& Look)
{
	if (!State->IsInLobby() || (Visitor && Visitor != Joiner))
	{
		return;
	}
	Visitor = Joiner;
	const FString Known = Lobby::TidyName(Name, LOCTEXT("SomebodyElse", "Somebody").ToString());
	State->SetPerson(EFootballTeam::Away, {true, Known, Look});
	State->Show(FMatchCue::MakeSound(EMatchSound::Style, 0.7, 1.2));
	Joiner->GetLink()->Drive(GetPlayer(EFootballTeam::Away));
	UMatchLobbies::Get(this).Advertise(State->GetSettings(), State->GetPerson(EFootballTeam::Home).Name, true);
	UE_LOG(LogJustFootball, Log, TEXT("Somebody has joined the lobby"));
}

void AFootballMatch::Logout(AController* Exiting)
{
	Super::Logout(Exiting);
	if (!Exiting || Exiting != Visitor || GetWorld()->bIsTearingDown)
	{
		return;
	}
	UE_LOG(LogJustFootball, Log, TEXT("The rival has left"));
	Visitor = nullptr;
	State->RivalLeft();
	State->SetPerson(EFootballTeam::Away, FLobbyPlayer());
	ReturnToLobby();
	UMatchLobbies::Get(this).Advertise(State->GetSettings(), State->GetPerson(EFootballTeam::Home).Name, false);
}

bool AFootballMatch::CanStart() const
{
	return State->IsInLobby() && Visitor;
}

void AFootballMatch::StartFromLobby()
{
	if (CanStart())
	{
		KickOff();
	}
}

void AFootballMatch::ReturnToLobby()
{
	if (bOnline && !State->IsInLobby())
	{
		for (const EFootballTeam Team : {EFootballTeam::Home, EFootballTeam::Away})
		{
			FLobbyPlayer Person = State->GetPerson(Team);
			Person.bAgain = false;
			State->SetPerson(Team, Person);
		}
		ChooseVenue();
		State->SetPlaying(false);
	}
}

void AFootballMatch::GiveToAI(AFootballer* Self, AFootballer* Rival, int32 Seed)
{
	AFootballAIController* Brain = GetWorld()->SpawnActor<AFootballAIController>();
	Brain->Setup(Self, Rival, GetBall(), Seed);
	Brain->Possess(Self);
	Brains.Add(Brain);
}

void AFootballMatch::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!State->IsSetUp() || State->IsInLobby())
	{
		return;
	}

	const FMatchTuning Tuning = State->GetTuning();
	if (State->Rules.Tick(DeltaTime, Tuning))
	{
		EnterPhase();
	}
	if (GetRules().GetPhase() == EMatchPhase::Playing)
	{
		State->Style.Tick(DeltaTime, Tuning);
	}
	if (bAutoplay && GetRules().GetPhase() == EMatchPhase::Finished && GetRules().GetPhaseTime() > Tuning.CelebrationTime)
	{
		Rematch();
	}
	TickPowerUps(DeltaTime);
	HelpThumbs();
}

void AFootballMatch::EnterPhase()
{
	State->EnterPhase();
	if (GetRules().GetPhase() == EMatchPhase::Kickoff)
	{
		for (AFootballAIController* Brain : Brains)
		{
			Brain->ResetBrain();
		}
	}
	else if (GetRules().GetPhase() == EMatchPhase::Finished)
	{
		UE_LOG(LogJustFootball, Log, TEXT("Full time: Home %d - %d Away"), GetRules().GetScore(EFootballTeam::Home), GetRules().GetScore(EFootballTeam::Away));
	}
}

void AFootballMatch::HelpThumbs()
{
	/** Topped up every frame, so it lasts exactly as long as the leap. */
	constexpr double Moment = 0.05;

	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	const AFootballPlayerController* Human = Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController());
	const bool bThumbs = !bAutoplay && Human && Human->IsUsingTouchscreen();
	AFootballer* Home = GetPlayer(EFootballTeam::Home);
	Home->SetEasy(bThumbs);
	for (AFootballAIController* Brain : Brains)
	{
		Brain->SetSkill(bThumbs ? Settings.Easy.Rival : Settings.Opponent);
	}
	if (bThumbs && GetRules().GetPhase() == EMatchPhase::Playing && Human->GetThumbPlay().IsSmashing() && Home->IsAirborne())
	{
		State->SlowTime(Settings.Easy.SmashSlowdown, Moment);
	}
}

void AFootballMatch::TickPowerUps(double DeltaTime)
{
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	FPowerUps& PowerUps = State->PowerUps;
	const bool bNone = bNoPowerUps || (bOnline && !State->GetSettings().bPowerUps);

	if (GetRules().GetPhase() == EMatchPhase::Playing)
	{
		if (bNone)
		{
			PowerUps.WearOff(DeltaTime, Settings.PowerUps);
		}
		else
		{
			PowerUps.Tick(DeltaTime, Settings.PowerUps, Settings.Arena, {GetPlayer(EFootballTeam::Home)->GetFeet(), GetPlayer(EFootballTeam::Away)->GetFeet()});
		}
		TakePowerUps();
	}
	else if (GetRules().GetPhase() == EMatchPhase::GoalScored)
	{
		PowerUps.WearOff(DeltaTime, Settings.PowerUps);
	}
	State->ApplyPowerUps();
}

void AFootballMatch::TakePowerUps()
{
	constexpr double BubbleRadius = 66.0;

	const FPowerUpTuning& Tuning = UJustFootballSettings::Get().PowerUps;
	const AMatchBall* Ball = GetBall();
	const TArray<FPowerUpDrop> Waiting = GetPowerUps().GetDrops();
	for (const FPowerUpDrop& Drop : Waiting)
	{
		const FVector Bubble = Drop.Location + FVector(0.0, 0.0, APowerUpPickup::FloatHeight);

		// Run into it, or knock the ball into it.
		TOptional<EFootballTeam> Taker;
		double Nearest = TNumericLimits<double>::Max();
		for (const AFootballer* Player : {GetPlayer(EFootballTeam::Home), GetPlayer(EFootballTeam::Away)})
		{
			const FBallBody Body = Player->GetBallBody();
			const double Gap = FVector::Dist2D(Body.Feet, Drop.Location);
			const bool bLevel = Body.Feet.Z < Bubble.Z + BubbleRadius;
			if (bLevel && Gap < Nearest && Gap < Tuning.TakeRadius + Body.Radius - UJustFootballSettings::Get().Footballer.BodyRadius)
			{
				Nearest = Gap;
				Taker = Player->GetTeam();
			}
		}
		if (!Taker.IsSet() && Ball->GetLastToucher() && FVector::Dist(Ball->GetState().Position, Bubble) < BubbleRadius + Ball->GetTuning().Radius)
		{
			Taker = Ball->GetLastToucher()->GetTeam();
		}
		if (!Taker.IsSet() || !State->PowerUps.Take(Drop.Id, *Taker, Tuning))
		{
			continue;
		}

		constexpr double TakeSlowScale = 0.3;
		constexpr double TakeSlowTime = 0.18;
		UE_LOG(LogJustFootball, Log, TEXT("%.1fs %s took %s"), GetRules().GetPhaseTime(), *UEnum::GetValueAsString(*Taker), *UEnum::GetValueAsString(Drop.Kind));
		State->Show(FMatchCue::MakeNotice(Drop.Kind, *Taker));
		State->Show(FMatchCue::MakeBurst(Bubble, FootballLook::PowerUpColour(Drop.Kind)));
		State->SlowTime(TakeSlowScale, TakeSlowTime);
		State->Show(FMatchCue::MakeShake(0.6));
		State->Show(FMatchCue::MakeSound(EMatchSound::Style, 1.0, 1.5));
		const bool bFreeze = Drop.Kind == EPowerUp::Freeze;
		State->Show(FMatchCue::MakeSound(bFreeze ? EMatchSound::Post : EMatchSound::PowerKick, 0.7, bFreeze ? 1.8 : 0.7));
	}
}

void AFootballMatch::DropPowerUp(EPowerUp Kind, const FVector& Location)
{
	State->PowerUps.Drop(Kind, Location);
}

void AFootballMatch::Rematch()
{
	if (GetRules().GetPhase() == EMatchPhase::Finished)
	{
		ChooseVenue();
		NoteVenue();
		State->Rules.Start(Football::Opponent(GetRules().GetKickoffTeam()));
		EnterPhase();
	}
}

void AFootballMatch::AskForRematch(EFootballTeam By)
{
	if (!bOnline)
	{
		Rematch();
		return;
	}
	if (GetRules().GetPhase() != EMatchPhase::Finished)
	{
		return;
	}
	const auto SetAgain = [this](EFootballTeam Team, bool bAgain)
	{
		FLobbyPlayer Person = State->GetPerson(Team);
		Person.bAgain = bAgain;
		State->SetPerson(Team, Person);
	};
	SetAgain(By, true);
	if (State->GetPerson(EFootballTeam::Home).bAgain && State->GetPerson(EFootballTeam::Away).bAgain)
	{
		SetAgain(EFootballTeam::Home, false);
		SetAgain(EFootballTeam::Away, false);
		Rematch();
	}
}

void AFootballMatch::AddStyle(EFootballTeam Team, TConstArrayView<EStyleMove> Moves)
{
	constexpr double StackHeight = 34.0;

	const int32 Before = GetStyle().ValueFor(Team);
	TArray<EStyleMove> Known;
	if (GetStyle().GetOwner() == Team)
	{
		Known = GetStyle().GetMoves();
	}
	State->Style.AddTouch(Team, Moves);

	const FVector BallAt = GetBall()->GetState().Position;
	int32 Shown = 0;
	for (const EStyleMove Move : Moves)
	{
		if (!Known.Contains(Move))
		{
			State->Show(FMatchCue::MakePopup(Football::StyleMoveName(Move), FootballLook::TeamColour(Team), BallAt + FVector(0.0, 0.0, 60.0 + StackHeight * Shown++)));
		}
	}

	const int32 After = GetStyle().ValueFor(Team);
	if (After > Before)
	{
		State->Show(FMatchCue::MakeSound(EMatchSound::Style, 0.6, 0.9 + 0.15 * After));
	}
}

void AFootballMatch::OnBallTouched(const FBallTouch& Touch)
{
	const FBallState& Ball = GetBall()->GetState();
	UE_LOG(LogJustFootball, Verbose, TEXT("%.2fs %s %s, ball at %s moving %s"), GetRules().GetPhaseTime(),
		*UEnum::GetValueAsString(Touch.Player->GetTeam()), *UEnum::GetValueAsString(Touch.Kind),
		*Ball.Position.ToCompactString(), *Ball.Velocity.ToCompactString());

	if (GetRules().GetPhase() != EMatchPhase::Playing || !Touch.Player)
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

	if (Touch.Kind == ETouchKind::Slide || Touch.Kind == ETouchKind::Save)
	{
		State->Show(FMatchCue::MakePopup(Football::TouchName(Touch.Kind), FootballLook::TeamColour(Team), Ball.Position + FVector(0.0, 0.0, 60.0)));
	}

	// The joiner has already heard their own.
	State->PlayKick(Touch, Team != State->GetMyTeam());
	if (Ball.bOnFire)
	{
		State->Show(FMatchCue::MakeBurst(Ball.Position, FootballLook::PowerUpColour(EPowerUp::Fireball), 0.6));
		State->Show(FMatchCue::MakeShake(0.7));
	}

	if (Touch.bPerfect)
	{
		constexpr double HitStopScale = 0.08;
		constexpr double HitStopTime = 0.07;
		State->SlowTime(HitStopScale, HitStopTime);
		State->Show(FMatchCue::MakePopup(LOCTEXT("Perfect", "PERFECT"), FootballLook::GoldColour, Ball.Position + FVector(0.0, 0.0, 20.0)));
		State->Show(FMatchCue::MakeShake(0.8));
	}
}

void AFootballMatch::OnNutmeg(AFootballer* Attacker, AFootballer* Victim)
{
	if (GetRules().GetPhase() == EMatchPhase::Playing)
	{
		UE_LOG(LogJustFootball, Verbose, TEXT("%.2fs nutmeg on %s at %s"), GetRules().GetPhaseTime(), *UEnum::GetValueAsString(Victim->GetTeam()), *Victim->GetFeet().ToCompactString());
		AddStyle(Attacker->GetTeam(), {EStyleMove::Nutmeg});
		Victim->Stumble();
	}
}

void AFootballMatch::OnBlasted(AFootballer* Attacker, AFootballer* Victim)
{
	constexpr double Shove = 900.0;
	constexpr double Lift = 480.0;

	if (GetRules().GetPhase() != EMatchPhase::Playing)
	{
		return;
	}
	const FVector At = Victim->GetActorLocation();
	const FLinearColor Colour = FootballLook::PowerUpColour(EPowerUp::Fireball);
	State->Show(FMatchCue::MakeBurst(At, Colour, 0.8));
	State->Show(FMatchCue::MakeSound(EMatchSound::PowerKick, 1.0, 0.6));
	State->Show(FMatchCue::MakeShake(0.9));
	if (Victim->KnockDown(GetBall()->GetState().Velocity.GetSafeNormal2D() * Shove + FVector(0.0, 0.0, Lift)))
	{
		State->Show(FMatchCue::MakePopup(LOCTEXT("Blasted", "BLASTED!"), Colour, At + FVector(0.0, 0.0, 90.0)));
	}
}

void AFootballMatch::OnTrampled(AFootballer* Trampler, AFootballer* Victim)
{
	const FLinearColor Colour = FootballLook::PowerUpColour(EPowerUp::Giant);
	State->Show(FMatchCue::MakeShockwave(Victim->GetFeet(), Colour, 200.0));
	State->Show(FMatchCue::MakePopup(LOCTEXT("Flattened", "FLATTENED!"), Colour, Victim->GetActorLocation() + FVector(0.0, 0.0, 90.0)));
	State->Show(FMatchCue::MakeSound(EMatchSound::Kick, 1.0, 0.55));
	State->Show(FMatchCue::MakeShake(0.7));
}

void AFootballMatch::OnFooled(AFootballer* Attacker, AFootballer* Victim, ESkill Skill)
{
	if (GetRules().GetPhase() == EMatchPhase::Playing)
	{
		UE_LOG(LogJustFootball, Verbose, TEXT("%.2fs %s fell for %s at %s"), GetRules().GetPhaseTime(), *UEnum::GetValueAsString(Victim->GetTeam()),
			*UEnum::GetValueAsString(Skill), *Victim->GetFeet().ToCompactString());
		AddStyle(Attacker->GetTeam(), {Football::StyleMoveFor(Skill)});
	}
}

void AFootballMatch::OnGoal(EFootballTeam Scorer)
{
	const double LiveTime = GetRules().GetPhaseTime();
	if (!State->Rules.ScoreGoal(Scorer))
	{
		return;
	}
	EnterPhase();

	TArray<FString> Moves;
	for (const EStyleMove Move : GetStyle().GetMoves())
	{
		Moves.Add(Football::StyleMoveName(Move).ToString());
	}
	UE_LOG(LogJustFootball, Log, TEXT("Goal for %s [%s] after %.1fs. Home %d - %d Away"),
		Scorer == EFootballTeam::Home ? TEXT("Home") : TEXT("Away"),
		GetStyle().GetOwner() == Scorer ? *FString::Join(Moves, TEXT(", ")) : TEXT(""), LiveTime,
		GetRules().GetScore(EFootballTeam::Home), GetRules().GetScore(EFootballTeam::Away));
}

void AFootballMatch::OnSuperJump(AFootballer* Player)
{
	State->Show(FMatchCue::MakePopup(LOCTEXT("SuperJump", "SKY JUMP"), FootballLook::GoldColour, Player->GetActorLocation() + FVector(0.0, 0.0, 90.0)));
	State->Show(FMatchCue::MakeSound(EMatchSound::Style, 0.7, 0.7));
}

#undef LOCTEXT_NAMESPACE
