#include "Player/FootballerAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"

namespace
{
	const FName Waist = "spine_01";
	const FName Neck = "neck_01";
	const FName Head = "head";
	const FName Hips = "pelvis";
	const FName Shin = "calf_l";
	const FName Ankle = "foot_l";

	/** The bones where stretching the body stops. */
	const FName Ends[] = {Head, "hand_l", "hand_r", "foot_l", "foot_r"};

	/** Runs on a worker thread, so it works from its own copy of the layers. */
	struct FFootballerAnimProxy : public FAnimInstanceProxy
	{
		explicit FFootballerAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

		virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
		{
			FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
			const UFootballerAnimInstance* Footballer = CastChecked<UFootballerAnimInstance>(Instance);
			Layers = Footballer->Layers;
			Look = Footballer->Look;
			Physique = Footballer->Physique;
		}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			Output.ResetToRefPose();
			for (const FPoseLayer& Layer : Layers)
			{
				LayOver(Output, Layer);
			}
			TurnHead(Output);
			Stretch(Output);
			return true;
		}

	private:
		static FCompactPoseBoneIndex Find(const FBoneContainer& Bones, FName Name)
		{
			const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
			return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
		}

		void LayOver(FPoseContext& Output, const FPoseLayer& Layer)
		{
			FPoseContext Over(this);
			Over.ResetToRefPose();
			FAnimationPoseData OverData(Over);
			Layer.Clip->GetAnimationPose(OverData, FAnimExtractContext(Layer.Time));

			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			const FCompactPoseBoneIndex From = Find(Bones, Waist);
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
			{
				const bool bUpperBody = Bone == From || (From.IsValid() && Bones.BoneIsChildOf(Bone, From));
				if (bUpperBody || !Layer.bUpperBodyOnly)
				{
					Output.Pose[Bone].BlendWith(Over.Pose[Bone], Layer.Weight);
				}
			}
		}

		/** The neck takes some of the turn and the head the rest. */
		void TurnHead(FPoseContext& Output) const
		{
			constexpr double NeckShare = 0.35;

			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			const FCompactPoseBoneIndex NeckBone = Find(Bones, Neck);
			const FCompactPoseBoneIndex HeadBone = Find(Bones, Head);
			if (!NeckBone.IsValid() || !HeadBone.IsValid() || Look.IsIdentity(UE_KINDA_SMALL_NUMBER))
			{
				return;
			}
			FCSPose<FCompactPose> Body;
			Body.InitPose(Output.Pose);
			Turn(Body, NeckBone, FQuat::Slerp(FQuat::Identity, Look, NeckShare));
			Turn(Body, HeadBone, FQuat::Slerp(FQuat::Identity, Look, 1.0 - NeckShare));
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Body, Output.Pose);
		}

		static void Turn(FCSPose<FCompactPose>& Body, FCompactPoseBoneIndex Bone, const FQuat& By)
		{
			FTransform Place = Body.GetComponentSpaceTransform(Bone);
			Place.SetRotation((By * Place.GetRotation()).GetNormalized());
			Body.SetComponentSpaceTransform(Bone, Place);
		}

		/** Makes every bone longer and thicker, from the hips out, and lifts the hips so that the boots stay on the ground. */
		void Stretch(FPoseContext& Output) const
		{
			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			const FCompactPoseBoneIndex HipBone = Find(Bones, Hips);
			const int32 ShinBone = Bones.GetReferenceSkeleton().FindBoneIndex(Shin);
			const int32 AnkleBone = Bones.GetReferenceSkeleton().FindBoneIndex(Ankle);
			if ((Physique.Height == 1.0 && Physique.Build == 1.0) || !HipBone.IsValid() || ShinBone == INDEX_NONE || AnkleBone == INDEX_NONE)
			{
				return;
			}

			const FVector Size = UFootballerAnimInstance::StretchOf(Bones.GetReferenceSkeleton(), Hips, Physique);
			for (const FName End : Ends)
			{
				if (const FCompactPoseBoneIndex Bone = Find(Bones, End); Bone.IsValid())
				{
					Output.Pose[Bone].SetScale3D(FVector::OneVector / Size);
				}
			}

			const double AnkleHeight = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones.GetReferenceSkeleton(), AnkleBone).GetLocation().Z;
			FCSPose<FCompactPose> Body;
			Body.InitPose(Output.Pose);
			const FTransform Under = Body.GetComponentSpaceTransform(Bones.GetParentBoneIndex(HipBone));
			FTransform Place = Body.GetComponentSpaceTransform(HipBone);
			Place.SetLocation(FVector(0.0, 0.0, AnkleHeight) + (Place.GetLocation() - FVector(0.0, 0.0, AnkleHeight)) * Physique.Height);
			Output.Pose[HipBone] = Place.GetRelativeTransform(Under);
			Output.Pose[HipBone].SetScale3D(Size);
		}

		TArray<FPoseLayer> Layers;
		FQuat Look = FQuat::Identity;
		FPhysique Physique;
	};
}

FVector UFootballerAnimInstance::StretchOf(const FReferenceSkeleton& Skeleton, FName Bone, const FPhysique& Physique)
{
	const int32 AnkleBone = Skeleton.FindBoneIndex(Ankle);
	for (int32 Index = Skeleton.FindBoneIndex(Bone); Index != INDEX_NONE; Index = Skeleton.GetParentIndex(Index))
	{
		if (MakeArrayView(Ends).Contains(Skeleton.GetBoneName(Index)))
		{
			return FVector::OneVector;
		}
	}
	if (AnkleBone == INDEX_NONE)
	{
		return FVector::OneVector;
	}

	// Every bone lies along the same one of its own axes, which is the one the shin takes to get to the ankle.
	const FVector Along = Skeleton.GetRefBonePose()[AnkleBone].GetLocation().GetAbs();
	FVector Size(Physique.Build);
	Size[Along.X > Along.Y && Along.X > Along.Z ? 0 : Along.Y > Along.Z ? 1 : 2] = Physique.Height;
	return Size;
}

FAnimInstanceProxy* UFootballerAnimInstance::CreateAnimInstanceProxy()
{
	return new FFootballerAnimProxy(this);
}

void UFootballerAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
	delete Proxy;
}
