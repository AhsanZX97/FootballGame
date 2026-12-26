#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Core/JustFootballSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Locker/Wardrobe.h"
#include "Misc/AutomationTest.h"
#include "Player/DribbleFoot.h"
#include "Player/FootballerClips.h"
#include "Player/Gait.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FGaitSpec, "JustFootball.Gait",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	const FFootballerTuning Tuning;

	static double Stride(const FGaitBlend& Mix)
	{
		return Mix.Walk * Gait::WalkStride + Mix.Jog * Gait::JogStride + Mix.Sprint * Gait::SprintStride;
	}
END_DEFINE_SPEC(FGaitSpec)

void FGaitSpec::Define()
{
	It("stands still when not moving", [this]()
	{
		const FGaitBlend Mix = Gait::Blend(FVector::ZeroVector);
		TestEqual("idle", Mix.Idle, 1.0);
		TestEqual("cadence", Mix.Cadence, 0.0);
	});

	It("always mixes to a whole pose, whatever the speed and direction", [this]()
	{
		for (double Speed = 0.0; Speed <= 1400.0; Speed += 70.0)
		{
			for (double Yaw = -180.0; Yaw <= 180.0; Yaw += 15.0)
			{
				const FGaitBlend Mix = Gait::Blend(FRotator(0, Yaw, 0).Vector() * Speed);
				TestNearlyEqual("paces", Mix.Idle + Mix.Walk + Mix.Jog + Mix.Sprint, 1.0, 1e-6);
				TestNearlyEqual("directions", Mix.Forward + Mix.Back + Mix.Left + Mix.Right, 1.0, 1e-6);
				TestTrue("nothing is negative", FMath::Min3(Mix.Idle, Mix.Walk, Mix.Jog) >= 0.0 && FMath::Min(Mix.Sprint, FMath::Min3(Mix.Forward, Mix.Back, FMath::Min(Mix.Left, Mix.Right))) >= 0.0);
			}
		}
	});

	It("jogs at jogging speed and sprints at sprinting speed", [this]()
	{
		TestTrue("jog", Gait::Blend(FVector(Tuning.JogSpeed, 0, 0)).Jog > 0.9);
		TestTrue("sprint", Gait::Blend(FVector(Tuning.SprintSpeed, 0, 0)).Sprint > 0.95);
	});

	It("moves the legs the way the body travels", [this]()
	{
		TestNearlyEqual("ahead", Gait::Blend(FVector(400, 0, 0)).Forward, 1.0, 1e-6);
		TestNearlyEqual("backwards", Gait::Blend(FVector(-400, 0, 0)).Back, 1.0, 1e-6);
		TestNearlyEqual("to the right", Gait::Blend(FVector(0, 400, 0)).Right, 1.0, 1e-6);
		TestNearlyEqual("to the left", Gait::Blend(FVector(0, -400, 0)).Left, 1.0, 1e-6);

		const FGaitBlend Diagonal = Gait::Blend(FVector(300, 300, 0));
		TestNearlyEqual("half ahead", Diagonal.Forward, 0.5, 1e-6);
		TestNearlyEqual("half right", Diagonal.Right, 0.5, 1e-6);
	});

	It("steps exactly fast enough that the boots do not skate", [this]()
	{
		for (const double Speed : {300.0, 400.0, static_cast<double>(Tuning.JogSpeed), static_cast<double>(Tuning.SprintSpeed)})
		{
			const FGaitBlend Mix = Gait::Blend(FVector(Speed, 0, 0));
			TestNearlyEqual("ground covered", Mix.Cadence * Stride(Mix), Speed, 1.0);
		}
	});

	It("looks towards the ball without twisting the neck off", [this]()
	{
		TestTrue("ahead", Gait::LookAt(FVector(300, 0, 0)).IsNearlyZero(0.1));
		TestTrue("right", Gait::LookAt(FVector(300, 200, 0)).Yaw > 20.0);
		TestTrue("left", Gait::LookAt(FVector(300, -200, 0)).Yaw < -20.0);
		TestTrue("up", Gait::LookAt(FVector(200, 0, 200)).Pitch > 20.0);
		for (double Yaw = -180.0; Yaw <= 180.0; Yaw += 5.0)
		{
			const FRotator Look = Gait::LookAt(FRotator(0, Yaw, 0).Vector() * 300.0 + FVector(0, 0, 900));
			TestTrue("stays within reach", FMath::Abs(Look.Yaw) <= 65.0 && FMath::Abs(Look.Pitch) <= 40.0);
		}
		TestTrue("gives up on what is directly behind", Gait::LookAt(FVector(-300, 0, 0)).IsNearlyZero(0.1));
	});
}

BEGIN_DEFINE_SPEC(FFootballerClipsSpec, "JustFootball.FootballerClips",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	/** The bone's place in the body at the given time, in component space. */
	static FVector BoneAt(const UAnimSequence& Clip, FName Bone, double Time)
	{
		const FReferenceSkeleton& Bones = Clip.GetSkeleton()->GetReferenceSkeleton();
		FTransform Place = FTransform::Identity;
		for (int32 Index = Bones.FindBoneIndex(Bone); Index != INDEX_NONE; Index = Bones.GetParentIndex(Index))
		{
			FTransform Local;
			Clip.GetBoneTransform(Local, FSkeletonPoseBoneIndex(Index), FAnimExtractContext(Time), true);
			Place = Place * Local;
		}
		return Place.GetLocation();
	}
END_DEFINE_SPEC(FFootballerClipsSpec)

void FFootballerClipsSpec::Define()
{
	const TArray<EAvatarAction> Moves = {EAvatarAction::Kick, EAvatarAction::Pass, EAvatarAction::Volley, EAvatarAction::Header, EAvatarAction::BicycleKick,
		EAvatarAction::Flick, EAvatarAction::Slide, EAvatarAction::Dive, EAvatarAction::Stumble, EAvatarAction::StepOver,
		EAvatarAction::Elastico, EAvatarAction::BallRoll, EAvatarAction::DragBack, EAvatarAction::Roulette, EAvatarAction::FakeShot, EAvatarAction::Celebrate,
		EAvatarAction::Despair};

	It("has a body that fits the space the rules give it", [this]()
	{
		const USkeletalMesh* Head = Wardrobe::LoadPart(TEXT("Body"));
		const USkeletalMesh* Boots = Wardrobe::LoadPart(EWardrobe::Boots, "Classic");
		if (TestNotNull("head", Head) && TestNotNull("boots", Boots))
		{
			const FBox Bounds = Head->GetImportedBounds().GetBox() + Boots->GetImportedBounds().GetBox();
			TestTrue("as tall as the player", FMath::Abs(Bounds.Max.Z - FFootballerTuning().BodyHeight) < 12.0);
			TestTrue("standing on the ground", FMath::Abs(Bounds.Min.Z) < 2.0);
		}
	});

	It("has a clip for every stance", [this]()
	{
		TestTrue("there are some", FootballerClips::Stances().Num() > 10);
		for (const FName Clip : FootballerClips::Stances())
		{
			TestNotNull(Clip.ToString(), FootballerClips::Load(Clip));
		}
	});

	It("has a clip for every move with either foot", [this, Moves]()
	{
		for (const EAvatarAction Move : Moves)
		{
			for (const double Foot : {DribbleFoot::Left, DribbleFoot::Right})
			{
				const FName Name = FootballerClips::ForAction(Move, Foot);
				const UAnimSequence* Clip = FootballerClips::Load(Name);
				if (TestNotNull(Name.ToString(), Clip))
				{
					TestTrue("a sensible length", Clip->GetPlayLength() > 0.25 && Clip->GetPlayLength() < 4.0);
					TestTrue("on the same skeleton as the body", Clip->GetSkeleton() == Wardrobe::LoadPart(TEXT("Body"))->GetSkeleton());
				}
			}
		}
		TestTrue("nothing to play for no move", FootballerClips::ForAction(EAvatarAction::None, DribbleFoot::Right).IsNone());
	});

	It("swings the foot it says it does, and gets it to the ball at once", [this]()
	{
		// The ball leaves on the first frame of the clip, so the boot has to be through it almost immediately.
		constexpr double Contact = 0.06;
		for (const EAvatarAction Move : {EAvatarAction::Kick, EAvatarAction::Pass, EAvatarAction::Volley, EAvatarAction::Flick})
		{
			for (const double Foot : {DribbleFoot::Left, DribbleFoot::Right})
			{
				const UAnimSequence* Clip = FootballerClips::Load(FootballerClips::ForAction(Move, Foot));
				if (!TestNotNull("clip", Clip))
				{
					continue;
				}
				const FName Swinging = Foot == DribbleFoot::Right ? FName("foot_r") : FName("foot_l");
				const FName Standing = Foot == DribbleFoot::Right ? FName("foot_l") : FName("foot_r");
				// The model faces +Y until the avatar turns it.
				const double Reach = BoneAt(*Clip, Swinging, Contact).Y - BoneAt(*Clip, Standing, Contact).Y;
				TestTrue(FString::Printf(TEXT("%s reaches out: %.0f cm"), *Clip->GetName(), Reach), Reach > 12.0);
			}
		}
	});

	It("takes as long over a trick as the player does", [this]()
	{
		/** It blends back into running at the end. */
		constexpr double Blend = 0.14;
		const FSkillTuning Tuning;
		const TPair<EAvatarAction, float> Tricks[] = {{EAvatarAction::StepOver, Tuning.StepOverTime}, {EAvatarAction::Elastico, Tuning.ElasticoTime},
			{EAvatarAction::BallRoll, Tuning.BallRollTime}, {EAvatarAction::DragBack, Tuning.DragBackTime}, {EAvatarAction::Roulette, Tuning.RouletteTime},
			{EAvatarAction::FakeShot, Tuning.FakeShotTime}};
		for (const TPair<EAvatarAction, float>& Trick : Tricks)
		{
			TestTrue("one of them", FootballerClips::IsTrick(Trick.Key));
			if (const UAnimSequence* Clip = FootballerClips::Load(FootballerClips::ForAction(Trick.Key, DribbleFoot::Right)))
			{
				TestEqual(Clip->GetName(), Clip->GetPlayLength() - Blend, static_cast<double>(Trick.Value), 0.08);
			}
		}
	});

	It("spins right round in a roulette, and ends up facing forward", [this]()
	{
		const UAnimSequence* Clip = FootballerClips::Load(FootballerClips::ForAction(EAvatarAction::Roulette, DribbleFoot::Right));
		if (!TestNotNull("clip", Clip))
		{
			return;
		}
		const auto Facing = [Clip](double Time)
		{
			// The model faces +Y, so its left hip is toward +X.
			const FVector Across = BoneAt(*Clip, FName("thigh_l"), Time) - BoneAt(*Clip, FName("thigh_r"), Time);
			return FMath::RadiansToDegrees(FMath::Atan2(Across.Y, Across.X));
		};
		double Before = Facing(0.0);
		double Turned = 0.0;
		for (double Time = 0.02; Time <= Clip->GetPlayLength(); Time += 0.02)
		{
			const double Now = Facing(Time);
			Turned += FMath::FindDeltaAngleDegrees(Before, Now);
			Before = Now;
		}
		TestTrue(FString::Printf(TEXT("a full turn: %.0f degrees"), Turned), FMath::Abs(FMath::Abs(Turned) - 360.0) < 30.0);
	});

	It("turns upside down for a bicycle kick", [this]()
	{
		constexpr double Contact = 0.07;
		const UAnimSequence* Clip = FootballerClips::Load(FootballerClips::ForAction(EAvatarAction::BicycleKick, DribbleFoot::Right));
		if (TestNotNull("clip", Clip))
		{
			const double Above = BoneAt(*Clip, FName("foot_r"), Contact).Z - BoneAt(*Clip, FName("head"), Contact).Z;
			TestTrue(FString::Printf(TEXT("boot %.0f cm above head"), Above), Above > 20.0);
		}
	});
}

#endif
