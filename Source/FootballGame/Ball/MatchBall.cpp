#include "Ball/MatchBall.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FootballLook.h"
#include "Player/Footballer.h"

namespace
{
	/** How long a kicker's own body ignores the ball, so a kick never rebounds off its owner. */
	constexpr double OwnKickGrace = 0.3;
	constexpr double WallPassWindow = 3.0;
	constexpr double NutmegGrace = 0.45;

	/** How soon after a kick the ball must reach the legs to count as a nutmeg. */
	constexpr double NutmegWindow = 1.5;
	constexpr int32 TrailLength = 26;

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

	UMaterialInstanceDynamic* Dark = FootballLook::Paint(this, FLinearColor(0.02f, 0.02f, 0.03f), 0.f, 0.4f);
	const TArray<FVector> Directions = PatchDirections();
	for (int32 Index = 0; Index < Patches.Num(); ++Index)
	{
		const FVector Direction = Directions[Index];
		Patches[Index]->SetStaticMesh(Sphere);
		Patches[Index]->SetMaterial(0, Dark);
		Patches[Index]->SetRelativeLocation(Direction * UJustFootballSettings::Get().Ball.Radius * 0.9);
		Patches[Index]->SetRelativeRotation(FRotationMatrix::MakeFromZ(Direction).Rotator());
		Patches[Index]->SetRelativeScale3D(FVector(0.32, 0.32, 0.1) * Scale * 1.15);
	}
}

void AMatchBall::AddPlayer(AFootballer* Player)
{
	Players.Add(Player);
	AddTickPrerequisiteActor(Player);
}

void AMatchBall::PlaceAt(const FVector& Location)
{
	State = FBallState();
	State.Position = Location;
	State.Position.Z = UJustFootballSettings::Get().Ball.Radius;
	LastToucher.Reset();
	Nutmegged.Reset();
	TimeSinceKick = 10.0;
	bWallSinceKick = false;
	bInGoal = false;
	bHasLanding = false;
	Trail.Reset();
	SetActorLocation(State.Position);
}

void AMatchBall::Strike(AFootballer* Player, const FTouchResult& Touch)
{
	State.Velocity = Touch.Velocity;
	State.Spin = Touch.Spin;
	State.Knuckle = Touch.Knuckle;
	State.KnuckleTime = 0.0;

	FBallTouch Event;
	Event.Player = Player;
	Event.Kind = Touch.Kind;
	Event.bPerfect = Touch.bPerfect;
	Event.Moves = Touch.Moves;
	Event.bDeliberate = true;
	if (LastToucher == Player && bWallSinceKick && TimeSinceKick < WallPassWindow)
	{
		Event.Moves.Add(EStyleMove::WallPass);
	}

	LastToucher = Player;
	TimeSinceKick = 0.0;
	bWallSinceKick = false;
	OnTouched.Broadcast(Event);
}

void AMatchBall::Dribble(AFootballer* Player, const FVector& Goal, double Grip, double DeltaTime)
{
	constexpr double PullRate = 9.0;

	const FVector Wanted = Player->GetVelocity() + (Goal - State.Position) * PullRate;
	const FVector Change = FVector(Wanted - State.Velocity) * FVector(1.0, 1.0, 0.0);
	State.Velocity += Change.GetClampedToMaxSize(Grip * DeltaTime);
	State.Spin = FVector::ZeroVector;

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

void AMatchBall::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	TimeSinceKick += DeltaTime;
	NutmegTime += DeltaTime;

	// Small slices, so a hard shot cannot pass through a player between frames.
	constexpr double MaxSlice = 1.0 / 120.0;
	FBallStep Total;
	double Remaining = DeltaTime;
	while (Remaining > UE_DOUBLE_SMALL_NUMBER)
	{
		const double Slice = FMath::Min(Remaining, MaxSlice);
		const FBallStep Step = BallPhysics::Advance(State, Slice, Settings.Ball, Settings.Arena);
		Total.Contacts |= Step.Contacts;
		Total.Impact = FMath::Max(Total.Impact, Step.Impact);
		CollideWithPlayers();
		Remaining -= Slice;
	}

	bWallSinceKick |= EnumHasAnyFlags(Total.Contacts, EBallContact::Wall | EBallContact::Frame);
	if (Total.Contacts != EBallContact::None)
	{
		OnBounced.Broadcast(Total);
	}

	bHasLanding = BallPhysics::PredictLanding(State, Settings.Ball, Settings.Arena, Landing, LandingTime);
	UpdateLook(DeltaTime);

	const TOptional<EFootballTeam> Scorer = BallPhysics::GoalFor(State, Settings.Ball, Settings.Arena);
	if (Scorer.IsSet() && !bInGoal)
	{
		bInGoal = true;
		OnGoal.Broadcast(*Scorer);
	}
}

void AMatchBall::CollideWithPlayers()
{
	const FBallTuning& Tuning = UJustFootballSettings::Get().Ball;

	for (const TWeakObjectPtr<AFootballer>& Player : Players)
	{
		if (!Player.IsValid())
		{
			continue;
		}
		const bool bOwnBall = LastToucher == Player && (TimeSinceKick < OwnKickGrace || Player->IsDribbling());
		const bool bJustNutmegged = Nutmegged == Player && NutmegTime < NutmegGrace;
		if (bOwnBall || bJustNutmegged)
		{
			continue;
		}

		// Only a kicked ball can go through the legs. Running it into someone is a challenge, not a trick.
		const bool bKicked = TimeSinceKick < NutmegWindow && !(LastToucher.IsValid() && LastToucher->IsDribbling());
		FBallBody Body = Player->GetBallBody();
		Body.bLegsClosed |= !bKicked;

		const EBodyContact Contact = BallPhysics::CollideWithBody(State, Body, Tuning);
		if (Contact == EBodyContact::Blocked)
		{
			LastToucher = Player;
			FBallTouch Event;
			Event.Player = Player.Get();
			OnTouched.Broadcast(Event);
		}
		else if (Contact == EBodyContact::Nutmeg)
		{
			Nutmegged = Player;
			NutmegTime = 0.0;
			if (LastToucher.IsValid() && LastToucher != Player)
			{
				OnNutmeg.Broadcast(LastToucher.Get(), Player.Get());
			}
		}
	}
}

void AMatchBall::UpdateLook(double DeltaTime)
{
	SetActorLocation(State.Position);

	// Roll the skin along the direction of travel.
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, State.Velocity);
	const double Turn = Axis.Size() / UJustFootballSettings::Get().Ball.Radius * DeltaTime;
	if (Turn > UE_KINDA_SMALL_NUMBER)
	{
		Pivot->SetWorldRotation(FQuat(Axis.GetSafeNormal(), FMath::Min(Turn, 0.6)) * Pivot->GetComponentQuat());
	}

	Trail.Add(State.Position);
	if (Trail.Num() > TrailLength)
	{
		Trail.RemoveAt(0);
	}
}
