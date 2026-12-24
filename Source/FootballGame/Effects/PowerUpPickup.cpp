#include "Effects/PowerUpPickup.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FootballLook.h"
#include "Effects/PowerUpIcon.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr double BubbleWidth = 132.0;
	constexpr double RimWidth = BubbleWidth + 2.0;
	constexpr double OutlineWidth = 4.0;

	/** The parts are laid out for a bubble of BubbleWidth, then everything is shrunk by this. */
	constexpr double ShownSize = 0.7;
	constexpr double LightBrightness = 3.5;

	UStaticMeshComponent* AddShape(AActor* Owner, const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Shape = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Shape->SetupAttachment(Parent);
		Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shape->SetCastShadow(false);
		return Shape;
	}
}

APowerUpPickup::APowerUpPickup()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Float = CreateDefaultSubobject<USceneComponent>(TEXT("Float"));
	Float->SetupAttachment(RootComponent);
	Spinner = CreateDefaultSubobject<USceneComponent>(TEXT("Spinner"));
	Spinner->SetupAttachment(Float);
	Bubble = AddShape(this, TEXT("Bubble"), Float);
	Rim = AddShape(this, TEXT("Rim"), Float);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Float);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetAttenuationRadius(420.f);
	Light->SetCastShadows(false);
}

void APowerUpPickup::Build(EPowerUp Kind)
{
	const FLinearColor Colour = FootballLook::PowerUpColour(Kind);

	Bubble->SetStaticMesh(FootballLook::Shape(FootballLook::EShape::Sphere));
	Bubble->SetRelativeScale3D(FVector(BubbleWidth / 100.0));
	Bubble->SetMaterial(0, FootballLook::Aura(this, Colour, 1.0f, 0.22f, 0.6f));

	Rim->SetStaticMesh(FootballLook::Shape(FootballLook::EShape::Sphere));
	Rim->SetRelativeScale3D(FVector(RimWidth / 100.0));
	Rim->SetMaterial(0, FootballLook::Rim());
	Rim->SetTranslucentSortPriority(1);

	Light->SetLightColor(Colour);

	const auto AddPart = [this](const FIconPart& Part, const FVector& Size, UMaterialInterface* Material)
	{
		UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(this);
		Shape->SetupAttachment(Spinner);
		Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shape->SetCastShadow(false);
		Shape->SetStaticMesh(FootballLook::Shape(Part.Shape));
		Shape->SetRelativeTransform(FTransform(Part.Rotation, Part.Location, Size / 100.0));
		Shape->SetMaterial(0, Material);
		Shape->RegisterComponent();
	};
	for (const FIconPart& Part : PowerUpIcon::PartsOf(Kind))
	{
		AddPart(Part, Part.Size, FootballLook::Paint(this, Part.Colour, 0.35f, 0.35f));
		AddPart(Part, Part.Size + FVector(OutlineWidth * 2.0), FootballLook::Outline());
	}
	Show(0.0, 1.0);
}

void APowerUpPickup::Show(double Age, double Lifetime)
{
	constexpr double PopTime = 0.45;
	constexpr double BobHeight = 9.0;
	constexpr double SpinRate = 95.0;
	constexpr double LeavingTime = 2.5;
	constexpr double FlashRate = 5.0;

	// Springs out past full size, then settles.
	const double T = FMath::Clamp(Age / PopTime, 0.0, 1.0);
	const double Pop = 1.0 + 2.7 * FMath::Cube(T - 1.0) + 1.7 * FMath::Square(T - 1.0);

	// Flashes when it is about to go.
	const bool bLeaving = Lifetime - Age < LeavingTime;
	const bool bShown = !bLeaving || FMath::Frac(Age * FlashRate) < 0.6;

	Float->SetRelativeLocation(FVector(0.0, 0.0, FloatHeight + BobHeight * FMath::Sin(Age * 2.6)));
	Float->SetRelativeScale3D(FVector(ShownSize * FMath::Max(0.01, Pop) * (bShown ? 1.0 : 0.85)));
	Spinner->SetRelativeRotation(FRotator(0.0, 180.0 + Age * SpinRate, 0.0));

	Light->SetIntensity(LightBrightness * T * (bShown ? 1.0 : 0.3));
}
