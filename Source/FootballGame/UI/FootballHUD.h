#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FootballHUD.generated.h"

class AFootballer;
class AMatchState;
class SMatchHUD;
class UTexture2D;

/**
 * Draws what lies on the pitch during a match: the rings round everybody's feet, the aim, the timing, and where the
 * ball will land. It also puts up SMatchHUD, which has everything else.
 */
UCLASS()
class FOOTBALLGAME_API AFootballHUD : public AHUD
{
	GENERATED_BODY()

public:
	AFootballHUD();

	virtual void DrawHUD() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void DrawTrail(const AMatchState& Match);
	void DrawLanding(const AMatchState& Match);

	/** Who is on which side, and who would get a pass. Only needed when there are teams. */
	/** The ring to pass to in the tutorial. */
	void DrawPassSpot(const AFootballer& Me);
	void DrawTeams(const AMatchState& Match, const AFootballer& Me);
	void DrawPlayerAids(const AMatchState& Match, const AFootballer& Player, const FVector& Aim, bool bShowAim);

	/** Under the power-ups waiting. */
	void DrawPickups(const AMatchState& Match);

	/** Coloured rings round the feet of anyone powered up. */
	void DrawPowerRings(const AMatchState& Match, const AFootballer& Player);

	/** Part of a circle lying on the pitch (or facing Normal), from 0 to Fraction of the way round. Thickness is in 1080p pixels. */
	void Ring(const FVector& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction = 1.0, const FVector& Normal = FVector::UpVector);

	/** The same with a dark edge, for what has to be seen on any pitch. */
	void InkedRing(const FVector& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction = 1.0, const FVector& Normal = FVector::UpVector);
	void WorldLine(const FVector& Start, const FVector& End, const FLinearColor& Colour, double Thickness);

	UPROPERTY() TObjectPtr<UTexture2D> Icons;
	UPROPERTY() TObjectPtr<UTexture2D> Coin;
	TSharedPtr<SMatchHUD> Stickers;

	double Scale = 1.0;
};
