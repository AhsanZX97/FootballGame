#pragma once

#include "Animation/AnimInstance.h"
#include "CoreMinimal.h"
#include "Player/FootballerStyling.h"
#include "FootballerAnimInstance.generated.h"

class UAnimSequence;
struct FReferenceSkeleton;

/** One clip laid over whatever is beneath it. */
struct FPoseLayer
{
	const UAnimSequence* Clip = nullptr;
	double Time = 0.0;
	double Weight = 1.0;

	/** Leaves the hips and legs alone, for doing something with the arms while running. */
	bool bUpperBodyOnly = false;
};

/** Stacks up the clips it is given, bottom first, then turns the head and stretches the body. Has no animation blueprint. */
UCLASS(Transient, NotBlueprintable)
class FOOTBALLGAME_API UFootballerAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	TArray<FPoseLayer> Layers;

	/** How far to turn the head, in the mesh's own space. */
	FQuat Look = FQuat::Identity;

	/** Taller or shorter, broader or slighter. Heads, hands and feet stay the size they are. */
	FPhysique Physique;

	/** How much bigger that makes a bone along each of its own axes, not those of the body. */
	static FVector StretchOf(const FReferenceSkeleton& Skeleton, FName Bone, const FPhysique& Physique);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
