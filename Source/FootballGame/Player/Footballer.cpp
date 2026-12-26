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

void AFootballer::Setup(EFootballTeam InTeam, AMatchBall* InBall, const FAppearance& Look)
{
	Team = InTeam;
	Ball = InBall;
	Avatar->Build(Look);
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
	bPullingBall = false;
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
	Snapshot.bAirborne = IsAirborne();
	Snapshot.bStumbling = StumbleLeft > 0.0;
	Snapshot.bDribbling = bDribbling;
	Snapshot.bBallSafe = IsBallSafe();
	Snapshot.bPullingBall = bPullingBall;
	Snapshot.bCloseControl = Intent.bCloseControl;
	Snapshot.Move = static_cast<uint8>(LastMove);
	Snapshot.Moves = Moves;
	Snapshot.bRightFoot = LastMoveFoot > 0.0;
	Snapshot.Blows = Blows;
	Snapshot.Launch = LastLaunch;
	Snapshot.StumbleTime = LastStumble;
	return Snapshot;
}

void AFootballer::BecomePuppet()
{
	bPuppet = true;
	GetCharacterMovement()->SetComponentTickEnabled(false);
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

	if (Blows != Snapshot.Blows)
	{
		Blows = Snapshot.Blows;
		Avatar->Play(EAvatarAction::Stumble);
		if (!Snapshot.Launch.IsZero())
		{
			Avatar->Tumble(FVector::DotProduct(Snapshot.Launch, GetActorForwardVector()) >= 0.0);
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
}

void AFootballer::TakeBlows(const FFootballerSnapshot& Snapshot)
{
	if (Blows == Snapshot.Blows)
	{
		return;
	}
	KnockdownRespite = 0.0;
	Snapshot.Launch.IsZero() ? Stumble(Snapshot.StumbleTime) : static_cast<void>(KnockDown(Snapshot.Launch));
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

void AFootballer::Stumble(double Seconds)
{
	if (Lunge == ELunge::None && !bPuppet)
	{
		++Blows;
		LastLaunch = FVector::ZeroVector;
		StumbleLeft = LastStumble = Seconds;
		DropEverything();
		Avatar->Play(EAvatarAction::Stumble);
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
	const FPowerUpTuning& Tuning = UJustFootballSettings::Get().PowerUps;
	Lunge = ELunge::None;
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
	// Only the host's word counts for who is fooled, and the joiner's rival is a puppet.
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

	TickPowers(DeltaTime);
	TickStamina(DeltaTime);
	TickMovement(DeltaTime);
	TickJump(DeltaTime);
	TickSkill(DeltaTime);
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
	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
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

	if (bFrozen || Lunge != ELunge::None || Trick.IsSet() || Powers.bIced)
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
	if (Rival.IsValid())
	{
		Context.Rival = Rival->GetFeet();
		Context.Clearance = Stats.BodyRadius + Rival->Stats.BodyRadius + Elbows;
	}
	const bool bFollowsOn = Trick.IsSet();
	Trick = FTrick{Skills::Begin(Skill, Context, UJustFootballSettings::Get().Skills), 0.0, bFollowsOn};
	Trick->bWatched = IsRivalWatching(Trick->Move.Front);
	if (Skill == ESkill::FakeShot)
	{
		StrikeHeld = 0.0;
		bStrikeSpent = true;
	}
	UE_LOG(LogJustFootball, Verbose, TEXT("%s does %s at %s"), *UEnum::GetValueAsString(Team), *UEnum::GetValueAsString(Skill), *GetFeet().ToCompactString());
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
	if (!Rival.IsValid() || !Trick->bWatched)
	{
		return;
	}
	const ESkill Skill = Trick->Move.Skill;
	const bool bClose = FVector::Dist2D(Rival->GetActorLocation(), GetActorLocation()) < Skills::FoolRange(Skill, UJustFootballSettings::Get().Skills);
	if (bClose && Rival->FallFor(Skill))
	{
		Ball->SlipPast(Rival.Get());
		OnFooled.Broadcast(this, Rival.Get(), Skill);
	}
}

bool AFootballer::IsRivalWatching(const FVector& Front) const
{
	/** As the cosine of the angle off dead ahead. */
	constexpr double Behind = -0.2;

	return Rival.IsValid() && FVector::DotProduct((Rival->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), Front) > Behind;
}

double AFootballer::FindOpenSide() const
{
	/** Fraction of the way out to the side wall before it matters which side of somebody they go. */
	constexpr double NearWall = 0.5;

	const double Out = GetActorLocation().Y / UJustFootballSettings::Get().Arena.HalfWidth;
	const FVector2D Heading = GetHeading();
	const FVector Way = Heading.IsNearlyZero() ? GetActorForwardVector() : FVector(Heading, 0.0);
	if (FMath::Abs(Out) < NearWall || FMath::IsNearlyZero(Way.X))
	{
		return Foot;
	}
	return FMath::Sign(-Out * Way.X);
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
	bStrikeSpent &= Intent.bStrikeHeld;
	if (const TOptional<FChargeReading> Strike = TickCharge(Intent.bStrikeHeld && !bStrikeSpent, DeltaTime, StrikeHeld, GetStrikeTuning()))
	{
		Swing = FSwing{*Strike, Stats.SwingWindow, false};
	}
	if (const TOptional<FChargeReading> Flick = TickCharge(Intent.Skill == ESkill::Flick, DeltaTime, FlickHeld, Settings.StrikeCharge))
	{
		Swing = FSwing{*Flick, Stats.SwingWindow, true};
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
	if (Swing->TimeLeft <= 0.0)
	{
		ActOut(Swing->bFlick ? EAvatarAction::Flick : !IsAirborne() ? EAvatarAction::Kick : HasBackToAim() ? EAvatarAction::BicycleKick : EAvatarAction::Volley);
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

bool AFootballer::IsBallShielded() const
{
	constexpr double ShieldScale = 0.8;
	constexpr double ThawTime = 0.5;

	if (!Rival.IsValid() || !Rival->IsDribbling())
	{
		return false;
	}
	if (Rival->IsBallSafe())
	{
		return true;
	}
	if (GetWorld()->GetTimeSeconds() - Rival->ThawedAt < ThawTime)
	{
		// Whoever froze them had all the time in the world to line this up, so it takes a tackle.
		return true;
	}
	if (Ball->GetLastToucher() != Rival.Get())
	{
		return false;
	}
	const FVector Flat(1.0, 1.0, 0.0);
	const double Gap = FMath::PointDistToSegment(Rival->GetActorLocation() * Flat, GetActorLocation() * Flat, Ball->GetState().Position * Flat);
	return Gap < Rival->Stats.BodyRadius * ShieldScale;
}

void AFootballer::PlayBall(const FSwing& InSwing)
{
	FTouchContext Context;
	Context.Ball = Ball->GetState();
	Context.AimPoint = Intent.AimPoint;
	Context.Facing = GetActorForwardVector();
	Context.Move = Intent.Move;
	Context.BallHeight = Context.Ball.Position.Z - Ball->GetSwell() - GetFeet().Z;
	Context.bAirborne = IsAirborne();
	Context.Charge = InSwing.Charge;
	Context.StyleChain = StyleChain;
	Context.bFire = Powers.bFire;

	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	const FTouchTuning TouchTuning = Powers.Apply(bEasy ? Settings.Easy.Apply(Settings.Touch) : Settings.Touch);
	const FTouchResult Touch = InSwing.bFlick
		? TouchSolver::Flick(Context, TouchTuning, Ball->GetTuning())
		: TouchSolver::Strike(Context, TouchTuning, Ball->GetTuning());

	if (Touch.Kind != ETouchKind::BicycleKick)
	{
		const FVector ToTarget = Intent.AimPoint - Context.Ball.Position;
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
	Ball->Strike(this, Touch);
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
	const bool bGliding = Trick.IsSet() || (Lunge == ELunge::Slide && LungeTime < Tuning.SlideTime);
	GetCharacterMovement()->GroundFriction = bGliding ? 0.f : WalkFriction;
	GetCharacterMovement()->BrakingDecelerationWalking = bGliding ? 0.f : WalkBraking;

	if (Lunge == ELunge::None)
	{
		return;
	}

	const bool bSlide = Lunge == ELunge::Slide;
	const double ActiveTime = bSlide ? Tuning.SlideTime : Tuning.DiveTime;
	LungeTime += DeltaTime;

	if (LungeTime < ActiveTime)
	{
		if (bSlide)
		{
			const double Fade = 1.0 - 0.5 * LungeTime / ActiveTime;
			GetCharacterMovement()->Velocity = LungeDirection * Tuning.SlideSpeed * Fade;
		}
		const double Reach = bSlide ? Tuning.SlideReach : Tuning.SaveReach;
		const bool bCanWinIt = !Ball->IsIced() && !(Rival.IsValid() && Rival->IsBallSafe());
		if (!bLungeTouched && bCanWinIt && FVector::Dist(Ball->GetState().Position, GetActorLocation()) < Reach)
		{
			PlayLungeTouch();
		}
	}
	else if (LungeTime > ActiveTime + LungeRecovery)
	{
		Lunge = ELunge::None;
	}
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
	const bool bHammered = State.Velocity.Size() > FastBall && Ball->GetLastToucher() != this && !(Rival.IsValid() && Rival->IsDribbling());
	const bool bDive = State.Position.Z - Ball->GetSwell() > HighBall * Size || bHammered;
	Lunge = bDive ? ELunge::Dive : ELunge::Slide;
	LungeTime = 0.0;
	bLungeTouched = false;
	DropEverything();

	LungeRecovery = Stamina >= Tuning.LungeCost ? Tuning.LungeRecovery : Tuning.ExhaustedRecovery;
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

	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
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
	constexpr double ParrySpeed = 950.0;
	constexpr double ParryLift = 430.0;
	constexpr double TackleRange = 170.0;

	bLungeTouched = true;
	const bool bSlide = Lunge == ELunge::Slide;
	const FVector BallAt = Ball->GetState().Position;
	if (!bSlide)
	{
		FVector Away = (Intent.AimPoint - BallAt).GetSafeNormal2D();
		const FVector Upfield(Football::AttackSign(Team), 0.0, 0.0);
		if (Away.IsNearlyZero() || FVector::DotProduct(Away, Upfield) < 0.0)
		{
			// Never parry a shot into your own net.
			Away = Upfield;
		}
		FTouchResult Parry;
		Parry.Kind = ETouchKind::Save;
		Parry.Velocity = Away * ParrySpeed + FVector(0.0, 0.0, ParryLift);
		Ball->Strike(this, Parry);
		return;
	}

	// A ball they are running with is theirs, even if it has just brushed somebody's shins.
	const bool bWonFromRival = Rival.IsValid() && (Rival->IsDribbling() || Ball->GetLastToucher() == Rival.Get())
		&& FVector::Dist2D(Rival->GetActorLocation(), BallAt) < TackleRange * Rival->Size;

	FTouchContext Context;
	Context.Ball = Ball->GetState();
	Context.AimPoint = Intent.AimPoint;
	Context.Facing = LungeDirection;
	Ball->Strike(this, TouchSolver::Tackle(Context, UJustFootballSettings::Get().Touch, Ball->GetTuning()));
	if (bWonFromRival)
	{
		// Out from under them. Off their legs, it would be carried along with them.
		Ball->SlipPast(Rival.Get());
		Rival->Stumble(Stats.TackledTime);
	}
}

void AFootballer::TickMagnet(double DeltaTime)
{
	/** A ball they have just kicked is let go for this long. */
	constexpr double LetGo = 1.2;

	const FPowerUpTuning& Tuning = UJustFootballSettings::Get().PowerUps;
	const double Distance = FVector::Dist2D(Ball->GetState().Position, GetActorLocation());
	const bool bOwnKick = Ball->GetLastToucher() == this && Ball->GetTimeSinceKick() < LetGo;
	const bool bRivalHasIt = Rival.IsValid() && Rival->IsDribbling();

	bPullingBall = Powers.bMagnet && !Ball->IsIced() && CanAct() && !bDribbling && !bOwnKick && Distance < (bRivalHasIt ? Tuning.MagnetStealRange : Tuning.MagnetRange);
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

	// Only the host's word counts for who is flattened, and the joiner's rival is a puppet.
	if (bFrozen || Powers.bIced || !Rival.IsValid() || Rival->bPuppet || !PowerUps::Tramples(Size, Rival->Size, UJustFootballSettings::Get().PowerUps))
	{
		return;
	}
	const FVector Gap = Rival->GetActorLocation() - GetActorLocation();
	const bool bTouching = Gap.Size2D() < Stats.BodyRadius + Rival->Stats.BodyRadius + Slack
		&& FMath::Abs(Rival->GetFeet().Z - GetFeet().Z) < Stats.BodyHeight;
	if (bTouching && Rival->KnockDown(Gap.GetSafeNormal2D() * Shove + FVector(0.0, 0.0, Lift)))
	{
		OnTrampled.Broadcast(this, Rival.Get());
	}
}

void AFootballer::TickDribble(double DeltaTime)
{
	constexpr double MaxBallHeight = 48.0;
	constexpr double AfterKick = 0.28;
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

	const bool bJustKicked = Ball->GetLastToucher() == this && Ball->GetTimeSinceKick() < AfterKick;
	const bool bRivalHasIt = Rival.IsValid() && Rival->IsDribbling()
		&& FVector::Dist2D(State.Position, Rival->GetActorLocation()) < Tuning.ControlRadius + ContestMargin;

	const bool bPulledAway = Rival.IsValid() && Rival->IsPullingBall();

	// In a trick the ball darts about, but they are the one doing it.
	const bool bRunningAway = !Trick.IsSet() && (State.Velocity - GetVelocity()).Size2D() >= Tuning.ControlMaxRelativeSpeed;

	bDribbling = CanAct() && !IsAirborne() && !bJustKicked && !bRivalHasIt && !bPulledAway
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
