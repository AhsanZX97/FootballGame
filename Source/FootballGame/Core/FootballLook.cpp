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

UStaticMesh* FootballLook::Shape(EShape Shape)
{
	switch (Shape)
	{
	case EShape::Sphere: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	case EShape::Cube: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	case EShape::Cylinder: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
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
