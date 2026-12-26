#include "Match/MatchState.h"
#include "Ball/MatchBall.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Effects/PowerUpEffects.h"
#include "Effects/PowerUpPickup.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FootballGame.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/LockerSave.h"
#include "Match/FootballArena.h"
#include "Misc/App.h"
#include "Net/UnrealNetwork.h"
#include "Online/MatchSnapshot.h"
#include "Player/FootballCamera.h"
#include "Player/Footballer.h"
#include "Player/FootballerAvatar.h"
#include "Player/FootballPlayerController.h"
#include "Sound/SoundBase.h"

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
	LoadSounds();
	PowerUps = FPowerUps(FMath::Rand());

	Ball = GetWorld()->SpawnActor<AMatchBall>();
	Home = SpawnPlayer(EFootballTeam::Home);
	Away = SpawnPlayer(EFootballTeam::Away);
	Home->SetRival(Away);
	Away->SetRival(Home);
	Ball->OnBounced.AddUObject(this, &AMatchState::OnBallBounced);
	Home->OnSkill.AddUObject(this, &AMatchState::OnSkill);
	Away->OnSkill.AddUObject(this, &AMatchState::OnSkill);

	Effects = GetWorld()->SpawnActor<APowerUpEffects>();
	Effects->Watch(this);

	if (IsOnline())
	{
		LobbyCamera = GetWorld()->SpawnActor<ACameraActor>(LobbyCameraAt, FRotator::ZeroRotator);
		LobbyCamera->GetCameraComponent()->SetFieldOfView(LobbyFieldOfView);
		LobbyCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	}
	if (GetNetMode() == NM_Client)
	{
		Home->BecomePuppet();
		Ball->OnTouched.AddUObject(this, &AMatchState::OnOwnTouch);
	}
}

AFootballer* AMatchState::SpawnPlayer(EFootballTeam Team)
{
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Start(-Football::AttackSign(Team) * 600.0, 0.0, 100.0);

	AFootballer* Player = GetWorld()->SpawnActor<AFootballer>(Start, FRotator::ZeroRotator, Parameters);
	Player->Setup(Team, Ball, Looks::Default(Team));
	Ball->AddPlayer(Player);
	return Player;
}

void AMatchState::Dress(EFootballTeam Team, const FAppearance& Look)
{
	UFootballerAvatar* Avatar = GetPlayer(Team)->GetAvatar();
	if (!(Avatar->GetWorn() == Look))
	{
		Avatar->Wear(Look);
	}
}

void AMatchState::LoadSounds()
{
	const auto Load = [this](EMatchSound Sound, const TCHAR* Name)
	{
		Sounds.Add(Sound, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)));
	};
	Load(EMatchSound::Kick, TEXT("SFX_Kick"));
	Load(EMatchSound::PowerKick, TEXT("SFX_PowerKick"));
	Load(EMatchSound::Bounce, TEXT("SFX_Bounce"));
	Load(EMatchSound::Wall, TEXT("SFX_Wall"));
	Load(EMatchSound::Post, TEXT("SFX_Post"));
	Load(EMatchSound::Style, TEXT("SFX_Style"));
	Load(EMatchSound::Goal, TEXT("SFX_Goal"));
	Load(EMatchSound::Whistle, TEXT("SFX_Whistle"));
}

FMatchTuning AMatchState::GetTuning() const
{
	FMatchTuning Tuning = UJustFootballSettings::Get().Match;
	if (IsOnline())
	{
		Tuning.BestOf = Settings.BestOf;
	}
	return Tuning;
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
		Headline = FText::GetEmpty();
	}
	if (Notice.IsSet() && (Notice->Age += DeltaTime) > NoticeLife)
	{
		Notice.Reset();
	}
	Home->SetStyleChain(Style.ValueFor(EFootballTeam::Home));
	Away->SetStyleChain(Style.ValueFor(EFootballTeam::Away));

	for (FMatchPopup& Popup : Popups)
	{
		Popup.Age += DeltaTime;
	}
	Popups.RemoveAll([](const FMatchPopup& Popup) { return Popup.Age > PopupLife; });
}

void AMatchState::EnterPhase()
{
	constexpr double GoalSlowScale = 0.3;
	constexpr double GoalSlowTime = 0.9;

	// Each screen works this out for itself, so none of it is sent.
	const bool bOnlyHere = true;
	const auto Celebrate = [this](EFootballTeam Winner)
	{
		GetPlayer(Winner)->Celebrate(true);
		GetPlayer(Football::Opponent(Winner))->Celebrate(false);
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
		Headline = LOCTEXT("Ready", "READY");
		HeadlineColour = FLinearColor::White;
		break;

	case EMatchPhase::Playing:
		Home->SetFrozen(false);
		Away->SetFrozen(false);
		Headline = LOCTEXT("Play", "PLAY!");
		HeadlineColour = FootballLook::GoldColour;
		Show(FMatchCue::MakeSound(EMatchSound::Whistle, 0.6), bOnlyHere);
		break;

	case EMatchPhase::GoalScored:
	{
		// Whoever has just let one in kicks off.
		const EFootballTeam Scorer = Football::Opponent(Rules.GetKickoffTeam());
		Headline = LOCTEXT("Goal", "GOAL!");
		HeadlineColour = FootballLook::TeamColour(Scorer);
		SlowTime(GoalSlowScale, GoalSlowTime);
		Show(FMatchCue::MakeSound(EMatchSound::Goal), bOnlyHere);
		Home->SetFrozen(true);
		Away->SetFrozen(true);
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
		Headline = Winner == GetMyTeam() ? LOCTEXT("Win", "YOU WIN") : LOCTEXT("Lose", "YOU LOSE");
		HeadlineColour = FootballLook::TeamColour(Winner);
		Celebrate(Winner);
		Show(FMatchCue::MakeSound(EMatchSound::Whistle), bOnlyHere);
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
	if (!Pay.IsEmpty() || !Human || !Human->GetFootballer())
	{
		return;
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
	constexpr double BallOffset = 250.0;
	constexpr double RunUp = 150.0;
	constexpr double RivalDepth = 950.0;

	const EFootballTeam Taker = Rules.GetKickoffTeam();
	Style.Reset();
	PowerUps.Clear();
	Notice.Reset();
	ApplyPowerUps();
	Ball->PlaceAt(FVector(-Football::AttackSign(Taker) * BallOffset, 0.0, 0.0));

	for (AFootballer* Player : {Home.Get(), Away.Get()})
	{
		const double Sign = Football::AttackSign(Player->GetTeam());
		const double Depth = Player->GetTeam() == Taker ? BallOffset + RunUp : RivalDepth;
		Player->LookAt({});
		Player->ResetAt(FVector(-Sign * Depth, 0.0, 0.0), FRotator(0.0, Sign > 0.0 ? 0.0 : 180.0, 0.0));
		Player->SetFrozen(true);
	}
}

void AMatchState::ApplyPowerUps()
{
	const FPowerUpTuning& Tuning = UJustFootballSettings::Get().PowerUps;
	Home->SetPowers(PowerUps.PowersOf(EFootballTeam::Home, Tuning));
	Away->SetPowers(PowerUps.PowersOf(EFootballTeam::Away, Tuning));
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
			Show(FMatchCue::MakeSound(EMatchSound::Style, 0.4, 1.9), true);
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
		if (USoundBase* Sound = Sounds.FindRef(Cue.Sound))
		{
			UGameplayStatics::PlaySound2D(this, Sound, Cue.Amount, Cue.Pitch);
		}
		break;

	case EMatchCue::Popup:
		Popups.Add({Cue.Text, Cue.Colour, Cue.Location});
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
		Notice = FPowerUpNotice{Cue.PowerUp, Cue.Team};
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
	const double Pitch = FMath::FRandRange(0.94, 1.06) / FMath::Sqrt(Touch.Player->GetSize());
	Show(FMatchCue::MakeSound(bPowerful ? EMatchSound::PowerKick : EMatchSound::Kick, Volume, Pitch), bOnlyHere);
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
		Show(FMatchCue::MakeSound(EMatchSound::Kick, Volume, Pitch / FMath::Sqrt(Player->GetSize())), true);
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
	if (EnumHasAnyFlags(Step.Contacts, EBallContact::Frame))
	{
		Show(FMatchCue::MakeSound(EMatchSound::Post, Volume), true);
	}
	else if (EnumHasAnyFlags(Step.Contacts, EBallContact::Wall))
	{
		Show(FMatchCue::MakeSound(EMatchSound::Wall, Volume), true);
	}
	else if (EnumHasAnyFlags(Step.Contacts, EBallContact::Ground))
	{
		Show(FMatchCue::MakeSound(EMatchSound::Bounce, Volume), true);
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
}

void AMatchState::SetSettings(const FLobbySettings& NewSettings)
{
	Settings = NewSettings;
	ForceNetUpdate();
}

void AMatchState::SetVenue(EVenue NewVenue)
{
	Venue = NewVenue;
	ForceNetUpdate();
	OnRep_Venue();
}

void AMatchState::OnRep_Venue()
{
	for (TActorIterator<AFootballArena> Arena(GetWorld()); Arena; ++Arena)
	{
		Arena->Show(Venue);
	}
}

void AMatchState::SetPerson(EFootballTeam Team, const FLobbyPlayer& Person)
{
	People[Football::TeamIndex(Team)] = Person;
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
}

void AMatchState::OnRep_People()
{
	DressPeople();
}

void AMatchState::DressPeople()
{
	if (!Ball || !IsOnline())
	{
		return;
	}
	const FAppearance HomeLook = LookOf(GetPerson(EFootballTeam::Home), EFootballTeam::Home);
	const FAppearance AwayLook = LookOf(GetPerson(EFootballTeam::Away), EFootballTeam::Away);
	Dress(EFootballTeam::Home, HomeLook);
	Dress(EFootballTeam::Away, Looks::InAwayKit(AwayLook, HomeLook));
	Away->SetActorHiddenInGame(!GetPerson(EFootballTeam::Away).bHere);
}

void AMatchState::ShowLobby()
{
	Rules = FMatchRules();
	Style.Reset();
	PowerUps.Clear();
	Notice.Reset();
	Popups.Reset();
	Headline = FText::GetEmpty();
	Pay.Reset();
	Tricks = 0;
	bShownPhase = false;
	SlowTimeLeft = 0.0;
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	ApplyPowerUps();

	for (AFootballer* Player : {Home.Get(), Away.Get()})
	{
		const double Side = Player == Home ? -1.0 : 1.0;
		Player->LookAt(LobbyCameraAt);
		Player->SetIntent(FFootballerIntent());
		Player->ResetAt(LobbyPlayerAt * FVector(1.0, Side, 1.0), FRotator(0.0, 180.0 + LobbyTurnedIn * Side, 0.0));
		Player->SetFrozen(true);
	}
	Ball->PlaceAt(LobbyPlayerAt * FVector(1.0, -1.0, 0.0) + FVector(-55.0, 48.0, 0.0));
	DressPeople();
}

#undef LOCTEXT_NAMESPACE
