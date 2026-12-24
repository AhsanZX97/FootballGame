#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "GameFramework/HUD.h"
#include "FootballHUD.generated.h"

class AFootballer;
class AFootballMatch;
class UFont;

/** Draws the score, the aiming and timing aids on the pitch, the style chain and the power-ups. */
UCLASS()
class FOOTBALLGAME_API AFootballHUD : public AHUD
{
	GENERATED_BODY()

public:
	AFootballHUD();

	virtual void DrawHUD() override;

private:
	enum class EAlign : uint8
	{
		Left,
		Centre,
		Right
	};

	void DrawTrail(const AFootballMatch& Match);
	void DrawLanding(const AFootballMatch& Match);
	void DrawPlayerAids(const AFootballer& Player);
	void DrawPopups(const AFootballMatch& Match);

	/** Names over the power-ups waiting, held at the edge of the screen when they are out of sight. */
	void DrawPickups(const AFootballMatch& Match);

	/** Coloured rings round the feet of anyone powered up. */
	void DrawPowerRings(const AFootballMatch& Match, const AFootballer& Player);

	/** What is in force, whose it is and how long is left. */
	void DrawActivePowerUps(const AFootballMatch& Match);

	/** The banner when one is taken. */
	void DrawNotice(const AFootballMatch& Match);

	/** Colour creeping in from the edges while something is acting on the player. */
	void DrawEdgeGlow(const AFootballMatch& Match);
	void DrawScore(const AFootballMatch& Match);
	void DrawStyle(const AFootballMatch& Match);
	void DrawStamina(const AFootballer& Player);
	void DrawHeadline(const AFootballMatch& Match);
	void DrawHelp();

	/** Size and position are in 1080p pixels and scale with the window. */
	void Write(const FText& Text, double X, double Y, int32 Size, const FLinearColor& Colour, EAlign Align = EAlign::Left);
	void Panel(double X, double Y, double Width, double Height, const FLinearColor& Colour);

	/** Part of a circle lying on the pitch (or facing Normal), from 0 to Fraction of the way round. */
	void Ring(const FVector& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction = 1.0, const FVector& Normal = FVector::UpVector);
	void WorldLine(const FVector& Start, const FVector& End, const FLinearColor& Colour, double Thickness);

	/** Canvas text only draws with a UFont asset, not with the Slate style fonts. */
	UPROPERTY() TObjectPtr<UFont> Typeface;

	double Scale = 1.0;
	double Width = 1920.0;
};
