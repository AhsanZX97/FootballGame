#include "Online/MatchLink.h"
#include "Ball/MatchBall.h"
#include "Core/JustFootballSettings.h"
#include "Engine/World.h"
#include "Locker/LockerSave.h"
#include "Match/FootballMatch.h"
#include "Match/MatchState.h"
#include "Online/LobbySave.h"
#include "Player/Footballer.h"
#include "Player/FootballPlayerController.h"

UMatchLink::UMatchLink()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;

	// Once everybody has moved.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UMatchLink::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_Client)
	{
		ServerIntroduce(ULobbySave::Load()->PlayerName, LookCode::Write(ULockerSave::Load()->Worn));
	}
}

void UMatchLink::ServerIntroduce_Implementation(const FString& Name, const FString& Look)
{
	if (AFootballMatch* Match = GetWorld()->GetAuthGameMode<AFootballMatch>())
	{
		Match->Welcome(CastChecked<AFootballPlayerController>(GetOwner()), Name, Look);
	}
}

void UMatchLink::ServerAskForRematch_Implementation()
{
	if (AFootballMatch* Match = GetWorld()->GetAuthGameMode<AFootballMatch>(); Match && Driven)
	{
		Match->AskForRematch(false);
	}
}

void UMatchLink::Drive(AFootballer* Player)
{
	if (Driven == Player)
	{
		return;
	}
	if (!Driven)
	{
		AMatchState::In(this)->OnCue.AddWeakLambda(this, [this](const FMatchCue& Cue) { Unsent.Add(Cue); });
	}
	Driven = Player;
	Driven->AddTickPrerequisiteActor(GetOwner());
}

void UMatchLink::ServerPlay_Implementation(const TArray<FControlFrame>& Frames)
{
	Receiver.Receive(Frames);
}

void UMatchLink::PassOnControls(double DeltaTime)
{
	if (Receiver.Next(DeltaTime) && Driven)
	{
		Driven->Obey(Receiver.Get());
	}
}

void UMatchLink::Say(const AFootballer& Me, const FFootballerIntent& Intent, bool bThumbs, double DeltaTime)
{
	FControlFrame Frame;
	Frame.Number = ++FrameNumber;
	Frame.Duration = DeltaTime;
	Frame.Intent = Intent;
	Frame.bThumbs = bThumbs;
	Me.NoteHeld(Frame);
	Sender.Add(Frame);
	bSaid = true;
}

void UMatchLink::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Function)
{
	Super::TickComponent(DeltaTime, TickType, Function);

	const AMatchState* Match = AMatchState::In(this);
	if (!Match || !Match->IsSetUp())
	{
		return;
	}
	if (Driven)
	{
		SendSnapshot(*Match, DeltaTime);
	}
	else if (bSaid)
	{
		bSaid = false;
		Clock += DeltaTime;

		// How things stand as the next frame begins.
		const AMatchBall& Ball = *Match->GetBall();
		FPastMoment Moment;
		Moment.Number = FrameNumber + 1;
		Moment.Time = Clock;
		Moment.Player = Match->GetMe()->GetFeet();
		Moment.Ball = Ball.GetState().Position;
		Moment.BallVelocity = Ball.GetState().Velocity;
		Moment.Toucher = Ball.GetLastToucher() ? Ball.GetLastToucher()->GetSeat() : Football::NoSeat;
		Past.Add(Moment);

		if (const TArray<FControlFrame> Packet = Sender.Take(DeltaTime); !Packet.IsEmpty())
		{
			ServerPlay(Packet);
		}
	}
}

void UMatchLink::SendSnapshot(const AMatchState& Match, double DeltaTime)
{
	constexpr double Interval = 1.0 / 60.0;

	if (!Unsent.IsEmpty())
	{
		ClientShow(Unsent);
		Unsent.Reset();
	}
	SinceSnapshot += DeltaTime;
	if (Match.IsInLobby() || SinceSnapshot < Interval - DeltaTime * 0.5)
	{
		return;
	}
	SinceSnapshot = 0.0;

	FMatchSnapshot Snapshot;
	Snapshot.Serial = ++Serial;
	Snapshot.Played = Receiver.Get().Number;
	Snapshot.Age = Receiver.GetAge();
	Snapshot.Rules = Match.GetRules();
	Snapshot.Style = Match.GetStyle();
	Snapshot.Drops = Match.GetPowerUps().GetDrops();
	Snapshot.Active = Match.GetPowerUps().GetActive();
	for (const AFootballer* Player : Match.GetPlayers())
	{
		Snapshot.Players.Add(Player->Report());
	}
	Snapshot.Ball = Match.GetBall()->Report();
	ClientFollow(Snapshot);
}

void UMatchLink::ClientShow_Implementation(const TArray<FMatchCue>& NewCues)
{
	if (AMatchState* Match = AMatchState::In(this); Match && Match->IsSetUp())
	{
		for (const FMatchCue& Cue : NewCues)
		{
			Match->Show(Cue);
		}
	}
}

void UMatchLink::ClientFollow_Implementation(const FMatchSnapshot& Snapshot)
{
	AMatchState* Match = AMatchState::In(this);
	if (!Match || !Match->IsSetUp() || Match->IsInLobby() || Snapshot.Serial <= Serial || Snapshot.Players.Num() != Match->GetPlayers().Num())
	{
		return;
	}
	Serial = Snapshot.Serial;

	if (Match->Mirror(Snapshot) && Snapshot.Rules.GetPhase() == EMatchPhase::Kickoff)
	{
		// Everybody has just been moved.
		Past.Clear();
	}
	const TOptional<double> Then = Past.TimeOf(Snapshot.Played, Snapshot.Age);
	if (Then.IsSet())
	{
		Lead = FMath::Max(0.0, Past.Now() - *Then);
	}
	const FFootballerSnapshot& Me = Snapshot.Players[Match->GetMySeat()];
	for (AFootballer* Player : Match->GetPlayers())
	{
		if (Player != Match->GetMe())
		{
			Player->Mirror(Snapshot.Players[Player->GetSeat()], Lead);
		}
	}
	Match->GetMe()->TakeBlows(Me);
	if (Then.IsSet())
	{
		CorrectPlayer(*Match, Me, *Then);
		CorrectBall(*Match, Snapshot, *Then);
	}
}

void UMatchLink::CorrectPlayer(AMatchState& Match, const FFootballerSnapshot& Player, double Then)
{
	constexpr double TooSmallToSee = 1.5;
	constexpr double TooBigToHide = 260.0;

	/** Of the difference, with each snapshot. */
	constexpr double Share = 0.15;

	// Jumps start at slightly different moments on the two machines, and both land on the same grass, so height is left alone.
	const FVector Error = (Player.Feet - Past.At(Then).Player) * FVector(1.0, 1.0, 0.0);
	LastError = Error.Size();
	if (LastError < TooSmallToSee)
	{
		return;
	}
	const FVector Before = Match.GetMe()->GetFeet();
	Match.GetMe()->Nudge(Error * (LastError > TooBigToHide ? 1.0 : Share));
	Past.MovePlayer(Match.GetMe()->GetFeet() - Before);
}

void UMatchLink::CorrectBall(AMatchState& Match, const FMatchSnapshot& Snapshot, double Then)
{
	constexpr double Share = 0.12;

	/** Nudging a ball any further would show. */
	constexpr double FurthestNudge = 40.0;

	AMatchBall& Ball = *Match.GetBall();
	const int32 Toucher = Snapshot.Ball.Toucher;
	const bool bDribbling = Snapshot.Players[Match.GetMySeat()].bDribbling && Match.GetMe()->IsDribbling();
	if (Past.AgreesOnBall(Then, Snapshot.Ball.Position, Snapshot.Ball.Velocity, Toucher, bDribbling))
	{
		const FVector Error = Snapshot.Ball.Position - Past.At(Then).Ball;
		if (Error.Size() < FurthestNudge)
		{
			Ball.Nudge(Error * Share);
			Past.MoveBall(Error * Share);
		}
		return;
	}

	// Somebody touched it, or something got in its way. Plays forward from there to now.
	FBallState State;
	State.Position = Snapshot.Ball.Position;
	State.Velocity = Snapshot.Ball.Velocity;
	State.Spin = Snapshot.Ball.Spin;
	State.Knuckle = Snapshot.Ball.Knuckle;
	State.KnuckleTime = Snapshot.Ball.KnuckleTime;
	State.bOnFire = Snapshot.Ball.bOnFire;
	State.bIced = Snapshot.Ball.bIced;
	Past.ReplayBall(Then, [&State, &Ball, Toucher](FPastMoment& Moment, double Elapsed)
	{
		BallPhysics::Advance(State, Elapsed, Ball.GetTuning(), Ball.GetArena());
		Moment.Ball = State.Position;
		Moment.BallVelocity = State.Velocity;
		Moment.Toucher = Toucher;
	});
	Ball.Adopt(Snapshot.Ball, State, Lead);
	++BallCorrections;
}
