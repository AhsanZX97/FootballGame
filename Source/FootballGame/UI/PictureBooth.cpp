#include "UI/PictureBooth.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Player/FootballerAvatar.h"
#include "ShaderCompiler.h"

namespace
{
	/** Up behind the menu's camera. */
	const FVector BoothAt(-8000.0, 0.0, 4000.0);
	constexpr int32 StandCount = 3;
	constexpr double StandGap = 1200.0;

	/** Twice the size the biggest card is drawn at, to smooth the edges. */
	constexpr int32 FilmSize = 256;
	constexpr double FieldOfView = 16.0;
	const FLinearColor BackdropColour(0.62f, 0.83f, 1.0f);

	/** What to point the camera at. */
	struct FFraming
	{
		double Height;

		/** From the top of the picture to the bottom, in cm. */
		double Size;

		/** Degrees the model is turned from facing the camera. */
		double Turn;
	};

	FFraming FramingOf(EPictureOf Of)
	{
		switch (Of)
		{
		case EPictureOf::Face: return {118.0, 66.0, 0.0};
		case EPictureOf::Head: return {131.0, 100.0, 24.0};
		case EPictureOf::Chest: return {80.0, 66.0, -18.0};
		case EPictureOf::Back: return {82.0, 140.0, 155.0};
		case EPictureOf::Hips: return {52.0, 62.0, -18.0};
		case EPictureOf::Legs: return {22.0, 56.0, 32.0};
		case EPictureOf::Bust: return {110.0, 118.0, 14.0};
		default: return {80.0, 168.0, 12.0};
		}
	}

	/** While shaders are still being built things are drawn in grey, which is no good for a picture. Never the case in a packaged game. */
	bool IsPaintReady()
	{
#if WITH_EDITOR
		return !GShaderCompilingManager || !GShaderCompilingManager->IsCompiling();
#else
		return true;
#endif
	}
}

APictureBooth::APictureBooth()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Backdrop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Backdrop"));
	Backdrop->SetupAttachment(RootComponent);
	Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Backdrop->SetCastShadow(false);

	const double HalfHeight = UJustFootballSettings::Get().Footballer.BodyHeight * 0.5;
	for (int32 Index = 0; Index < StandCount; ++Index)
	{
		const auto Name = [Index](const TCHAR* Part) { return FName(*FString::Printf(TEXT("%s%d"), Part, Index)); };
		FBoothStand& Stand = Stands.AddDefaulted_GetRef();
		const FVector Feet(0.0, (Index - (StandCount - 1) * 0.5) * StandGap, 0.0);

		// The avatar places itself as if its parent were the middle of a player's body.
		Stand.Spot = CreateDefaultSubobject<USceneComponent>(Name(TEXT("Spot")));
		Stand.Spot->SetupAttachment(RootComponent);
		Stand.Spot->SetRelativeLocation(Feet + FVector(0.0, 0.0, HalfHeight));
		Stand.Model = CreateDefaultSubobject<UFootballerAvatar>(Name(TEXT("Model")));
		Stand.Model->SetupAttachment(Stand.Spot);

		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name(TEXT("Light")));
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(Feet + FVector(-260.0, -90.0, 250.0));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(16.f);
		Light->SetAttenuationRadius(700.f);
		Light->SetCastShadows(false);

		Stand.Lens = CreateDefaultSubobject<USceneCaptureComponent2D>(Name(TEXT("Lens")));
		Stand.Lens->SetupAttachment(RootComponent);
		Stand.Lens->bCaptureEveryFrame = false;
		Stand.Lens->bCaptureOnMovement = false;
		Stand.Lens->FOVAngle = FieldOfView;
		Stand.Lens->CaptureSource = ESceneCaptureSource::SCS_FinalToneCurveHDR;
		Stand.Lens->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
		FEngineShowFlags& Flags = Stand.Lens->ShowFlags;
		Flags.SetMotionBlur(false);
		Flags.SetBloom(false);
		Flags.SetFog(false);
		Flags.SetAtmosphere(false);
		Flags.SetGlobalIllumination(false);
		Flags.SetAmbientOcclusion(false);
		Flags.SetEyeAdaptation(false);
		Flags.SetDepthOfField(false);
	}
}

void APictureBooth::BeginPlay()
{
	Super::BeginPlay();
	SetActorLocation(BoothAt);

	// Engine shapes are 100cm across.
	Backdrop->SetStaticMesh(FootballLook::Shape(FootballLook::EShape::Cube));
	Backdrop->SetMaterial(0, FootballLook::Paint(this, BackdropColour, 1.1f));
	Backdrop->SetRelativeLocation(FVector(400.0, 0.0, 0.0));
	Backdrop->SetRelativeScale3D(FVector(0.1, 60.0, 30.0));
	for (FBoothStand& Stand : Stands)
	{
		Stand.Model->Build(Looks::Default(EFootballTeam::Home));
	}
}

const FSlateBrush* APictureBooth::Take(FName Name, const FAppearance& Look, EPictureOf Of)
{
	constexpr float Radius = 14.f;

	FLockerPicture* Picture = Pictures.Find(Name);
	const bool bNew = !Picture;
	if (bNew)
	{
		Picture = &Pictures.Add(Name);
		Picture->Film = NewObject<UTextureRenderTarget2D>(this);
		Picture->Film->ClearColor = BackdropColour;
		Picture->Film->RenderTargetFormat = RTF_RGBA8_SRGB;
		Picture->Film->InitAutoFormat(FilmSize, FilmSize);
		Picture->Film->UpdateResourceImmediate(true);

		Picture->Brush = MakeShared<FSlateBrush>();
		Picture->Brush->DrawAs = ESlateBrushDrawType::RoundedBox;
		Picture->Brush->OutlineSettings = FSlateBrushOutlineSettings(Radius);
		Picture->Brush->ImageSize = FVector2f(FilmSize);
		Picture->Brush->SetResourceObject(Picture->Film);
	}
	if (bNew || !(Picture->Look == Look) || Picture->Of != Of)
	{
		Picture->Look = Look;
		Picture->Of = Of;
		Queue.AddUnique(Name);
	}
	return Picture->Brush.Get();
}

void APictureBooth::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!FApp::CanEverRender() || !IsPaintReady())
	{
		return;
	}
	for (FBoothStand& Stand : Stands)
	{
		// One frame to change and one for the picture, because the pose is only worked out at the end of a frame.
		if (!Stand.Taking.IsNone())
		{
			Stand.Lens->TextureTarget = Pictures[Stand.Taking].Film;
			Stand.Lens->CaptureSceneDeferred();
			Stand.Taking = NAME_None;
		}
		else if (!Queue.IsEmpty())
		{
			Stand.Taking = Queue[0];
			Queue.RemoveAt(0);
			Pose(Stand, Pictures[Stand.Taking]);
		}
	}
}

void APictureBooth::Pose(FBoothStand& Stand, const FLockerPicture& Picture)
{
	const FFraming Framing = FramingOf(Picture.Of);
	Stand.Model->Wear(Picture.Look);
	Stand.Model->Animate(0.0, FAvatarMotion());
	Stand.Spot->SetRelativeRotation(FRotator(0.0, 180.0 + Framing.Turn, 0.0));

	const FVector Feet = Stand.Spot->GetRelativeLocation() * FVector(1.0, 1.0, 0.0);
	const double Distance = Framing.Size * 0.5 / FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5));
	Stand.Lens->SetRelativeLocation(Feet + FVector(-Distance, 0.0, Framing.Height));

	Stand.Lens->ShowOnlyComponents.Reset();
	Stand.Lens->ShowOnlyComponent(Backdrop);
	Stand.Lens->ShowOnlyComponent(Stand.Model);
	for (USkeletalMeshComponent* Part : Stand.Model->GetClothes())
	{
		Stand.Lens->ShowOnlyComponent(Part);
	}
	for (UStaticMeshComponent* Piece : Stand.Model->GetPieces())
	{
		Stand.Lens->ShowOnlyComponent(Piece);
	}
}

bool APictureBooth::IsIdle() const
{
	return Queue.IsEmpty() && !Stands.ContainsByPredicate([](const FBoothStand& Stand) { return !Stand.Taking.IsNone(); });
}
