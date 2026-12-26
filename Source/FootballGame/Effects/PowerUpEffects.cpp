#include "Effects/PowerUpEffects.h"
#include "Ball/MatchBall.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Effects/SparkField.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Match/MatchState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/FootballCamera.h"
#include "Player/Footballer.h"
#include "Player/FootballerAvatar.h"
#include "Player/FootballPlayerController.h"

namespace
{
	constexpr int32 AfterimageCount = 5;
	constexpr double AfterimageLife = 0.3;
	constexpr int32 StarCount = 5;
	constexpr int32 BarsPerStar = 3;

	/** Power-ups flash for this long before they wear off. */
	constexpr double WarningTime = 1.8;

	/** Bright enough to bloom. */
	FLinearColor Glowing(const FLinearColor& Colour, float Brightness, float Alpha = 1.f)
	{
		return FLinearColor(Colour.R * Brightness, Colour.G * Brightness, Colour.B * Brightness, Alpha);
	}

	FVector RandomAcross(double Radius)
	{
		const double Angle = FMath::FRandRange(0.0, UE_DOUBLE_TWO_PI);
		return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Radius * FMath::Sqrt(FMath::FRand());
	}

	void Prepare(UMeshComponent* Shape, USceneComponent* Parent)
	{
		Shape->SetupAttachment(Parent);
		Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shape->SetCastShadow(false);
	}
}

APowerUpEffects::APowerUpEffects()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Sparks = CreateDefaultSubobject<USparkField>(TEXT("Sparks"));
	Sparks->SetupAttachment(RootComponent);

	Fireball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fireball"));
	Prepare(Fireball, RootComponent);
	Fireball->SetVisibility(false);

	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
	FireLight->SetupAttachment(RootComponent);
	FireLight->SetMobility(EComponentMobility::Movable);
	FireLight->SetIntensityUnits(ELightUnits::Candelas);
	FireLight->SetAttenuationRadius(700.f);
	FireLight->SetCastShadows(false);
	FireLight->SetIntensity(0.f);
}

void APowerUpEffects::Watch(const AMatchState* InMatch)
{
	Match = InMatch;
	Outfits.SetNum(2);
	Dress(Outfits[0], Match->GetPlayer(EFootballTeam::Home));
	Dress(Outfits[1], Match->GetPlayer(EFootballTeam::Away));

	Fireball->SetStaticMesh(FootballLook::Shape(FootballLook::EShape::Sphere));
	Fireball->SetMaterial(0, FootballLook::Aura(this, FLinearColor(1.0f, 0.35f, 0.03f), 6.f, 0.55f, 0.6f));
	FireLight->SetLightColor(FLinearColor(1.0f, 0.42f, 0.10f));

	MakeIce(BallIce);
	LastBall = Match->GetBall()->GetState().Position;
	Match->GetBall()->OnBounced.AddUObject(this, &APowerUpEffects::OnBallBounced);
	AddTickPrerequisiteActor(Match->GetBall());
}

void APowerUpEffects::Dress(FPowerUpOutfit& Outfit, AFootballer* Player)
{
	Outfit.Player = Player;
	Outfit.LastFeet = Player->GetFeet();
	Outfit.Aura = FootballLook::Aura(this, FLinearColor::White, 1.f, 0.f, 1.f);

	MakeIce(Outfit.Ice);

	Outfit.Stars = NewObject<UInstancedStaticMeshComponent>(this);
	Prepare(Outfit.Stars, RootComponent);
	Outfit.Stars->SetStaticMesh(FootballLook::Shape(FootballLook::EShape::Cube));
	Outfit.Stars->SetMaterial(0, FootballLook::Paint(this, FLinearColor(1.0f, 0.75f, 0.05f), 2.5f));
	Outfit.Stars->SetVisibility(false);
	Outfit.Stars->RegisterComponent();
	for (int32 Bar = 0; Bar < StarCount * BarsPerStar; ++Bar)
	{
		Outfit.Stars->AddInstance(FTransform::Identity);
	}

	for (int32 Index = 0; Index < AfterimageCount; ++Index)
	{
		MakeAfterimage(Outfit.Afterimages.AddDefaulted_GetRef(), *Player);
	}
}

void APowerUpEffects::MakeIce(FIceBlock& Ice)
{
	Ice.Block = NewObject<UStaticMeshComponent>(this);
	Prepare(Ice.Block, RootComponent);
	Ice.Block->SetStaticMesh(FootballLook::Shape(FootballLook::EShape::Cube));
	Ice.Block->SetMaterial(0, FootballLook::Aura(this, FLinearColor(0.42f, 0.80f, 1.0f), 1.1f, 0.42f, 0.5f));
	Ice.Block->SetVisibility(false);
	Ice.Block->RegisterComponent();
}

void APowerUpEffects::MakeAfterimage(FAfterimage& Image, const AFootballer& Player)
{
	Image.Paint = FootballLook::Aura(this, FootballLook::PowerUpColour(EPowerUp::Turbo), 2.2f, 0.35f, 0.8f);
	const auto Ready = [this, &Image](UMeshComponent& Part)
	{
		Prepare(&Part, RootComponent);
		for (int32 Slot = 0; Slot < Part.GetNumMaterials(); ++Slot)
		{
			Part.SetMaterial(Slot, Image.Paint);
		}
		Part.SetVisibility(false);
		Part.RegisterComponent();
	};

	TArray<USkeletalMeshComponent*> Bending = Player.GetAvatar()->GetClothes();
	Bending.Insert(Player.GetAvatar(), 0);
	for (const USkeletalMeshComponent* Part : Bending)
	{
		UPoseableMeshComponent* Body = NewObject<UPoseableMeshComponent>(this);
		Body->SetSkinnedAssetAndUpdate(Part->GetSkeletalMeshAsset());
		Ready(*Body);
		Image.Bodies.Add(Body);
	}
	for (const UStaticMeshComponent* Part : Player.GetAvatar()->GetPieces())
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetStaticMesh(Part->GetStaticMesh());
		Ready(*Piece);
		Image.Pieces.Add(Piece);
	}
}

void APowerUpEffects::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Match)
	{
		return;
	}
	for (FPowerUpOutfit& Outfit : Outfits)
	{
		TickPlayer(Outfit, DeltaTime);
	}
	TickBall(DeltaTime);
	TickPitch(DeltaTime);
	SetMood();
	Sparks->Advance(DeltaTime);
}

int32 APowerUpEffects::Due(double PerSecond, double DeltaTime)
{
	return FMath::FloorToInt32(PerSecond * DeltaTime + FMath::FRand());
}

void APowerUpEffects::TickPlayer(FPowerUpOutfit& Outfit, double DeltaTime)
{
	constexpr double IceWidth = 112.0;
	constexpr double IceAboveHead = 34.0;

	const AFootballer& Player = *Outfit.Player;
	const FPlayerPowers& Powers = Player.GetPowers();
	const FVector Feet = Player.GetFeet();
	const FVector IceSize(IceWidth, IceWidth, UJustFootballSettings::Get().Footballer.BodyHeight + IceAboveHead);

	TickAura(Outfit);
	TickIce(Outfit.Ice, Powers.bIced, Feet, Player.GetActorRotation().Yaw, IceSize * Player.GetSize(), DeltaTime);
	TickStars(Outfit);
	TickAfterimages(Outfit, DeltaTime);
	TickFootsteps(Outfit);

	if (Powers.bFire)
	{
		for (const FName Boot : {FName("foot_l"), FName("foot_r")})
		{
			const FVector At = Player.GetAvatar()->GetBoneLocation(Boot);
			Burn(At, At, FVector::ZeroVector, 26.0 * Player.GetSize(), 45.0, DeltaTime);
		}
	}

	if (Powers.bMagnet)
	{
		// Specks drawn in from all round, and a stream of them off the ball when it is caught.
		const FLinearColor Colour = FootballLook::PowerUpColour(EPowerUp::Magnet);
		for (int32 Count = Due(50.0, DeltaTime); Count > 0; --Count)
		{
			constexpr double Reach = 0.45;
			const double Angle = FMath::FRandRange(0.0, UE_DOUBLE_TWO_PI);
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
			FSpark Spark;
			Spark.Position = Feet + Out * FMath::FRandRange(170.0, 260.0) + FVector(0.0, 0.0, FMath::FRandRange(8.0, 110.0));
			Spark.Velocity = -Out * (Spark.Position - Feet).Size2D() / Reach;
			Spark.From = Glowing(Colour, 1.5f, 0.f);
			Spark.To = Glowing(Colour, 4.f);
			Spark.SizeFrom = 5.0;
			Spark.SizeTo = 11.0;
			Spark.Life = Reach * 0.85;
			Spark.Streak = 0.05;
			Sparks->Emit(Spark);
		}
		if (Player.IsPullingBall())
		{
			const FVector Ball = Match->GetBall()->GetState().Position;
			for (int32 Count = Due(120.0, DeltaTime); Count > 0; --Count)
			{
				FSpark Spark;
				Spark.Position = FMath::Lerp(Ball, Player.GetActorLocation(), FMath::FRand()) + FMath::VRand() * 14.0;
				Spark.Velocity = (Player.GetActorLocation() - Ball).GetSafeNormal() * 500.0;
				Spark.From = Glowing(Colour, 5.f);
				Spark.To = Glowing(Colour, 2.f, 0.f);
				Spark.SizeFrom = 16.0;
				Spark.Life = 0.25;
				Spark.Streak = 0.04;
				Sparks->Emit(Spark);
			}
		}
	}

	// Whatever has just landed on them swirls up round them.
	constexpr double SwirlTime = 0.7;
	for (const FActivePowerUp& PowerUp : Match->GetPowerUps().GetActive())
	{
		const double Age = PowerUp.Duration - PowerUp.TimeLeft;
		if (Age > SwirlTime || !Football::PowerUpActsOn(PowerUp.Kind, PowerUp.Owner, Player.GetTeam()))
		{
			continue;
		}
		for (int32 Count = Due(170.0, DeltaTime); Count > 0; --Count)
		{
			const double T = Age / SwirlTime;
			const double Angle = T * 14.0 + (Count % 2) * UE_DOUBLE_PI + FMath::FRandRange(-0.25, 0.25);
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
			FSpark Spark;
			Spark.Position = Feet + Out * 62.0 * Player.GetSize() + FVector(0.0, 0.0, T * 190.0 * Player.GetSize());
			Spark.Velocity = FVector(-Out.Y, Out.X, 0.6) * 110.0;
			Spark.From = Glowing(FootballLook::PowerUpColour(PowerUp.Kind), 5.f);
			Spark.To = Glowing(FootballLook::PowerUpColour(PowerUp.Kind), 1.5f, 0.f);
			Spark.SizeFrom = 24.0;
			Spark.Life = 0.45;
			Sparks->Emit(Spark);
		}
	}
}

void APowerUpEffects::TickAura(FPowerUpOutfit& Outfit)
{
	constexpr double PulseRate = 7.0;
	constexpr double WarningRate = 5.0;

	// The latest one that changes the player themselves.
	const FActivePowerUp* Worn = nullptr;
	for (const FActivePowerUp& PowerUp : Match->GetPowerUps().GetActive())
	{
		if (PowerUp.Kind != EPowerUp::BeachBall && Football::PowerUpActsOn(PowerUp.Kind, PowerUp.Owner, Outfit.Player->GetTeam()))
		{
			Worn = &PowerUp;
		}
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const bool bFlashedOff = Worn && Worn->TimeLeft < WarningTime && FMath::Frac(Worn->TimeLeft * WarningRate) < 0.4;
	if (!Worn || bFlashedOff)
	{
		Outfit.Player->GetAvatar()->Cover(nullptr);
		return;
	}
	const double Pulse = 0.5 + 0.5 * FMath::Sin(Now * PulseRate);
	Outfit.Aura->SetVectorParameterValue(TEXT("Colour"), FootballLook::PowerUpColour(Worn->Kind));
	Outfit.Aura->SetScalarParameterValue(TEXT("Glow"), static_cast<float>(2.2 + 1.6 * Pulse));
	Outfit.Aura->SetScalarParameterValue(TEXT("Fill"), 0.06 + 0.08 * Pulse);
	Outfit.Aura->SetScalarParameterValue(TEXT("Rim"), 1.1f);
	Outfit.Player->GetAvatar()->Cover(Outfit.Aura);
}

void APowerUpEffects::TickIce(FIceBlock& Ice, bool bIced, const FVector& Base, double Yaw, const FVector& Size, double DeltaTime)
{
	constexpr double SetTime = 0.16;

	/** As much mist and as many pieces as suit a block round a player. Smaller ones make fewer. */
	constexpr double PlayerWidth = 112.0;
	constexpr double MistRate = 45.0;
	constexpr double Pieces = 70.0;

	const FLinearColor Frost(0.55f, 0.85f, 1.0f);
	const double Share = Size.X / PlayerWidth;
	if (bIced)
	{
		Ice.Age = Ice.bWasThere ? Ice.Age + DeltaTime : 0.0;

		const FVector Grown = Size * FMath::Clamp(Ice.Age / SetTime, 0.05, 1.0);
		Ice.Block->SetWorldLocationAndRotation(Base + FVector(0.0, 0.0, Grown.Z * 0.5), FRotator(2.0, Yaw + 14.0, -2.0));
		Ice.Block->SetWorldScale3D(Grown / 100.0);

		for (int32 Count = Due(MistRate * Share, DeltaTime); Count > 0; --Count)
		{
			FSpark Mist;
			Mist.Position = Base + RandomAcross(85.0 * Share) + FVector(0.0, 0.0, 10.0);
			Mist.Velocity = RandomAcross(60.0) + FVector(0.0, 0.0, 18.0);
			Mist.From = Glowing(Frost, 1.2f, 0.45f);
			Mist.To = Glowing(Frost, 1.0f, 0.f);
			Mist.SizeFrom = 26.0;
			Mist.SizeTo = 60.0;
			Mist.Life = 0.8;
			Sparks->Emit(Mist);
		}
	}
	else if (Ice.bWasThere)
	{
		// The block shatters.
		const FVector Middle = Base + FVector(0.0, 0.0, Size.Z * 0.5);
		for (int32 Count = FMath::RoundToInt32(Pieces * Share); Count > 0; --Count)
		{
			const FVector Out = FVector(FMath::FRandRange(-0.45, 0.45), FMath::FRandRange(-0.45, 0.45), FMath::FRandRange(-0.45, 0.45)) * Size;
			FSpark Chunk;
			Chunk.Position = Middle + Out;
			Chunk.Velocity = Out * 5.0 + FVector(0.0, 0.0, FMath::FRandRange(80.0, 320.0));
			Chunk.From = Glowing(Frost, 2.2f);
			Chunk.To = Glowing(Frost, 1.2f, 0.f);
			Chunk.SizeFrom = FMath::FRandRange(8.0, 26.0);
			Chunk.SizeTo = 4.0;
			Chunk.Life = FMath::FRandRange(0.4, 0.8);
			Chunk.Lift = -900.0;
			Sparks->Emit(Chunk);
		}
	}
	Ice.Block->SetVisibility(bIced);
	Ice.bWasThere = bIced;
}

void APowerUpEffects::TickStars(FPowerUpOutfit& Outfit)
{
	constexpr double OrbitRate = 4.2;
	constexpr double SpinRate = 3.0;
	constexpr double OrbitRadius = 52.0;
	constexpr double AboveHead = 22.0;

	const AFootballer& Player = *Outfit.Player;
	const bool bDizzy = Player.GetPowers().bDizzy;
	Outfit.Stars->SetVisibility(bDizzy);
	if (!bDizzy)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const double Size = Player.GetSize();
	const FVector Crown = Player.GetFeet() + FVector(0.0, 0.0, (UJustFootballSettings::Get().Footballer.BodyHeight + AboveHead) * Size);

	TArray<FTransform> Bars;
	for (int32 Star = 0; Star < StarCount; ++Star)
	{
		const double Angle = Now * OrbitRate + UE_DOUBLE_TWO_PI * Star / StarCount;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.22 * FMath::Sin(Angle * 2.0));
		for (int32 Bar = 0; Bar < BarsPerStar; ++Bar)
		{
			const FQuat Arm = FQuat(FVector::ForwardVector, Now * SpinRate + UE_DOUBLE_PI * Bar / BarsPerStar);
			Bars.Emplace(Arm, Crown + Out * OrbitRadius * Size, FVector(0.05, 0.065, 0.27) * Size);
		}
	}
	Outfit.Stars->BatchUpdateInstancesTransforms(0, Bars, true, true, true);
}

void APowerUpEffects::TickAfterimages(FPowerUpOutfit& Outfit, double DeltaTime)
{
	constexpr double Interval = 0.05;
	constexpr double FastEnough = 520.0;

	const AFootballer& Player = *Outfit.Player;
	const bool bTurbo = Player.GetPowers().Speed > 1.0;
	const bool bMoving = Player.GetVelocity().Size2D() > FastEnough;

	Outfit.SinceAfterimage += DeltaTime;
	const bool bLeaveOne = bTurbo && bMoving && Outfit.SinceAfterimage >= Interval;
	FAfterimage* Oldest = &Outfit.Afterimages[0];
	for (FAfterimage& Image : Outfit.Afterimages)
	{
		Image.Age += DeltaTime;
		Oldest = Image.Age > Oldest->Age ? &Image : Oldest;
	}
	if (bLeaveOne)
	{
		Outfit.SinceAfterimage = 0.0;
		Oldest->Age = 0.0;
		for (UPoseableMeshComponent* Body : Oldest->Bodies)
		{
			Body->SetWorldTransform(Player.GetAvatar()->GetComponentTransform());
			Body->CopyPoseFromSkeletalComponent(Player.GetAvatar());
		}
		const TArray<UStaticMeshComponent*> Worn = Player.GetAvatar()->GetPieces();
		for (int32 Index = 0; Index < FMath::Min(Worn.Num(), Oldest->Pieces.Num()); ++Index)
		{
			Oldest->Pieces[Index]->SetWorldTransform(Worn[Index]->GetComponentTransform());
		}
	}
	for (FAfterimage& Image : Outfit.Afterimages)
	{
		const double Left = 1.0 - Image.Age / AfterimageLife;
		for (UPoseableMeshComponent* Body : Image.Bodies)
		{
			Body->SetVisibility(Left > 0.0);
		}
		for (UStaticMeshComponent* Piece : Image.Pieces)
		{
			Piece->SetVisibility(Left > 0.0);
		}
		Image.Paint->SetScalarParameterValue(TEXT("Opacity"), FMath::Max(0.0, Left) * 0.6);
	}

	if (bTurbo && bMoving)
	{
		const FLinearColor Colour = FootballLook::PowerUpColour(EPowerUp::Turbo);
		for (int32 Count = Due(90.0, DeltaTime); Count > 0; --Count)
		{
			FSpark Streak;
			Streak.Position = Player.GetActorLocation() + FVector(0.0, 0.0, FMath::FRandRange(-70.0, 60.0) * Player.GetSize()) + RandomAcross(38.0);
			Streak.Velocity = Player.GetVelocity() * 0.35;
			Streak.From = Glowing(FMath::FRand() < 0.3f ? FLinearColor::White : Colour, 4.f);
			Streak.To = Glowing(Colour, 1.5f, 0.f);
			Streak.SizeFrom = 6.0;
			Streak.SizeTo = 1.0;
			Streak.Life = 0.28;
			Streak.Streak = 0.16;
			Sparks->Emit(Streak);
		}
	}
}

void APowerUpEffects::TickFootsteps(FPowerUpOutfit& Outfit)
{
	constexpr double StepLength = 270.0;
	constexpr double Huge = 1.45;
	constexpr double Teleported = 300.0;

	const AFootballer& Player = *Outfit.Player;
	const FVector Feet = Player.GetFeet();
	const double Moved = FVector::Dist2D(Feet, Outfit.LastFeet);
	Outfit.LastFeet = Feet;
	if (Player.GetSize() < Huge || Player.IsAirborne() || Moved > Teleported)
	{
		return;
	}
	Outfit.Stepped += Moved;
	if (Outfit.Stepped >= StepLength)
	{
		Outfit.Stepped = 0.0;
		Shockwave(Feet, FLinearColor(0.85f, 0.95f, 0.65f), 110.0);
		if (AFootballCamera* Camera = GetCamera())
		{
			Camera->Shake(0.32);
		}
	}
}

void APowerUpEffects::TickBall(double DeltaTime)
{
	const AMatchBall& Ball = *Match->GetBall();
	const FBallState& State = Ball.GetState();
	const double Radius = Ball.GetTuning().Radius;

	Fireball->SetVisibility(State.bOnFire);
	FireLight->SetIntensity(State.bOnFire ? FMath::FRandRange(60.f, 95.f) : 0.f);
	if (State.bOnFire)
	{
		Fireball->SetWorldLocation(State.Position);
		Fireball->SetWorldScale3D(FVector(Radius * 2.0 / 100.0 * FMath::FRandRange(1.25, 1.45)));
		FireLight->SetWorldLocation(State.Position + FVector(0.0, 0.0, Radius));
		Burn(LastBall, State.Position, State.Velocity * 0.08, Radius * 3.4, 640.0, DeltaTime);

		// Smoke hangs in the air behind it.
		for (int32 Count = Due(45.0, DeltaTime); Count > 0; --Count)
		{
			FSpark Smoke;
			Smoke.Position = FMath::Lerp(LastBall, State.Position, FMath::FRand());
			Smoke.Velocity = FMath::VRand() * 30.0;
			Smoke.From = FLinearColor(0.10f, 0.08f, 0.08f, 0.45f);
			Smoke.To = FLinearColor(0.16f, 0.15f, 0.15f, 0.f);
			Smoke.SizeFrom = Radius * 1.6;
			Smoke.SizeTo = Radius * 5.0;
			Smoke.Life = 0.9;
			Smoke.Lift = 120.0;
			Sparks->Emit(Smoke);
		}
	}

	constexpr double IceMargin = 16.0;
	const double Half = Radius + IceMargin;
	const FVector Shown = Ball.GetActorLocation();
	TickIce(BallIce, State.bIced, FVector(Shown.X, Shown.Y, FMath::Max(0.0, Shown.Z - Half)), 0.0, FVector(Half * 2.0), DeltaTime);

	if (Ball.GetSwell() > 1.0 && State.Velocity.Size() > 250.0)
	{
		for (int32 Count = Due(40.0, DeltaTime); Count > 0; --Count)
		{
			FSpark Confetti;
			Confetti.Position = State.Position + FMath::VRand() * Radius;
			Confetti.Velocity = FMath::VRand() * 70.0;
			Confetti.From = Glowing(FootballLook::Rainbow(FMath::FRand()), 2.5f);
			Confetti.To = FLinearColor(Confetti.From.R, Confetti.From.G, Confetti.From.B, 0.f);
			Confetti.SizeFrom = 12.0;
			Confetti.SizeTo = 5.0;
			Confetti.Life = 0.7;
			Sparks->Emit(Confetti);
		}
	}
	LastBall = State.Position;
}

void APowerUpEffects::TickPitch(double DeltaTime)
{
	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;

	if (Match->GetMe()->GetPowers().Gravity < 1.0)
	{
		// Everything loose drifts up off the grass.
		const FLinearColor Colour = FootballLook::PowerUpColour(EPowerUp::MoonGravity);
		for (int32 Count = Due(110.0, DeltaTime); Count > 0; --Count)
		{
			FSpark Mote;
			Mote.Position = FVector(FMath::FRandRange(-1.0, 1.0) * Arena.HalfLength, FMath::FRandRange(-1.0, 1.0) * Arena.HalfWidth, 5.0);
			Mote.Velocity = FVector(0.0, 0.0, FMath::FRandRange(50.0, 130.0));
			Mote.From = Glowing(Colour, FMath::FRandRange(1.3f, 2.4f));
			Mote.To = Glowing(Colour, 1.5f, 0.f);
			Mote.SizeFrom = FMath::FRandRange(7.0, 17.0);
			Mote.SizeTo = 3.0;
			Mote.Life = FMath::FRandRange(1.8, 3.2);
			Sparks->Emit(Mote);
		}
	}

	for (const FPowerUpDrop& Waiting : Match->GetPowerUps().GetDrops())
	{
		const FLinearColor Colour = FootballLook::PowerUpColour(Waiting.Kind);
		for (int32 Count = Due(9.0, DeltaTime); Count > 0; --Count)
		{
			FSpark Rising;
			Rising.Position = Waiting.Location + RandomAcross(50.0) + FVector(0.0, 0.0, 4.0);
			Rising.Velocity = FVector(0.0, 0.0, FMath::FRandRange(120.0, 240.0));
			Rising.From = Glowing(Colour, 1.5f);
			Rising.To = Glowing(Colour, 1.f, 0.f);
			Rising.SizeFrom = 6.0;
			Rising.SizeTo = 2.0;
			Rising.Life = 0.9;
			Rising.Streak = 0.05;
			Sparks->Emit(Rising);
		}
	}
}

void APowerUpEffects::Burn(const FVector& From, const FVector& To, const FVector& Velocity, double Width, double PerSecond, double DeltaTime)
{
	for (int32 Count = Due(PerSecond, DeltaTime); Count > 0; --Count)
	{
		FSpark Flame;
		Flame.Position = FMath::Lerp(From, To, FMath::FRand()) + FMath::VRand() * Width * 0.28;
		Flame.Velocity = Velocity + FMath::VRand() * 45.0;
		Flame.From = FMath::FRand() < 0.35f ? FLinearColor(9.0f, 5.5f, 1.2f, 0.95f) : FLinearColor(8.0f, 2.2f, 0.15f, 0.9f);
		Flame.To = FLinearColor(1.8f, 0.10f, 0.01f, 0.f);
		Flame.SizeFrom = Width * FMath::FRandRange(0.6, 1.0);
		Flame.SizeTo = Width * 0.15;
		Flame.Life = FMath::FRandRange(0.25, 0.6);
		Flame.Lift = 520.0;
		Sparks->Emit(Flame);
	}
}

void APowerUpEffects::Burst(const FVector& Location, const FLinearColor& Colour, double Strength)
{
	const int32 Pieces = FMath::RoundToInt32(70 * Strength);
	for (int32 Count = 0; Count < Pieces; ++Count)
	{
		const FVector Out = FMath::VRand();
		FSpark Piece;
		Piece.Position = Location + Out * 25.0;
		Piece.Velocity = Out * FMath::FRandRange(250.0, 950.0) * Strength;
		Piece.From = Glowing(Count % 4 == 0 ? FLinearColor::White : Colour, 5.f);
		Piece.To = Glowing(Colour, 1.5f, 0.f);
		Piece.SizeFrom = FMath::FRandRange(8.0, 24.0);
		Piece.SizeTo = 2.0;
		Piece.Life = FMath::FRandRange(0.35, 0.8);
		Piece.Lift = -350.0;
		Piece.Drag = 2.6;
		Piece.Streak = 0.03;
		Sparks->Emit(Piece);
	}

	FSpark Flash;
	Flash.Position = Location;
	Flash.From = Glowing(Colour, 2.5f, 0.5f);
	Flash.To = Glowing(Colour, 1.5f, 0.f);
	Flash.SizeFrom = 120.0 * Strength;
	Flash.SizeTo = 420.0 * Strength;
	Flash.Life = 0.16;
	Sparks->Emit(Flash);

	Shockwave(FVector(Location.X, Location.Y, 0.0), Colour, 260.0 * Strength);
}

void APowerUpEffects::Shockwave(const FVector& Ground, const FLinearColor& Colour, double Radius)
{
	constexpr int32 Puffs = 30;
	constexpr double Life = 0.42;
	constexpr double Drag = 3.0;

	for (int32 Puff = 0; Puff < Puffs; ++Puff)
	{
		const double Angle = UE_DOUBLE_TWO_PI * Puff / Puffs;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
		FSpark Dust;
		Dust.Position = Ground + Out * Radius * 0.2 + FVector(0.0, 0.0, 8.0);
		Dust.Velocity = Out * Radius * 0.8 * Drag / (1.0 - FMath::Exp(-Drag * Life));
		Dust.From = Glowing(Colour, 2.2f, 0.85f);
		Dust.To = Glowing(Colour, 1.2f, 0.f);
		Dust.SizeFrom = 16.0;
		Dust.SizeTo = 34.0;
		Dust.Life = Life;
		Dust.Drag = Drag;
		Sparks->Emit(Dust);
	}
}

void APowerUpEffects::OnBallBounced(const FBallStep& Step)
{
	constexpr double HardBounce = 260.0;

	const AMatchBall& Ball = *Match->GetBall();
	if (Ball.GetSwell() < 1.0 || Step.Impact < HardBounce)
	{
		return;
	}
	for (int32 Count = 0; Count < 26; ++Count)
	{
		FSpark Confetti;
		Confetti.Position = Ball.GetState().Position + FMath::VRand() * Ball.GetTuning().Radius;
		Confetti.Velocity = FMath::VRand() * FMath::FRandRange(150.0, 420.0) + FVector(0.0, 0.0, 160.0);
		Confetti.From = Glowing(FootballLook::Rainbow(FMath::FRand()), 3.f);
		Confetti.To = FLinearColor(Confetti.From.R, Confetti.From.G, Confetti.From.B, 0.f);
		Confetti.SizeFrom = 15.0;
		Confetti.SizeTo = 5.0;
		Confetti.Life = 0.7;
		Confetti.Lift = -500.0;
		Sparks->Emit(Confetti);
	}
}

void APowerUpEffects::SetMood() const
{
	const FLinearColor Moonlight(0.74f, 0.70f, 1.12f);
	const FLinearColor Frostbite(0.68f, 0.88f, 1.10f);

	if (AFootballCamera* Camera = GetCamera())
	{
		const FPlayerPowers& Powers = Match->GetMe()->GetPowers();
		Camera->SetMood(Powers.bIced ? Frostbite : Powers.Gravity < 1.0 ? Moonlight : FLinearColor::White);
	}
}

AFootballCamera* APowerUpEffects::GetCamera() const
{
	const AFootballPlayerController* Human = Cast<AFootballPlayerController>(GetWorld()->GetFirstPlayerController());
	return Human ? Human->GetFootballCamera() : nullptr;
}
