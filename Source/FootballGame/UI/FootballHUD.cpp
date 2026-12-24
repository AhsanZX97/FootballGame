#include "UI/FootballHUD.h"
#include "Ball/MatchBall.h"
#include "CanvasItem.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Match/FootballMatch.h"
#include "Player/Footballer.h"
#include "Player/FootballPlayerController.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	constexpr double DesignHeight = 1080.0;
	const FLinearColor PanelColour(0.01f, 0.015f, 0.04f, 0.72f);
	const FLinearColor Muted(0.75f, 0.80f, 0.90f);

	FLinearColor Fade(const FLinearColor& Colour, double Alpha)
	{
		return FLinearColor(Colour.R, Colour.G, Colour.B, Alpha);
	}

	/** Team colours are tuned for paint. On screen they need lifting to be readable. */
	FLinearColor Bright(const FLinearColor& Colour)
	{
		return FMath::Lerp(Colour, FLinearColor::White, 0.28f);
	}
}

AFootballHUD::AFootballHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	Typeface = Roboto.Object;
}

void AFootballHUD::DrawHUD()
{
	Super::DrawHUD();

	const AFootballMatch* Match = GetWorld()->GetAuthGameMode<AFootballMatch>();
	if (!Match || !Canvas || !Match->GetBall() || !Match->GetPlayer(EFootballTeam::Home))
	{
		return;
	}
	Scale = Canvas->SizeY / DesignHeight;
	Width = Canvas->SizeX / Scale;

	const AFootballer& Player = *Match->GetPlayer(EFootballTeam::Home);
	DrawTrail(*Match);
	DrawLanding(*Match);
	if (Match->GetRules().GetPhase() != EMatchPhase::Finished)
	{
		DrawPlayerAids(Player);
	}
	DrawPopups(*Match);
	DrawScore(*Match);
	DrawStyle(*Match);
	DrawStamina(Player);
	DrawHeadline(*Match);

	const AFootballPlayerController* Controller = Cast<AFootballPlayerController>(PlayerOwner);
	if (Controller && Controller->IsHelpVisible())
	{
		DrawHelp();
	}
}

void AFootballHUD::DrawTrail(const AFootballMatch& Match)
{
	constexpr double SlowBall = 700.0;
	constexpr double FastBall = 2400.0;

	const double Heat = FMath::GetMappedRangeValueClamped(FVector2D(SlowBall, FastBall), FVector2D(0.0, 1.0), Match.GetBall()->GetState().Velocity.Size());
	if (Heat <= 0.0)
	{
		return;
	}
	const FStyleChain& Style = Match.GetStyle();
	const bool bGolazo = Style.IsGolazo(Style.GetOwner(), UJustFootballSettings::Get().Match);
	const FLinearColor Colour = bGolazo ? FootballLook::GoldColour : FLinearColor::White;

	const TArray<FVector>& Trail = Match.GetBall()->GetTrail();
	for (int32 Index = 1; Index < Trail.Num(); ++Index)
	{
		const double Age = static_cast<double>(Index) / Trail.Num();
		WorldLine(Trail[Index - 1], Trail[Index], Fade(Colour, Age * 0.7 * Heat), 1.0 + 9.0 * Age);
	}
}

void AFootballHUD::DrawLanding(const AFootballMatch& Match)
{
	constexpr double MinWarning = 0.12;

	const AMatchBall& Ball = *Match.GetBall();

	// A knuckleball gives no clue where it will come down.
	if (!Ball.HasLanding() || Ball.GetLandingTime() < MinWarning || Ball.GetState().Knuckle > 0.0)
	{
		return;
	}
	const FVector Spot(Ball.GetLanding().X, Ball.GetLanding().Y, 2.0);
	const double Closing = FMath::Clamp(Ball.GetLandingTime(), 0.0, 1.5) / 1.5;
	Ring(Spot, 26.0, Fade(FLinearColor::White, 0.9), 3.0);
	Ring(Spot, 26.0 + 90.0 * Closing, Fade(FLinearColor::White, 0.45), 2.0);
}

void AFootballHUD::DrawPlayerAids(const AFootballer& Player)
{
	const FVector Feet(Player.GetFeet().X, Player.GetFeet().Y, 2.0);
	const FLinearColor Colour = Bright(FootballLook::HomeColour);
	Ring(Feet, 48.0, Fade(Colour, 0.55), 2.5);

	// Aim reticle, lying on whatever surface the cursor is over.
	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
	const FVector Aim = Player.GetIntent().AimPoint;
	FVector Normal = FVector::UpVector;
	if (Aim.Z > 1.0)
	{
		Normal = FMath::Abs(FMath::Abs(Aim.X) - Arena.HalfLength) < 1.0 ? FVector::ForwardVector : FVector::RightVector;
	}
	const FVector Lifted = Aim + (Normal == FVector::UpVector ? FVector(0.0, 0.0, 2.0) : FVector::ZeroVector);
	Ring(Lifted, 34.0, Fade(Colour, 0.95), 3.5, 1.0, Normal);
	Ring(Lifted, 7.0, FLinearColor::White, 3.0, 1.0, Normal);

	// Strike meter closes around the aim point, jump meter around the feet. Gold means let go now.
	if (const TOptional<FChargeReading> Strike = Player.GetStrikeCharge())
	{
		const FLinearColor Meter = Strike->bPerfect ? FootballLook::GoldColour : FLinearColor::White;
		Ring(Lifted, Strike->bPerfect ? 58.0 : 50.0, Meter, Strike->bPerfect ? 9.0 : 6.0, Strike->Power, Normal);
		Ring(Feet, Strike->bPerfect ? 76.0 : 66.0, Meter, Strike->bPerfect ? 9.0 : 5.0, Strike->Power);
	}
	if (const TOptional<FChargeReading> Jump = Player.GetJumpCharge())
	{
		const FLinearColor Meter = Jump->bPerfect ? FootballLook::GoldColour : FLinearColor(0.35f, 1.0f, 0.55f);
		Ring(Feet, Jump->bPerfect ? 96.0 : 86.0, Meter, Jump->bPerfect ? 9.0 : 6.0, Jump->Power);
	}
}

void AFootballHUD::DrawPopups(const AFootballMatch& Match)
{
	constexpr double Life = 1.3;
	constexpr double Rise = 70.0;
	constexpr double LineHeight = 34.0;
	constexpr double LineWidth = 220.0;

	// Newest first, so it keeps its place and older ones move up out of its way.
	TArray<FVector2D> Taken;
	const TArray<FMatchPopup>& Popups = Match.GetPopups();
	for (int32 Index = Popups.Num() - 1; Index >= 0; --Index)
	{
		const FMatchPopup& Popup = Popups[Index];
		const double T = Popup.Age / Life;
		const FVector Screen = Canvas->Project(Popup.Location + FVector(0.0, 0.0, Rise * FMath::Sqrt(T)));
		if (Screen.Z > 0.0)
		{
			FVector2D Spot(Screen.X / Scale, Screen.Y / Scale);
			for (const FVector2D& Other : Taken)
			{
				if (FMath::Abs(Spot.X - Other.X) < LineWidth && FMath::Abs(Spot.Y - Other.Y) < LineHeight)
				{
					Spot.Y = Other.Y - LineHeight;
				}
			}
			Taken.Add(Spot);

			const double Alpha = 1.0 - FMath::Square(T);
			Write(Popup.Text.ToUpper(), Spot.X, Spot.Y, 26, Fade(Bright(Popup.Colour), Alpha), EAlign::Centre);
		}
	}
}

void AFootballHUD::DrawScore(const AFootballMatch& Match)
{
	// Top left, because the middle of the screen is where the goal is.
	constexpr double Left = 28.0;
	constexpr double BoardWidth = 400.0;
	constexpr double Middle = Left + BoardWidth * 0.5;
	const FMatchRules& Rules = Match.GetRules();

	Panel(Left, 24.0, BoardWidth, 100.0, PanelColour);
	Panel(Left, 24.0, 10.0, 100.0, FootballLook::HomeColour);
	Panel(Left + BoardWidth - 10.0, 24.0, 10.0, 100.0, FootballLook::AwayColour);
	Write(LOCTEXT("You", "YOU"), Left + 28.0, 46.0, 24, FLinearColor::White);
	Write(LOCTEXT("Rival", "RIVAL"), Left + BoardWidth - 28.0, 46.0, 24, FLinearColor::White, EAlign::Right);
	Write(FText::AsNumber(Rules.GetScore(EFootballTeam::Home)), Middle - 42.0, 28.0, 50, FLinearColor::White, EAlign::Centre);
	Write(INVTEXT("-"), Middle, 30.0, 42, Muted, EAlign::Centre);
	Write(FText::AsNumber(Rules.GetScore(EFootballTeam::Away)), Middle + 42.0, 28.0, 50, FLinearColor::White, EAlign::Centre);
	Write(FText::Format(LOCTEXT("FirstTo", "First to {0}"), UJustFootballSettings::Get().Match.PointsToWin), Middle, 95.0, 17, Muted, EAlign::Centre);
}

void AFootballHUD::DrawStyle(const AFootballMatch& Match)
{
	const FStyleChain& Style = Match.GetStyle();
	if (Style.Value() == 0)
	{
		return;
	}
	const FMatchTuning& Tuning = UJustFootballSettings::Get().Match;
	const bool bGolazo = Style.IsGolazo(Style.GetOwner(), Tuning);
	const FLinearColor Colour = bGolazo ? FootballLook::GoldColour : Bright(FootballLook::TeamColour(Style.GetOwner()));
	const double Middle = Width * 0.5;

	TArray<FText> Names;
	for (const EStyleMove Move : Style.GetMoves())
	{
		Names.Add(Football::StyleMoveName(Move));
	}
	Write(FText::Join(INVTEXT("  +  "), Names), Middle, 900.0, 30, Colour, EAlign::Centre);

	constexpr double PipWidth = 70.0;
	const double Left = Middle - PipWidth * Tuning.GolazoChain * 0.5;
	for (int32 Pip = 0; Pip < Tuning.GolazoChain; ++Pip)
	{
		Panel(Left + PipWidth * Pip + 3.0, 946.0, PipWidth - 6.0, 10.0, Pip < Style.Value() ? Colour : PanelColour);
	}
	if (bGolazo)
	{
		Write(LOCTEXT("WorthTwo", "NEXT GOAL IS WORTH 2"), Middle, 962.0, 22, FootballLook::GoldColour, EAlign::Centre);
	}
}

void AFootballHUD::DrawStamina(const AFootballer& Player)
{
	constexpr double BarWidth = 320.0;
	constexpr double LowStamina = 0.35;

	const double Fraction = Player.GetStamina() / UJustFootballSettings::Get().Footballer.MaxStamina;
	const double Left = Width * 0.5 - BarWidth * 0.5;
	Panel(Left - 4.0, 1022.0, BarWidth + 8.0, 22.0, PanelColour);
	Panel(Left, 1026.0, BarWidth * Fraction, 14.0, Fraction > LowStamina ? FLinearColor(0.25f, 0.95f, 0.55f) : FLinearColor(1.0f, 0.35f, 0.15f));
	Write(LOCTEXT("Stamina", "STAMINA"), Width * 0.5, 998.0, 14, Muted, EAlign::Centre);
}

void AFootballHUD::DrawHeadline(const AFootballMatch& Match)
{
	const FText Headline = Match.GetHeadline();
	if (Headline.IsEmpty())
	{
		return;
	}
	const double PopIn = FMath::Clamp(Match.GetRules().GetPhaseTime() / 0.12, 0.0, 1.0);
	Write(Headline, Width * 0.5, 290.0, FMath::RoundToInt32(FMath::Lerp(130.0, 96.0, PopIn)), Bright(Match.GetHeadlineColour()), EAlign::Centre);

	if (Match.GetRules().GetPhase() == EMatchPhase::Finished)
	{
		Write(LOCTEXT("PressR", "Press R for a rematch"), Width * 0.5, 440.0, 28, FLinearColor::White, EAlign::Centre);
	}
}

void AFootballHUD::DrawHelp()
{
	struct FRow
	{
		FText Key;
		FText Action;
	};
	const FRow Rows[] = {
		{LOCTEXT("KeyMouse", "Mouse"), LOCTEXT("DoMouse", "Aim every touch, and pick the foot you dribble on")},
		{LOCTEXT("KeyMove", "WASD"), LOCTEXT("DoMove", "Move. Held as you strike: bend, drive or knuckle")},
		{LOCTEXT("KeyStrike", "Left click"), LOCTEXT("DoStrike", "Tap to pass, hold to shoot. Release on gold")},
		{LOCTEXT("KeyFlick", "E"), LOCTEXT("DoFlick", "Flick the ball up. Hold for a flatter flick")},
		{LOCTEXT("KeyJump", "Space"), LOCTEXT("DoJump", "Hold to charge a jump. Strike in the air")},
		{LOCTEXT("KeyLunge", "Right click"), LOCTEXT("DoLunge", "Slide tackle, or dive to save")},
		{LOCTEXT("KeyClose", "Shift"), LOCTEXT("DoClose", "Close control: face cursor, legs shut")},
		{LOCTEXT("KeySprint", "Ctrl / 2x WASD"), LOCTEXT("DoSprint", "Sprint")},
		{LOCTEXT("KeyCamera", "C / Wheel"), LOCTEXT("DoCamera", "Camera / zoom")},
	};

	constexpr double Left = 28.0;
	constexpr double RowHeight = 27.0;
	const double Height = RowHeight * UE_ARRAY_COUNT(Rows) + 84.0;
	double Y = DesignHeight - Height - 28.0;

	Panel(Left, Y, 545.0, Height, PanelColour);
	Y += 12.0;
	Write(LOCTEXT("HelpGoal", "3 different tricks before you score = GOLAZO, worth 2"), Left + 16.0, Y, 15, FootballLook::GoldColour);
	Y += 32.0;
	for (const FRow& Row : Rows)
	{
		Write(Row.Key, Left + 16.0, Y, 15, FLinearColor::White);
		Write(Row.Action, Left + 158.0, Y, 15, Muted);
		Y += RowHeight;
	}
	Write(LOCTEXT("HideHelp", "H to hide"), Left + 16.0, Y + 4.0, 13, Fade(Muted, 0.7));
}

void AFootballHUD::Write(const FText& Text, double X, double Y, int32 Size, const FLinearColor& Colour, EAlign Align)
{
	// Slate font sizes are in points at 96 dpi.
	const int32 Points = FMath::Max(6, FMath::RoundToInt32(Size * Scale * 0.75));
	const FSlateFontInfo Font(Typeface, Points, TEXT("Bold"));

	double Left = X * Scale;
	if (Align != EAlign::Left)
	{
		const double TextWidth = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font).X;
		Left -= Align == EAlign::Centre ? TextWidth * 0.5 : TextWidth;
	}

	FCanvasTextItem Item(FVector2D(Left, Y * Scale), Text, Font, Colour);
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.6f * Colour.A), FVector2D(1.5, 1.5) * Scale);
	Canvas->DrawItem(Item);
}

void AFootballHUD::Panel(double X, double Y, double PanelWidth, double Height, const FLinearColor& Colour)
{
	FCanvasTileItem Tile(FVector2D(X, Y) * Scale, FVector2D(PanelWidth, Height) * Scale, Colour);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

void AFootballHUD::Ring(const FVector& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction, const FVector& Normal)
{
	constexpr int32 Segments = 40;

	FVector AxisA;
	FVector AxisB;
	Normal.FindBestAxisVectors(AxisA, AxisB);

	const int32 Count = FMath::CeilToInt32(Segments * FMath::Clamp(Fraction, 0.0, 1.0));
	const auto PointAt = [&](int32 Index)
	{
		const double Angle = UE_DOUBLE_TWO_PI * Fraction * Index / FMath::Max(1, Count);
		return Centre + (AxisA * FMath::Cos(Angle) + AxisB * FMath::Sin(Angle)) * Radius;
	};
	for (int32 Index = 0; Index < Count; ++Index)
	{
		WorldLine(PointAt(Index), PointAt(Index + 1), Colour, Thickness);
	}
}

void AFootballHUD::WorldLine(const FVector& Start, const FVector& End, const FLinearColor& Colour, double Thickness)
{
	const FVector A = Canvas->Project(Start);
	const FVector B = Canvas->Project(End);
	if (A.Z <= 0.0 || B.Z <= 0.0)
	{
		return;
	}
	FCanvasLineItem Line{FVector2D(A), FVector2D(B)};
	Line.SetColor(Colour);
	Line.LineThickness = Thickness * Scale;
	Line.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Line);
}

#undef LOCTEXT_NAMESPACE
