#include "Player/Footballer.h"
#include "Ball/MatchBall.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "FootballGame.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Online/ControlStream.h"
#include "Online/MatchSnapshot.h"
#include "Player/DribbleFoot.h"
#include "Player/FootballerAvatar.h"
#include "Player/FootballerClips.h"

namespace
{
	constexpr double GravityScale = 1.5;
	constexpr float WalkFriction = 8.f;
	constexpr float WalkBraking = 3600.f;
	constexpr float RunAcceleration = 4500.f;

	/** Stamina needed for a perfect jump to become a super jump. */
	constexpr double SuperJumpStamina = 40.0;

	/** Sprinting is locked out until stamina recovers to this after running dry. */
	constexpr double WindedUntil = 20.0;

	/** How long a call for the ball is heard for. */
	constexpr double CallTime = 0.9;

	/** Somebody carried on at more than this goes head over heels. */
	constexpr double TumbleSpeed = 600.0;

	/** Seconds after a kick in which the ball cannot be brought under control. */
	constexpr double AfterKick = 0.28;

	EAvatarAction ActionFor(ETouchKind Kind)
	{
		switch (Kind)
		{
		case ETouchKind::Pass: return EAvatarAction::Pass;
		case ETouchKind::Volley: return EAvatarAction::Volley;
		case ETouchKind::Header: return EAvatarAction::Header;
		case ETouchKind::BicycleKick: return EAvatarAction::BicycleKick;
		case ETouchKind::Flick: return EAvatarAction::Flick;
		default: return EAvatarAction::Kick;
		}
	}

	EAvatarAction ActionFor(ESkill Skill)
	{
		switch (Skill)
		{
		case ESkill::StepOver: return EAvatarAction::StepOver;
		case ESkill::Elastico: return EAvatarAction::Elastico;
		case ESkill::BallRoll: return EAvatarAction::BallRoll;
		case ESkill::DragBack: return EAvatarAction::DragBack;
		case ESkill::Roulette: return EAvatarAction::Roulette;
		case ESkill::FakeShot: return EAvatarAction::FakeShot;
		default: return EAvatarAction::Flick;
		}
	}
}

AFootballer::AFootballer(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.DoNotCreateDefaultSubobject(ACharacter::MeshComponentName))
	, LastMove(EAvatarAction::None)
{
	PrimaryActorTick.bCanEverTick = true;

	// Online, each side has footballers of its own and UMatchLink keeps them together.
	bReplicates = false;

	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;
	const float HalfHeight = Tuning.BodyHeight * 0.5f;
	GetCapsuleComponent()->InitCapsuleSize(Tuning.BodyRadius, HalfHeight);

	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->GravityScale = GravityScale;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0, 900.0, 0.0);
	Movement->MaxAcceleration = RunAcceleration;
	Movement->BrakingDecelerationWalking = WalkBraking;
	Movement->GroundFriction = WalkFriction;
	Movement->AirControl = 0.45f;
	Movement->bCanWalkOffLedges = true;
	Movement->bRunPhysicsWithNoController = true;

	Avatar = CreateDefaultSubobject<UFootballerAvatar>(TEXT("Avatar"));
	Avatar->SetupAttachment(GetCapsuleComponent());
	Avatar->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight));
	Stats = Tuning;
}

void AFootballer::Setup(int32 InSeat, AMatchBall* InBall, const FAppearance& Look)
{
	Seat = InSeat;
	Ball = InBall;
	Avatar->Build(Look);
}

AFootballer* AFootballer::FindOther(TFunctionRef<bool(const AFootballer&)> Fits) const
{
	AFootballer* Nearest = nullptr;
	double NearestGap = TNumericLimits<double>::Max();
	for (const TWeakObjectPtr<AFootballer>& Player : Ball->GetPlayers())
	{
		if (!Player.IsValid() || Player == this || !Fits(*Player))
		{
			continue;
		}
		const double Gap = FVector::DistSquared2D(Player->GetActorLocation(), GetActorLocation());
		if (Gap < NearestGap)
		{
			NearestGap = Gap;
			Nearest = Player.Get();
		}
	}
	return Nearest;
}

AFootballer* AFootballer::FindNearestRival() const
{
	return FindOther([this](const AFootballer& Other) { return !IsMateOf(Other); });
}

AFootballer* AFootballer::FindCarrier() const
{
	return FindOther([](const AFootballer& Other) { return Other.IsDribbling(); });
}

AFootballer* AFootballer::GetMateOnBall() const
{
	return FindOther([this](const AFootballer& Other) { return IsMateOf(Other) && Other.IsDribbling(); });
}

AFootballer* AFootballer::FindReceiver() const
{
	const FVector Aim = (Intent.AimPoint - GetActorLocation()).GetSafeNormal2D();
	AFootballer* Best = nullptr;
	double BestMatch = -2.0;
	for (const TWeakObjectPtr<AFootballer>& Player : Ball->GetPlayers())
	{
		if (Player.IsValid() && IsMateOf(*Player))
		{
			const double Match = FVector::DotProduct((Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), Aim);
			if (Match > BestMatch)
			{
				BestMatch = Match;
				Best = Player.Get();
			}
		}
	}
	return Best;
}

void AFootballer::SetFrozen(bool bInFrozen)
{
	bFrozen = bInFrozen;
	if (bFrozen)
	{
		DropEverything();
	}
}

void AFootballer::DropEverything()
{
	StrikeHeld = FlickHeld = JumpHeld = 0.0;
	Swing.Reset();
	Trick.Reset();
	SkillWaiting = ESkill::None;
	bDribbling = false;
	bReceiving = false;
	bPullingBall = false;
	CallLeft = 0.0;
}

void AFootballer::NoteHeld(FControlFrame& Frame) const
{
	Frame.StrikeHeld = StrikeHeld;
	Frame.FlickHeld = FlickHeld;
	Frame.JumpHeld = JumpHeld;
}

void AFootballer::Obey(const FControlFrame& Frame)
{
	Intent = Frame.Intent;
	bEasy = Frame.bThumbs;
	StrikeHeld = Frame.StrikeHeld;
	FlickHeld = Frame.FlickHeld;
	JumpHeld = Frame.JumpHeld;
}

FFootballerSnapshot AFootballer::Report() const
{
	FFootballerSnapshot Snapshot;
	Snapshot.Feet = GetFeet();
	Snapshot.Velocity = GetVelocity();
	Snapshot.Yaw = GetActorRotation().Yaw;
	Snapshot.Stamina = Stamina;
	Snapshot.AimPoint = Intent.AimPoint;
	Snapshot.StrikeHeld = StrikeHeld;
	Snapshot.FlickHeld = FlickHeld;
	Snapshot.JumpHeld = JumpHeld;
	Snapshot.Lunge = static_cast<uint8>(Lunge);
	Snapshot.SlideLength = GetSlideLength();
	Snapshot.bAirborne = IsAirborne();
	Snapshot.bStumbling = StumbleLeft > 0.0;
	Snapshot.bDribbling = bDribbling;
	Snapshot.bBallSafe = IsBallSafe();
	Snapshot.bPullingBall = bPullingBall;
	Snapshot.bCloseControl = Intent.bCloseControl;
	Snapshot.bCalling = IsCalling();
	Snapshot.Move = static_cast<uint8>(LastMove);
	Snapshot.Moves = Moves;
	Snapshot.bRightFoot = LastMoveFoot > 0.0;
	Snapshot.Blows = Blows;
	Snapshot.Launch = LastLaunch;
	Snapshot.Momentum = LastMomentum;
	Snapshot.StumbleTime = LastStumble;
	return Snapshot;
}

void AFootballer::SetPuppet(bool bInPuppet)
{
	bPuppet = bInPuppet;
	GetCharacterMovement()->SetComponentTickEnabled(!bPuppet);
	PuppetFeet = GetFeet();
	PuppetYaw = GetActorRotation().Yaw;
}

void AFootballer::Mirror(const FFootballerSnapshot& Snapshot, double Lead)
{
	/** Guessing further ahead than this goes wrong more often than right. */
	constexpr double FurthestGuess = 0.12;

	const double Ahead = FMath::Min(Lead, FurthestGuess);
	const FVector Shown = GetFeet();
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = Snapshot.Velocity;
	PuppetFeet = Snapshot.Feet + Snapshot.Velocity * Ahead;
	if (Snapshot.bAirborne)
	{
		const double Fall = Movement->GetGravityZ() * Ahead;
		Movement->Velocity.Z += Fall;
		PuppetFeet.Z = FMath::Max(0.0, PuppetFeet.Z + Fall * Ahead * 0.5);
	}
	if (IsAirborne() != Snapshot.bAirborne)
	{
		Movement->SetMovementMode(Snapshot.bAirborne ? MOVE_Falling : MOVE_Walking);
		Movement->Velocity = Snapshot.Velocity;
	}
	PuppetYaw = Snapshot.Yaw;
	Glide.Begin(Shown, PuppetFeet);

	Intent.AimPoint = Snapshot.AimPoint;
	Intent.bCloseControl = Snapshot.bCloseControl;
	Stamina = Snapshot.Stamina;
	StrikeHeld = Snapshot.StrikeHeld;
	FlickHeld = Snapshot.FlickHeld;
	JumpHeld = Snapshot.JumpHeld;
	Lunge = static_cast<ELunge>(FMath::Min<uint8>(Snapshot.Lunge, static_cast<uint8>(ELunge::Dive)));
	StumbleLeft = Snapshot.bStumbling ? 1.0 : 0.0;
	bDribbling = Snapshot.bDribbling;
	bPuppetBallSafe = Snapshot.bBallSafe;
	bPullingBall = Snapshot.bPullingBall;
	CallLeft = Snapshot.bCalling ? CallTime : 0.0;

	if (Blows != Snapshot.Blows)
	{
		Blows = Snapshot.Blows;
		Avatar->Play(EAvatarAction::Stumble);
		const FVector Thrown = Snapshot.Launch.IsZero() ? Snapshot.Momentum : Snapshot.Launch;
		if (!Snapshot.Launch.IsZero() || Thrown.Size2D() > TumbleSpeed)
		{
			Avatar->Tumble(FVector::DotProduct(Thrown, GetActorForwardVector()) >= 0.0);
		}
		if (Snapshot.Launch.IsZero() && !Snapshot.Momentum.IsNearlyZero())
		{
			Avatar->Sway(Snapshot.Momentum, Snapshot.StumbleTime);
		}
	}
	if (Moves != Snapshot.Moves)
	{
		Moves = Snapshot.Moves;
		Foot = Snapshot.bRightFoot ? 1.0 : -1.0;
		const EAvatarAction Action = static_cast<EAvatarAction>(FMath::Min<uint8>(Snapshot.Move, static_cast<uint8>(EAvatarAction::Despair)));
		Avatar->Play(Action, Foot);
		if (FootballerClips::IsTrick(Action))
		{
			OnSkill.Broadcast(this);
		}
	}
	if (Snapshot.SlideLength > 0.0)
	{
		Avatar->FinishAt(Snapshot.SlideLength);
	}
}

void AFootballer::TakeBlows(const FFootballerSnapshot& Snapshot)
{
	if (IsSliding() && Snapshot.SlideLength > 0.0 && GetSlideLength() > 0.0)
	{
		// It may have looked clean from here and been a scramble there.
		LungeRecovery = Snapshot.SlideLength - LungeActive;
	}
	if (Blows == Snapshot.Blows)
	{
		return;
	}
	KnockdownRespite = 0.0;
	if (Snapshot.Launch.IsZero())
	{
		Stumble(Snapshot.StumbleTime, Snapshot.Momentum);
		if (Coast.IsSet())
		{
			BrushPast(FindNearestRival());
		}
	}
	else
	{
		KnockDown(Snapshot.Launch);
	}
	Blows = Snapshot.Blows;
}

void AFootballer::SetPowers(const FPlayerPowers& NewPowers)
{
	if (NewPowers.Size != Powers.Size)
	{
		Avatar->Jiggle();
	}
	if (NewPowers.bIced && !Powers.bIced)
	{
		// Whoever has the ball keeps it, as that freezes too.
		const bool bHadBall = bDribbling;
		Lunge = ELunge::None;
		Coast.Reset();
		DropEverything();
		bDribbling = bHadBall;
		GetCharacterMovement()->StopMovementImmediately();
	}
	if (Powers.bIced && !NewPowers.bIced)
	{
		ThawedAt = GetWorld()->GetTimeSeconds();
	}
	Powers = NewPowers;
}

void AFootballer::ResetAt(const FVector& Location, const FRotator& Rotation)
{
	Lunge = ELunge::None;
	StumbleLeft = 0.0;
	Coast.Reset();
	KnockdownRespite = 0.0;
	SkillRest = 0.0;
	Fooled.Reset();
	Stamina = Stats.MaxStamina;
	bWinded = false;
	DropEverything();
	Avatar->Play(EAvatarAction::None);

	Size = Powers.Size;
	SetActorScale3D(FVector(Size));
	PuppetFeet = Location;
	PuppetYaw = Rotation.Yaw;
	Glide = FGlide();

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetActorLocationAndRotation(Location + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0), Rotation, false, nullptr, ETeleportType::ResetPhysics);
}

void AFootballer::Stumble(double Seconds, const FVector& Momentum)
{
	if (Lunge != ELunge::None || bPuppet)
	{
		return;
	}
	++Blows;
	LastLaunch = FVector::ZeroVector;
	LastMomentum = Momentum;
	StumbleLeft = LastStumble = Seconds;
	DropEverything();
	Avatar->Play(EAvatarAction::Stumble);
	Coast.Reset();
	if (!Momentum.IsNearlyZero())
	{
		Coast = FCoast{Momentum, Seconds, 0.0, UJustFootballSettings::Get().Tackle.Reel};
		Avatar->Sway(Momentum, Seconds);
	}
	if (Momentum.Size2D() > TumbleSpeed)
	{
		Avatar->Tumble(FVector::DotProduct(Momentum, GetActorForwardVector()) >= 0.0);
	}
}

bool AFootballer::KnockDown(const FVector& Launch)
{
	if (Powers.bIced || KnockdownRespite > 0.0 || bPuppet)
	{
		return false;
	}
	++Blows;
	LastLaunch = Launch;
	LastMomentum = FVector::ZeroVector;
	const FPowerUpTuning& Tuning = UJustFootballSettings::Get().PowerUps;
	Lunge = ELunge::None;
	Coast.Reset();
	StumbleLeft = Tuning.KnockdownTime;
	KnockdownRespite = Tuning.KnockdownTime + Tuning.KnockdownRespite;
	DropEverything();
	Avatar->Play(EAvatarAction::Stumble);
	Avatar->Tumble(FVector::DotProduct(Launch, GetActorForwardVector()) >= 0.0);
	LaunchCharacter(Launch, true, true);
	return true;
}

bool AFootballer::FallFor(ESkill Skill)
{
	// Only the host's word counts for who is fooled, and everybody else on the joiner's side is a puppet.
	if (bPuppet || bFrozen || Powers.bIced || IsStandingFirm())
	{
		return false;
	}
	const FSkillTuning& Tuning = UJustFootballSettings::Get().Skills;
	const double Now = GetWorld()->GetTimeSeconds();
	const double* Before = Fooled.Find(Skill);
	if (Before && Now - *Before < Tuning.Memory)
	{
		return false;
	}
	Fooled.Add(Skill, Now);
	if (Lunge != ELunge::None)
	{
		// They have gone to ground for where it was.
		bLungeTouched = true;
	}
	else if (Now - FooledAt > Tuning.FooledTime + Tuning.FooledRespite)
	{
		FooledAt = Now;
		Stumble(Tuning.FooledTime);
	}
	return true;
}

bool AFootballer::IsStandingFirm() const
{
	return !IsAirborne() && Lunge == ELunge::None && (Intent.bCloseControl || Intent.Move.IsNearlyZero());
}

bool AFootballer::IsBallSafe() const
{
	if (bPuppet)
	{
		return bPuppetBallSafe;
	}
	return Trick.IsSet() && (Trick->bFollowsOn || Trick->Time > UJustFootballSettings::Get().Skills.ExposedTime);
}

void AFootballer::Celebrate(bool bWon)
{
	Avatar->Play(bWon ? EAvatarAction::Celebrate : EAvatarAction::Despair);
}

FVector AFootballer::GetFeet() const
{
	return GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

bool AFootballer::IsAirborne() const
{
	return GetCharacterMovement()->IsFalling();
}

FBallBody AFootballer::GetBallBody() const
{
	constexpr double SlidingHeight = 60.0;

	FBallBody Body;
	Body.Feet = GetFeet();
	Body.Velocity = GetVelocity();
	Body.Facing = GetActorForwardVector();
	Body.Radius = Stats.BodyRadius;
	Body.Height = Lunge == ELunge::Slide ? SlidingHeight * Size : Stats.BodyHeight;
	Body.Size = Size;
	Body.bLegsClosed = Intent.bCloseControl || Lunge != ELunge::None || IsAirborne() || Powers.bIced;
	return Body;
}

TOptional<FChargeReading> AFootballer::GetStrikeCharge() const
{
	if (StrikeHeld > 0.0)
	{
		return ChargeMeter::Read(StrikeHeld, GetStrikeTuning());
	}
	return FlickHeld > 0.0 ? ChargeMeter::Read(FlickHeld, UJustFootballSettings::Get().StrikeCharge) : TOptional<FChargeReading>();
}

const FChargeTuning& AFootballer::GetStrikeTuning() const
{
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	return bEasy ? Settings.Easy.StrikeCharge : Settings.StrikeCharge;
}

TOptional<FChargeReading> AFootballer::GetJumpCharge() const
{
	return JumpHeld > 0.0 ? ChargeMeter::Read(JumpHeld, UJustFootballSettings::Get().JumpCharge) : TOptional<FChargeReading>();
}

void AFootballer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!Ball)
	{
		return;
	}
	if (bPuppet)
	{
		TickPowers(DeltaTime);
		TickPuppet(DeltaTime);
		TickAvatar(DeltaTime);
		return;
	}
	StumbleLeft = FMath::Max(0.0, StumbleLeft - DeltaTime);
	KnockdownRespite = FMath::Max(0.0, KnockdownRespite - DeltaTime);
	StopBrushing();

	TickPowers(DeltaTime);
	TickStamina(DeltaTime);
	TickMovement(DeltaTime);
	TickJump(DeltaTime);
	TickSkill(DeltaTime);
	TickPass(DeltaTime);
	TickRobbed();
	TickSwing(DeltaTime);
	TickLunge(DeltaTime);
	TickMagnet(DeltaTime);
	TickDribble(DeltaTime);
	TickTrample();
	TickAvatar(DeltaTime);
}

void AFootballer::TickPuppet(double DeltaTime)
{
	constexpr double TurnRate = 18.0;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	for (double* Held : {&StrikeHeld, &FlickHeld, &JumpHeld})
	{
		*Held += *Held > 0.0 ? DeltaTime : 0.0;
	}

	// Carries on until the next snapshot says otherwise.
	PuppetFeet += Movement->Velocity * DeltaTime;
	if (IsAirborne())
	{
		Movement->Velocity.Z += Movement->GetGravityZ() * DeltaTime;
	}
	const FArenaTuning& Arena = Ball->GetArena();
	PuppetFeet.X = FMath::Clamp(PuppetFeet.X, -Arena.HalfLength, Arena.HalfLength);
	PuppetFeet.Y = FMath::Clamp(PuppetFeet.Y, -Arena.HalfWidth, Arena.HalfWidth);
	PuppetFeet.Z = FMath::Max(PuppetFeet.Z, 0.0);

	Glide.Tick(DeltaTime);
	const FVector Middle = PuppetFeet + Glide.Offset + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FRotator Facing = FMath::RInterpTo(GetActorRotation(), FRotator(0.0, PuppetYaw, 0.0), DeltaTime, TurnRate);
	SetActorLocationAndRotation(Middle, Facing, false, nullptr, ETeleportType::TeleportPhysics);
}

void AFootballer::TickPowers(double DeltaTime)
{
	constexpr double GrowRate = 7.0;
	constexpr double CloseEnough = 0.005;

	if (Size != Powers.Size)
	{
		// Grow from the ground up, not from the middle.
		const double Before = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Size = FMath::IsNearlyEqual(Size, Powers.Size, CloseEnough) ? Powers.Size : FMath::FInterpTo(Size, Powers.Size, DeltaTime, GrowRate);
		SetActorScale3D(FVector(Size));
		AddActorWorldOffset(FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Before));
	}

	FPlayerPowers Eased = Powers;
	Eased.Size = Size;
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	Stats = Eased.Apply(bEasy ? Settings.Easy.Apply(Settings.Footballer) : Settings.Footballer, Ball->GetSwell());

	GetCharacterMovement()->GravityScale = GravityScale * Powers.Gravity;
	GetCharacterMovement()->MaxAcceleration = RunAcceleration * FMath::Max(1.0, Powers.Speed);
}

void AFootballer::TickStamina(double DeltaTime)
{
	const FFootballerTuning& Tuning = Stats;

	const bool bCharging = StrikeHeld > 0.0 || FlickHeld > 0.0 || JumpHeld > 0.0;
	bSprinting = Intent.bSprint && !Intent.bCloseControl && !bCharging && !bWinded && CanAct() && !Intent.Move.IsNearlyZero();

	const double Rate = bSprinting ? -Tuning.SprintDrain : Tuning.StaminaRegen;
	Stamina = FMath::Clamp(Stamina + Rate * DeltaTime, 0.0, static_cast<double>(Tuning.MaxStamina));
	bWinded = Stamina <= 0.0 || (bWinded && Stamina < WindedUntil);
}

void AFootballer::TickMovement(double DeltaTime)
{
	constexpr double StumbleSpeedScale = 0.3;
	constexpr double TurnRate = 14.0;

	const FFootballerTuning& Tuning = Stats;
	UCharacterMovementComponent* Movement = GetCharacterMovement();

	double Speed = Intent.bCloseControl ? Tuning.CloseControlSpeed : bSprinting ? Tuning.SprintSpeed : Tuning.JogSpeed;
	if (StrikeHeld > 0.0 || FlickHeld > 0.0 || JumpHeld > 0.0)
	{
		Speed *= Tuning.ChargingSpeedScale;
	}
	if (StumbleLeft > 0.0)
	{
		Speed *= StumbleSpeedScale;
	}
	Movement->MaxWalkSpeed = Speed;

	// Facing is locked in the air: jump with your back to goal and the strike is a bicycle kick.
	Movement->bOrientRotationToMovement = !Intent.bCloseControl && !IsAirborne() && Lunge == ELunge::None && !Trick.IsSet();

	if (bFrozen || Lunge != ELunge::None || Trick.IsSet() || Coast.IsSet() || Powers.bIced)
	{
		return;
	}
	AddMovementInput(FVector(GetHeading(), 0.0));

	if (Intent.bCloseControl && !IsAirborne())
	{
		const FRotator ToCursor(0.0, (Intent.AimPoint - GetActorLocation()).Rotation().Yaw, 0.0);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), ToCursor, DeltaTime, TurnRate));
	}
}

bool AFootballer::TickCoast(double DeltaTime)
{
	if (!Coast.IsSet())
	{
		return false;
	}

	// Halfway through the frame, so that they get as far whatever the frame rate.
	const double Gone = FMath::Min(1.0, (Coast->Time + DeltaTime * 0.5) / Coast->Length);
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Coast->Velocity.GetSafeNormal2D());
	const FVector Now = Coast->Velocity * (1.0 - Gone) + Side * Coast->Reel * FMath::Cos(Gone * UE_DOUBLE_TWO_PI);
	FVector& Velocity = GetCharacterMovement()->Velocity;
	Velocity = FVector(Now.X, Now.Y, Velocity.Z);
	Coast->Time += DeltaTime;
	if (Coast->Time >= Coast->Length)
	{
		Coast.Reset();
	}
	return true;
}

TOptional<FChargeReading> AFootballer::TickCharge(bool bButton, double DeltaTime, double& Held, const FChargeTuning& Tuning) const
{
	if (!CanAct())
	{
		Held = 0.0;
		return {};
	}
	if (bButton)
	{
		Held += DeltaTime;
		return {};
	}
	if (Held > 0.0)
	{
		const FChargeReading Reading = ChargeMeter::Read(Held, Tuning);
		Held = 0.0;
		return Reading;
	}
	return {};
}

void AFootballer::TickJump(double DeltaTime)
{
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	const FFootballerTuning& Tuning = Stats;

	const bool bGrounded = !IsAirborne();
	const TOptional<FChargeReading> Release = TickCharge(Intent.bJumpHeld && (bGrounded || JumpHeld > 0.0), DeltaTime, JumpHeld, Settings.JumpCharge);
	if (!Release.IsSet() || !bGrounded)
	{
		return;
	}

	double Lift = Release->bTap ? Tuning.HopSpeed : FMath::Lerp(static_cast<double>(Tuning.HopSpeed), static_cast<double>(Tuning.FullJumpSpeed), Release->Power);
	if (Release->bPerfect && Stamina >= SuperJumpStamina)
	{
		Lift = Tuning.SuperJumpSpeed;
		Stamina = 0.0;
		OnSuperJump.Broadcast(this);
	}
	LaunchCharacter(FVector(0.0, 0.0, Lift), false, true);
}

void AFootballer::TickSkill(double DeltaTime)
{
	const FSkillTuning& Tuning = UJustFootballSettings::Get().Skills;

	SkillRest = FMath::Max(0.0, SkillRest - DeltaTime);
	SkillPatience -= DeltaTime;
	if (Intent.Skill != SkillAsked)
	{
		SkillAsked = Intent.Skill;
		if (Skills::IsGroundMove(SkillAsked))
		{
			SkillWaiting = SkillAsked;
			SkillPatience = Tuning.Window;
		}
	}
	if (SkillWaiting != ESkill::None && CanStart(SkillWaiting))
	{
		StartSkill(SkillWaiting);
		SkillWaiting = ESkill::None;
	}
	else if (SkillPatience <= 0.0)
	{
		SkillWaiting = ESkill::None;
	}

	if (!Trick.IsSet())
	{
		return;
	}
	if (!bDribbling || IsAirborne())
	{
		EndSkill();
		return;
	}

	// Halfway through the frame, so that they get as far whatever the frame rate.
	const FSkillMoment Moment = Skills::At(Trick->Move, Trick->Time + DeltaTime * 0.5, Tuning, Stats);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = FVector(Moment.Velocity.X, Moment.Velocity.Y, Movement->Velocity.Z);
	SetActorRotation(Moment.Facing.Rotation());

	Trick->Time += DeltaTime;
	if (!Trick->bTurned && Trick->Time >= Trick->Move.Duration * Tuning.TurnsAt)
	{
		Trick->bTurned = true;
		FoolRival();
	}
	if (Trick->Time >= Trick->Move.Duration)
	{
		EndSkill();
	}
}

bool AFootballer::CanStart(ESkill Skill) const
{
	// A second step-over turns the first into an elastico, whatever that has got to.
	const bool bFollowsOn = Skill == ESkill::Elastico && GetSkill() == ESkill::StepOver;
	return CanAct() && bDribbling && !IsAirborne() && !Ball->IsIced() && (bFollowsOn || (!Trick.IsSet() && SkillRest <= 0.0));
}

void AFootballer::StartSkill(ESkill Skill)
{
	/** Room for their arms as they go past each other. */
	constexpr double Elbows = 32.0;

	FSkillContext Context;
	Context.Feet = GetFeet();
	Context.Velocity = GetVelocity();
	Context.Facing = GetActorForwardVector();
	Context.Way = GetHeading();
	Context.Prefer = FindOpenSide();
	AFootballer* Marker = FindNearestRival();
	if (Marker)
	{
		Context.Rival = Marker->GetFeet();
		Context.Clearance = Stats.BodyRadius + Marker->Stats.BodyRadius + Elbows;
	}
	const bool bFollowsOn = Trick.IsSet();
	Trick = FTrick{Skills::Begin(Skill, Context, UJustFootballSettings::Get().Skills), 0.0, bFollowsOn, Marker};
	Trick->bWatched = IsWatching(Marker, Trick->Move.Front);
	if (Skill == ESkill::FakeShot)
	{
		StrikeHeld = 0.0;
		bStrikeSpent = true;
	}
	UE_LOG(LogJustFootball, Verbose, TEXT("%d %s does %s at %s"), Seat, *UEnum::GetValueAsString(GetTeam()), *UEnum::GetValueAsString(Skill), *GetFeet().ToCompactString());
	ActOut(ActionFor(Skill), Trick->Move.GetFoot());
	OnSkill.Broadcast(this);
}

void AFootballer::EndSkill()
{
	Foot = Trick->Move.Side;
	SkillRest = UJustFootballSettings::Get().Skills.Rest;
	Trick.Reset();
}

void AFootballer::FoolRival()
{
	AFootballer* Marker = Trick->Marker.Get();
	if (!Marker || !Trick->bWatched)
	{
		return;
	}
	const ESkill Skill = Trick->Move.Skill;
	const bool bClose = FVector::Dist2D(Marker->GetActorLocation(), GetActorLocation()) < Skills::FoolRange(Skill, UJustFootballSettings::Get().Skills);
	if (bClose && Marker->FallFor(Skill))
	{
		Ball->SlipPast(Marker);
		OnFooled.Broadcast(this, Marker, Skill);
	}
}

bool AFootballer::IsWatching(const AFootballer* Marker, const FVector& Front) const
{
	/** As the cosine of the angle off dead ahead. */
	constexpr double Behind = -0.2;

	return Marker && FVector::DotProduct((Marker->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), Front) > Behind;
}

double AFootballer::FindOpenSide() const
{
	/** Fraction of the way out to the side wall before it matters which side of somebody they go. */
	constexpr double NearWall = 0.5;

	const double Out = GetActorLocation().Y / Ball->GetArena().HalfWidth;
	const FVector2D Heading = GetHeading();
	const FVector Way = Heading.IsNearlyZero() ? GetActorForwardVector() : FVector(Heading, 0.0);
	if (FMath::Abs(Out) < NearWall || FMath::IsNearlyZero(Way.X))
	{
		return Foot;
	}
	return FMath::Sign(-Out * Way.X);
}

void AFootballer::TickPass(double DeltaTime)
{
	/** Longer than for a shot, so that a pass can be played on first time. */
	constexpr double Window = 0.4;

	CallLeft = FMath::Max(0.0, CallLeft - DeltaTime);
	const bool bPressed = Intent.bPassHeld && !bPassWasHeld;
	bPassWasHeld = Intent.bPassHeld;
	if (!bPressed || bFrozen || !CanPass())
	{
		return;
	}
	if (GetMateOnBall())
	{
		CallLeft = CallTime;
	}
	else if (CanAct() && !Ball->IsIced())
	{
		// It pulls out of a shot, whose button has to be let go before it winds up another.
		StrikeHeld = 0.0;
		bStrikeSpent = Intent.bStrikeHeld;
		Swing = FSwing{ChargeMeter::Read(0.0, GetStrikeTuning()), Window, EKick::Pass};
	}
}

void AFootballer::TickRobbed()
{
	// Somebody standing over a shot is not ready for a rival's foot. They can neither take the pace off it nor still shoot.
	const AFootballer* Toucher = Ball->GetLastToucher();
	const bool bByRival = Toucher && Toucher != this && !IsMateOf(*Toucher) && Ball->GetTimeSinceKick() < AfterKick;
	const bool bShooting = StrikeHeld > 0.0 || (Swing.IsSet() && Swing->Kick == EKick::Strike);
	bRobbed = bEasy && bByRival && !IsAirborne() && (bRobbed || (bShooting && IsBallInReach()));
	if (bRobbed)
	{
		StrikeHeld = 0.0;
		if (Swing.IsSet() && Swing->Kick == EKick::Strike)
		{
			Swing.Reset();
		}
	}
}

void AFootballer::TickSwing(double DeltaTime)
{
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();

	if (Ball->IsIced())
	{
		// Nobody can have a shot ready for the moment it thaws. It has to be won first.
		StrikeHeld = FlickHeld = 0.0;
		Swing.Reset();
		return;
	}
	StrikeHeld = Intent.bCallOff ? 0.0 : StrikeHeld;
	bStrikeSpent &= Intent.bStrikeHeld;
	if (const TOptional<FChargeReading> Strike = TickCharge(Intent.bStrikeHeld && !bStrikeSpent && !bRobbed, Intent.bStrikeWaits && StrikeHeld > 0.0 ? 0.0 : DeltaTime, StrikeHeld, GetStrikeTuning()))
	{
		Swing = FSwing{*Strike, Stats.SwingWindow, EKick::Strike};
	}
	if (const TOptional<FChargeReading> Flick = TickCharge(Intent.Skill == ESkill::Flick, DeltaTime, FlickHeld, Settings.StrikeCharge))
	{
		Swing = FSwing{*Flick, Stats.SwingWindow, EKick::Flick};
	}

	if (!Swing.IsSet())
	{
		return;
	}
	if (IsBallInReach() && !IsBallShielded())
	{
		PlayBall(*Swing);
		Swing.Reset();
		return;
	}
	Swing->TimeLeft -= DeltaTime;
	if (Swing->TimeLeft <= 0.0 && Swing->Kick == EKick::Pass)
	{
		// They did not have it after all, so they must have wanted it.
		CallLeft = CallTime;
		Swing.Reset();
	}
	else if (Swing->TimeLeft <= 0.0)
	{
		ActOut(Swing->Kick == EKick::Flick ? EAvatarAction::Flick : !IsAirborne() ? EAvatarAction::Kick : HasBackToAim() ? EAvatarAction::BicycleKick : EAvatarAction::Volley);
		Swing.Reset();
	}
}

bool AFootballer::IsBallInReach() const
{
	constexpr double AboveHead = 25.0;

	const FFootballerTuning& Tuning = Stats;
	const FVector& BallAt = Ball->GetState().Position;
	if (IsAirborne())
	{
		return FVector::Dist(BallAt, GetActorLocation()) < Tuning.AirReach;
	}
	return FVector::Dist2D(BallAt, GetActorLocation()) < Tuning.StrikeReach
		&& BallAt.Z - GetFeet().Z < Tuning.BodyHeight + AboveHead;
}

bool AFootballer::IsRunningThrough() const
{
	constexpr double Touching = 12.0;

	const AFootballer* Carrier = FindCarrier();
	return Carrier && FVector::Dist2D(Carrier->GetActorLocation(), GetActorLocation()) < Stats.BodyRadius + Carrier->Stats.BodyRadius + Touching
		&& Tackling::IsInTheWay(Carrier->GetActorLocation(), Carrier->Stats.BodyRadius, GetActorLocation(), Ball->GetState().Position);
}

bool AFootballer::IsBallShielded() const
{
	constexpr double ThawTime = 0.5;

	const AFootballer* Carrier = FindCarrier();
	if (!Carrier)
	{
		return false;
	}
	if (Carrier->IsBallSafe() || IsMateOf(*Carrier))
	{
		return true;
	}
	if (GetWorld()->GetTimeSeconds() - Carrier->ThawedAt < ThawTime)
	{
		// Whoever froze them had all the time in the world to line this up, so it takes a tackle.
		return true;
	}
	if (Ball->GetLastToucher() != Carrier)
	{
		return false;
	}
	return Tackling::IsInTheWay(Carrier->GetActorLocation(), Carrier->Stats.BodyRadius, GetActorLocation(), Ball->GetState().Position);
}

FTouchResult AFootballer::SolveKick(const FSwing& InSwing, const FTouchContext& Context) const
{
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	const FTouchTuning Tuning = Powers.Apply(bEasy ? Settings.Easy.Apply(Settings.Touch) : Settings.Touch);
	if (InSwing.Kick == EKick::Flick)
	{
		return TouchSolver::Flick(Context, Tuning, Ball->GetTuning());
	}
	const AFootballer* Receiver = InSwing.Kick == EKick::Pass ? FindReceiver() : nullptr;
	const bool bToSpot = InSwing.Kick == EKick::Pass && !Receiver && PassSpot.IsSet();
	if (!Receiver && !bToSpot)
	{
		return TouchSolver::Strike(Context, Tuning, Ball->GetTuning());
	}
	TArray<FRunner> Rivals;
	for (const TWeakObjectPtr<AFootballer>& Player : Ball->GetPlayers())
	{
		if (Player.IsValid() && Player->GetTeam() != GetTeam())
		{
			Rivals.Add(Player->AsRunner(false));
		}
	}
	const FRunner To = bToSpot ? FRunner{*PassSpot} : Receiver->AsRunner(true);
	return TouchSolver::Pass(Context, To, Rivals, Tuning, Ball->GetTuning(), Ball->GetArena());
}

FRunner AFootballer::AsRunner(bool bExpectsIt) const
{
	/** Seconds it takes to see a pass, for whoever it is meant for and for anybody else. */
	constexpr double Expected = 0.1;
	constexpr double Surprised = 0.2;

	/** About how long somebody on the floor is out of it, and somebody in a block of ice. */
	constexpr double GetUp = 0.3;
	constexpr double Never = 10.0;

	/** The share of the reach they can dribble from that they can count on at a run. */
	constexpr double Sure = 0.6;

	FRunner Runner;
	Runner.Feet = GetFeet();
	Runner.Velocity = GetVelocity();
	Runner.Speed = Stats.SprintSpeed;
	Runner.Reach = bExpectsIt ? Stats.ControlRadius * Sure : Stats.StrikeReach;
	Runner.Reaction = bFrozen || Powers.bIced ? Never : (bExpectsIt ? Expected : Surprised) + (IsBusy() ? GetUp : 0.0);
	Runner.Radius = Stats.BodyRadius;
	Runner.Height = Stats.BodyHeight;
	return Runner;
}

FTouchContext AFootballer::Describe(const FSwing& InSwing) const
{
	FTouchContext Context;
	Context.Ball = Ball->GetState();
	Context.AimPoint = Intent.AimPoint;
	Context.Facing = GetActorForwardVector();
	Context.Move = Intent.Move;
	Context.Curl = Intent.Curl;
	Context.BallHeight = Context.Ball.Position.Z - Ball->GetSwell() - GetFeet().Z;
	Context.bAirborne = IsAirborne();
	Context.Charge = InSwing.Charge;
	Context.StyleChain = StyleChain;
	Context.bFire = Powers.bFire;
	return Context;
}

TArray<FVector> AFootballer::ForeseeStrike(double Gap) const
{
	constexpr double Longest = 2.0;
	constexpr double Slice = 1.0 / 60.0;

	TArray<FVector> Way;
	if (StrikeHeld <= 0.0 || !IsBallInReach())
	{
		return Way;
	}
	const FSwing Now{ChargeMeter::Read(StrikeHeld, GetStrikeTuning()), 0.0, EKick::Strike};
	const FTouchContext Context = Describe(Now);
	const FTouchResult Touch = SolveKick(Now, Context);
	FBallState State = Context.Ball;
	State.Velocity = Touch.Velocity;
	State.Spin = Touch.Spin;

	double Since = 0.0;
	EBallContact Hit = EBallContact::None;
	for (double Time = 0.0; Time < Longest && !EnumHasAnyFlags(Hit, EBallContact::Wall | EBallContact::Frame | EBallContact::Net); Time += Slice)
	{
		const FVector Before = State.Position;
		Hit = BallPhysics::Advance(State, Slice, Ball->GetTuning(), Ball->GetArena()).Contacts;
		const double Step = FVector::Dist(Before, State.Position);
		const bool bBlocked = FindOther([&State, this](const AFootballer& Other)
		{
			const FBallBody Body = Other.GetBallBody();
			return FVector::Dist2D(State.Position, Body.Feet) < Body.Radius + Ball->GetTuning().Radius && State.Position.Z - Body.Feet.Z < Body.Height;
		}) != nullptr;
		if (bBlocked)
		{
			break;
		}

		// Evenly spaced, however fast it goes.
		for (double Next = Gap - Since; Next < Step; Next += Gap)
		{
			Way.Add(FMath::Lerp(Before, State.Position, Next / Step));
		}
		Since = FMath::Fmod(Since + Step, Gap);
	}
	return Way;
}

void AFootballer::PlayBall(const FSwing& InSwing)
{
	const FTouchContext Context = Describe(InSwing);
	const FTouchResult Touch = SolveKick(InSwing, Context);
	if (Touch.Kind != ETouchKind::BicycleKick)
	{
		const FVector ToTarget = InSwing.Kick == EKick::Pass ? Touch.Velocity : Intent.AimPoint - Context.Ball.Position;
		if (!ToTarget.IsNearlyZero(1.0))
		{
			SetActorRotation(FRotator(0.0, ToTarget.Rotation().Yaw, 0.0));
		}
	}
	if (Trick.IsSet())
	{
		EndSkill();
	}
	ActOut(ActionFor(Touch.Kind));
	bDribbling = false;
	Ball->Strike(this, Touch, InSwing.Kick == EKick::Pass ? FindReceiver() : nullptr);
	if (InSwing.Kick == EKick::Pass)
	{
		OnPass.Broadcast(this);
	}
}

void AFootballer::TickLunge(double DeltaTime)
{
	const FFootballerTuning& Tuning = Stats;

	const bool bPressed = Intent.bLungeHeld && !bLungeWasHeld;
	bLungeWasHeld = Intent.bLungeHeld;
	if (bPressed && CanAct() && !IsAirborne())
	{
		StartLunge();
	}

	// Walking friction would shorten a slide or a trick, and by more at low frame rates.
	const bool bCoasting = TickCoast(DeltaTime);
	const bool bGliding = Trick.IsSet() || bCoasting || (Lunge == ELunge::Slide && LungeTime < LungeActive);
	GetCharacterMovement()->GroundFriction = bGliding ? 0.f : WalkFriction;
	GetCharacterMovement()->BrakingDecelerationWalking = bGliding ? 0.f : WalkBraking;

	if (Lunge == ELunge::None)
	{
		return;
	}

	const bool bSlide = Lunge == ELunge::Slide;
	LungeTime += DeltaTime;

	if (LungeTime < LungeActive)
	{
		if (bSlide && !bCoasting)
		{
			const double Fade = 1.0 - 0.5 * LungeTime / LungeActive;
			GetCharacterMovement()->Velocity = LungeDirection * Tuning.SlideSpeed * Fade;
		}
		const double Reach = bSlide ? Tuning.SlideReach : Tuning.SaveReach;
		const bool bCanWinIt = !Ball->IsIced() && !FindOther([](const AFootballer& Other) { return Other.IsBallSafe(); }) && !GetMateOnBall();
		const bool bThere = FVector::Dist(Ball->GetState().Position, GetActorLocation()) < Reach || (bSlide && IsRunningThrough());
		if (!bLungeTouched && bCanWinIt && bThere)
		{
			PlayLungeTouch();
		}
	}
	else if (LungeTime > LungeActive + LungeRecovery)
	{
		Lunge = ELunge::None;
	}
	if (const double Length = GetSlideLength(); Length > 0.0)
	{
		Avatar->FinishAt(Length);
	}
}

double AFootballer::GetSlideLength() const
{
	const bool bSettled = Coast.IsSet() || LungeTime >= LungeActive;
	return Lunge == ELunge::Slide && bSettled ? LungeActive + LungeRecovery : 0.0;
}

void AFootballer::StartLunge()
{
	constexpr double HighBall = 70.0;
	constexpr double FastBall = 1300.0;
	constexpr double DiveLowLift = 190.0;
	constexpr double DiveHighLift = 440.0;
	constexpr double TooFar = 700.0;

	const FFootballerTuning& Tuning = Stats;
	const FBallState& State = Ball->GetState();

	// Low ball: slide for it. High or hammered ball: dive for it. One at a rival's feet is not hammered, however fast they run.
	const bool bHammered = State.Velocity.Size() > FastBall && Ball->GetLastToucher() != this && !FindCarrier();
	const bool bDive = State.Position.Z - Ball->GetSwell() > HighBall * Size || bHammered;
	Lunge = bDive ? ELunge::Dive : ELunge::Slide;
	LungeTime = 0.0;
	bLungeTouched = false;
	DropEverything();

	// Getting to the ball in time gets them up from a slide sooner.
	bLungeTired = Stamina < Tuning.LungeCost;
	LungeActive = bDive ? Tuning.DiveTime : Tuning.SlideTime;
	LungeRecovery = bLungeTired ? Tuning.ExhaustedRecovery : bDive ? Tuning.LungeRecovery : UJustFootballSettings::Get().Tackle.MissRecovery;
	Stamina = FMath::Max(0.0, Stamina - Tuning.LungeCost);

	const FVector Meet = bDive ? FindLungePoint(Tuning.DiveSpeed, Tuning.DiveTime) : FindLungePoint(Tuning.SlideSpeed, Tuning.SlideTime);
	const bool bChaseBall = FVector::Dist2D(Meet, GetActorLocation()) < TooFar;
	LungeDirection = ((bChaseBall ? Meet : Intent.AimPoint) - GetActorLocation()).GetSafeNormal2D();
	if (LungeDirection.IsNearlyZero())
	{
		LungeDirection = GetActorForwardVector();
	}
	SetActorRotation(LungeDirection.Rotation());

	if (bDive)
	{
		const double Lift = Meet.Z > Tuning.BodyHeight * 0.75 ? DiveHighLift : DiveLowLift;
		LaunchCharacter(LungeDirection * Tuning.DiveSpeed + FVector(0.0, 0.0, Lift), true, true);
	}
	ActOut(bDive ? EAvatarAction::Dive : EAvatarAction::Slide);
}

FVector AFootballer::FindLungePoint(double Speed, double Duration) const
{
	constexpr double Slice = 1.0 / 60.0;

	const FArenaTuning& Arena = Ball->GetArena();
	FBallState Future = Ball->GetState();
	FVector Best = Future.Position;
	double BestGap = TNumericLimits<double>::Max();
	for (double Time = 0.0; Time < Duration; Time += Slice)
	{
		const double Gap = FVector::Dist2D(Future.Position, GetActorLocation()) - Speed * Time;
		if (Gap < BestGap)
		{
			BestGap = Gap;
			Best = Future.Position;
		}
		if (Gap <= 0.0)
		{
			break;
		}
		BallPhysics::Advance(Future, Slice, Ball->GetTuning(), Arena);
	}
	return Best;
}

void AFootballer::PlayLungeTouch()
{
	bLungeTouched = true;
	Lunge == ELunge::Slide ? Tackle() : Parry();
}

void AFootballer::Parry()
{
	constexpr double ParrySpeed = 950.0;
	constexpr double ParryLift = 430.0;

	FVector Away = (Intent.AimPoint - Ball->GetState().Position).GetSafeNormal2D();
	const FVector Upfield(Football::AttackSign(GetTeam()), 0.0, 0.0);
	if (Away.IsNearlyZero() || FVector::DotProduct(Away, Upfield) < 0.0)
	{
		// Never parry a shot into your own net.
		Away = Upfield;
	}
	FTouchResult Touch;
	Touch.Kind = ETouchKind::Save;
	Touch.Velocity = Away * ParrySpeed + FVector(0.0, 0.0, ParryLift);
	Ball->Strike(this, Touch);
}

void AFootballer::Tackle()
{
	constexpr double TackleRange = 170.0;

	// A ball they are running with is theirs, even if it has just brushed somebody's shins.
	const FVector BallAt = Ball->GetState().Position;
	AFootballer* Tackled = FindOther([this, &BallAt](const AFootballer& Other)
	{
		return !IsMateOf(Other) && (Other.IsDribbling() || Ball->GetLastToucher() == &Other)
			&& FVector::Dist2D(Other.GetActorLocation(), BallAt) < TackleRange * Other.Size;
	});

	FTackleContext Context;
	Context.Ball = Ball->GetState();
	Context.Feet = GetFeet();
	Context.Slide = LungeDirection;
	Context.Speed = GetVelocity().Size2D();
	Context.AimPoint = Intent.AimPoint;
	Context.bTired = bLungeTired;
	if (Tackled)
	{
		Context.Victim = FTackled{Tackled->GetFeet(), Tackled->GetVelocity(), Tackled->Stats.BodyRadius};
	}
	const FTackleResult Result = Tackling::Solve(Context, UJustFootballSettings::Get().Tackle, Stats, Ball->GetTuning(), Ball->GetArena());

	FTouchResult Touch;
	Touch.Kind = ETouchKind::Slide;
	Touch.Velocity = Result.Ball;
	Touch.bScramble = Result.bScramble;
	Ball->Strike(this, Touch);

	Coast = FCoast{LungeDirection * Context.Speed, Result.SlideOn};
	LungeActive = LungeTime + Result.SlideOn;
	LungeRecovery = Result.Recovery;
	if (Tackled)
	{
		// Out from under them. Off their legs, it would be carried along with them.
		Ball->SlipPast(Tackled);
		BrushPast(Tackled);
		Tackled->Stumble(Result.Stumble, Result.Momentum);
	}
}

void AFootballer::BrushPast(AFootballer* Other)
{
	const auto Pass = [this](AFootballer* Each, bool bThrough)
	{
		if (Each)
		{
			GetCapsuleComponent()->IgnoreActorWhenMoving(Each, bThrough);
			Each->GetCapsuleComponent()->IgnoreActorWhenMoving(this, bThrough);
		}
	};
	Pass(Brushing.Get(), false);
	Pass(Other, true);
	Brushing = Other;
}

void AFootballer::StopBrushing()
{
	constexpr double Slack = 6.0;

	const AFootballer* Other = Brushing.Get();
	if (Other && !Coast.IsSet() && !Other->Coast.IsSet()
		&& FVector::Dist2D(Other->GetActorLocation(), GetActorLocation()) > Stats.BodyRadius + Other->Stats.BodyRadius + Slack)
	{
		BrushPast(nullptr);
	}
}

void AFootballer::TickMagnet(double DeltaTime)
{
	/** A ball they have just kicked is let go for this long. */
	constexpr double LetGo = 1.2;

	const FPowerUpTuning& Tuning = UJustFootballSettings::Get().PowerUps;
	const double Distance = FVector::Dist2D(Ball->GetState().Position, GetActorLocation());
	const bool bOwnKick = Ball->GetLastToucher() == this && Ball->GetTimeSinceKick() < LetGo;
	const AFootballer* Carrier = FindCarrier();
	const bool bLeaveIt = bDribbling || bOwnKick || (Carrier && IsMateOf(*Carrier));

	bPullingBall = Powers.bMagnet && !Ball->IsIced() && CanAct() && !bLeaveIt && Distance < (Carrier ? Tuning.MagnetStealRange : Tuning.MagnetRange);
	if (bPullingBall)
	{
		Ball->Attract(GetFeet() + FVector(0.0, 0.0, Ball->GetTuning().Radius), Tuning.MagnetPull, Tuning.MagnetSpeed, DeltaTime);
	}
}

void AFootballer::TickTrample()
{
	constexpr double Slack = 14.0;
	constexpr double Shove = 650.0;
	constexpr double Lift = 420.0;

	if (bFrozen || Powers.bIced)
	{
		return;
	}
	const FPowerUpTuning& Tuning = UJustFootballSettings::Get().PowerUps;
	for (const TWeakObjectPtr<AFootballer>& Rival : Ball->GetPlayers())
	{
		// Only the host's word counts for who is flattened, and everybody else on the joiner's side is a puppet.
		if (!Rival.IsValid() || Rival->GetTeam() == GetTeam() || Rival->bPuppet || !PowerUps::Tramples(Size, Rival->Size, Tuning))
		{
			continue;
		}
		const FVector Gap = Rival->GetActorLocation() - GetActorLocation();
		const bool bTouching = Gap.Size2D() < Stats.BodyRadius + Rival->Stats.BodyRadius + Slack
			&& FMath::Abs(Rival->GetFeet().Z - GetFeet().Z) < Stats.BodyHeight;
		if (bTouching && Rival->KnockDown(Gap.GetSafeNormal2D() * Shove + FVector(0.0, 0.0, Lift)))
		{
			OnTrampled.Broadcast(this, Rival.Get());
		}
	}
}

void AFootballer::TickDribble(double DeltaTime)
{
	constexpr double MaxBallHeight = 48.0;
	constexpr double ContestMargin = 45.0;
	constexpr double MovingSpeed = 60.0;

	if (Ball->IsIced())
	{
		// If it froze at the feet of somebody who froze too, it is still theirs when they thaw.
		bDribbling &= Powers.bIced;
		return;
	}
	const FFootballerTuning& Tuning = Stats;
	const FBallState& State = Ball->GetState();
	const double Distance = FVector::Dist2D(State.Position, GetActorLocation());

	const bool bFreshKick = Ball->GetTimeSinceKick() < AfterKick;
	const bool bJustKicked = Ball->GetLastToucher() == this && bFreshKick;

	const bool bTaken = FindOther([&State, &Tuning](const AFootballer& Other)
	{
		return Other.IsPullingBall()
			|| (Other.IsDribbling() && FVector::Dist2D(State.Position, Other.GetActorLocation()) < Tuning.ControlRadius + ContestMargin);
	}) != nullptr;

	// A pass is meant for them, so they can take it at more of a pace.
	const AFootballer* Toucher = Ball->GetLastToucher();
	const double Pace = (State.Velocity - GetVelocity()).Size2D();
	bReceiving = Pace >= Tuning.ControlMaxRelativeSpeed && ((Toucher && IsMateOf(*Toucher)) || (bReceiving && bDribbling));

	// In a trick the ball darts about, but they are the one doing it.
	const bool bRunningAway = !Trick.IsSet() && Pace >= Tuning.ControlMaxRelativeSpeed * (bReceiving ? Tuning.ReceivingScale : 1.f);

	bDribbling = CanAct() && Drill != EDrill::Tackle && !IsAirborne() && !bJustKicked && !bRobbed && !bTaken
		&& Distance < Tuning.ControlRadius
		&& State.Position.Z - Ball->GetSwell() - GetFeet().Z < MaxBallHeight * Size
		&& !bRunningAway;
	if (!bDribbling)
	{
		return;
	}

	if (Trick.IsSet())
	{
		/** The ball has to keep up with quick feet. It closes in at this rate, so it is sent to where they will want it by then. */
		constexpr double QuickFeet = 26.0;

		const FSkillMoment Soon = Skills::At(Trick->Move, Trick->Time + 1.0 / QuickFeet, UJustFootballSettings::Get().Skills, Stats);
		Ball->Dribble(this, GetFeet() + Soon.Ball, Tuning.CloseControlGrip * QuickFeet, DeltaTime, QuickFeet);
		return;
	}

	FVector Direction = GetActorForwardVector();
	if (Intent.bCloseControl)
	{
		Direction = (Intent.AimPoint - GetActorLocation()).GetSafeNormal2D();
	}
	else if (GetVelocity().Size2D() > MovingSpeed)
	{
		Direction = GetVelocity().GetSafeNormal2D();
	}

	const double Grip = Intent.bCloseControl ? Tuning.CloseControlGrip : bSprinting ? Tuning.SprintDribbleGrip : Tuning.DribbleGrip;
	Foot = DribbleFoot::Choose(Foot, Direction, Intent.AimPoint - GetActorLocation());
	Ball->Dribble(this, DribbleFoot::CarrySpot(GetFeet(), Direction, Foot, Tuning), Grip, DeltaTime);
}

void AFootballer::TickAvatar(double DeltaTime)
{
	const FTransform Body = GetActorTransform();
	const FVector Eyes = GetFeet() + FVector(0.0, 0.0, Stats.BodyHeight * 0.8);

	FAvatarMotion Motion;

	// In the model's own scale, so a giant takes giant strides and a tiny player scurries.
	Motion.LocalVelocity = Body.InverseTransformVector(GetVelocity());
	Motion.LocalBall = Body.InverseTransformVectorNoScale(LookingAt.Get(Ball->GetState().Position) - Eyes);
	Motion.bAirborne = IsAirborne();
	Motion.bCrouched = Intent.bCloseControl && !bFrozen;
	if (const TOptional<FChargeReading> Strike = GetStrikeCharge())
	{
		Motion.StrikeCharge = Strike->Power;
	}
	if (const TOptional<FChargeReading> Jump = GetJumpCharge())
	{
		Motion.JumpCharge = Jump->Power;
	}
	Motion.Foot = StrikingFoot();
	Motion.bBackToAim = HasBackToAim();
	Avatar->Animate(Powers.bIced ? 0.0 : DeltaTime, Motion);
}

void AFootballer::ActOut(EAvatarAction Action, double WithFoot)
{
	LastMove = Action;
	LastMoveFoot = WithFoot;
	++Moves;
	Avatar->Play(Action, LastMoveFoot);
}

double AFootballer::StrikingFoot() const
{
	return DribbleFoot::ForStrike(Foot, GetActorForwardVector(), Ball->GetState().Position - GetActorLocation());
}

bool AFootballer::HasBackToAim() const
{
	return TouchSolver::HasBackTo(GetActorForwardVector(), (Intent.AimPoint - Ball->GetState().Position).GetSafeNormal2D());
}
