#include "Core/FootballLook.h"
#include "Components/MeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Match/VenueLook.h"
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
	case EShape::Plane: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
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

UMaterialInstanceDynamic* FootballLook::Coat(UMeshComponent& Mesh, FName Slot, ECoat Coat)
{
	const int32 Index = Mesh.GetMaterialIndex(Slot);
	if (Index == INDEX_NONE)
	{
		return nullptr;
	}
	const auto Base = [Coat]()
	{
		switch (Coat)
		{
		case ECoat::Kit: return LoadMaterial(TEXT("/Game/Materials/M_Kit.M_Kit"));
		case ECoat::Face: return LoadMaterial(TEXT("/Game/Materials/M_Face.M_Face"));
		case ECoat::Item: return LoadMaterial(TEXT("/Game/Materials/M_Item.M_Item"));
		case ECoat::Hair: return LoadMaterial(TEXT("/Game/Materials/M_Hair.M_Hair"));
		default: return LoadMaterial(TEXT("/Game/Materials/M_Footballer.M_Footballer"));
		}
	}();
	UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Mesh.GetMaterial(Index));
	if (!Paint || Paint->Parent != Base)
	{
		/** Lifts the players' own colours out of the green light coming off the grass. */
		constexpr float Fill = 0.2f;

		Paint = UMaterialInstanceDynamic::Create(Base, &Mesh);
		Paint->SetScalarParameterValue(TEXT("Glow"), Fill);
		Mesh.SetMaterial(Index, Paint);
	}
	return Paint;
}

void FootballLook::Dye(UMeshComponent& Mesh, FName Slot, const FLinearColor& Colour, float Roughness)
{
	if (UMaterialInstanceDynamic* Paint = Coat(Mesh, Slot, ECoat::Plain))
	{
		Paint->SetVectorParameterValue(TEXT("Colour"), Colour);
		Paint->SetScalarParameterValue(TEXT("Roughness"), Roughness);
	}
}

UMaterialInstanceDynamic* FootballLook::FaceIcon()
{
	return UMaterialInstanceDynamic::Create(LoadMaterial(TEXT("/Game/Materials/M_FaceIcon.M_FaceIcon")), GetTransientPackage());
}

UMaterialInstanceDynamic* FootballLook::Glass(UObject* Outer, const FLinearColor& Colour, float Opacity)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(LoadMaterial(TEXT("/Game/Materials/M_Glass.M_Glass")), Outer);
	Material->SetVectorParameterValue(TEXT("Colour"), Colour);
	Material->SetScalarParameterValue(TEXT("Opacity"), Opacity);
	return Material;
}

UMaterialInstanceDynamic* FootballLook::Scenery(UObject* Outer, float Glow, float Roughness)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(LoadMaterial(TEXT("/Game/Materials/M_Scenery.M_Scenery")), Outer);
	Material->SetScalarParameterValue(TEXT("Glow"), Glow);
	Material->SetScalarParameterValue(TEXT("Roughness"), Roughness);
	return Material;
}

UMaterialInstanceDynamic* FootballLook::Fence(UObject* Outer, const FVenueFence& Fence)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(LoadMaterial(TEXT("/Game/Materials/M_Fence.M_Fence")), Outer);
	Material->SetVectorParameterValue(TEXT("Colour"), Fence.Colour);
	Material->SetScalarParameterValue(TEXT("Opacity"), Fence.Opacity);
	Material->SetScalarParameterValue(TEXT("Fill"), Fence.Fill);
	Material->SetScalarParameterValue(TEXT("Spacing"), Fence.Spacing);
	Material->SetScalarParameterValue(TEXT("Width"), Fence.Width);
	Material->SetScalarParameterValue(TEXT("Slant"), Fence.bSlant ? 1.f : 0.f);
	return Material;
}

UMaterialInstanceDynamic* FootballLook::Sky(UObject* Outer, const FVenueSky& Sky, const FVector& ToSun)
{
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(LoadMaterial(TEXT("/Game/Materials/M_Sky.M_Sky")), Outer);
	Material->SetVectorParameterValue(TEXT("Zenith"), Sky.Zenith);
	Material->SetVectorParameterValue(TEXT("Horizon"), Sky.Horizon);
	Material->SetVectorParameterValue(TEXT("Below"), Sky.Below);
	Material->SetVectorParameterValue(TEXT("Sun"), Sky.Sun);
	Material->SetVectorParameterValue(TEXT("SunWay"), FLinearColor(ToSun));
	Material->SetScalarParameterValue(TEXT("SunSize"), Sky.SunSize);
	Material->SetScalarParameterValue(TEXT("Stars"), Sky.Stars);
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
