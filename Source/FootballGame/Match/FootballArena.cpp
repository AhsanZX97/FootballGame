#include "Match/FootballArena.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/SkyLight.h"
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

	/** Set by eye so that shade on a phone looks like it does on a computer. */
	constexpr float PhoneSkyIntensity = 0.6f;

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
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	LightGrass = AddGroup(TEXT("LightGrass"));
	DarkGrass = AddGroup(TEXT("DarkGrass"));
	Lines = AddGroup(TEXT("Lines"));
	CentreCircle = AddGroup(TEXT("CentreCircle"));
	Boards = AddGroup(TEXT("Boards"));
	Rails = AddGroup(TEXT("Rails"));
	GlassWalls = AddGroup(TEXT("GlassWalls"));
	HomeGoal = AddGroup(TEXT("HomeGoal"));
	AwayGoal = AddGroup(TEXT("AwayGoal"));
	Nets = AddGroup(TEXT("Nets"));
	Rooftops = AddGroup(TEXT("Rooftops"));
	TallRooftops = AddGroup(TEXT("TallRooftops"));
	GlassWalls->SetCastShadow(false);
	Nets->SetCastShadow(false);
	Rails->SetCastShadow(false);
	Lines->SetCastShadow(false);
	CentreCircle->SetCastShadow(false);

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
	if (GetWorld()->GetFeatureLevel() == ERHIFeatureLevel::ES3_1)
	{
		LightShadeOnPhones();
	}
}

void AFootballArena::LightShadeOnPhones()
{
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
	{
		USkyLightComponent* Light = It->GetLightComponent();
		Light->SetRealTimeCapture(false);
		Light->SourceType = SLS_SpecifiedCubemap;
		Light->SetCubemap(PhoneSky);
		Light->SetIntensity(PhoneSkyIntensity);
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

	using FootballLook::EShape;
	UStaticMesh* Cube = FootballLook::Shape(EShape::Cube);
	UStaticMesh* Rod = FootballLook::Shape(EShape::Cylinder);

	const auto Prepare = [](UInstancedStaticMeshComponent* Group, UStaticMesh* Mesh, UMaterialInterface* Material)
	{
		Group->ClearInstances();
		Group->SetStaticMesh(Mesh);
		Group->SetMaterial(0, Material);
	};

	const FLinearColor White(0.95f, 0.97f, 1.0f);
	Prepare(LightGrass, Cube, FootballLook::Paint(this, FLinearColor(0.13f, 0.47f, 0.17f), 0.f, 0.95f));
	Prepare(DarkGrass, Cube, FootballLook::Paint(this, FLinearColor(0.09f, 0.37f, 0.13f), 0.f, 0.95f));
	Prepare(Lines, Cube, FootballLook::Paint(this, White, 0.15f));
	Prepare(CentreCircle, Cube, FootballLook::Paint(this, White, 0.15f));
	Prepare(Boards, Cube, FootballLook::Paint(this, FLinearColor(0.06f, 0.09f, 0.20f)));
	Prepare(Rails, Rod, FootballLook::Paint(this, FLinearColor(1.0f, 0.78f, 0.25f), 0.8f));
	Prepare(GlassWalls, Cube, FootballLook::Glass(this, FLinearColor(0.55f, 0.80f, 1.0f), 0.07f));
	Prepare(HomeGoal, Rod, FootballLook::Paint(this, FMath::Lerp(White, FootballLook::HomeColour, 0.85f), 0.3f));
	Prepare(AwayGoal, Rod, FootballLook::Paint(this, FMath::Lerp(White, FootballLook::AwayColour, 0.85f), 0.3f));
	Prepare(Nets, Rod, FootballLook::Paint(this, White, 0.1f));
	Prepare(Rooftops, Cube, FootballLook::Paint(this, FLinearColor(0.52f, 0.20f, 0.13f)));
	Prepare(TallRooftops, Cube, FootballLook::Paint(this, FLinearColor(0.17f, 0.17f, 0.36f)));

	BuildPitch();
	BuildCage();
	BuildGoals();
	BuildCity();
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

void AFootballArena::BuildCage()
{
	constexpr double Thickness = 16.0;
	constexpr double RailRadius = 6.0;
	constexpr double BlockerDepth = 50.0;

	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
	const double X = Arena.HalfLength + Thickness * 0.5;
	const double Y = Arena.HalfWidth + Thickness * 0.5;
	const double GlassZ = BoardHeight + GlassHeight * 0.5;
	const double GoalEdge = Arena.GoalHalfWidth + Arena.PostRadius * 2.0;

	for (const double Side : {-1.0, 1.0})
	{
		// Along the touchlines.
		AddBlock(Boards, FVector(0, Side * Y, BoardHeight * 0.5), FVector(Arena.HalfLength * 2.0 + Thickness * 2.0, Thickness, BoardHeight));
		AddBlock(GlassWalls, FVector(0, Side * Y, GlassZ), FVector(Arena.HalfLength * 2.0, 3.0, GlassHeight));
		AddRod(Rails, FVector(-X, Side * Y, BoardHeight), FVector(X, Side * Y, BoardHeight), RailRadius);
		AddRod(Rails, FVector(-X, Side * Y, BoardHeight + GlassHeight), FVector(X, Side * Y, BoardHeight + GlassHeight), RailRadius * 0.7);

		// Behind the goals, either side of the mouth and over the bar.
		for (const double Flank : {-1.0, 1.0})
		{
			const double PanelWidth = Arena.HalfWidth - GoalEdge;
			const double PanelY = Flank * (GoalEdge + PanelWidth * 0.5);
			AddBlock(Boards, FVector(Side * X, PanelY, BoardHeight * 0.5), FVector(Thickness, PanelWidth, BoardHeight));
			AddBlock(GlassWalls, FVector(Side * X, PanelY, GlassZ), FVector(3.0, PanelWidth, GlassHeight));
			AddRod(Rails, FVector(Side * X, Flank * GoalEdge, BoardHeight), FVector(Side * X, Flank * Y, BoardHeight), RailRadius);
			AddRod(Rails, FVector(Side * X, Flank * Y, 0), FVector(Side * X, Flank * Y, BoardHeight + GlassHeight), RailRadius * 1.6);
		}
		AddRod(Rails, FVector(Side * X, -Y, BoardHeight + GlassHeight), FVector(Side * X, Y, BoardHeight + GlassHeight), RailRadius * 0.7);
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
