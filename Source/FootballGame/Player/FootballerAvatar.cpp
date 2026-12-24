#include "Player/FootballerAvatar.h"
#include "Animation/AnimSequence.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/DribbleFoot.h"
#include "Player/FootballerAnimInstance.h"
#include "Player/Gait.h"

namespace
{
	/** Below this speed the player counts as standing still. */
	constexpr double MovingSpeed = 220.0;

	/** The model was made facing +Y. */
	const FRotator Upright(0.0, -90.0, 0.0);

	/** The paint for each part of the model, by material slot. */
	UMaterialInterface* PaintFor(FName Slot, EFootballTeam Team, UObject* Outer)
	{
		const bool bHome = Team == EFootballTeam::Home;
		const FLinearColor Shirt = FootballLook::TeamColour(Team);
		const FLinearColor White(0.95f, 0.95f, 0.97f);

		if (Slot == "Skin") return FootballLook::Cloth(Outer, bHome ? FLinearColor(0.88f, 0.46f, 0.33f) : FLinearColor(0.36f, 0.17f, 0.09f), 0.6f);
		if (Slot == "Shirt") return FootballLook::Cloth(Outer, Shirt, 0.8f, Shirt * 0.62f);
		if (Slot == "Shorts") return FootballLook::Cloth(Outer, bHome ? White : FLinearColor(0.05f, 0.05f, 0.07f), 0.8f);
		if (Slot == "Socks") return FootballLook::Cloth(Outer, Shirt, 0.85f);
		if (Slot == "Boots") return FootballLook::Cloth(Outer, bHome ? FLinearColor(1.0f, 0.75f, 0.05f) : FLinearColor(0.05f, 0.90f, 0.75f), 0.35f);
		if (Slot == "Soles") return FootballLook::Cloth(Outer, bHome ? FLinearColor(0.05f, 0.05f, 0.07f) : White, 0.6f);
		if (Slot == "Hair") return FootballLook::Cloth(Outer, bHome ? FLinearColor(0.10f, 0.045f, 0.02f) : FLinearColor(0.95f, 0.70f, 0.22f), 0.7f);
		if (Slot == "Eyes") return FootballLook::Cloth(Outer, FLinearColor(0.012f, 0.010f, 0.015f), 0.5f);
		if (Slot == "Mouth") return FootballLook::Cloth(Outer, FLinearColor(0.22f, 0.03f, 0.03f), 0.7f);
		return FootballLook::Cloth(Outer, White, 0.8f);
	}

	/** Moves that only need the first part of the clip when the player is already running on. */
	bool CanRunOutOf(EAvatarAction Action)
	{
		return Action == EAvatarAction::Kick || Action == EAvatarAction::Pass || Action == EAvatarAction::Flick;
	}

	void Ease(double& Value, double Target, double DeltaTime, double Rate)
	{
		Value = FMath::FInterpTo(Value, Target, DeltaTime, Rate);
	}
}

UFootballerAvatar::UFootballerAvatar()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	SetRelativeRotation(Upright);
}

void UFootballerAvatar::Build(EFootballTeam Team)
{
	SetSkeletalMesh(FootballerClips::LoadBody(Team));
	for (const FName Slot : GetMaterialSlotNames())
	{
		SetMaterialByName(Slot, PaintFor(Slot, Team, this));
	}

	for (const FName Clip : FootballerClips::Stances())
	{
		Clips.Add(Clip, FootballerClips::Load(Clip));
	}
	for (uint8 Action = static_cast<uint8>(EAvatarAction::Kick); Action <= static_cast<uint8>(EAvatarAction::Despair); ++Action)
	{
		for (const double Foot : {DribbleFoot::Left, DribbleFoot::Right})
		{
			const FName Clip = FootballerClips::ForAction(static_cast<EAvatarAction>(Action), Foot);
			Clips.Add(Clip, FootballerClips::Load(Clip));
		}
	}

	SetAnimInstanceClass(UFootballerAnimInstance::StaticClass());
	Pose = Cast<UFootballerAnimInstance>(GetAnimInstance());

	// So that a frame is posed from this frame's movement, not the last one's.
	AddTickPrerequisiteActor(GetOwner());
}

void UFootballerAvatar::Play(EAvatarAction NewAction, double Foot)
{
	Previous = NewAction == EAvatarAction::None ? FMove() : Current;
	Current = FMove();
	Current.Action = NewAction;
	Current.Clip = Find(FootballerClips::ForAction(NewAction, Foot));
}

void UFootballerAvatar::Animate(double DeltaTime, const FAvatarMotion& Motion)
{
	if (!Pose)
	{
		return;
	}
	Clock += DeltaTime;
	Pose->Layers.Reset();
	AddRunning(DeltaTime, Motion.LocalVelocity);
	AddStances(DeltaTime, Motion);
	AddMoves(DeltaTime);
	TurnHead(DeltaTime, Motion.LocalBall);
	MakeFaces(DeltaTime, Motion);
	Contort(DeltaTime);
}

void UFootballerAvatar::Tumble(bool bForwards)
{
	SinceTumble = 0.0;
	TumbleSign = bForwards ? -1.0 : 1.0;
}

void UFootballerAvatar::Contort(double DeltaTime)
{
	constexpr double JiggleSize = 0.3;
	constexpr double JiggleRate = 26.0;
	constexpr double JiggleFade = 4.5;
	constexpr double TumbleTime = 0.62;

	SinceJiggle += DeltaTime;
	SinceTumble += DeltaTime;

	const double Stretch = JiggleSize * FMath::Sin(SinceJiggle * JiggleRate) * FMath::Exp(-SinceJiggle * JiggleFade);
	SetRelativeScale3D(FVector(1.0 - Stretch * 0.5, 1.0 - Stretch * 0.5, 1.0 + Stretch));

	// Round the middle of the body rather than the feet.
	const double Turned = 360.0 * TumbleSign * FMath::SmoothStep(0.0, TumbleTime, SinceTumble);
	const FQuat Spin = FRotator(Turned, 0.0, 0.0).Quaternion();
	const FVector Feet(0.0, 0.0, -UJustFootballSettings::Get().Footballer.BodyHeight * 0.5);
	SetRelativeLocationAndRotation(Spin.RotateVector(Feet), Spin * Upright.Quaternion());
}

const UAnimSequence* UFootballerAvatar::Find(FName Clip) const
{
	const TObjectPtr<UAnimSequence>* Found = Clips.Find(Clip);
	return Found ? Found->Get() : nullptr;
}

void UFootballerAvatar::Lay(FName Clip, double Time, double Weight, bool bUpperBodyOnly)
{
	const UAnimSequence* Sequence = Find(Clip);
	if (Sequence && Weight > UE_KINDA_SMALL_NUMBER)
	{
		Pose->Layers.Add({Sequence, Time, FMath::Min(Weight, 1.0), bUpperBodyOnly});
	}
}

void UFootballerAvatar::LayStance(FName Clip, double Weight)
{
	if (const UAnimSequence* Sequence = Find(Clip))
	{
		const double Time = FMath::Fmod(Clock, static_cast<double>(Sequence->GetPlayLength()));
		Lay(Clip, Time, Weight, true);
		Lay(Clip, Time, Weight * Standing);
	}
}

void UFootballerAvatar::AddRunning(double DeltaTime, const FVector& LocalVelocity)
{
	constexpr double TurnRate = 14.0;

	Velocity = FMath::VInterpTo(Velocity, FVector(LocalVelocity.X, LocalVelocity.Y, 0.0), DeltaTime, TurnRate);
	Standing = 1.0 - FMath::SmoothStep(MovingSpeed * 0.3, MovingSpeed, Velocity.Size());

	const FGaitBlend Mix = Gait::Blend(Velocity);
	Stride = FMath::Frac(Stride + Mix.Cadence * DeltaTime);

	const double IdleLength = Find("Idle") ? Find("Idle")->GetPlayLength() : 1.0;
	Lay("Idle", FMath::Fmod(Clock, IdleLength), 1.0);

	// Each layer covers what is beneath it, so a share of the whole becomes a share of what has been laid so far.
	double Laid = Mix.Idle;
	const auto Step = [this, &Laid](FName Clip, double Share)
	{
		Laid += Share;
		if (const UAnimSequence* Sequence = Find(Clip))
		{
			Lay(Clip, Stride * Sequence->GetPlayLength(), Laid > 0.0 ? Share / Laid : 0.0);
		}
	};
	Step("Walk_Fwd", Mix.Walk * Mix.Forward);
	Step("Walk_Bwd", Mix.Walk * Mix.Back);
	Step("Walk_Left", Mix.Walk * Mix.Left);
	Step("Walk_Right", Mix.Walk * Mix.Right);
	Step("Jog_Fwd", Mix.Jog * Mix.Forward);
	Step("Sprint", Mix.Sprint * Mix.Forward);
	Step("Jog_Bwd", (Mix.Jog + Mix.Sprint) * Mix.Back);
	Step("Jog_Left", (Mix.Jog + Mix.Sprint) * Mix.Left);
	Step("Jog_Right", (Mix.Jog + Mix.Sprint) * Mix.Right);
}

void UFootballerAvatar::AddStances(double DeltaTime, const FAvatarMotion& Motion)
{
	constexpr double BodyRate = 14.0;
	constexpr double SwingRate = 18.0;

	/** Rising this fast is all "rise", falling this fast is all "fall". */
	constexpr double RisingSpeed = 250.0;

	Ease(Crouch, Motion.bCrouched ? 1.0 : 0.0, DeltaTime, BodyRate);
	Ease(InAir, Motion.bAirborne ? 1.0 : 0.0, DeltaTime, SwingRate);
	Ease(Coil, Motion.JumpCharge.IsSet() ? 0.35 + 0.65 * *Motion.JumpCharge : 0.0, DeltaTime, SwingRate);
	Ease(WindUp, Motion.StrikeCharge.IsSet() ? 0.4 + 0.6 * *Motion.StrikeCharge : 0.0, DeltaTime, SwingRate);
	if (Motion.StrikeCharge.IsSet())
	{
		StrikeFoot = WindUp < 0.1 ? Motion.Foot : StrikeFoot;
		bOverhead = Motion.bAirborne && Motion.bBackToAim;
	}
	SinceLanding = bWasAirborne && !Motion.bAirborne ? 0.0 : SinceLanding + DeltaTime;
	bWasAirborne = Motion.bAirborne;

	LayStance("Guard", Crouch);
	if (const UAnimSequence* Landing = Find("Land"); Landing && SinceLanding < Landing->GetPlayLength())
	{
		const double Fade = 1.0 - FMath::SmoothStep(0.5, 1.0, SinceLanding / Landing->GetPlayLength());
		Lay("Land", SinceLanding, Fade * FMath::Lerp(0.35, 1.0, Standing));
	}
	LayStance("JumpCharge", Coil);

	const double Rising = FMath::SmoothStep(-RisingSpeed, RisingSpeed, Motion.LocalVelocity.Z);
	Lay("Fall", FMath::Fmod(Clock, 0.5), InAir);
	Lay("Rise", FMath::Fmod(Clock, 1.0), InAir * Rising);

	const bool bLeft = StrikeFoot == DribbleFoot::Left;
	if (bOverhead)
	{
		Lay(bLeft ? "Overhead_L" : "Overhead_R", FMath::Fmod(Clock, 1.0), WindUp);
	}
	else
	{
		LayStance(bLeft ? "WindUp_L" : "WindUp_R", WindUp);
	}
}

void UFootballerAvatar::AddMoves(double DeltaTime)
{
	/** Quick enough that the boot is through the ball as it leaves. */
	constexpr double FadeIn = 0.04;
	constexpr double FadeOut = 0.14;
	constexpr double RunOnAfter = 0.24;

	if (Previous.Clip)
	{
		Previous.Time += DeltaTime;
		Previous.Weight -= DeltaTime / FadeOut;
		if (Previous.Weight <= 0.0)
		{
			Previous = FMove();
		}
		else
		{
			Pose->Layers.Add({Previous.Clip, FMath::Min(Previous.Time, static_cast<double>(Previous.Clip->GetPlayLength())), Previous.Weight});
		}
	}

	if (!Current.Clip)
	{
		return;
	}
	Current.Time += DeltaTime;
	Current.Weight = FMath::Min(1.0, Current.Weight + DeltaTime / FadeIn);
	Pose->Layers.Add({Current.Clip, FMath::Min(Current.Time, static_cast<double>(Current.Clip->GetPlayLength())), Current.Weight});

	const bool bRunOn = CanRunOutOf(Current.Action) && Standing < 0.5;
	if (Current.Time >= (bRunOn ? RunOnAfter : Current.Clip->GetPlayLength() - FadeOut))
	{
		Previous = Current;
		Current = FMove();
	}
}

void UFootballerAvatar::TurnHead(double DeltaTime, const FVector& LocalBall)
{
	constexpr double LookRate = 10.0;

	// Moves have their own idea of where the head goes.
	const bool bFree = !Current.Clip || CanRunOutOf(Current.Action);
	Look = FMath::RInterpTo(Look, bFree ? Gait::LookAt(LocalBall) * (1.0 - InAir * WindUp) : FRotator::ZeroRotator, DeltaTime, LookRate);

	const FQuat Turned = GetRelativeRotation().Quaternion();
	Pose->Look = Turned.Inverse() * Look.Quaternion() * Turned;
}

void UFootballerAvatar::MakeFaces(double DeltaTime, const FAvatarMotion& Motion)
{
	constexpr double BlinkTime = 0.13;
	constexpr double FaceRate = 16.0;

	const bool bHappy = Current.Action == EAvatarAction::Celebrate;
	const bool bSad = Current.Action == EAvatarAction::Despair || Current.Action == EAvatarAction::Stumble;
	const bool bStraining = Current.Action == EAvatarAction::Dive || Current.Action == EAvatarAction::BicycleKick;
	const double Effort = FMath::Max(Motion.StrikeCharge.Get(0.0), Motion.JumpCharge.Get(0.0));

	const auto Pull = [this, DeltaTime](FName Shape, double Target)
	{
		double& Value = Face.FindOrAdd(Shape);
		Ease(Value, Target, DeltaTime, FaceRate);
		SetMorphTarget(Shape, Value);
	};
	Pull("Happy", bHappy ? 1.0 : 0.0);
	Pull("Shout", bHappy ? 1.0 : bStraining ? 0.6 : 0.0);
	Pull("Frown", bSad ? 1.0 : 0.0);
	Pull("Focus", bHappy || bSad ? 0.0 : Effort);

	if (Clock > NextBlink + BlinkTime)
	{
		NextBlink = Clock + FMath::FRandRange(1.5, 4.5);
	}
	SetMorphTarget("Blink", Clock > NextBlink && !bHappy ? 1.f : 0.f);
}
