#include "Core/FootballLook.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	UMaterialInterface* LoadMaterial(const TCHAR* Path)
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path);
		return Material ? Material : UMaterial::GetDefaultMaterial(MD_Surface);
	}
}

FLinearColor FootballLook::PowerUpColour(EPowerUp Kind)
{
	switch (Kind)
	{
	case EPowerUp::Giant: return FLinearColor(0.50f, 1.00f, 0.02f);
	case EPowerUp::Turbo: return FLinearColor(1.00f, 0.80f, 0.02f);
	case EPowerUp::Fireball: return FLinearColor(1.00f, 0.22f, 0.01f);
	case EPowerUp::Magnet: return FLinearColor(1.00f, 0.03f, 0.45f);
	case EPowerUp::Freeze: return FLinearColor(0.20f, 0.75f, 1.00f);
	case EPowerUp::Shrink: return FLinearColor(0.45f, 0.08f, 1.00f);
	case EPowerUp::Dizzy: return FLinearColor(1.00f, 0.45f, 0.80f);
	case EPowerUp::BeachBall: return FLinearColor(0.00f, 0.85f, 0.65f);
	case EPowerUp::MoonGravity: return FLinearColor(0.62f, 0.55f, 1.00f);
	}
	return FLinearColor::White;
}

FLinearColor FootballLook::Rainbow(double Around)
{
	return FLinearColor(static_cast<float>(FMath::Frac(Around) * 360.0), 0.95f, 1.f).HSVToLinearRGB();
}

UStaticMesh* FootballLook::Shape(EShape Shape)
{
	switch (Shape)
	{
	case EShape::Sphere: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	case EShape::Cube: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	case EShape::Cylinder: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	case EShape::Cone: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	}
	return nullptr;
}

UMaterialInstanceDynamic* FootballLook::Paint(UObject* Outer, const FLinearColor& Colour, float Glow, float Roughness)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(LoadMaterial(TEXT("/Game/Materials/M_Paint.M_Paint")), Outer);
	Material->SetVectorParameterValue(TEXT("Colour"), Colour);
	Material->SetScalarParameterValue(TEXT("Glow"), Glow);
	Material->SetScalarParameterValue(TEXT("Roughness"), Roughness);
	return Material;
}

UMaterialInstanceDynamic* FootballLook::Cloth(UObject* Outer, const FLinearColor& Colour, float Roughness, TOptional<FLinearColor> Stripe)
{
	/** Lifts the players' own colours out of the green light coming off the grass. */
	constexpr float Fill = 0.2f;

	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(LoadMaterial(TEXT("/Game/Materials/M_Footballer.M_Footballer")), Outer);
	Material->SetScalarParameterValue(TEXT("Glow"), Fill);
	Material->SetVectorParameterValue(TEXT("Colour"), Colour);
	Material->SetVectorParameterValue(TEXT("Accent"), Stripe.Get(Colour));
	Material->SetScalarParameterValue(TEXT("Stripes"), Stripe.IsSet() ? 1.f : 0.f);
	Material->SetScalarParameterValue(TEXT("Roughness"), Roughness);
	return Material;
}

UMaterialInstanceDynamic* FootballLook::Glass(UObject* Outer, const FLinearColor& Colour, float Opacity)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(LoadMaterial(TEXT("/Game/Materials/M_Glass.M_Glass")), Outer);
	Material->SetVectorParameterValue(TEXT("Colour"), Colour);
	Material->SetScalarParameterValue(TEXT("Opacity"), Opacity);
	return Material;
}

UMaterialInstanceDynamic* FootballLook::Aura(UObject* Outer, const FLinearColor& Colour, float Glow, float Fill, float Rim)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(LoadMaterial(TEXT("/Game/Materials/M_Aura.M_Aura")), Outer);
	Material->SetVectorParameterValue(TEXT("Colour"), Colour);
	Material->SetScalarParameterValue(TEXT("Glow"), Glow);
	Material->SetScalarParameterValue(TEXT("Fill"), Fill);
	Material->SetScalarParameterValue(TEXT("Rim"), Rim);
	return Material;
}

UMaterialInterface* FootballLook::Outline()
{
	return LoadMaterial(TEXT("/Game/Materials/M_Outline.M_Outline"));
}

UMaterialInterface* FootballLook::Rim()
{
	return LoadMaterial(TEXT("/Game/Materials/M_Rim.M_Rim"));
}

UMaterialInterface* FootballLook::Spark()
{
	return LoadMaterial(TEXT("/Game/Materials/M_Spark.M_Spark"));
}
