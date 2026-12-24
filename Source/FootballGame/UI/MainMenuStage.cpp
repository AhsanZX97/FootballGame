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
#include "Locker/LockerSave.h"
#include "Match/FootballArena.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/FootballerAvatar.h"

namespace
{
	// Looking up the pitch at the orange goal, with blue on the left and orange on the right, like the logo.
	constexpr double CameraAtX = -60.0;
	const FVector CameraAt(CameraAtX, 0.0, 105.0);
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

	constexpr double MenuFocus = PlayersX - CameraAtX;
	constexpr float MenuFstop = 1.4f;

	/** How far left of the middle the player stands while they are being dressed, where 1 is the edge of the screen. */
	constexpr double ToTheLeft = 0.27;

	/** How the camera looks at the player in the locker. */
	struct FShot
	{
		double Distance;
		double Height;

		/** Degrees they are turned from facing the camera. */
		double Turn;
	};

	FShot ShotFor(EStageView View)
	{
		switch (View)
		{
		case EStageView::Behind: return {430.0, 84.0, 150.0};
		case EStageView::Head: return {265.0, 124.0, 20.0};
		case EStageView::Face: return {200.0, 119.0, 0.0};
		case EStageView::Chest: return {330.0, 92.0, 0.0};
		case EStageView::Legs: return {190.0, 34.0, 25.0};
		default: return {430.0, 84.0, 0.0};
		}
	}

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
	Lens.DepthOfFieldFocalDistance = MenuFocus;
	Lens.bOverride_DepthOfFieldFstop = true;
	Lens.DepthOfFieldFstop = MenuFstop;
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
	Facing = 180.0 - TurnedIn;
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
	const FAppearance Look = ULockerSave::Load()->Worn;
	Home->Build(Look);
	Away->Build(Looks::RivalOf(Look));
	Ball = GetWorld()->SpawnActor<AMatchBall>();
	Ball->PlaceAt(FVector(PlayersX - 55.0, -PlayersY + 48.0, 0.0));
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

void AMainMenuStage::Dress(const FAppearance& Look)
{
	Home->Wear(Look);
	Away->Wear(Looks::RivalOf(Look));
	Away->SetVisibility(View == EStageView::Menu, true);
}

void AMainMenuStage::Show(EStageView NewView)
{
	const bool bMenu = NewView == EStageView::Menu;
	if (View != NewView)
	{
		Closeness = 1.0;

		// The short way round, however many times they have been spun.
		Turned = FMath::UnwindDegrees(Turned);
		TurnTo = ShotFor(NewView).Turn;
	}
	View = NewView;
	bSpinning &= !bMenu;
	Away->SetVisibility(bMenu, true);
	Ball->SetActorHiddenInGame(!bMenu);
}

void AMainMenuStage::Turn(double Degrees)
{
	Turned += Degrees;
	TurnTo = Turned;
}

void AMainMenuStage::Zoom(double Steps)
{
	constexpr double Step = 0.9;
	Closeness = FMath::Clamp(Closeness * FMath::Pow(Step, Steps), 0.6, 1.15);
}

void AMainMenuStage::MoveCamera(double DeltaTime)
{
	constexpr double GlideRate = 6.0;
	constexpr double SpinRate = 70.0;

	/** Close up, everything behind the player would be a smear without a smaller aperture. */
	constexpr float LockerFstop = 4.f;

	FVector At = CameraAt;
	double Pitch = CameraPitch;
	double Focus = MenuFocus;
	double FaceTo = 180.0 - TurnedIn;
	if (View != EStageView::Menu)
	{
		const FShot Shot = ShotFor(View);
		Focus = Shot.Distance * Closeness;
		const double Aside = Focus * ToTheLeft * FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5));
		At = FVector(PlayersX - Focus, -PlayersY + Aside, Shot.Height);
		Pitch = 0.0;
		FaceTo = 180.0 - FMath::RadiansToDegrees(FMath::Atan2(Aside, Focus));
	}

	if (bSpinning)
	{
		TurnTo += SpinRate * DeltaTime;
		Turned = TurnTo;
	}
	Turned = FMath::FInterpTo(Turned, View == EStageView::Menu ? 0.0 : TurnTo, DeltaTime, GlideRate);

	Camera->SetRelativeLocation(FMath::VInterpTo(Camera->GetRelativeLocation(), At, DeltaTime, GlideRate));
	Camera->SetRelativeRotation(FMath::RInterpTo(Camera->GetRelativeRotation(), FRotator(Pitch, 0.0, 0.0), DeltaTime, GlideRate));
	FPostProcessSettings& Lens = Camera->PostProcessSettings;
	Lens.DepthOfFieldFocalDistance = FMath::FInterpTo(Lens.DepthOfFieldFocalDistance, Focus, DeltaTime, GlideRate);
	Lens.DepthOfFieldFstop = FMath::FInterpTo(Lens.DepthOfFieldFstop, View == EStageView::Menu ? MenuFstop : LockerFstop, DeltaTime, GlideRate);

	Facing = FMath::FInterpTo(Facing, FaceTo, DeltaTime, GlideRate);
	Home->GetAttachParent()->SetRelativeRotation(FRotator(0.0, Facing + Turned, 0.0));
}

void AMainMenuStage::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	FitWindow();
	MoveCamera(DeltaTime);
	Rays->AddLocalRotation(FRotator(0.0, 0.0, RaySpin * DeltaTime));

	// Measured from the middle of the body.
	const FVector Eyes(0.0, 0.0, UJustFootballSettings::Get().Footballer.BodyHeight * 0.3);
	for (UFootballerAvatar* Avatar : {Home.Get(), Away.Get()})
	{
		FAvatarMotion Standing;
		if (View == EStageView::Menu)
		{
			Standing.LocalBall = Avatar->GetAttachParent()->GetComponentTransform().InverseTransformPositionNoScale(Watched) - Eyes;
		}
		Avatar->Animate(DeltaTime, Standing);
	}
}
