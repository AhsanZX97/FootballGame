#include "Ball/MatchBall.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FootballLook.h"
#include "Online/MatchSnapshot.h"
#include "Player/Footballer.h"

namespace
{
	/** How long a kicker's own body ignores the ball, so a kick never rebounds off its owner. */
	constexpr double OwnKickGrace = 0.3;
	constexpr double WallPassWindow = 3.0;
	constexpr double BeatenGrace = 0.45;

	/** How soon after a kick the ball must reach the legs to count as a nutmeg. */
	constexpr double NutmegWindow = 1.5;
	constexpr int32 TrailLength = 26;

	/** A burning ball goes out below this speed. */
	constexpr double BurnMinSpeed = 700.0;

	/** The twelve corners of an icosahedron: where the dark patches of a football sit. */
	TArray<FVector> PatchDirections()
	{
		const double Phi = (1.0 + FMath::Sqrt(5.0)) / 2.0;
		TArray<FVector> Directions;
		for (const double A : {-1.0, 1.0})
		{
			for (const double B : {-Phi, Phi})
			{
				Directions.Add(FVector(0.0, A, B).GetSafeNormal());
				Directions.Add(FVector(A, B, 0.0).GetSafeNormal());
				Directions.Add(FVector(B, 0.0, A).GetSafeNormal());
			}
		}
		return Directions;
	}
}

AMatchBall::AMatchBall()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(RootComponent);
	Skin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Skin"));
	Skin->SetupAttachment(Pivot);
	Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	for (int32 Index = 0; Index < 12; ++Index)
	{
		UStaticMeshComponent* Patch = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Patch%d"), Index));
		Patch->SetupAttachment(Pivot);
		Patch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Patches.Add(Patch);
	}
}

void AMatchBall::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Engine shapes are 100cm across.
	const double Scale = UJustFootballSettings::Get().Ball.Radius * 2.0 / 100.0;
	UStaticMesh* Sphere = FootballLook::Shape(FootballLook::EShape::Sphere);

	Skin->SetStaticMesh(Sphere);
	Skin->SetRelativeScale3D(FVector(Scale));
	Skin->SetMaterial(0, FootballLook::Paint(this, FLinearColor(0.95f, 0.95f, 0.92f), 0.35f, 0.4f));
	const TArray<FVector> Directions = PatchDirections();
	for (int32 Index = 0; Index < Patches.Num(); ++Index)
	{
		const FVector Direction = Directions[Index];
		Patches[Index]->SetStaticMesh(Sphere);
		Patches[Index]->SetRelativeLocation(Direction * UJustFootballSettings::Get().Ball.Radius * 0.9);
		Patches[Index]->SetRelativeRotation(FRotationMatrix::MakeFromZ(Direction).Rotator());
	}
	PaintPatches(false);
}

void AMatchBall::PaintPatches(bool bRainbow)
{
	constexpr double FootballPatch = 0.37;
	constexpr double BeachBallPatch = 0.58;
	constexpr int32 Colours = 6;

	const double Scale = UJustFootballSettings::Get().Ball.Radius * 2.0 / 100.0;
	const double Across = bRainbow ? BeachBallPatch : FootballPatch;
	for (int32 Index = 0; Index < Patches.Num(); ++Index)
	{
		const FLinearColor Colour = bRainbow ? FootballLook::Rainbow(static_cast<double>(Index % Colours) / Colours) : FLinearColor(0.02f, 0.02f, 0.03f);
		Patches[Index]->SetMaterial(0, FootballLook::Paint(this, Colour, bRainbow ? 0.5f : 0.f, 0.4f));
		Patches[Index]->SetRelativeScale3D(FVector(Across, Across, 0.115) * Scale);
	}
	bIsRainbow = bRainbow;
}

void AMatchBall::AddPlayer(AFootballer* Player)
{
	Players.Add(Player);
	AddTickPrerequisiteActor(Player);
}

void AMatchBall::RemovePlayer(AFootballer* Player)
{
	Players.Remove(Player);
	RemoveTickPrerequisiteActor(Player);
}

void AMatchBall::PlaceAt(const FVector& Location)
{
	State = FBallState();
	State.Position = Location;
	State.bIced = Powers.bIced;
	Size = Powers.Size;
	TickPowers(0.0);
	State.Position.Z = Tuning.Radius;
	LastToucher.Reset();
	MeantFor.Reset();
	Beaten.Reset();
	TimeSinceKick = 10.0;
	bWallSinceKick = false;
	bInGoal = false;
	bHasLanding = false;
	Trail.Reset();
	Glide = FGlide();
	SetActorLocation(State.Position);
}

FBallSnapshot AMatchBall::Report() const
{
	const auto SeatOf = [](const TWeakObjectPtr<AFootballer>& Player) { return Player.IsValid() ? Player->GetSeat() : Football::NoSeat; };
	FBallSnapshot Snapshot;
	Snapshot.Position = State.Position;
	Snapshot.Velocity = State.Velocity;
	Snapshot.Spin = State.Spin;
	Snapshot.Knuckle = State.Knuckle;
	Snapshot.KnuckleTime = State.KnuckleTime;
	Snapshot.bOnFire = State.bOnFire;
	Snapshot.bIced = State.bIced;
	Snapshot.Toucher = SeatOf(LastToucher);
	Snapshot.Beaten = BeatenTime < BeatenGrace ? SeatOf(Beaten) : Football::NoSeat;
	Snapshot.SinceKick = TimeSinceKick;
	return Snapshot;
}

void AMatchBall::Adopt(const FBallSnapshot& Snapshot, const FBallState& Now, double Lead)
{
	const FVector Shown = GetActorLocation();
	State = Now;
	Glide.Begin(Shown, State.Position);
	LastToucher = FindPlayer(Snapshot.Toucher);
	MeantFor.Reset();
	Beaten = FindPlayer(Snapshot.Beaten);
	BeatenTime = 0.0;
	TimeSinceKick = Snapshot.SinceKick + Lead;
	bWallSinceKick = false;
}

void AMatchBall::SetPowers(const FBallPowers& NewPowers)
{
	Powers = NewPowers;
	if (Powers.bIced && !State.bIced)
	{
		const FVector At = State.Position;
		State = FBallState();
		State.Position = At;
	}
	State.bIced = Powers.bIced;
}

void AMatchBall::SlipPast(AFootballer* Player)
{
	Beaten = Player;
	BeatenTime = 0.0;
}

void AMatchBall::Nudge(const FVector& By)
{
	State.Position += By;
	Glide.Offset -= By;
}

AFootballer* AMatchBall::FindPlayer(int32 Seat) const
{
	for (const TWeakObjectPtr<AFootballer>& Player : Players)
	{
		if (Player.IsValid() && Player->GetSeat() == Seat)
		{
			return Player.Get();
		}
	}
	return nullptr;
}

AFootballer* AMatchBall::GetMeantFor() const
{
	/** Seconds after which nobody would still be waiting for it. */
	constexpr double Astray = 2.5;

	return TimeSinceKick < Astray ? MeantFor.Get() : nullptr;
}

void AMatchBall::Strike(AFootballer* Player, const FTouchResult& Touch, AFootballer* For)
{
	State.Velocity = Touch.Velocity;
	State.Spin = Touch.Spin;
	State.Knuckle = Touch.Knuckle;
	State.KnuckleTime = 0.0;
	State.bOnFire = Touch.bOnFire;

	FBallTouch Event;
	Event.Player = Player;
	Event.Kind = Touch.Kind;
	Event.bPerfect = Touch.bPerfect;
	Event.bScramble = Touch.bScramble;
	Event.Moves = Touch.Moves;
	Event.bDeliberate = true;
	if (LastToucher == Player && bWallSinceKick && TimeSinceKick < WallPassWindow)
	{
		Event.Moves.Add(EStyleMove::WallPass);
	}

	LastToucher = Player;
	MeantFor = For;
	TimeSinceKick = 0.0;
	bRushedKick = Touch.bRushed;
	bWallSinceKick = false;
	OnTouched.Broadcast(Event);
}

void AMatchBall::Dribble(AFootballer* Player, const FVector& Goal, double Grip, double DeltaTime, double Rate)
{
	const FVector Wanted = Player->GetVelocity() + (Goal - State.Position) * Rate;
	const FVector Change = FVector(Wanted - State.Velocity) * FVector(1.0, 1.0, 0.0);
	State.Velocity += Change.GetClampedToMaxSize(Grip * DeltaTime);
	State.Spin = FVector::ZeroVector;
	State.bOnFire = false;
	MeantFor.Reset();

	const bool bCollectedWallPass = LastToucher == Player && bWallSinceKick && TimeSinceKick < WallPassWindow;
	if (LastToucher != Player || bCollectedWallPass)
	{
		FBallTouch Event;
		Event.Player = Player;
		Event.Kind = ETouchKind::Dribble;
		if (bCollectedWallPass)
		{
			Event.Moves.Add(EStyleMove::WallPass);
		}
		LastToucher = Player;
		OnTouched.Broadcast(Event);
	}
	bWallSinceKick = false;
}

void AMatchBall::Attract(const FVector& Point, double Pull, double TopSpeed, double DeltaTime)
{
	BallPhysics::Attract(State, Point, Pull, TopSpeed, DeltaTime);
}

double AMatchBall::GetSwell() const
{
	return Tuning.Radius - UJustFootballSettings::Get().Ball.Radius;
}

void AMatchBall::TickPowers(double DeltaTime)
{
	constexpr double GrowRate = 7.0;

	Size = FMath::FInterpTo(Size, Powers.Size, DeltaTime, GrowRate);
	FBallPowers Eased = Powers;
	Eased.Size = Size;
	Tuning = Eased.Apply(UJustFootballSettings::Get().Ball);
	Pivot->SetRelativeScale3D(FVector(Size));

	const bool bRainbow = Powers.Size > 1.0;
	if (bRainbow != bIsRainbow)
	{
		PaintPatches(bRainbow);
	}
}

void AMatchBall::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	TickPowers(DeltaTime);
	TimeSinceKick += DeltaTime;
	BeatenTime += DeltaTime;

	// Small slices, so a hard shot cannot pass through a player between frames.
	constexpr double MaxSlice = 1.0 / 120.0;
	FBallStep Total;
	double Remaining = DeltaTime;
	while (Remaining > UE_DOUBLE_SMALL_NUMBER)
	{
		const double Slice = FMath::Min(Remaining, MaxSlice);
		const FBallStep Step = BallPhysics::Advance(State, Slice, Tuning, Arena);
		Total.Contacts |= Step.Contacts;
		Total.Impact = FMath::Max(Total.Impact, Step.Impact);
		CollideWithPlayers();
		Remaining -= Slice;
	}

	State.bOnFire &= State.Velocity.Size() > BurnMinSpeed;
	bWallSinceKick |= EnumHasAnyFlags(Total.Contacts, EBallContact::Wall | EBallContact::Frame);
	if (Total.Contacts != EBallContact::None)
	{
		OnBounced.Broadcast(Total);
	}

	bHasLanding = BallPhysics::PredictLanding(State, Tuning, Arena, Landing, LandingTime);
	UpdateLook(DeltaTime);

	const TOptional<EFootballTeam> Scorer = BallPhysics::GoalFor(State, Tuning, Arena);
	if (Scorer.IsSet() && !bInGoal)
	{
		bInGoal = true;
		OnGoal.Broadcast(*Scorer);
	}
}

void AMatchBall::CollideWithPlayers()
{
	for (const TWeakObjectPtr<AFootballer>& Player : Players)
	{
		if (!Player.IsValid())
		{
			continue;
		}
		const bool bOwnBall = LastToucher == Player && (TimeSinceKick < OwnKickGrace || Player->IsDribbling() || Player->IsSliding() || State.bOnFire);
		const bool bJustBeaten = Beaten == Player && BeatenTime < BeatenGrace;
		const bool bSafe = LastToucher != Player && LastToucher.IsValid() && LastToucher->IsBallSafe();
		if (bOwnBall || bJustBeaten || bSafe)
		{
			continue;
		}

		// Only a kicked ball can go through the legs. Running it into someone is a challenge, not a trick.
		const bool bKicked = TimeSinceKick < NutmegWindow && !bRushedKick && !(LastToucher.IsValid() && LastToucher->IsDribbling());
		const bool bFromMate = LastToucher.IsValid() && LastToucher != Player && LastToucher->GetTeam() == Player->GetTeam();
		FBallBody Body = Player->GetBallBody();
		Body.bLegsClosed |= !bKicked || bFromMate;

		const EBodyContact Contact = BallPhysics::CollideWithBody(State, Body, Tuning);
		if (Contact == EBodyContact::Blocked)
		{
			LastToucher = Player;
			MeantFor.Reset();
			FBallTouch Event;
			Event.Player = Player.Get();
			OnTouched.Broadcast(Event);
		}
		else if (Contact == EBodyContact::Nutmeg)
		{
			SlipPast(Player.Get());
			if (LastToucher.IsValid() && LastToucher != Player)
			{
				OnNutmeg.Broadcast(LastToucher.Get(), Player.Get());
			}
		}
		else if (Contact == EBodyContact::Blasted)
		{
			SlipPast(Player.Get());
			if (!bFromMate)
			{
				OnBlasted.Broadcast(LastToucher.Get(), Player.Get());
			}
		}
	}
}

void AMatchBall::UpdateLook(double DeltaTime)
{
	Glide.Tick(DeltaTime);
	const FVector Shown = State.Position + Glide.Offset;
	SetActorLocation(Shown);

	// Roll the skin along the direction of travel.
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, State.Velocity);
	const double Turn = Axis.Size() / Tuning.Radius * DeltaTime;
	if (Turn > UE_KINDA_SMALL_NUMBER)
	{
		Pivot->SetWorldRotation(FQuat(Axis.GetSafeNormal(), FMath::Min(Turn, 0.6)) * Pivot->GetComponentQuat());
	}

	Trail.Add(Shown);
	if (Trail.Num() > TrailLength)
	{
		Trail.RemoveAt(0);
	}
}
