#include "UI/MainMenuStage.h"
#include "Ball/MatchBall.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Match/FootballArena.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/FootballerAvatar.h"

namespace
{
	// Looking up the pitch at the orange goal, with blue on the left and orange on the right, like the logo.
	const FVector CameraAt(-60.0, 0.0, 105.0);
	constexpr double CameraPitch = -1.0;
	constexpr double FieldOfView = 50.0;

	constexpr double PlayersX = 440.0;
	constexpr double PlayersY = 172.0;

	/** How far each player is turned in toward the middle of the screen. */
	constexpr double TurnedIn = 24.0;

	/** The sun is off to one side, so without this their faces are half in the dark. */
	const FVector FaceLightAt(120.0, 0.0, 230.0);
	constexpr float FaceLightBrightness = 20.f;

	/** Stands some way behind the goal, hiding the city. The rays spread out from behind the logo. */
	const FVector SkyAt(2400.0, 0.0, 300.0);
	constexpr double SkySize = 6000.0;
	constexpr float SkyGlow = 0.7f;
	constexpr int32 RayCount = 12;

	/** Degrees per second. */
	constexpr double RaySpin = 2.5;

	/** The cursor is treated as being this far in front of the camera, which puts it between the camera and the players. */
	constexpr double CursorDepth = 260.0;
}

AMainMenuStage::AMainMenuStage()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetRelativeLocationAndRotation(CameraAt, FRotator(CameraPitch, 0.0, 0.0));
	Camera->SetFieldOfView(FieldOfView);
	Camera->bOverrideAspectRatioAxisConstraint = true;

	// Softens the goal and the sky, so the logo and the players stand out from them.
	FPostProcessSettings& Lens = Camera->PostProcessSettings;
	Lens.bOverride_DepthOfFieldFocalDistance = true;
	Lens.DepthOfFieldFocalDistance = PlayersX - CameraAt.X;
	Lens.bOverride_DepthOfFieldFstop = true;
	Lens.DepthOfFieldFstop = 1.4f;
	Lens.bOverride_DepthOfFieldSensorWidth = true;
	Lens.DepthOfFieldSensorWidth = 60.f;

	FaceLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FaceLight"));
	FaceLight->SetupAttachment(RootComponent);
	FaceLight->SetRelativeLocation(FaceLightAt);
	FaceLight->SetIntensityUnits(ELightUnits::Candelas);
	FaceLight->SetIntensity(FaceLightBrightness);
	FaceLight->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
	FaceLight->SetCastShadows(false);

	Sky = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sky"));
	Rays = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rays"));
	for (UStaticMeshComponent* Part : {Sky.Get(), static_cast<UStaticMeshComponent*>(Rays.Get())})
	{
		Part->SetupAttachment(RootComponent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);

		// Otherwise the glow turns the grass teal.
		Part->SetAffectDynamicIndirectLighting(false);
	}

	Home = AddFootballer(TEXT("Home"), -1.0);
	Away = AddFootballer(TEXT("Away"), 1.0);
	Watched = CameraAt;
}

UFootballerAvatar* AMainMenuStage::AddFootballer(const TCHAR* Name, double Side)
{
	// The avatar places itself as if its parent were the middle of a player's body, facing the way they do.
	const double HalfHeight = UJustFootballSettings::Get().Footballer.BodyHeight * 0.5;
	USceneComponent* Body = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("%sBody"), Name));
	Body->SetupAttachment(RootComponent);
	Body->SetRelativeLocationAndRotation(FVector(PlayersX, PlayersY * Side, HalfHeight), FRotator(0.0, 180.0 + TurnedIn * Side, 0.0));

	UFootballerAvatar* Avatar = CreateDefaultSubobject<UFootballerAvatar>(Name);
	Avatar->SetupAttachment(Body);
	Avatar->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight));
	return Avatar;
}

void AMainMenuStage::BeginPlay()
{
	Super::BeginPlay();
	PaintSky();
	HideGlass();
	Home->Build(EFootballTeam::Home);
	Away->Build(EFootballTeam::Away);
	GetWorld()->SpawnActor<AMatchBall>()->PlaceAt(FVector(PlayersX - 55.0, -PlayersY + 48.0, 0.0));
}

void AMainMenuStage::PaintSky()
{
	constexpr double Thickness = 10.0;

	// Engine shapes are 100cm across.
	Sky->SetStaticMesh(FootballLook::Shape(FootballLook::EShape::Cube));
	Sky->SetMaterial(0, FootballLook::Paint(this, FLinearColor(0.01f, 0.30f, 0.90f), SkyGlow));
	Sky->SetRelativeLocation(SkyAt + FVector(Thickness * 2.0, 0.0, 0.0));
	Sky->SetRelativeScale3D(FVector(Thickness, SkySize, SkySize) / 100.0);

	// Each ray is a cone squashed flat, with its point in the middle.
	Rays->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")));
	Rays->SetMaterial(0, FootballLook::Paint(this, FLinearColor(0.05f, 0.45f, 1.0f), SkyGlow));
	Rays->SetRelativeLocation(SkyAt);
	const double Length = SkySize * 0.5;
	const double Width = UE_DOUBLE_PI * Length / RayCount;
	for (int32 Index = 0; Index < RayCount; ++Index)
	{
		const FQuat Turn(FVector::ForwardVector, UE_DOUBLE_TWO_PI * Index / RayCount);
		Rays->AddInstance(FTransform(Turn, Turn.GetUpVector() * -Length * 0.5, FVector(Thickness, Width, Length) / 100.0));
	}
}

void AMainMenuStage::HideGlass()
{
	// The cage has no glass behind the goal, and the gap shows up as a stripe in the sky.
	for (TActorIterator<AFootballArena> Arena(GetWorld()); Arena; ++Arena)
	{
		if (UPrimitiveComponent* Glass = Cast<UPrimitiveComponent>(Arena->GetDefaultSubobjectByName(TEXT("GlassWalls"))))
		{
			Glass->SetVisibility(false);
		}
	}
}

void AMainMenuStage::FitWindow()
{
	FVector2D Window = FVector2D::ZeroVector;
	if (const UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->GetViewportSize(Window);
	}
	const bool bNarrow = Window.X < Window.Y * Camera->AspectRatio;
	Camera->SetAspectRatioAxisConstraint(bNarrow ? AspectRatio_MaintainXFOV : AspectRatio_MaintainYFOV);
}

void AMainMenuStage::LookAlong(const FVector& Origin, const FVector& Direction)
{
	Watched = Origin + Direction * CursorDepth;
}

void AMainMenuStage::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	FitWindow();
	Rays->AddLocalRotation(FRotator(0.0, 0.0, RaySpin * DeltaTime));

	// Measured from the middle of the body.
	const FVector Eyes(0.0, 0.0, UJustFootballSettings::Get().Footballer.BodyHeight * 0.3);
	for (UFootballerAvatar* Avatar : {Home.Get(), Away.Get()})
	{
		FAvatarMotion Standing;
		Standing.LocalBall = Avatar->GetAttachParent()->GetComponentTransform().InverseTransformPositionNoScale(Watched) - Eyes;
		Avatar->Animate(DeltaTime, Standing);
	}
}
