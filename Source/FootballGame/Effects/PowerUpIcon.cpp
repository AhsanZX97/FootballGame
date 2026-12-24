#include "Effects/PowerUpIcon.h"

namespace
{
	using FootballLook::EShape;

	const FLinearColor White(0.95f, 0.97f, 1.0f);

	/** Points are across and up, on the plane that faces the camera. */
	FVector At(double Across, double Up)
	{
		return FVector(0.0, Across, Up);
	}

	FIconPart Ball(const FVector& Centre, double Width, const FLinearColor& Colour)
	{
		return {EShape::Sphere, Centre, FVector(Width), FQuat::Identity, Colour};
	}

	/** A block running from one point to another. */
	FIconPart Bar(const FVector& From, const FVector& To, double Thickness, const FLinearColor& Colour)
	{
		const FVector Along = To - From;
		return {EShape::Cube, (From + To) * 0.5, FVector(Thickness, Thickness, Along.Size()), FRotationMatrix::MakeFromZ(Along).ToQuat(), Colour};
	}

	/** Bars crossing at a point: three make a star, or a snowflake. */
	void AddStar(TArray<FIconPart>& Parts, const FVector& Centre, double Width, double Thickness, const FLinearColor& Colour)
	{
		for (int32 Arm = 0; Arm < 3; ++Arm)
		{
			const double Angle = UE_DOUBLE_PI * Arm / 3.0;
			const FVector Reach = At(FMath::Sin(Angle), FMath::Cos(Angle)) * Width * 0.5;
			Parts.Add(Bar(Centre - Reach, Centre + Reach, Thickness, Colour));
		}
	}

	/** Up is 1 for a growing arrow and -1 for a shrinking one. */
	void AddArrow(TArray<FIconPart>& Parts, double Up, const FLinearColor& Colour)
	{
		const FQuat Turned = Up > 0.0 ? FQuat::Identity : FQuat(FVector::ForwardVector, UE_DOUBLE_PI);
		Parts.Add({EShape::Cone, At(0.0, 18.0 * Up), FVector(64.0, 64.0, 48.0), Turned, Colour});
		Parts.Add({EShape::Cylinder, At(0.0, -22.0 * Up), FVector(28.0, 28.0, 38.0), Turned, White});
	}
}

TArray<FIconPart> PowerUpIcon::PartsOf(EPowerUp Kind)
{
	const FLinearColor Colour = FootballLook::PowerUpColour(Kind);
	TArray<FIconPart> Parts;
	switch (Kind)
	{
	case EPowerUp::Giant:
		AddArrow(Parts, 1.0, Colour);
		break;

	case EPowerUp::Shrink:
		AddArrow(Parts, -1.0, Colour);
		break;

	case EPowerUp::Turbo:
		Parts.Add(Bar(At(16.0, 44.0), At(-12.0, 0.0), 17.0, Colour));
		Parts.Add(Bar(At(-16.0, 3.0), At(17.0, 3.0), 15.0, Colour));
		Parts.Add(Bar(At(13.0, 5.0), At(-10.0, -44.0), 13.0, Colour));
		break;

	case EPowerUp::Fireball:
		Parts.Add(Ball(At(0.0, -12.0), 56.0, Colour));
		Parts.Add({EShape::Cone, At(0.0, 22.0), FVector(46.0, 46.0, 50.0), FQuat::Identity, Colour});
		Parts.Add({EShape::Cone, At(-18.0, 12.0), FVector(24.0, 24.0, 34.0), FQuat::Identity, Colour});
		Parts.Add({EShape::Cone, At(18.0, 10.0), FVector(24.0, 24.0, 30.0), FQuat::Identity, Colour});
		for (const double Side : {-1.0, 1.0})
		{
			Parts.Add(Ball(At(0.0, -16.0) + FVector(14.0 * Side, 0.0, 0.0), 34.0, FLinearColor(1.0f, 0.75f, 0.05f)));
		}
		break;

	case EPowerUp::Magnet:
		for (const double Side : {-1.0, 1.0})
		{
			Parts.Add(Bar(At(22.0 * Side, 22.0), At(22.0 * Side, 42.0), 18.0, White));
			Parts.Add(Bar(At(22.0 * Side, -12.0), At(22.0 * Side, 22.0), 18.0, Colour));
			Parts.Add(Bar(At(24.0 * Side, -8.0), At(7.0 * Side, -34.0), 18.0, Colour));
		}
		Parts.Add(Bar(At(-12.0, -31.0), At(12.0, -31.0), 18.0, Colour));
		break;

	case EPowerUp::Freeze:
		AddStar(Parts, FVector::ZeroVector, 88.0, 8.0, White);
		for (int32 Arm = 0; Arm < 6; ++Arm)
		{
			const double Angle = UE_DOUBLE_TWO_PI * Arm / 6.0;
			const FVector Out = At(FMath::Sin(Angle), FMath::Cos(Angle));
			const FVector Across = At(Out.Z, -Out.Y);
			for (const double Side : {-1.0, 1.0})
			{
				Parts.Add(Bar(Out * 22.0, Out * 34.0 + Across * 12.0 * Side, 6.0, Colour));
			}
		}
		break;

	case EPowerUp::Dizzy:
		AddStar(Parts, At(-20.0, 16.0), 44.0, 10.0, FLinearColor(1.0f, 0.75f, 0.05f));
		AddStar(Parts, At(22.0, 22.0), 32.0, 8.0, Colour);
		AddStar(Parts, At(8.0, -22.0), 50.0, 11.0, Colour);
		break;

	case EPowerUp::BeachBall:
	{
		Parts.Add(Ball(FVector::ZeroVector, 72.0, White));
		int32 Index = 0;
		for (const FVector& Way : {FVector::ForwardVector, FVector::RightVector, FVector::UpVector, FVector::BackwardVector, FVector::LeftVector, FVector::DownVector})
		{
			const FQuat Facing = FRotationMatrix::MakeFromZ(Way).ToQuat();
			Parts.Add({EShape::Sphere, Way * 31.0, FVector(50.0, 50.0, 14.0), Facing, FootballLook::Rainbow(Index++ / 6.0)});
		}
		break;
	}

	case EPowerUp::MoonGravity:
	{
		const FQuat Tilt = FRotator(0.0, 0.0, 24.0).Quaternion();
		Parts.Add(Ball(FVector::ZeroVector, 56.0, FLinearColor(1.0f, 0.86f, 0.50f)));
		Parts.Add({EShape::Cylinder, FVector::ZeroVector, FVector(98.0, 98.0, 4.0), Tilt, Colour});
		for (const FVector& Way : {FVector(1.0, 0.4, 0.8), FVector(-1.0, -0.3, 0.9), FVector(0.9, -0.7, -0.6), FVector(-0.9, 0.6, -0.7)})
		{
			const FVector Out = Way.GetSafeNormal();
			Parts.Add({EShape::Sphere, Out * 26.0, FVector(18.0, 18.0, 6.0), FRotationMatrix::MakeFromZ(Out).ToQuat(), FLinearColor(0.80f, 0.60f, 0.28f)});
		}
		break;
	}
	}
	return Parts;
}
