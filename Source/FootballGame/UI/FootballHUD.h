#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "GameFramework/HUD.h"
#include "FootballHUD.generated.h"

class AFootballer;
class AMatchState;
class AFootballPlayerController;
class UFont;
class UTexture2D;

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

	void DrawTrail(const AMatchState& Match);
	void DrawLanding(const AMatchState& Match);
	/** Who is on which side, and who is you. Only needed when there are teams. */
	void DrawTeams(const AMatchState& Match, const AFootballer& Me);

	/** A teammate's name over their head, or at the edge of the screen when they are out of view, and whether they want the ball or would get it. */
	void DrawMate(const AMatchState& Match, const AFootballer& Me, const AFootballer& Mate);
	void DrawPlayerAids(const AFootballer& Player, bool bShowAim);
	void DrawPopups(const AMatchState& Match);

	/** Names over the power-ups waiting, held at the edge of the screen when they are out of sight. */
	void DrawPickups(const AMatchState& Match);

	/** Coloured rings round the feet of anyone powered up. */
	void DrawPowerRings(const AMatchState& Match, const AFootballer& Player);

	/** What is in force, whose it is and how long is left. */
	void DrawActivePowerUps(const AMatchState& Match);

	/** The banner when one is taken. */
	void DrawNotice(const AMatchState& Match);

	/** Colour creeping in from the edges while something is acting on the player. */
	void DrawEdgeGlow(const AMatchState& Match);
	void DrawScore(const AMatchState& Match);
	void DrawStyle(const AMatchState& Match);
	void DrawStamina(const AFootballer& Player);
	void DrawHeadline(const AMatchState& Match, bool bTouch);

	/** At full time: what it paid, line by line under the score, adding up in the middle. */
	void DrawPay(const AMatchState& Match);

	/** The stick and buttons, saying what they would do now, and a mark on the aim because there is no cursor. */
	void DrawTouchscreen(const AFootballPlayerController& Controller, const AFootballer& Player);
	void DrawHelp(const AMatchState& Match);
	void DrawTouchHelp(const AMatchState& Match);
	FVector MatchBallAt() const;

	/** The biggest size, up to Size, at which Text is no wider than Widest. */
	int32 SizeToFit(const FText& Text, int32 Size, double Widest) const;

	/** Size and position are in 1080p pixels and scale with the window. */
	void Write(const FText& Text, double X, double Y, int32 Size, const FLinearColor& Colour, EAlign Align = EAlign::Left);
	void Panel(double X, double Y, double Width, double Height, const FLinearColor& Colour);

	/** A solid triangle on the screen, with its point at Tip. */
	void Pointer(const FVector2D& Tip, double Size, const FLinearColor& Colour);
	void Picture(const UTexture2D& Texture, double X, double Y, double Size);

	/** Part of a circle lying on the pitch (or facing Normal), from 0 to Fraction of the way round. */
	void Ring(const FVector& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction = 1.0, const FVector& Normal = FVector::UpVector);

	/** A filled circle on the screen, and the outline of one from 0 to Fraction of the way round. */
	void Disc(const FVector2D& Centre, double Radius, const FLinearColor& Colour);
	void Hoop(const FVector2D& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction = 1.0);
	void WorldLine(const FVector& Start, const FVector& End, const FLinearColor& Colour, double Thickness);

	/** Canvas text only draws with a UFont asset, not with the Slate style fonts. */
	UPROPERTY() TObjectPtr<UFont> Typeface;
	UPROPERTY() TObjectPtr<UTexture2D> Coin;

	double Scale = 1.0;
	double Width = 1920.0;

	/** Kept empty at the sides, for a phone's camera hole. */
	double SafeLeft = 0.0;
	double SafeRight = 0.0;
};
