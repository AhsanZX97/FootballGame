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

namespace
{
	void OpenArena(const UObject* Context, const FString& Extra, bool bThumbs)
	{
		const FString Options = FString::Printf(TEXT("game=%s?%s%s"), *AFootballMatch::StaticClass()->GetPathName(), *Extra, bThumbs ? TEXT("?Touch") : TEXT(""));
		UGameplayStatics::OpenLevel(Context, TEXT("/Game/Maps/Arena1v1"), true, Options);
	}
}

AFootballMatch::AFootballMatch()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	SpectatorClass = nullptr;
	GameStateClass = AMatchState::StaticClass();
	PlayerControllerClass = AFootballPlayerController::StaticClass();
	HUDClass = AFootballHUD::StaticClass();
}

void AFootballMatch::Open(const UObject* Context, EMatchMode Mode, bool bThumbs)
{
	OpenArena(Context, TEXT("Mode=") + Football::ModeName(Mode).ToString(), bThumbs);
}

void AFootballMatch::OpenTutorial(const UObject* Context, bool bThumbs)
{
	OpenArena(Context, TEXT("Tutorial"), bThumbs);
}

void AFootballMatch::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	bAutoplay = UGameplayStatics::HasOption(Options, TEXT("Autoplay"));
	bNoPowerUps = UGameplayStatics::HasOption(Options, TEXT("NoPowerUps"));
	bTouch = UGameplayStatics::HasOption(Options, TEXT("Touch"));
	bOnline = UGameplayStatics::HasOption(Options, TEXT("Online"));
	Mode = Football::ModeNamed(UGameplayStatics::ParseOption(Options, TEXT("Mode"))).Get(EMatchMode::OneVsOne);
	FixedVenue = Venues::Named(UGameplayStatics::ParseOption(Options, TEXT("Venue")));
	bTutorial = !bOnline && UGameplayStatics::HasOption(Options, TEXT("Tutorial"));
	if (bTutorial)
	{
		// Always the same, and it does not use up a turn of the venues.
		bNoPowerUps = true;
		Mode = EMatchMode::OneVsOne;
		FixedVenue = FixedVenue.Get(EVenue::Rooftop);
	}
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

	if (bTutorial)
	{
		// Straight away, so that it does not start by itself again even if they leave in the middle of it.
		UTutorialSave::NoteSeen();
		State->Tutorial.Emplace();
	}
	State->OnArrival.AddUObject(this, &AFootballMatch::Meet);
	FLobbySettings Settings;
	Settings.SetMode(Mode);
	State->SetSettings(Settings);
	State->SetUp();
	AMatchBall* Ball = GetBall();
	Ball->OnTouched.AddUObject(this, &AFootballMatch::OnBallTouched);
	Ball->OnNutmeg.AddUObject(this, &AFootballMatch::OnNutmeg);
	Ball->OnBlasted.AddUObject(this, &AFootballMatch::OnBlasted);
	Ball->OnGoal.AddUObject(this, &AFootballMatch::OnGoal);

	AFootballPlayerController* Human = Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!bAutoplay && Human)
	{
		Human->Play(GetPlayer(0));
		if (bTouch)
		{
			Human->UseTouchscreen(true);
		}
		if (bTutorial)
		{
			Human->PutHelpAway();
		}
	}
	if (Human)
	{
		Human->Follow(GetPlayer(0), Ball);
	}

	if (bOnline)
	{
		OpenLobby();
		return;
	}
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

void AFootballMatch::Meet(AFootballer* Player)
{
	Player->OnSuperJump.AddUObject(this, &AFootballMatch::OnSuperJump);
	Player->OnTrampled.AddUObject(this, &AFootballMatch::OnTrampled);
	Player->OnFooled.AddUObject(this, &AFootballMatch::OnFooled);
	Player->OnSkill.AddUObject(this, &AFootballMatch::OnSkill);
	Player->OnPass.AddUObject(this, &AFootballMatch::OnPass);
}

void AFootballMatch::KickOff()
{
	Staff();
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
	State->SetHost({true, Save->PlayerName, LookCode::Write(ULockerSave::Load()->Worn)});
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
	Settings.Tidy(State->GetHost().Name);
	State->SetSettings(Settings);
	if (Visitor)
	{
		Visitor->GetLink()->Drive(GetPlayer(Settings.GetGuestSeat()));
	}
	UMatchLobbies::Get(this).Advertise(Settings, State->GetHost().Name, Visitor != nullptr);
}

void AFootballMatch::Welcome(AFootballPlayerController* Joiner, const FString& Name, const FString& Look)
{
	if (!State->IsInLobby() || (Visitor && Visitor != Joiner))
	{
		return;
	}
	Visitor = Joiner;
	const FString Known = Lobby::TidyName(Name, LOCTEXT("SomebodyElse", "Somebody").ToString());
	State->SetGuest({true, Known, Look});
	State->Show(FMatchCue::MakeSound(EMatchSound::Joined));
	Joiner->GetLink()->Drive(GetPlayer(State->GetSettings().GetGuestSeat()));
	UMatchLobbies::Get(this).Advertise(State->GetSettings(), State->GetHost().Name, true);
	UE_LOG(LogJustFootball, Log, TEXT("Somebody has joined the lobby"));
}

void AFootballMatch::Logout(AController* Exiting)
{
	Super::Logout(Exiting);
	if (!Exiting || Exiting != Visitor || GetWorld()->bIsTearingDown)
	{
		return;
	}
	UE_LOG(LogJustFootball, Log, TEXT("The other player has left"));
	Visitor = nullptr;
	State->RivalLeft();
	State->SetGuest(FLobbyPlayer());
	ReturnToLobby();
	UMatchLobbies::Get(this).Advertise(State->GetSettings(), State->GetHost().Name, false);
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
		ForgetRematch();
		DismissAI();
		ChooseVenue();
		State->SetPlaying(false);
	}
}

void AFootballMatch::ForgetRematch()
{
	FLobbyPlayer Host = State->GetHost();
	FLobbyPlayer Guest = State->GetGuest();
	Host.bAgain = false;
	Guest.bAgain = false;
	State->SetHost(Host);
	State->SetGuest(Guest);
}

bool AFootballMatch::IsPerson(const AFootballer& Player) const
{
	const bool bHost = Player.GetSeat() == 0 && !bAutoplay && Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController());
	return bHost || (Visitor && Player.GetSeat() == State->GetSettings().GetGuestSeat());
}

void AFootballMatch::DismissAI()
{
	for (AFootballAIController* Brain : Brains)
	{
		Brain->UnPossess();
		Brain->Destroy();
	}
	Brains.Reset();
}

void AFootballMatch::Staff()
{
	DismissAI();
	for (AFootballer* Player : GetPlayers())
	{
		if (!IsPerson(*Player))
		{
			AFootballAIController* Brain = GetWorld()->SpawnActor<AFootballAIController>();
			Brain->Setup(Player, GetBall(), FMath::Rand());
			Brain->Possess(Player);
			Brains.Add(Brain);
			Player->SetEasy(false);
		}
	}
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
	if (bTutorial)
	{
		TickTutorial();
	}
}

void AFootballMatch::TickTutorial()
{
	if (bBallAstray)
	{
		bBallAstray = false;
		GetBall()->PlaceAt(FTutorial::BallSpot());
	}
	const AFootballer& Player = *GetPlayer(0);
	if (Player.IsDribbling())
	{
		Teach(ELesson::Run);
	}
	if (Player.IsAirborne() && !Player.IsBusy())
	{
		// Off the ground, and not in a dive.
		Teach(ELesson::Jump);
	}
}

void AFootballMatch::Teach(ELesson Done)
{
	if (!bTutorial || GetRules().GetPhase() != EMatchPhase::Playing || !State->Tutorial->Learn(Done))
	{
		return;
	}
	AFootballer* Player = GetPlayer(0);
	const ELesson Next = State->Tutorial->GetLesson();
	Player->SetDrill(Next == ELesson::Tackle ? EDrill::Tackle : Next == ELesson::Jump ? EDrill::Jump : EDrill::None);
	Player->SetPassSpot(Next == ELesson::Pass ? FTutorial::PassSpot(Player->GetFeet(), State->GetArena()) : TOptional<FVector>());
	const double Pitch = 1.0 + 0.15 * static_cast<int32>(Done);
	State->Show(FMatchCue::MakeSound(EMatchSound::Style, 1.0, Pitch));
	State->Show(FMatchCue::MakePopup(LOCTEXT("LessonLearnt", "NICE!"), FootballLook::GoldColour, Player->GetActorLocation() + FVector(0.0, 0.0, 120.0), FMatchCue::BigPopup));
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
	const FBrainTuning& Rival = State->HasTeams() ? Settings.Easy.Pair : Settings.Easy.Rival;
	AFootballer* Me = GetPlayer(0);
	Me->SetEasy(bThumbs);
	for (AFootballAIController* Brain : Brains)
	{
		// Gentle when everybody it is up against has only their thumbs.
		bool bUpAgainst = false;
		bool bAllThumbs = true;
		const auto Ask = [&](bool bMates)
		{
			for (const AFootballer* Player : GetPlayers())
			{
				if (IsPerson(*Player) && (Player->GetTeam() == Brain->GetFootballer()->GetTeam()) == bMates)
				{
					bUpAgainst |= !bMates;
					bAllThumbs &= Player->IsEasy();
				}
			}
		};
		Ask(false);
		if (!bUpAgainst)
		{
			// Only computers on the other side, so what matters is who it is playing with.
			Ask(true);
		}
		Brain->SetSkill(!bAllThumbs || bAutoplay ? Settings.Opponent : bUpAgainst ? Rival : Settings.Easy.Mate);
	}
	if (bThumbs && GetRules().GetPhase() == EMatchPhase::Playing && Human->GetThumbPlay().IsSmashing() && Me->IsAirborne())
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
			TArray<FVector, TInlineAllocator<4>> Feet;
			for (const AFootballer* Player : GetPlayers())
			{
				Feet.Add(Player->GetFeet());
			}
			PowerUps.Tick(DeltaTime, Settings.PowerUps, State->GetArena(), Feet);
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
		const AFootballer* Taker = nullptr;
		double Nearest = TNumericLimits<double>::Max();
		for (const AFootballer* Player : GetPlayers())
		{
			const FBallBody Body = Player->GetBallBody();
			const double Gap = FVector::Dist2D(Body.Feet, Drop.Location);
			const bool bLevel = Body.Feet.Z < Bubble.Z + BubbleRadius;
			if (bLevel && Gap < Nearest && Gap < Tuning.TakeRadius + Body.Radius - UJustFootballSettings::Get().Footballer.BodyRadius)
			{
				Nearest = Gap;
				Taker = Player;
			}
		}
		if (!Taker && Ball->GetLastToucher() && FVector::Dist(Ball->GetState().Position, Bubble) < BubbleRadius + Ball->GetTuning().Radius)
		{
			Taker = Ball->GetLastToucher();
		}
		if (!Taker || !State->PowerUps.Take(Drop.Id, Taker->GetSeat(), Tuning))
		{
			continue;
		}

		constexpr double TakeSlowScale = 0.3;
		constexpr double TakeSlowTime = 0.18;
		UE_LOG(LogJustFootball, Log, TEXT("%.1fs %d %s took %s"), GetRules().GetPhaseTime(), Taker->GetSeat(), *UEnum::GetValueAsString(Taker->GetTeam()), *UEnum::GetValueAsString(Drop.Kind));
		State->Show(FMatchCue::MakeNotice(Drop.Kind, Taker->GetSeat()));
		State->Show(FMatchCue::MakeBurst(Bubble, FootballLook::PowerUpColour(Drop.Kind)));
		State->SlowTime(TakeSlowScale, TakeSlowTime);
		State->Show(FMatchCue::MakeShake(0.6));
		State->Show(FMatchCue::MakeSound(EMatchSound::PowerUpTaken, 1.0, 1.0, Bubble));
		if (Drop.Kind == EPowerUp::Freeze)
		{
			State->Show(FMatchCue::MakeSound(EMatchSound::Freeze));
		}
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

void AFootballMatch::AskForRematch(bool bByHost)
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
	FLobbyPlayer Person = bByHost ? State->GetHost() : State->GetGuest();
	Person.bAgain = true;
	bByHost ? State->SetHost(Person) : State->SetGuest(Person);
	if (State->GetHost().bAgain && State->GetGuest().bAgain)
	{
		ForgetRematch();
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
		State->Show(FMatchCue::MakeSound(EMatchSound::Style, 1.0, 0.9 + 0.15 * After, BallAt));
	}
}

void AFootballMatch::OnBallTouched(const FBallTouch& Touch)
{
	const FBallState& Ball = GetBall()->GetState();
	UE_LOG(LogJustFootball, Verbose, TEXT("%.2fs %d %s %s, ball at %s moving %s"), GetRules().GetPhaseTime(), Touch.Player->GetSeat(),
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
	if (Touch.Kind == ETouchKind::Flick)
	{
		Teach(ELesson::Trick);
	}

	if (Touch.Kind == ETouchKind::Slide || Touch.Kind == ETouchKind::Save)
	{
		Teach(ELesson::Tackle);
		const FVector Above = Ball.Position + FVector(0.0, 0.0, 60.0);
		State->Show(Touch.bScramble ? FMatchCue::MakePopup(LOCTEXT("Scramble", "Loose ball!"), FLinearColor::White, Above)
			: FMatchCue::MakePopup(Football::TouchName(Touch.Kind), FootballLook::TeamColour(Team), Above));
	}

	// The joiner has already heard their own.
	State->PlayKick(Touch, Visitor && Touch.Player->GetSeat() == State->GetSettings().GetGuestSeat());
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
		State->Show(FMatchCue::MakePopup(LOCTEXT("Perfect", "PERFECT"), FootballLook::GoldColour, Ball.Position + FVector(0.0, 0.0, 170.0), FMatchCue::BigPopup));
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
	State->Show(FMatchCue::MakeSound(EMatchSound::Blasted, 1.0, 1.0, At));
	State->Show(FMatchCue::MakeShake(0.9));
	if (Victim->KnockDown(GetBall()->GetState().Velocity.GetSafeNormal2D() * Shove + FVector(0.0, 0.0, Lift)))
	{
		State->Show(FMatchCue::MakePopup(LOCTEXT("Blasted", "BLASTED!"), Colour, At + FVector(0.0, 0.0, 90.0), FMatchCue::BigPopup));
	}
}

void AFootballMatch::OnTrampled(AFootballer* Trampler, AFootballer* Victim)
{
	const FLinearColor Colour = FootballLook::PowerUpColour(EPowerUp::Giant);
	State->Show(FMatchCue::MakeShockwave(Victim->GetFeet(), Colour, 200.0));
	State->Show(FMatchCue::MakePopup(LOCTEXT("Flattened", "FLATTENED!"), Colour, Victim->GetActorLocation() + FVector(0.0, 0.0, 90.0), FMatchCue::BigPopup));
	State->Show(FMatchCue::MakeSound(EMatchSound::Flattened, 1.0, 1.0, Victim->GetActorLocation()));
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
	if (bTutorial && Scorer != EFootballTeam::Home)
	{
		bBallAstray = true;
		return;
	}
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
	State->Show(FMatchCue::MakePopup(LOCTEXT("SuperJump", "SKY JUMP"), FootballLook::GoldColour, Player->GetActorLocation() + FVector(0.0, 0.0, 90.0), FMatchCue::BigPopup));
	State->Show(FMatchCue::MakeSound(EMatchSound::SuperJump, 1.0, 1.0, Player->GetActorLocation()));
}

void AFootballMatch::OnPass(AFootballer* Player)
{
	Teach(ELesson::Pass);
}

void AFootballMatch::OnSkill(AFootballer* Player)
{
	Teach(ELesson::Trick);
}

#undef LOCTEXT_NAMESPACE
