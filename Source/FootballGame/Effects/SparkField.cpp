#include "Effects/SparkField.h"
#include "Core/FootballLook.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr int32 MaxSparks = 900;
	constexpr int32 DataPerSpark = 4;

	/** Engine shapes are 100cm across. */
	constexpr double ShapeSize = 100.0;
}

USparkField::USparkField()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCastShadow(false);
	SetReceivesDecals(false);
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);
	SetNumCustomDataFloats(DataPerSpark);
}

void USparkField::Emit(const FSpark& Spark)
{
	if (Sparks.Num() < MaxSparks)
	{
		Sparks.Add(Spark);
		return;
	}
	Next = (Next + 1) % MaxSparks;
	Sparks[Next] = Spark;
}

void USparkField::Advance(double DeltaTime)
{
	// Loaded here rather than in the constructor, so the class can be created before the game's content is ready.
	if (!GetStaticMesh())
	{
		SetStaticMesh(FootballLook::Shape(FootballLook::EShape::Sphere));
		SetMaterial(0, FootballLook::Spark());
	}

	for (FSpark& Spark : Sparks)
	{
		Spark.Age += DeltaTime;
		Spark.Velocity.Z += Spark.Lift * DeltaTime;
		Spark.Velocity *= FMath::Exp(-Spark.Drag * DeltaTime);
		Spark.Position += Spark.Velocity * DeltaTime;
	}
	Sparks.RemoveAll([](const FSpark& Spark) { return Spark.Age >= Spark.Life; });

	TArray<FTransform> Transforms;
	TArray<float> Data;
	Transforms.Reserve(Sparks.Num());
	Data.Reserve(Sparks.Num() * DataPerSpark);
	for (const FSpark& Spark : Sparks)
	{
		const double T = Spark.Age / Spark.Life;
		const double Width = FMath::Lerp(Spark.SizeFrom, Spark.SizeTo, T) / ShapeSize;
		const double Length = Width + Spark.Velocity.Size() * Spark.Streak / ShapeSize;
		Transforms.Emplace(Spark.Velocity.ToOrientationQuat(), Spark.Position, FVector(Length, Width, Width));

		const FLinearColor Colour = FMath::Lerp(Spark.From, Spark.To, static_cast<float>(T));
		Data.Append({Colour.R, Colour.G, Colour.B, Colour.A});
	}

	// Only the difference in number is added or removed, so most frames just move what is there.
	while (GetInstanceCount() > Transforms.Num())
	{
		RemoveInstance(GetInstanceCount() - 1);
	}
	if (GetInstanceCount() < Transforms.Num())
	{
		const TArray<FTransform> Extra(Transforms.GetData() + GetInstanceCount(), Transforms.Num() - GetInstanceCount());
		AddInstances(Extra, false, true);
	}
	if (!Transforms.IsEmpty())
	{
		SetCustomData(0, Transforms.Num() - 1, Data);
		BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
	}
}
