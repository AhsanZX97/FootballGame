#include "Player/FootballerAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "BonePose.h"

namespace
{
	const FName Waist = "spine_01";
	const FName Neck = "neck_01";
	const FName Head = "head";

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
		}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			Output.ResetToRefPose();
			for (const FPoseLayer& Layer : Layers)
			{
				LayOver(Output, Layer);
			}
			TurnHead(Output);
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

		TArray<FPoseLayer> Layers;
		FQuat Look = FQuat::Identity;
	};
}

FAnimInstanceProxy* UFootballerAnimInstance::CreateAnimInstanceProxy()
{
	return new FFootballerAnimProxy(this);
}

void UFootballerAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
	delete Proxy;
}
