#pragma once

#include "Components/InstancedStaticMeshComponent.h"
#include "CoreMinimal.h"
#include "SparkField.generated.h"

/** One glowing blob. Flames, dust, frost and explosions are all made of these. */
struct FSpark
{
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;

	/** Colour and opacity at birth and at death. Colours above 1 glow. */
	FLinearColor From = FLinearColor::White;
	FLinearColor To = FLinearColor(1.f, 1.f, 1.f, 0.f);

	/** Width in cm at birth and at death. */
	double SizeFrom = 20.0;
	double SizeTo = 0.0;
	double Life = 0.5;

	/** Upward acceleration. Flames rise, chunks fall. */
	double Lift = 0.0;

	/** Share of its speed lost each second. */
	double Drag = 0.0;

	/** Smeared along its path by this many seconds of travel. */
	double Streak = 0.0;
	double Age = 0.0;
};

/** Moves and draws every spark on the pitch as one instanced mesh. The oldest make way when there are too many. */
UCLASS()
class FOOTBALLGAME_API USparkField : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	USparkField();

	void Emit(const FSpark& Spark);
	void Advance(double DeltaTime);

private:
	TArray<FSpark> Sparks;
	int32 Next = 0;
};
