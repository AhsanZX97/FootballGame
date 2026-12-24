#include "Player/Footballer.h"
#include "Ball/MatchBall.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/DribbleFoot.h"
#include "Player/FootballerAvatar.h"

namespace
{
	constexpr double GravityScale = 1.5;
	constexpr float WalkFriction = 8.f;
	constexpr float WalkBraking = 3600.f;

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
}

AFootballer::AFootballer(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.DoNotCreateDefaultSubobject(ACharacter::MeshComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;
	const float HalfHeight = Tuning.BodyHeight * 0.5f;
	GetCapsuleComponent()->InitCapsuleSize(Tuning.BodyRadius, HalfHeight);

	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->GravityScale = GravityScale;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0, 900.0, 0.0);
	Movement->MaxAcceleration = 4500.f;
	Movement->BrakingDecelerationWalking = WalkBraking;
	Movement->GroundFriction = WalkFriction;
	Movement->AirControl = 0.45f;
	Movement->bCanWalkOffLedges = true;

	Avatar = CreateDefaultSubobject<UFootballerAvatar>(TEXT("Avatar"));
	Avatar->SetupAttachment(GetCapsuleComponent());
	Avatar->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight));
}

void AFootballer::Setup(EFootballTeam InTeam, AMatchBall* InBall)
{
	Team = InTeam;
	Ball = InBall;
	Avatar->Build(Team);
}

void AFootballer::SetFrozen(bool bInFrozen)
{
	bFrozen = bInFrozen;
	if (bFrozen)
	{
		StrikeHeld = FlickHeld = JumpHeld = 0.0;
		Swing.Reset();
		bDribbling = false;
	}
}

void AFootballer::ResetAt(const FVector& Location, const FRotator& Rotation)
{
	Lunge = ELunge::None;
	StumbleLeft = 0.0;
	Stamina = UJustFootballSettings::Get().Footballer.MaxStamina;
	bWinded = false;
	StrikeHeld = FlickHeld = JumpHeld = 0.0;
	Swing.Reset();
	Avatar->Play(EAvatarAction::None);

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetActorLocationAndRotation(Location + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0), Rotation, false, nullptr, ETeleportType::ResetPhysics);
}

void AFootballer::Stumble()
{
	if (Lunge == ELunge::None)
	{
		StumbleLeft = UJustFootballSettings::Get().Footballer.StumbleTime;
		StrikeHeld = FlickHeld = JumpHeld = 0.0;
		Swing.Reset();
		Avatar->Play(EAvatarAction::Stumble);
	}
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

	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;
	FBallBody Body;
	Body.Feet = GetFeet();
	Body.Velocity = GetVelocity();
	Body.Facing = GetActorForwardVector();
	Body.Radius = Tuning.BodyRadius;
	Body.Height = Lunge == ELunge::Slide ? SlidingHeight : Tuning.BodyHeight;
	Body.bLegsClosed = Intent.bCloseControl || Lunge != ELunge::None || IsAirborne();
	return Body;
}

TOptional<FChargeReading> AFootballer::GetStrikeCharge() const
{
	const double Held = FMath::Max(StrikeHeld, FlickHeld);
	return Held > 0.0 ? ChargeMeter::Read(Held, UJustFootballSettings::Get().StrikeCharge) : TOptional<FChargeReading>();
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
	StumbleLeft = FMath::Max(0.0, StumbleLeft - DeltaTime);

	TickStamina(DeltaTime);
	TickMovement(DeltaTime);
	TickJump(DeltaTime);
	TickSwing(DeltaTime);
	TickLunge(DeltaTime);
	TickDribble(DeltaTime);
	TickAvatar(DeltaTime);
}

void AFootballer::TickStamina(double DeltaTime)
{
	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;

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

	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;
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
	Movement->bOrientRotationToMovement = !Intent.bCloseControl && !IsAirborne() && Lunge == ELunge::None;

	if (bFrozen || Lunge != ELunge::None)
	{
		return;
	}
	AddMovementInput(FVector(Intent.Move, 0.0));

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
	const FFootballerTuning& Tuning = Settings.Footballer;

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

void AFootballer::TickSwing(double DeltaTime)
{
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();

	if (const TOptional<FChargeReading> Strike = TickCharge(Intent.bStrikeHeld, DeltaTime, StrikeHeld, Settings.StrikeCharge))
	{
		Swing = FSwing{*Strike, Settings.Footballer.SwingWindow, false};
	}
	if (const TOptional<FChargeReading> Flick = TickCharge(Intent.bFlickHeld, DeltaTime, FlickHeld, Settings.StrikeCharge))
	{
		Swing = FSwing{*Flick, Settings.Footballer.SwingWindow, true};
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

	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;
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

	if (!Rival.IsValid() || Ball->GetLastToucher() != Rival.Get() || !Rival->IsDribbling())
	{
		return false;
	}
	const FVector Flat(1.0, 1.0, 0.0);
	const double Gap = FMath::PointDistToSegment(Rival->GetActorLocation() * Flat, GetActorLocation() * Flat, Ball->GetState().Position * Flat);
	return Gap < UJustFootballSettings::Get().Footballer.BodyRadius * ShieldScale;
}

void AFootballer::PlayBall(const FSwing& InSwing)
{
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();

	FTouchContext Context;
	Context.Ball = Ball->GetState();
	Context.AimPoint = Intent.AimPoint;
	Context.Facing = GetActorForwardVector();
	Context.Move = Intent.Move;
	Context.BallHeight = Context.Ball.Position.Z - GetFeet().Z;
	Context.bAirborne = IsAirborne();
	Context.Charge = InSwing.Charge;
	Context.StyleChain = StyleChain;

	const FTouchResult Touch = InSwing.bFlick
		? TouchSolver::Flick(Context, Settings.Touch, Settings.Ball)
		: TouchSolver::Strike(Context, Settings.Touch, Settings.Ball);

	if (Touch.Kind != ETouchKind::BicycleKick)
	{
		const FVector ToTarget = Intent.AimPoint - Context.Ball.Position;
		if (!ToTarget.IsNearlyZero(1.0))
		{
			SetActorRotation(FRotator(0.0, ToTarget.Rotation().Yaw, 0.0));
		}
	}
	ActOut(ActionFor(Touch.Kind));
	bDribbling = false;
	Ball->Strike(this, Touch);
}

void AFootballer::TickLunge(double DeltaTime)
{
	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;

	const bool bPressed = Intent.bLungeHeld && !bLungeWasHeld;
	bLungeWasHeld = Intent.bLungeHeld;
	if (bPressed && CanAct() && !IsAirborne())
	{
		StartLunge();
	}

	// Walking friction would shorten the slide, and by more at low frame rates.
	const bool bSliding = Lunge == ELunge::Slide && LungeTime < Tuning.SlideTime;
	GetCharacterMovement()->GroundFriction = bSliding ? 0.f : WalkFriction;
	GetCharacterMovement()->BrakingDecelerationWalking = bSliding ? 0.f : WalkBraking;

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
		if (!bLungeTouched && FVector::Dist(Ball->GetState().Position, GetActorLocation()) < Reach)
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

	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;
	const FBallState& State = Ball->GetState();

	// Low ball: slide for it. High or hammered ball: dive for it.
	const bool bDive = State.Position.Z > HighBall || (State.Velocity.Size() > FastBall && Ball->GetLastToucher() != this);
	Lunge = bDive ? ELunge::Dive : ELunge::Slide;
	LungeTime = 0.0;
	bLungeTouched = false;
	bDribbling = false;
	StrikeHeld = FlickHeld = JumpHeld = 0.0;
	Swing.Reset();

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

	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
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
		BallPhysics::Advance(Future, Slice, Settings.Ball, Settings.Arena);
	}
	return Best;
}

void AFootballer::PlayLungeTouch()
{
	constexpr double TackleSpeed = 1250.0;
	constexpr double TackleLift = 160.0;
	constexpr double ParrySpeed = 950.0;
	constexpr double ParryLift = 430.0;
	constexpr double TackleRange = 170.0;

	bLungeTouched = true;
	const bool bSlide = Lunge == ELunge::Slide;
	const FVector BallAt = Ball->GetState().Position;

	FVector Away = (Intent.AimPoint - BallAt).GetSafeNormal2D();
	const FVector Upfield(Football::AttackSign(Team), 0.0, 0.0);
	if (Away.IsNearlyZero() || (!bSlide && FVector::DotProduct(Away, Upfield) < 0.0))
	{
		// Never parry a shot into your own net.
		Away = Upfield;
	}

	const bool bWonFromRival = bSlide && Rival.IsValid() && Ball->GetLastToucher() == Rival.Get()
		&& FVector::Dist2D(Rival->GetActorLocation(), BallAt) < TackleRange;

	FTouchResult Touch;
	Touch.Kind = bSlide ? ETouchKind::Slide : ETouchKind::Save;
	Touch.Velocity = Away * (bSlide ? TackleSpeed : ParrySpeed) + FVector(0.0, 0.0, bSlide ? TackleLift : ParryLift);
	Ball->Strike(this, Touch);

	if (bWonFromRival)
	{
		Rival->Stumble();
	}
}

void AFootballer::TickDribble(double DeltaTime)
{
	constexpr double MaxBallHeight = 48.0;
	constexpr double AfterKick = 0.28;
	constexpr double ContestMargin = 45.0;
	constexpr double MovingSpeed = 60.0;

	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;
	const FBallState& State = Ball->GetState();
	const double Distance = FVector::Dist2D(State.Position, GetActorLocation());

	const bool bJustKicked = Ball->GetLastToucher() == this && Ball->GetTimeSinceKick() < AfterKick;
	const bool bRivalHasIt = Rival.IsValid() && Rival->IsDribbling()
		&& FVector::Dist2D(State.Position, Rival->GetActorLocation()) < Tuning.ControlRadius + ContestMargin;

	bDribbling = CanAct() && !IsAirborne() && !bJustKicked && !bRivalHasIt
		&& Distance < Tuning.ControlRadius
		&& State.Position.Z - GetFeet().Z < MaxBallHeight
		&& (State.Velocity - GetVelocity()).Size2D() < Tuning.ControlMaxRelativeSpeed;
	if (!bDribbling)
	{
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
	const FVector Eyes = GetFeet() + FVector(0.0, 0.0, UJustFootballSettings::Get().Footballer.BodyHeight * 0.8);

	FAvatarMotion Motion;
	Motion.LocalVelocity = Body.InverseTransformVectorNoScale(GetVelocity());
	Motion.LocalBall = Body.InverseTransformVectorNoScale(Ball->GetState().Position - Eyes);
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
	Avatar->Animate(DeltaTime, Motion);
}

void AFootballer::ActOut(EAvatarAction Action)
{
	Avatar->Play(Action, StrikingFoot());
}

double AFootballer::StrikingFoot() const
{
	return DribbleFoot::ForStrike(Foot, GetActorForwardVector(), Ball->GetState().Position - GetActorLocation());
}

bool AFootballer::HasBackToAim() const
{
	return TouchSolver::HasBackTo(GetActorForwardVector(), (Intent.AimPoint - Ball->GetState().Position).GetSafeNormal2D());
}
