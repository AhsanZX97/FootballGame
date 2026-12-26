#include "Match/FootballArena.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Pitch surround between the touchline and the boards. */
	constexpr double LineWidth = 9.0;
	constexpr double LineHeight = 0.6;
	constexpr double BoardHeight = 95.0;
	constexpr double GlassHeight = 420.0;

	/** Between the posts that hold a fence up. */
	constexpr double PostSpacing = 500.0;

	/** The nearest there is to a sky, with everything else inside it. */
	constexpr double SkyRadius = 80000.0;

	/** The first one in the map, or null. There is only ever one of each light. */
	template <typename TActor>
	TActor* FindInMap(const AActor& From)
	{
		TActorIterator<TActor> It(From.GetWorld());
		return It ? *It : nullptr;
	}

	/** Engine shapes are 100cm across and centred on their origin. */
	void AddBlock(UInstancedStaticMeshComponent* Group, const FVector& Centre, const FVector& Size, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		Group->AddInstance(FTransform(Rotation, Centre, Size / 100.0));
	}

	void AddRod(UInstancedStaticMeshComponent* Group, const FVector& Start, const FVector& End, double Radius)
	{
		const FVector Along = End - Start;
		Group->AddInstance(FTransform(FRotationMatrix::MakeFromZ(Along).Rotator(), (Start + End) * 0.5, FVector(Radius / 50.0, Radius / 50.0, Along.Size() / 100.0)));
	}
}

AFootballArena::AFootballArena()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	LightGrass = AddGroup(TEXT("LightGrass"));
	DarkGrass = AddGroup(TEXT("DarkGrass"));
	Lines = AddGroup(TEXT("Lines"));
	CentreCircle = AddGroup(TEXT("CentreCircle"));
	Boards = AddGroup(TEXT("Boards"));
	Rails = AddGroup(TEXT("Rails"));
	GlassWalls = AddGroup(TEXT("GlassWalls"));
	Fence = AddGroup(TEXT("Fence"));
	HomeGoal = AddGroup(TEXT("HomeGoal"));
	AwayGoal = AddGroup(TEXT("AwayGoal"));
	Nets = AddGroup(TEXT("Nets"));
	Rooftops = AddGroup(TEXT("Rooftops"));
	TallRooftops = AddGroup(TEXT("TallRooftops"));
	GlassWalls->SetCastShadow(false);
	Fence->SetCastShadow(false);
	Nets->SetCastShadow(false);
	Rails->SetCastShadow(false);
	Lines->SetCastShadow(false);
	CentreCircle->SetCastShadow(false);

	SkyBall = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SkyBall"));
	SkyBall->SetupAttachment(RootComponent);
	SkyBall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkyBall->SetCastShadow(false);
	SkyBall->SetVisibility(false);

	// Everything is inside it, so to the lighting it would be a wall on every side.
	SkyBall->SetAffectDynamicIndirectLighting(false);
	SkyBall->SetAffectDistanceFieldLighting(false);
	SkyBall->SetVisibleInRayTracing(false);

	for (const TCHAR* Name : {TEXT("Floor"), TEXT("WallNorth"), TEXT("WallSouth"), TEXT("WallEast"), TEXT("WallWest")})
	{
		Blockers.Add(AddBlocker(Name));
	}

	static ConstructorHelpers::FObjectFinder<UTextureCube> Sky(TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap"));
	PhoneSky = Sky.Object;
}

void AFootballArena::BeginPlay()
{
	Super::BeginPlay();
	LightUp();
}

void AFootballArena::Show(EVenue NewVenue)
{
	if (Venue != NewVenue)
	{
		Venue = NewVenue;
		Build();
		LightUp();
	}
}

void AFootballArena::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TrafficTime += DeltaTime;
	for (int32 Lane = 0; Lane < Traffic.Num(); ++Lane)
	{
		TArray<FTransform> Places;
		for (int32 Index = 0; Index < Traffic[Lane].Count; ++Index)
		{
			Places.Add(Traffic[Lane].At(Index, TrafficTime));
		}
		Movers[Lane]->BatchUpdateInstancesTransforms(0, Places, false, true, true);
	}
}

FVenueLight AFootballArena::ReadLight() const
{
	FVenueLight Light;
	if (const ADirectionalLight* Sun = FindInMap<ADirectionalLight>(*this))
	{
		Light.Sun = Sun->GetActorRotation();
		Light.SunColour = Sun->GetLightComponent()->GetLightColor();
		Light.SunStrength = Sun->GetLightComponent()->Intensity;
	}
	if (const ASkyLight* Shade = FindInMap<ASkyLight>(*this))
	{
		Light.ShadeColour = Shade->GetLightComponent()->GetLightColor();
		Light.ShadeStrength = Shade->GetLightComponent()->Intensity;
	}
	if (const AExponentialHeightFog* Haze = FindInMap<AExponentialHeightFog>(*this))
	{
		const UExponentialHeightFogComponent& Fog = *Haze->GetComponent();
		Light.HazeColour = Fog.FogInscatteringLuminance;
		Light.HazeDensity = Fog.FogDensity;
		Light.HazeFalloff = Fog.FogHeightFalloff;
		Light.HazeStart = Fog.StartDistance;
	}
	return Light;
}

void AFootballArena::LightUp()
{
	if (!MapLight.IsSet())
	{
		MapLight = ReadLight();
	}
	const FVenueLight Light = Venues::Look(Venue).Light.Get(*MapLight);

	if (const ADirectionalLight* Sun = FindInMap<ADirectionalLight>(*this))
	{
		ULightComponent* Lamp = Sun->GetLightComponent();
		Lamp->SetWorldRotation(Light.Sun);
		Lamp->SetLightColor(Light.SunColour);
		Lamp->SetIntensity(Light.SunStrength);
	}
	if (const ASkyLight* Shade = FindInMap<ASkyLight>(*this))
	{
		USkyLightComponent* Lamp = Shade->GetLightComponent();
		const bool bPhone = GetWorld()->GetFeatureLevel() == ERHIFeatureLevel::ES3_1;
		if (bPhone)
		{
			// It copies the real sky, which phones do not draw, so it gives them no light and shadows go black.
			Lamp->SetRealTimeCapture(false);
			Lamp->SourceType = SLS_SpecifiedCubemap;
			Lamp->SetCubemap(PhoneSky);
		}
		Lamp->SetLightColor(Light.ShadeColour);
		Lamp->SetIntensity(bPhone ? Light.PhoneShadeStrength : Light.ShadeStrength);
	}
	if (const AExponentialHeightFog* Haze = FindInMap<AExponentialHeightFog>(*this))
	{
		UExponentialHeightFogComponent* Fog = Haze->GetComponent();
		Fog->SetFogInscatteringColor(Light.HazeColour);
		Fog->SetFogDensity(Light.HazeDensity);
		Fog->SetFogHeightFalloff(Light.HazeFalloff);
		Fog->SetStartDistance(Light.HazeStart);
		// A painted sky has its own haze at the bottom, and more over it makes it grey.
		Fog->SetFogCutoffDistance(Light.Sky.IsSet() ? SkyRadius * 0.5 : 0.0);
	}
	if (const ASkyAtmosphere* RealSky = FindInMap<ASkyAtmosphere>(*this))
	{
		RealSky->GetComponent()->SetVisibility(!Light.Sky.IsSet());
	}
	SkyBall->SetVisibility(Light.Sky.IsSet());
	if (Light.Sky.IsSet())
	{
		SkyBall->SetStaticMesh(FootballLook::Shape(FootballLook::EShape::Sphere));
		SkyBall->SetMaterial(0, FootballLook::Sky(this, *Light.Sky, -Light.Sun.Vector()));
		SkyBall->SetRelativeScale3D(FVector(SkyRadius / 50.0));
	}
}

UInstancedStaticMeshComponent* AFootballArena::AddGroup(const TCHAR* Name)
{
	UInstancedStaticMeshComponent* Group = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	Group->SetupAttachment(RootComponent);
	Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return Group;
}

UBoxComponent* AFootballArena::AddBlocker(const TCHAR* Name)
{
	UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(Name);
	Box->SetupAttachment(RootComponent);
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	return Box;
}

void AFootballArena::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

void AFootballArena::Build()
{
	using FootballLook::EShape;
	const FVenueLook Look = Venues::Look(Venue);
	UStaticMesh* Cube = FootballLook::Shape(EShape::Cube);
	UStaticMesh* Rod = FootballLook::Shape(EShape::Cylinder);

	const auto Prepare = [](UInstancedStaticMeshComponent* Group, UStaticMesh* Mesh, UMaterialInterface* Material)
	{
		Group->ClearInstances();
		Group->SetStaticMesh(Mesh);
		Group->SetMaterial(0, Material);
	};

	const auto Paint = [this](const FVenuePaint& Paint)
	{
		return FootballLook::Paint(this, Paint.Colour, Paint.Glow, Paint.Roughness);
	};

	Prepare(LightGrass, Cube, Paint(Look.Pitch));
	Prepare(DarkGrass, Cube, Paint(Look.OtherPitch));
	Prepare(Lines, Cube, Paint(Look.Lines));
	Prepare(CentreCircle, Cube, Paint(Look.Lines));
	Prepare(Rails, Rod, Paint(Look.Rails));
	Prepare(GlassWalls, Cube, FootballLook::Glass(this, FLinearColor(0.55f, 0.80f, 1.0f), 0.07f));
	Prepare(Fence, FootballLook::Shape(EShape::Plane), Look.Fence ? FootballLook::Fence(this, *Look.Fence) : nullptr);
	Prepare(HomeGoal, Rod, Paint(Look.HomeGoal));
	Prepare(AwayGoal, Rod, Paint(Look.AwayGoal));
	Prepare(Nets, Rod, Paint(Look.Nets));
	Prepare(Rooftops, Cube, FootballLook::Paint(this, FLinearColor(0.52f, 0.20f, 0.13f)));
	Prepare(TallRooftops, Cube, FootballLook::Paint(this, FLinearColor(0.17f, 0.17f, 0.36f)));

	// Boards in several colours need a paint that takes one from each piece.
	Prepare(Boards, Cube, Look.Panels.IsEmpty() ? Paint(Look.Boards) : FootballLook::Scenery(this, Look.Boards.Glow, Look.Boards.Roughness));
	Boards->SetNumCustomDataFloats(Look.Panels.IsEmpty() ? 0 : 3);

	BuildPitch();
	BuildCage(Look);
	BuildGoals();
	if (Venue == EVenue::Rooftop)
	{
		BuildCity();
	}
	BuildSurroundings();
}

void AFootballArena::BuildPitch()
{
	constexpr int32 Stripes = 12;
	constexpr double SlabDepth = 40.0;
	constexpr double CircleRadius = 260.0;
	constexpr int32 CircleSegments = 48;

	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
	const double Length = Arena.HalfLength * 2.0;
	const double Width = Arena.HalfWidth * 2.0;

	const double StripeLength = Length / Stripes;
	for (int32 Index = 0; Index < Stripes; ++Index)
	{
		const double X = -Arena.HalfLength + StripeLength * (Index + 0.5);
		AddBlock(Index % 2 == 0 ? LightGrass : DarkGrass, FVector(X, 0, -SlabDepth * 0.5), FVector(StripeLength, Width, SlabDepth));
	}

	// Grass inside the goals.
	for (const double Side : {-1.0, 1.0})
	{
		AddBlock(DarkGrass, FVector(Side * (Arena.HalfLength + Arena.GoalDepth * 0.5), 0, -SlabDepth * 0.5), FVector(Arena.GoalDepth, Arena.GoalHalfWidth * 2.0 + 40.0, SlabDepth));
	}

	const double Z = LineHeight * 0.5;
	AddBlock(Lines, FVector(0, 0, Z), FVector(LineWidth, Width, LineHeight));
	for (const double Side : {-1.0, 1.0})
	{
		AddBlock(Lines, FVector(Side * (Arena.HalfLength - LineWidth * 0.5), 0, Z), FVector(LineWidth, Width, LineHeight));
		AddBlock(Lines, FVector(0, Side * (Arena.HalfWidth - LineWidth * 0.5), Z), FVector(Length, LineWidth, LineHeight));

		const double BoxDepth = 330.0;
		const double BoxHalfWidth = Arena.GoalHalfWidth + 150.0;
		AddBlock(Lines, FVector(Side * (Arena.HalfLength - BoxDepth), 0, Z), FVector(LineWidth, BoxHalfWidth * 2.0, LineHeight));
		for (const double Flank : {-1.0, 1.0})
		{
			AddBlock(Lines, FVector(Side * (Arena.HalfLength - BoxDepth * 0.5), Flank * BoxHalfWidth, Z), FVector(BoxDepth, LineWidth, LineHeight));
		}
	}

	const double SegmentLength = UE_DOUBLE_TWO_PI * CircleRadius / CircleSegments + 3.0;
	for (int32 Index = 0; Index < CircleSegments; ++Index)
	{
		const double Angle = UE_DOUBLE_TWO_PI * Index / CircleSegments;
		AddBlock(CentreCircle, FVector(FMath::Cos(Angle) * CircleRadius, FMath::Sin(Angle) * CircleRadius, Z),
			FVector(LineWidth, SegmentLength, LineHeight), FRotator(0.0, FMath::RadiansToDegrees(Angle), 0.0));
	}

	Blockers[0]->SetBoxExtent(FVector(Arena.HalfLength + 400.0, Arena.HalfWidth + 400.0, 50.0));
	Blockers[0]->SetRelativeLocation(FVector(0, 0, -50.0));
}

void AFootballArena::BuildCage(const FVenueLook& Look)
{
	constexpr double Thickness = 16.0;
	constexpr double RailRadius = 6.0;
	constexpr double BlockerDepth = 50.0;

	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
	const double X = Arena.HalfLength + Thickness * 0.5;
	const double Y = Arena.HalfWidth + Thickness * 0.5;
	const double GlassZ = BoardHeight + GlassHeight * 0.5;
	const double GoalEdge = Arena.GoalHalfWidth + Arena.PostRadius * 2.0;

	const auto AddBoard = [this, &Look](const FVector& Centre, const FVector& Size)
	{
		constexpr double PanelLength = 300.0;
		if (Look.Panels.IsEmpty())
		{
			AddBlock(Boards, Centre, Size);
			return;
		}
		const FVector Along = Size.X > Size.Y ? FVector::ForwardVector : FVector::RightVector;
		const double Length = FMath::Max(Size.X, Size.Y);
		const int32 Count = FMath::Max(1, FMath::RoundToInt32(Length / PanelLength));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FLinearColor& Colour = Look.Panels[Boards->GetInstanceCount() % Look.Panels.Num()];
			const FVector Panel = FVector(Along.X > 0.0 ? Length / Count : Size.X, Along.Y > 0.0 ? Length / Count : Size.Y, Size.Z);
			AddBlock(Boards, Centre + Along * Length * ((Index + 0.5) / Count - 0.5), Panel);
			Boards->SetCustomData(Boards->GetInstanceCount() - 1, {Colour.R, Colour.G, Colour.B});
		}
	};
	const auto AddGlass = [this, &Look](const FVector& Centre, const FVector& Size)
	{
		if (!Look.Fence)
		{
			AddBlock(GlassWalls, Centre, Size);
		}
	};

	for (const double Side : {-1.0, 1.0})
	{
		// Along the touchlines.
		AddBoard(FVector(0, Side * Y, BoardHeight * 0.5), FVector(Arena.HalfLength * 2.0 + Thickness * 2.0, Thickness, BoardHeight));
		AddGlass(FVector(0, Side * Y, GlassZ), FVector(Arena.HalfLength * 2.0, 3.0, GlassHeight));
		AddRod(Rails, FVector(-X, Side * Y, BoardHeight), FVector(X, Side * Y, BoardHeight), RailRadius);
		AddRod(Rails, FVector(-X, Side * Y, BoardHeight + GlassHeight), FVector(X, Side * Y, BoardHeight + GlassHeight), RailRadius * 0.7);

		// Behind the goals, either side of the mouth and over the bar.
		for (const double Flank : {-1.0, 1.0})
		{
			const double PanelWidth = Arena.HalfWidth - GoalEdge;
			const double PanelY = Flank * (GoalEdge + PanelWidth * 0.5);
			AddBoard(FVector(Side * X, PanelY, BoardHeight * 0.5), FVector(Thickness, PanelWidth, BoardHeight));
			AddGlass(FVector(Side * X, PanelY, GlassZ), FVector(3.0, PanelWidth, GlassHeight));
			AddRod(Rails, FVector(Side * X, Flank * GoalEdge, BoardHeight), FVector(Side * X, Flank * Y, BoardHeight), RailRadius);
			AddRod(Rails, FVector(Side * X, Flank * Y, 0), FVector(Side * X, Flank * Y, BoardHeight + GlassHeight), RailRadius * 1.6);
		}
		AddRod(Rails, FVector(Side * X, -Y, BoardHeight + GlassHeight), FVector(Side * X, Y, BoardHeight + GlassHeight), RailRadius * 0.7);
	}

	if (Look.Fence)
	{
		BuildFence();
	}

	// Players stop at the goal line too, so nobody can hide inside a goal.
	const double WallHeight = Arena.Height * 0.5;
	const FVector EndExtent(BlockerDepth, Arena.HalfWidth + BlockerDepth * 2.0, WallHeight);
	const FVector SideExtent(Arena.HalfLength + BlockerDepth * 2.0, BlockerDepth, WallHeight);
	Blockers[1]->SetBoxExtent(EndExtent);
	Blockers[1]->SetRelativeLocation(FVector(Arena.HalfLength + BlockerDepth, 0, WallHeight));
	Blockers[2]->SetBoxExtent(EndExtent);
	Blockers[2]->SetRelativeLocation(FVector(-Arena.HalfLength - BlockerDepth, 0, WallHeight));
	Blockers[3]->SetBoxExtent(SideExtent);
	Blockers[3]->SetRelativeLocation(FVector(0, Arena.HalfWidth + BlockerDepth, WallHeight));
	Blockers[4]->SetBoxExtent(SideExtent);
	Blockers[4]->SetRelativeLocation(FVector(0, -Arena.HalfWidth - BlockerDepth, WallHeight));
}

void AFootballArena::BuildFence()
{
	constexpr double PostRadius = 5.0;

	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
	const double Top = BoardHeight + GlassHeight;
	const double Bar = Arena.GoalHeight + Arena.PostRadius * 2.0;
	const double GoalEdge = Arena.GoalHalfWidth + Arena.PostRadius * 2.0;

	// Each sheet faces the pitch, and there is nothing to see from behind it.
	const auto AddSheet = [this](const FVector& Centre, const FVector& Inward, double Length, double Height)
	{
		Fence->AddInstance(FTransform(FRotationMatrix::MakeFromZY(Inward, FVector::UpVector).ToQuat(), Centre, FVector(Length, Height, 100.0) / 100.0));
	};
	for (const double Side : {-1.0, 1.0})
	{
		AddSheet(FVector(0, Side * Arena.HalfWidth, (BoardHeight + Top) * 0.5), FVector(0, -Side, 0), Arena.HalfLength * 2.0, GlassHeight);
		const int32 Gaps = FMath::RoundToInt32(Arena.HalfLength * 2.0 / PostSpacing);
		for (int32 Index = 1; Index < Gaps; ++Index)
		{
			const double X = -Arena.HalfLength + Arena.HalfLength * 2.0 * Index / Gaps;
			AddRod(Rails, FVector(X, Side * (Arena.HalfWidth + PostRadius), BoardHeight), FVector(X, Side * (Arena.HalfWidth + PostRadius), Top), PostRadius);
		}

		// Behind the goals, and over the bar.
		const FVector Inward(-Side, 0, 0);
		const double PanelWidth = Arena.HalfWidth - GoalEdge;
		for (const double Flank : {-1.0, 1.0})
		{
			AddSheet(FVector(Side * Arena.HalfLength, Flank * (GoalEdge + PanelWidth * 0.5), (BoardHeight + Top) * 0.5), Inward, PanelWidth, GlassHeight);
			AddRod(Rails, FVector(Side * (Arena.HalfLength + PostRadius), Flank * GoalEdge, Bar), FVector(Side * (Arena.HalfLength + PostRadius), Flank * GoalEdge, Top), PostRadius);
		}
		AddSheet(FVector(Side * Arena.HalfLength, 0, (Bar + Top) * 0.5), Inward, GoalEdge * 2.0, Top - Bar);
	}
}

void AFootballArena::BuildGoals()
{
	constexpr double NetSpacing = 40.0;
	constexpr double NetRadius = 0.9;

	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
	const double PostY = Arena.GoalHalfWidth + Arena.PostRadius;
	const double BarZ = Arena.GoalHeight + Arena.PostRadius;

	for (const double Side : {-1.0, 1.0})
	{
		UInstancedStaticMeshComponent* Frame = Side < 0.0 ? HomeGoal : AwayGoal;
		const double Front = Side * Arena.HalfLength;
		const double Back = Side * (Arena.HalfLength + Arena.GoalDepth);

		AddRod(Frame, FVector(Front, -PostY, 0), FVector(Front, -PostY, BarZ), Arena.PostRadius);
		AddRod(Frame, FVector(Front, PostY, 0), FVector(Front, PostY, BarZ), Arena.PostRadius);
		AddRod(Frame, FVector(Front, -PostY - Arena.PostRadius, BarZ), FVector(Front, PostY + Arena.PostRadius, BarZ), Arena.PostRadius);

		for (double Y = -PostY; Y <= PostY + 1.0; Y += PostY * 2.0 / FMath::RoundToDouble(PostY * 2.0 / NetSpacing))
		{
			AddRod(Nets, FVector(Back, Y, 0), FVector(Back, Y, BarZ), NetRadius);
			AddRod(Nets, FVector(Front, Y, BarZ), FVector(Back, Y, BarZ), NetRadius);
		}
		for (double Z = NetSpacing; Z <= BarZ + 1.0; Z += NetSpacing)
		{
			AddRod(Nets, FVector(Back, -PostY, Z), FVector(Back, PostY, Z), NetRadius);
			AddRod(Nets, FVector(Front, -PostY, Z), FVector(Back, -PostY, Z), NetRadius);
			AddRod(Nets, FVector(Front, PostY, Z), FVector(Back, PostY, Z), NetRadius);
		}
		for (double Depth = NetSpacing; Depth < Arena.GoalDepth; Depth += NetSpacing)
		{
			const double X = Side * (Arena.HalfLength + Depth);
			AddRod(Nets, FVector(X, -PostY, 0), FVector(X, -PostY, BarZ), NetRadius);
			AddRod(Nets, FVector(X, PostY, 0), FVector(X, PostY, BarZ), NetRadius);
			AddRod(Nets, FVector(X, -PostY, BarZ), FVector(X, PostY, BarZ), NetRadius);
		}
	}
}

void AFootballArena::BuildCity()
{
	constexpr double Spacing = 1500.0;
	constexpr int32 Rings = 6;
	constexpr double StreetZ = -6000.0;

	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
	FRandomStream Random(11);

	// The building the pitch sits on.
	AddBlock(TallRooftops, FVector(0, 0, StreetZ * 0.5 - 45.0), FVector(Arena.HalfLength * 2.0 + 700.0, Arena.HalfWidth * 2.0 + 500.0, -StreetZ));

	for (int32 Row = -Rings; Row <= Rings; ++Row)
	{
		for (int32 Column = -Rings; Column <= Rings; ++Column)
		{
			const FVector2D Block(Row * Spacing, Column * Spacing);
			if (FMath::Abs(Block.X) < Arena.HalfLength + Spacing * 0.8 && FMath::Abs(Block.Y) < Arena.HalfWidth + Spacing * 0.8)
			{
				continue;
			}
			const double Distance = Block.Size() / (Rings * Spacing);
			const double Top = Random.FRandRange(-2600.0, -500.0) + FMath::Square(Distance) * Random.FRandRange(200.0, 2600.0);
			const FVector Size(Random.FRandRange(700.0, 1150.0), Random.FRandRange(700.0, 1150.0), Top - StreetZ);
			AddBlock(Random.FRand() < 0.5 ? Rooftops : TallRooftops, FVector(Block.X, Block.Y, StreetZ + Size.Z * 0.5), Size);
		}
	}
}

UInstancedStaticMeshComponent* AFootballArena::AddModel(const FString& Mesh, float Glow, float Roughness)
{
	UInstancedStaticMeshComponent* Model = NewObject<UInstancedStaticMeshComponent>(this);
	Model->SetupAttachment(RootComponent);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetStaticMesh(Venues::LoadModel(Mesh));
	Model->SetMaterial(0, FootballLook::Scenery(this, Glow, Roughness));
	Model->RegisterComponent();
	return Model;
}

void AFootballArena::BuildSurroundings()
{
	for (TArray<TObjectPtr<UInstancedStaticMeshComponent>>* Old : {&Models, &Movers})
	{
		for (UInstancedStaticMeshComponent* Model : *Old)
		{
			Model->DestroyComponent();
		}
		Old->Reset();
	}

	FSurroundings Around = Venues::Surroundings(Venue, UJustFootballSettings::Get().Arena);
	for (const FScenery& Thing : Around.Things)
	{
		UInstancedStaticMeshComponent* Model = AddModel(Thing.Mesh, Thing.Glow, Thing.Roughness);
		Model->SetCastShadow(Thing.bShadow);
		Model->SetNumCustomDataFloats(Thing.Tints.IsEmpty() ? 0 : 3);
		Model->AddInstances(Thing.Places, false);
		for (int32 Index = 0; Index < Thing.Tints.Num(); ++Index)
		{
			Model->SetCustomData(Index, {Thing.Tints[Index].R, Thing.Tints[Index].G, Thing.Tints[Index].B});
		}
		Models.Add(Model);
	}
	for (const FTraffic& Lane : Around.Traffic)
	{
		UInstancedStaticMeshComponent* Mover = AddModel(Lane.Mesh, 0.f, 0.85f);
		for (int32 Index = 0; Index < Lane.Count; ++Index)
		{
			Mover->AddInstance(Lane.At(Index, TrafficTime));
		}
		Movers.Add(Mover);
	}
	Traffic = MoveTemp(Around.Traffic);
}
