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
	constexpr double FieldOfView = 50.0;
	constexpr double DesignHeight = 1080.0;
	constexpr double DesignWidth = 1920.0;

	/** Far enough to one side that the camera looks straight up the pitch at the goal when they are on the right of the screen. */
	const FVector PlayerAt(440.0, 150.0, 0.0);

	/** In front of the foot nearer the middle of the screen. */
	const FVector BallAt = PlayerAt + FVector(-50.0, -62.0, 0.0);

	/** The sun is off to one side, so without this their face is half in the dark. */
	const FVector FaceLightAt = PlayerAt + FVector(-320.0, 172.0, 230.0);
	constexpr float FaceLightBrightness = 20.f;

	/** Stands some way behind the goal, hiding the city. The rays spread out from behind the logo. */
	const FVector SkyAt(2400.0, 0.0, 300.0);
	constexpr double SkySize = 6000.0;
	constexpr float SkyGlow = 0.7f;
	constexpr int32 RayCount = 12;

	/** Degrees per second. */
	constexpr double RaySpin = 2.5;

	/** Softens the goal and the sky, so the logo and the player stand out from them. */
	constexpr float MenuFstop = 1.4f;

	/** Close up, everything behind the player would be a smear without a smaller aperture. */
	constexpr float LockerFstop = 4.f;

	/** How the camera looks at the player. */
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
		case EStageView::Menu: return {430.0, 84.0, 12.0};
		case EStageView::Behind: return {430.0, 84.0, 150.0};
		case EStageView::Head: return {265.0, 124.0, 20.0};
		case EStageView::Face: return {200.0, 119.0, 0.0};
		case EStageView::Chest: return {330.0, 92.0, 0.0};
		case EStageView::Legs: return {190.0, 34.0, 25.0};
		default: return {430.0, 84.0, 0.0};
		}
	}

	/** The cursor is treated as being this far in front of the camera, which puts it between the camera and the player. */
	constexpr double CursorDepth = 260.0;
}

AMainMenuStage::AMainMenuStage()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetFieldOfView(FieldOfView);
	Camera->bOverrideAspectRatioAxisConstraint = true;

	FPostProcessSettings& Lens = Camera->PostProcessSettings;
	Lens.bOverride_DepthOfFieldFocalDistance = true;
	Lens.DepthOfFieldFocalDistance = ShotFor(EStageView::Menu).Distance;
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

	// The avatar places itself as if its parent were the middle of a player's body, facing the way they do.
	const double HalfHeight = UJustFootballSettings::Get().Footballer.BodyHeight * 0.5;
	USceneComponent* Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetRelativeLocation(PlayerAt + FVector(0.0, 0.0, HalfHeight));

	Player = CreateDefaultSubobject<UFootballerAvatar>(TEXT("Player"));
	Player->SetupAttachment(Body);
	Player->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight));
	Turned = TurnTo = ShotFor(EStageView::Menu).Turn;
}

void AMainMenuStage::BeginPlay()
{
	Super::BeginPlay();
	PaintSky();
	HideGlass();
	Player->Build(ULockerSave::Load()->Worn);
	Ball = GetWorld()->SpawnActor<AMatchBall>();
	Ball->PlaceAt(BallAt);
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
	for (TActorIterator<AFootballArena> Arena(GetWorld()); Arena; ++Arena)
	{
		// The cage has no glass behind the goal, and the gap shows up as a stripe in the sky.
		if (UPrimitiveComponent* Glass = Cast<UPrimitiveComponent>(Arena->GetDefaultSubobjectByName(TEXT("GlassWalls"))))
		{
			Glass->SetVisibility(false);
		}

		// What held it up would be another, at the edge of a wide screen. Only the rails along the top of the boards stay, which are the lowest.
		if (UInstancedStaticMeshComponent* Rails = Cast<UInstancedStaticMeshComponent>(Arena->GetDefaultSubobjectByName(TEXT("Rails"))))
		{
			const auto HeightOf = [Rails](int32 Index)
			{
				FTransform Where;
				Rails->GetInstanceTransform(Index, Where);
				return Where.GetLocation().Z;
			};
			double Lowest = MAX_dbl;
			for (int32 Index = 0; Index < Rails->GetInstanceCount(); ++Index)
			{
				Lowest = FMath::Min(Lowest, HeightOf(Index));
			}
			for (int32 Index = Rails->GetInstanceCount() - 1; Index >= 0; --Index)
			{
				if (HeightOf(Index) > Lowest + 1.0)
				{
					Rails->RemoveInstance(Index);
				}
			}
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
	if (Window.X > 0.0 && Window.Y > 0.0)
	{
		WindowShape = Window.X / Window.Y;
	}
	const bool bNarrow = WindowShape < Camera->AspectRatio;
	Camera->SetAspectRatioAxisConstraint(bNarrow ? AspectRatio_MaintainXFOV : AspectRatio_MaintainYFOV);
}

void AMainMenuStage::LookAlong(const FVector& Origin, const FVector& Direction)
{
	Watched = Origin + Direction * CursorDepth;
}

void AMainMenuStage::Dress(const FAppearance& Look)
{
	Player->Wear(Look);
}

void AMainMenuStage::StandOnTheRight(double InFromTheRight, bool bInFillsWindow)
{
	FromTheRight = InFromTheRight;
	bFillsWindow = bInFillsWindow;
}

double AMainMenuStage::GetAside() const
{
	if (View != EStageView::Menu)
	{
		return ToTheLeft;
	}
	constexpr double Edge = DesignWidth * 0.5;
	const double WindowEdge = bFillsWindow ? FMath::Max(Edge, WindowShape * DesignHeight * 0.5) : Edge;
	return (FromTheRight - WindowEdge) / Edge;
}

bool AMainMenuStage::Poke(const FVector& Origin, const FVector& Direction)
{
	/** To either side of the middle of them, and over their head. Generous, for a thumb. */
	constexpr double Reach = 50.0;
	constexpr double Hat = 25.0;

	const FVector Feet = GetActorLocation() + PlayerAt;
	if (View != EStageView::Menu || Direction.X <= 0.0)
	{
		return false;
	}
	const FVector Hit = Origin + Direction * ((Feet.X - Origin.X) / Direction.X) - Feet;
	return FMath::Abs(Hit.Y) < Reach && Hit.Z > 0.0 && Hit.Z < UJustFootballSettings::Get().Footballer.BodyHeight + Hat && ShowOff.Poke();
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
	ShowOff.Stop();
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

	const FShot Shot = ShotFor(View);
	const double Focus = Shot.Distance * Closeness;
	const double Aside = Focus * GetAside() * FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5));
	const FVector At = PlayerAt + FVector(-Focus, Aside, Shot.Height);
	const double FaceTo = 180.0 - FMath::RadiansToDegrees(FMath::Atan2(Aside, Focus));
	if (!bInPlace)
	{
		bInPlace = true;
		Camera->SetRelativeLocation(At);
		Facing = FaceTo;
		Watched = GetActorLocation() + At;
	}

	if (bSpinning)
	{
		TurnTo += SpinRate * DeltaTime;
		Turned = TurnTo;
	}
	Turned = FMath::FInterpTo(Turned, TurnTo, DeltaTime, GlideRate);

	Camera->SetRelativeLocation(FMath::VInterpTo(Camera->GetRelativeLocation(), At, DeltaTime, GlideRate));
	FPostProcessSettings& Lens = Camera->PostProcessSettings;
	Lens.DepthOfFieldFocalDistance = FMath::FInterpTo(Lens.DepthOfFieldFocalDistance, Focus, DeltaTime, GlideRate);
	Lens.DepthOfFieldFstop = FMath::FInterpTo(Lens.DepthOfFieldFstop, View == EStageView::Menu ? MenuFstop : LockerFstop, DeltaTime, GlideRate);

	Facing = FMath::FInterpTo(Facing, FaceTo, DeltaTime, GlideRate);
	Player->GetAttachParent()->SetRelativeRotation(FRotator(0.0, Facing + Turned, 0.0));
}

void AMainMenuStage::MovePlayer(double DeltaTime)
{
	const double HalfHeight = UJustFootballSettings::Get().Footballer.BodyHeight * 0.5;
	FAvatarMotion Motion;
	if (View == EStageView::Menu)
	{
		switch (ShowOff.Tick(DeltaTime))
		{
		case EShowOffCue::Cheer: Player->Play(EAvatarAction::Celebrate); break;
		case EShowOffCue::TakeOff: Player->Play(EAvatarAction::None); Player->Tumble(false); break;
		case EShowOffCue::Land: Player->Jiggle(); break;
		default: break;
		}
		Motion.bAirborne = ShowOff.IsInAir();
		Motion.JumpCharge = ShowOff.GetCrouch();

		// Measured from the middle of the body.
		const FVector Eyes(0.0, 0.0, HalfHeight * 0.6);
		Motion.LocalBall = Player->GetAttachParent()->GetComponentTransform().InverseTransformPositionNoScale(Watched) - Eyes;
	}
	Player->GetAttachParent()->SetRelativeLocation(PlayerAt + FVector(0.0, 0.0, HalfHeight + ShowOff.GetHeight()));
	Player->Animate(DeltaTime, Motion);
}

void AMainMenuStage::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	FitWindow();
	MoveCamera(DeltaTime);
	MovePlayer(DeltaTime);
	Rays->AddLocalRotation(FRotator(0.0, 0.0, RaySpin * DeltaTime));
}
