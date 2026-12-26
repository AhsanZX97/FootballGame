#include "Core/JustFootballSettings.h"
#include "Engine/StaticMesh.h"
#include "Match/Scenery.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshResources.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FScenerySpec, "JustFootball.Scenery",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FArenaTuning Arena;

	static TArray<FVector> PointsOf(const FString& Mesh)
	{
		TArray<FVector> Points;
		if (const UStaticMesh* Model = Venues::LoadModel(Mesh))
		{
			const FPositionVertexBuffer& Buffer = Model->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
			for (uint32 Index = 0; Index < Buffer.GetNumVertices(); ++Index)
			{
				Points.Add(FVector(Buffer.VertexPosition(Index)));
			}
		}
		return Points;
	}

	/** Goes over every corner of everything in a venue, wherever its traffic has got to. */
	static void ForEachPoint(const FSurroundings& Around, TFunctionRef<void(const FString& Mesh, const FVector& Point)> Look)
	{
		constexpr int32 Moments = 60;
		for (const FScenery& Thing : Around.Things)
		{
			const TArray<FVector> Points = PointsOf(Thing.Mesh);
			for (const FTransform& Place : Thing.Places)
			{
				for (const FVector& Point : Points)
				{
					Look(Thing.Mesh, Place.TransformPosition(Point));
				}
			}
		}
		for (const FTraffic& Lane : Around.Traffic)
		{
			const TArray<FVector> Points = PointsOf(Lane.Mesh);
			const double Lap = FVector::Dist(Lane.From, Lane.To) / Lane.Speed;
			for (int32 Moment = 0; Moment < Moments; ++Moment)
			{
				const FTransform Place = Lane.At(0, Lap * Moment / Moments);
				for (const FVector& Point : Points)
				{
					Look(Lane.Mesh, Place.TransformPosition(Point));
				}
			}
		}
	}

	static constexpr EVenue Built[] = {EVenue::Park, EVenue::City, EVenue::Desert};
	static FString NameOf(EVenue Venue) { return UEnum::GetValueAsString(Venue); }
END_DEFINE_SPEC(FScenerySpec)

void FScenerySpec::Define()
{
	BeforeEach([this]() { Arena = FArenaTuning(); });

	for (const EMatchMode Mode : {EMatchMode::OneVsOne, EMatchMode::TwoVsTwo})
	{
		Describe(FString::Printf(TEXT("every venue in a %s"), *Football::ModeName(Mode).ToString()), [this, Mode]()
		{
			BeforeEach([this, Mode]() { Arena = UJustFootballSettings::Get().GetArena(Mode); });

			for (const EVenue Venue : Built)
			{
				It(FString::Printf(TEXT("has a model for everything in %s"), *NameOf(Venue)), [this, Venue]()
				{
					const FSurroundings Around = Venues::Surroundings(Venue, Arena);
					TestTrue("there is something there", Around.Things.Num() > 5);
					for (const FScenery& Thing : Around.Things)
					{
						TestNotNull(Thing.Mesh, Venues::LoadModel(Thing.Mesh));
						TestTrue("a tint for each or for none", Thing.Tints.IsEmpty() || Thing.Tints.Num() == Thing.Places.Num());
					}
					for (const FTraffic& Lane : Around.Traffic)
					{
						TestNotNull(Lane.Mesh, Venues::LoadModel(Lane.Mesh));
					}
				});

				It(FString::Printf(TEXT("keeps out of the cameras' way in %s"), *NameOf(Venue)), [this, Venue]()
				{
					TMap<FString, double> Worst;
					ForEachPoint(Venues::Surroundings(Venue, Arena), [this, &Worst](const FString& Mesh, const FVector& Point)
					{
						const double Over = Point.Z - Venues::Headroom(Point, Arena);
						if (Over > 0.0)
						{
							double& Known = Worst.FindOrAdd(Mesh);
							Known = FMath::Max(Known, Over);
						}
					});
					for (const TPair<FString, double>& Each : Worst)
					{
						AddError(FString::Printf(TEXT("%s is %.0f cm too tall for where it is"), *Each.Key, Each.Value));
					}
				});

				It(FString::Printf(TEXT("is the same for both players in %s"), *NameOf(Venue)), [this, Venue]()
				{
					const FSurroundings Host = Venues::Surroundings(Venue, Arena);
					const FSurroundings Joiner = Venues::Surroundings(Venue, Arena);
					bool bSame = Host.Things.Num() == Joiner.Things.Num();
					for (int32 Index = 0; bSame && Index < Host.Things.Num(); ++Index)
					{
						const TArray<FTransform>& Mine = Host.Things[Index].Places;
						const TArray<FTransform>& Theirs = Joiner.Things[Index].Places;
						bSame = Mine.Num() == Theirs.Num();
						for (int32 Place = 0; bSame && Place < Mine.Num(); ++Place)
						{
							bSame = Mine[Place].Equals(Theirs[Place]);
						}
					}
					TestTrue("the same", bSame);
				});
			}
		});
	}

	Describe("a bigger pitch", [this]()
	{
		It("has the same things round it, just as far from the boards", [this]()
		{
			const FArenaTuning& Bigger = UJustFootballSettings::Get().GetArena(EMatchMode::TwoVsTwo);
			const auto FurthestBench = [](const FArenaTuning& Pitch)
			{
				double Gap = 0.0;
				for (const FScenery& Thing : Venues::Surroundings(EVenue::Park, Pitch).Things)
				{
					for (const FTransform& Place : Thing.Places)
					{
						const FVector At = Place.GetLocation().GetAbs();
						Gap = Thing.Mesh == TEXT("Stand") ? At.Y - Pitch.HalfWidth : Gap;
					}
				}
				return Gap;
			};
			TestEqual("the stands", FurthestBench(Bigger), FurthestBench(Arena), 0.1);
		});
	});

	Describe("headroom", [this]()
	{
		It("leaves nothing on the pitch or in the goals", [this]()
		{
			TestTrue("the middle", Venues::Headroom(FVector::ZeroVector, Arena) < 1.0);
			TestTrue("the corner", Venues::Headroom(FVector(Arena.HalfLength - 5, Arena.HalfWidth - 5, 0), Arena) < 1.0);
			TestTrue("the net", Venues::Headroom(FVector(-Arena.HalfLength - Arena.GoalDepth + 5, 0, 0), Arena) < 1.0);
		});

		It("lets things be taller further away, and any height out of shot", [this]()
		{
			const double Near = Venues::Headroom(FVector(2000, 0, 0), Arena);
			const double Far = Venues::Headroom(FVector(3000, 0, 0), Arena);
			TestTrue("a bush behind the goal", Near > 100.0 && Near < 500.0);
			TestTrue("a tree further back", Far > 700.0);
			TestTrue("a tower beyond that", Venues::Headroom(FVector(6000, 0, 0), Arena) > 10000.0);
			TestTrue("the same at both ends", Near == Venues::Headroom(FVector(-2000, 0, 0), Arena));
		});
	});

	Describe("traffic", [this]()
	{
		It("goes from one end to the other and then starts again", [this]()
		{
			FTraffic Lane;
			Lane.To = FVector(1000, 0, 0);
			Lane.Speed = 100.0;
			TestEqual("sets off", Lane.At(0, 0.0).GetLocation().X, 0.0, 0.01);
			TestEqual("on its way", Lane.At(0, 4.0).GetLocation().X, 400.0, 0.01);
			TestEqual("round again", Lane.At(0, 13.0).GetLocation().X, 300.0, 0.01);
		});

		It("keeps them evenly apart", [this]()
		{
			FTraffic Lane;
			Lane.To = FVector(0, 900, 0);
			Lane.Count = 3;
			TestEqual("the second", Lane.At(1, 0.0).GetLocation().Y, 300.0, 0.01);
			TestEqual("the third", Lane.At(2, 0.0).GetLocation().Y, 600.0, 0.01);
			TestEqual("facing the way they go", Lane.At(1, 0.0).Rotator().Yaw, 90.0, 0.01);
		});

		It("comes down between hops and never goes under the ground", [this]()
		{
			FTraffic Lane;
			Lane.To = FVector(1000, 0, 0);
			Lane.Hop = 20.0;
			Lane.HopLength = 50.0;
			double Lowest = MAX_dbl;
			double Highest = 0.0;
			for (double Time = 0.0; Time < 5.0; Time += 0.01)
			{
				Lowest = FMath::Min(Lowest, Lane.At(0, Time).GetLocation().Z);
				Highest = FMath::Max(Highest, Lane.At(0, Time).GetLocation().Z);
			}
			TestEqual("lands", Lowest, 0.0, 1.0);
			TestEqual("hops", Highest, 20.0, 1.0);
		});
	});
}

#endif
