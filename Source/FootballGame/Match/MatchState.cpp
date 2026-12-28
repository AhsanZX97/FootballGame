#include "Match/MatchState.h"
#include "Audio/GameAudio.h"
#include "Ball/MatchBall.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Community/Feedback.h"
#include "Community/Reminders.h"
#include "Core/FootballLook.h"
#include "Effects/PowerUpEffects.h"
#include "Effects/PowerUpPickup.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FootballGame.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/LockerSave.h"
#include "Match/FootballArena.h"
#include "Match/Formation.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "Online/MatchSnapshot.h"
#include "Player/FootballCamera.h"
#include "Player/Footballer.h"
#include "Player/FootballerAvatar.h"
#include "Player/FootballPlayerController.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	constexpr double PopupLife = 1.3;
	constexpr double LiveHeadlineTime = 0.7;
	constexpr double NoticeLife = 2.4;

	// The lobby stands people where the main menu does, to either side of its panel.
	const FVector LobbyCameraAt(-60.0, 0.0, 105.0);
	constexpr float LobbyFieldOfView = 50.f;
	const FVector LobbyPlayerAt(440.0, 172.0, 0.0);
	constexpr double LobbyTurnedIn = 24.0;

	/** Behind the camera, for the computer's players. */
	const FVector LobbyWingsAt(-900.0, 300.0, 0.0);

	/** Blank if the code is not one this version of the game can read. */
	FAppearance LookOf(const FLobbyPlayer& Person, EFootballTeam Team)
	{
		return LookCode::Read(Person.Look).Get(Looks::Default(Team));
	}
}

AMatchState::AMatchState()
{
	PrimaryActorTick.bCanEverTick = true;
}

AMatchState* AMatchState::In(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	return World ? World->GetGameState<AMatchState>() : nullptr;
}

void AMatchState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMatchState, bPlaying);
	DOREPLIFETIME(AMatchState, Settings);
	DOREPLIFETIME(AMatchState, People);
	DOREPLIFETIME(AMatchState, Venue);
}

void AMatchState::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_Client)
	{
		SetUp();
		ShowLobby();
	}
}

void AMatchState::SetUp()
{
	PowerUps = FPowerUps(FMath::Rand());

	Ball = GetWorld()->SpawnActor<AMatchBall>();
	Ball->OnBounced.AddUObject(this, &AMatchState::OnBallBounced);
	Assemble();
	ShowPlace();

	if (IsOnline())
	{
		LobbyCamera = GetWorld()->SpawnActor<ACameraActor>(LobbyCameraAt, FRotator::ZeroRotator);
		LobbyCamera->GetCameraComponent()->SetFieldOfView(LobbyFieldOfView);
		LobbyCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	}
	if (GetNetMode() == NM_Client)
	{
		Ball->OnTouched.AddUObject(this, &AMatchState::OnOwnTouch);
	}
}

void AMatchState::Assemble()
{
	Ball->SetArena(GetArena());
	const int32 Count = Tutorial ? 1 : Football::SeatCount(GetMode());
	if (Players.Num() != Count)
	{
		while (Players.Num() > Count)
		{
			AFootballer* Gone = Players.Pop();
			Ball->RemovePlayer(Gone);
			Gone->Destroy();
		}
		while (Players.Num() < Count)
		{
			Players.Add(SpawnPlayer(Players.Num()));
			OnArrival.Broadcast(Players.Last());
		}

		// They dress whoever was here when they arrived.
		if (Effects)
		{
			Effects->Destroy();
		}
		Effects = GetWorld()->SpawnActor<APowerUpEffects>();
		Effects->Watch(this);
	}
	if (GetNetMode() == NM_Client)
	{
		for (AFootballer* Player : Players)
		{
			Player->SetPuppet(Player->GetSeat() != GetMySeat());
		}
	}
}

AFootballer* AMatchState::SpawnPlayer(int32 Seat)
{
	constexpr double Apart = 200.0;

	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const EFootballTeam Team = Football::TeamOf(Seat);
	const FVector Start(-Football::AttackSign(Team) * 600.0, Seat / 2 * Apart, 100.0);

	AFootballer* Player = GetWorld()->SpawnActor<AFootballer>(Start, FRotator::ZeroRotator, Parameters);
	Player->Setup(Seat, Ball, Looks::Default(Team));
	Player->OnSkill.AddUObject(this, &AMatchState::OnSkill);
	Ball->AddPlayer(Player);
	return Player;
}

const FLobbyPlayer* AMatchState::GetOtherIn(int32 Seat) const
{
	const bool bPersons = Seat == 0 || Seat == Settings.GetGuestSeat();
	return IsOnline() && bPersons && Seat != GetMySeat() ? &GetOther() : nullptr;
}

FMatchTuning AMatchState::GetTuning() const
{
	FMatchTuning Tuning = UJustFootballSettings::Get().Match;
	Tuning.BestOf = IsOnline() ? Settings.BestOf : UJustFootballSettings::Get().GetBestOf(GetMode());
	return Tutorial ? FTutorial::Hurry(Tuning) : Tuning;
}

void AMatchState::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Ball)
	{
		return;
	}

	if (SlowTimeLeft > 0.0)
	{
		SlowTimeLeft -= FApp::GetDeltaTime();
		if (SlowTimeLeft <= 0.0)
		{
			UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		}
	}
	if (Rules.GetPhase() == EMatchPhase::Playing && Rules.GetPhaseTime() > LiveHeadlineTime)
	{
		Call = FCall();
	}
	if (Notice.IsSet() && (Notice->Age += DeltaTime) > NoticeLife)
	{
		Notice.Reset();
	}
	for (AFootballer* Player : Players)
	{
		Player->SetStyleChain(Style.ValueFor(Player->GetTeam()));
	}

	for (FMatchPopup& Popup : Popups)
	{
		Popup.Age += DeltaTime;
	}
	Popups.RemoveAll([](const FMatchPopup& Popup) { return Popup.Age > PopupLife; });
}

FStanding AMatchState::GetStanding() const
{
	const EFootballTeam Mine = GetMyTeam();
	return {Rules.GetScore(Mine), Rules.GetScore(Football::Opponent(Mine)), GetTuning().GoalsToWin()};
}

void AMatchState::EnterPhase()
{
	constexpr double GoalSlowScale = 0.3;
	constexpr double GoalSlowTime = 0.9;

	// Each screen works this out for itself, so none of it is sent.
	const bool bOnlyHere = true;
	const auto Celebrate = [this](EFootballTeam Winner)
	{
		for (AFootballer* Player : Players)
		{
			Player->Celebrate(Player->GetTeam() == Winner);
		}
	};
	const auto Freeze = [this](bool bFrozen)
	{
		for (AFootballer* Player : Players)
		{
			Player->SetFrozen(bFrozen);
		}
	};

	switch (Rules.GetPhase())
	{
	case EMatchPhase::Kickoff:
		if (Rules.GetScore(EFootballTeam::Home) + Rules.GetScore(EFootballTeam::Away) == 0)
		{
			Pay.Reset();
			Tricks = 0;
		}
		SetUpKickoff();
		Call = Tutorial ? Commentary::ForTutorial() : Commentary::ForKickoff(GetStanding());
		break;

	case EMatchPhase::Playing:
		Freeze(false);
		Call = {LOCTEXT("Play", "PLAY!")};
		Show(FMatchCue::MakeSound(EMatchSound::Whistle), bOnlyHere);
		break;

	case EMatchPhase::GoalScored:
	{
		// Whoever has just let one in kicks off.
		const EFootballTeam Scorer = Football::Opponent(Rules.GetKickoffTeam());

		// The one in the tutorial has nobody to beat, so it is called like any other rather than as the winner.
		Call = Commentary::ForGoal(Tutorial ? FStanding{1, 0, 2} : GetStanding(), Scorer == GetMyTeam(), Style.ValueFor(Scorer), FMath::Rand());
		SlowTime(GoalSlowScale, GoalSlowTime);
		Show(FMatchCue::MakeSound(Scorer == GetMyTeam() ? EMatchSound::Goal : EMatchSound::Conceded), bOnlyHere);
		Freeze(true);
		Celebrate(Scorer);

		// Paid as the last goal goes in, so that leaving before the end of the celebrations costs nothing.
		Tricks += Scorer == GetMyTeam() ? Style.ValueFor(Scorer) : 0;
		if (const TOptional<EFootballTeam> Winner = Rules.GetWinner(GetTuning()))
		{
			PayUp(*Winner == GetMyTeam() ? EMatchEnd::Won : EMatchEnd::Lost);
		}
		break;
	}

	case EMatchPhase::Finished:
	{
		PowerUps.Clear();
		ApplyPowerUps();
		const EFootballTeam Winner = Rules.GetWinner(GetTuning()).Get(EFootballTeam::Home);
		const AFootballPlayerController* Human = Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController());
		Call = Tutorial ? Commentary::ForTutorialOver() : Commentary::ForResult(GetStanding(), FMath::Rand());
		Celebrate(Winner);
		Show(FMatchCue::MakeSound(EMatchSound::FullTime), bOnlyHere);
		Show(FMatchCue::MakeSound(Winner == GetMyTeam() ? EMatchSound::Won : EMatchSound::Lost), bOnlyHere);
		break;
	}
	}
}

void AMatchState::RivalLeft()
{
	const EFootballTeam Mine = GetMyTeam();
	PayUp(Rules.GetScore(Mine) > Rules.GetScore(Football::Opponent(Mine)) ? EMatchEnd::Won : EMatchEnd::CutShort);
}

void AMatchState::PayUp(EMatchEnd End)
{
	const AFootballPlayerController* Human = Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Pay.IsEmpty() || Tutorial || !Human || !Human->GetFootballer())
	{
		return;
	}
	UFeedbackSave::NoteMatch();
	if (UReminders* Reminders = UReminders::In(this))
	{
		Reminders->PutOff();
	}

	const FDateTime Now = FDateTime::Now();
	ULockerSave* Save = ULockerSave::Load();

	FMatchReport Report;
	Report.End = End;
	Report.GoalsToWin = GetTuning().GoalsToWin();
	Report.Goals = Rules.GetScore(GetMyTeam());
	Report.Tricks = Tricks;
	Report.bOnline = IsOnline();
	Report.bFirstWinOfDay = Save->Wallet.IsFirstWinOn(Now);
	Pay = MatchPay::WorkOut(Report, UJustFootballSettings::Get().Money);
	if (Pay.IsEmpty())
	{
		return;
	}
	Save->Wallet.Earn(MatchPay::Total(Pay));
	if (End == EMatchEnd::Won)
	{
		Save->Wallet.NoteWin(Now);
	}
	Coins = Save->Wallet.GetCoins();
	UE_LOG(LogJustFootball, Log, TEXT("Paid %d coins, which makes %d"), MatchPay::Total(Pay), Coins);
	if (!Save->Store())
	{
		UE_LOG(LogJustFootball, Warning, TEXT("The coins could not be saved"));
	}
}

void AMatchState::SetUpKickoff()
{
	const EFootballTeam Taker = Rules.GetKickoffTeam();
	Style.Reset();
	PowerUps.Clear();
	Notice.Reset();
	ApplyPowerUps();
	Ball->PlaceAt(Tutorial ? FTutorial::BallSpot() : Formation::BallSpot(Taker));

	for (AFootballer* Player : Players)
	{
		const double Sign = Football::AttackSign(Player->GetTeam());
		Player->LookAt({});
		Player->ResetAt(Formation::KickoffSpot(Player->GetSeat(), GetMode(), Taker, GetArena()), FRotator(0.0, Sign > 0.0 ? 0.0 : 180.0, 0.0));
		Player->SetFrozen(true);
	}
}

void AMatchState::ApplyPowerUps()
{
	const FPowerUpTuning& Tuning = UJustFootballSettings::Get().PowerUps;
	for (AFootballer* Player : Players)
	{
		Player->SetPowers(PowerUps.PowersOf(Player->GetSeat(), Tuning));
	}
	Ball->SetPowers(PowerUps.PowersOfBall(Tuning));
	ShowPickups();
}

void AMatchState::ShowPickups()
{
	const TArray<FPowerUpDrop>& Waiting = PowerUps.GetDrops();
	for (auto Pickup = Pickups.CreateIterator(); Pickup; ++Pickup)
	{
		if (!Waiting.ContainsByPredicate([&Pickup](const FPowerUpDrop& Drop) { return Drop.Id == Pickup.Key(); }))
		{
			Pickup.Value()->Destroy();
			Pickup.RemoveCurrent();
		}
	}
	for (const FPowerUpDrop& Drop : Waiting)
	{
		TObjectPtr<APowerUpPickup>& Pickup = Pickups.FindOrAdd(Drop.Id);
		if (!Pickup)
		{
			Pickup = GetWorld()->SpawnActor<APowerUpPickup>(Drop.Location, FRotator::ZeroRotator);
			Pickup->Build(Drop.Kind);
			Show(FMatchCue::MakeSound(EMatchSound::PowerUpReady, 1.0, 1.0, Drop.Location), true);
		}
		Pickup->Show(Drop.Age, UJustFootballSettings::Get().PowerUps.Lifetime);
	}
}

void AMatchState::SlowTime(double Scale, double RealSeconds)
{
	// Two machines cannot slow down at the same moment, so online it is kept for when nobody is playing.
	if (!IsOnline() || Rules.GetPhase() == EMatchPhase::GoalScored)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, Scale);
		SlowTimeLeft = RealSeconds;
	}
}

void AMatchState::Show(const FMatchCue& Cue, bool bOnlyHere)
{
	switch (Cue.Kind)
	{
	case EMatchCue::Sound:
		if (UGameAudio* Audio = UGameAudio::In(this))
		{
			Audio->Play(Cue.Sound, Cue.Amount, Cue.Pitch, Cue.Location);
		}
		break;

	case EMatchCue::Popup:
		Popups.Add({Cue.Text, Cue.Colour, Cue.Location, Cue.Amount});
		break;

	case EMatchCue::Burst:
		Effects->Burst(Cue.Location, Cue.Colour, Cue.Amount);
		break;

	case EMatchCue::Shockwave:
		Effects->Shockwave(Cue.Location, Cue.Colour, Cue.Amount);
		break;

	case EMatchCue::Shake:
	{
		const AFootballPlayerController* Human = Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController());
		if (Human && Human->GetFootballCamera())
		{
			Human->GetFootballCamera()->Shake(Cue.Amount);
		}
		break;
	}

	case EMatchCue::Notice:
		Notice = FPowerUpNotice{Cue.PowerUp, Cue.Seat};
		break;
	}

	if (!bOnlyHere)
	{
		OnCue.Broadcast(Cue);
	}
}

void AMatchState::PlayKick(const FBallTouch& Touch, bool bOnlyHere)
{
	// Big players boom and tiny ones squeak.
	const bool bPowerful = Touch.bPerfect || Ball->GetState().bOnFire;
	const double Volume = FMath::Clamp(Ball->GetState().Velocity.Size() / 2200.0, 0.35, 1.0);
	const double Pitch = 1.0 / FMath::Sqrt(Touch.Player->GetSize());
	Show(FMatchCue::MakeSound(bPowerful ? EMatchSound::PowerKick : EMatchSound::Kick, Volume, Pitch, Ball->GetState().Position), bOnlyHere);
}

void AMatchState::OnOwnTouch(const FBallTouch& Touch)
{
	// Straight away, without waiting to hear it from the host.
	if (Touch.bDeliberate && Touch.Player == GetMe() && Rules.GetPhase() == EMatchPhase::Playing)
	{
		PlayKick(Touch, true);
	}
}

void AMatchState::OnSkill(AFootballer* Player)
{
	constexpr double Volume = 0.35;
	constexpr double Pitch = 1.35;

	// A light touch. Each screen sees tricks for itself, so it is not sent.
	if (Rules.GetPhase() == EMatchPhase::Playing)
	{
		Show(FMatchCue::MakeSound(EMatchSound::Kick, Volume, Pitch / FMath::Sqrt(Player->GetSize()), Ball->GetState().Position), true);
	}
}

void AMatchState::OnBallBounced(const FBallStep& Step)
{
	constexpr double QuietImpact = 120.0;
	constexpr double LoudImpact = 1800.0;
	if (Step.Impact < QuietImpact)
	{
		return;
	}

	// The joiner hears their own ball bounce.
	const double Volume = FMath::GetMappedRangeValueClamped(FVector2D(QuietImpact, LoudImpact), FVector2D(0.1, 0.9), Step.Impact);
	const FVector& At = Ball->GetState().Position;
	if (EnumHasAnyFlags(Step.Contacts, EBallContact::Frame))
	{
		Show(FMatchCue::MakeSound(EMatchSound::Post, Volume, 1.0, At), true);
	}
	else if (EnumHasAnyFlags(Step.Contacts, EBallContact::Wall))
	{
		Show(FMatchCue::MakeSound(EMatchSound::Wall, Volume, 1.0, At), true);
	}
	else if (EnumHasAnyFlags(Step.Contacts, EBallContact::Ground))
	{
		Show(FMatchCue::MakeSound(EMatchSound::Bounce, Volume, 1.0, At), true);
	}
}

bool AMatchState::Mirror(const FMatchSnapshot& Snapshot)
{
	const bool bNewPhase = !bShownPhase || Snapshot.Rules.GetPhase() != Rules.GetPhase();
	Rules = Snapshot.Rules;

	// First, as a goal is paid for by the tricks behind it.
	Style = Snapshot.Style;
	if (bNewPhase)
	{
		bShownPhase = true;
		EnterPhase();
	}
	PowerUps.Mirror(Snapshot.Drops, Snapshot.Active);
	ApplyPowerUps();
	return bNewPhase;
}

void AMatchState::SetPlaying(bool bInPlaying)
{
	bPlaying = bInPlaying;
	ForceNetUpdate();
	if (!bPlaying)
	{
		ShowLobby();
	}
	DressPeople();
}

void AMatchState::SetSettings(const FLobbySettings& NewSettings)
{
	const FLobbySettings Before = Settings;
	Settings = NewSettings;
	ForceNetUpdate();
	OnRep_Settings(Before);
}

void AMatchState::OnRep_Settings(const FLobbySettings& Before)
{
	if (!Ball || (Before.Mode == Settings.Mode && Before.bTogether == Settings.bTogether))
	{
		return;
	}
	Assemble();
	ShowPlace();
	if (IsInLobby())
	{
		StandInLobby();
	}
	DressPeople();
}

void AMatchState::SetVenue(EVenue NewVenue)
{
	Venue = NewVenue;
	ForceNetUpdate();
	OnRep_Venue();
}

void AMatchState::OnRep_Venue()
{
	ShowPlace();
}

void AMatchState::ShowPlace()
{
	for (TActorIterator<AFootballArena> Place(GetWorld()); Place; ++Place)
	{
		Place->Show(Venue, GetArena());
	}
}

void AMatchState::SetPerson(int32 Index, const FLobbyPlayer& Person)
{
	People[Index] = Person;
	ForceNetUpdate();
	DressPeople();
}

void AMatchState::OnRep_Playing()
{
	if (!bPlaying && Ball)
	{
		RivalLeft();
		ShowLobby();
	}
	DressPeople();
}

void AMatchState::OnRep_People()
{
	DressPeople();
}

void AMatchState::DressPeople()
{
	if (!Ball)
	{
		return;
	}
	const FAppearance Host = IsOnline() ? LookOf(GetHost(), EFootballTeam::Home) : ULockerSave::Load()->Worn;
	const auto LookFor = [this, &Host](int32 Seat)
	{
		const bool bGuest = IsOnline() && Seat == Settings.GetGuestSeat();
		const FAppearance Guest = LookOf(GetGuest(), EFootballTeam::Away);
		if (HasTeams())
		{
			return Looks::InTeamKit(Seat == 0 ? Host : bGuest ? Guest : Looks::OfComputer(Seat), Football::TeamOf(Seat));
		}
		return Seat == 0 ? Host : bGuest ? Looks::InAwayKit(Guest, Host) : Looks::RivalOf(Host);
	};
	for (AFootballer* Player : Players)
	{
		const int32 Seat = Player->GetSeat();
		const FAppearance Look = LookFor(Seat);
		if (!(Player->GetAvatar()->GetWorn() == Look))
		{
			Player->GetAvatar()->Wear(Look);
		}

		// The computer's players have nothing to wait in a lobby for.
		const bool bHere = Seat == 0 || (Seat == Settings.GetGuestSeat() && GetGuest().bHere);
		Player->SetActorHiddenInGame(IsInLobby() && !bHere);
	}
}

void AMatchState::ShowLobby()
{
	Rules = FMatchRules();
	Style.Reset();
	PowerUps.Clear();
	Notice.Reset();
	Popups.Reset();
	Call = FCall();
	Pay.Reset();
	Tricks = 0;
	bShownPhase = false;
	SlowTimeLeft = 0.0;
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	ApplyPowerUps();
	StandInLobby();
	DressPeople();
}

void AMatchState::StandInLobby()
{
	for (AFootballer* Player : Players)
	{
		const int32 Seat = Player->GetSeat();
		const bool bPerson = Seat == 0 || Seat == Settings.GetGuestSeat();
		const double Side = Seat == 0 || (!bPerson && Seat % 2 == 0) ? -1.0 : 1.0;
		Player->LookAt(LobbyCameraAt);
		Player->SetIntent(FFootballerIntent());
		Player->ResetAt((bPerson ? LobbyPlayerAt : LobbyWingsAt + FVector(0.0, Seat * 100.0, 0.0)) * FVector(1.0, Side, 1.0), FRotator(0.0, 180.0 + LobbyTurnedIn * Side, 0.0));
		Player->SetFrozen(true);
	}
	Ball->PlaceAt(LobbyPlayerAt * FVector(1.0, -1.0, 0.0) + FVector(-55.0, 48.0, 0.0));
}

#undef LOCTEXT_NAMESPACE
