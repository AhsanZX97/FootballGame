#include "UI/FootballHUD.h"
#include "Ball/MatchBall.h"
#include "CanvasItem.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/Canvas.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Match/MatchState.h"
#include "Player/Footballer.h"
#include "Player/FootballPlayerController.h"
#include "UI/MatchHUD.h"
#include "UI/StickerButton.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Under every menu, whichever was opened first. */
	constexpr int32 BehindMenus = -10;

	FLinearColor Fade(const FLinearColor& Colour, double Alpha)
	{
		return FLinearColor(Colour.R, Colour.G, Colour.B, Alpha);
	}

	/** Team colours are tuned for paint. On screen they need lifting to be readable. */
	FLinearColor Bright(const FLinearColor& Colour)
	{
		return FMath::Lerp(Colour, FLinearColor::White, 0.28f);
	}

	/**
	 * Unreal moves the HUD clear of a phone's camera hole, which takes it away from the pitch and the fingers it has
	 * to line up with. This gives it the whole screen for as long as it lives, and the HUD keeps clear by itself.
	 */
	class FWholeScreen
	{
	public:
		explicit FWholeScreen(UCanvas& InCanvas)
			: Canvas(InCanvas)
			, View(InCanvas.SceneView->UnscaledViewRect)
			, SizeX(InCanvas.SizeX, View.Width())
			, SizeY(InCanvas.SizeY, View.Height())
			, ClipX(InCanvas.ClipX, View.Width())
			, ClipY(InCanvas.ClipY, View.Height())
		{
			Canvas.Canvas->PushAbsoluteTransform(FTranslationMatrix(FVector(View.Min.X, View.Min.Y, 0.0)));
		}

		~FWholeScreen()
		{
			Canvas.Canvas->PopTransform();
		}

	private:
		UCanvas& Canvas;
		FIntRect View;
		TGuardValue<int32> SizeX;
		TGuardValue<int32> SizeY;
		TGuardValue<float> ClipX;
		TGuardValue<float> ClipY;
	};
}

AFootballHUD::AFootballHUD()
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> IconSheet(TEXT("/Game/UI/T_Icons.T_Icons"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> CoinPicture(TEXT("/Game/UI/T_Coin.T_Coin"));
	Icons = IconSheet.Object;
	Coin = CoinPicture.Object;
}

void AFootballHUD::BeginPlay()
{
	Super::BeginPlay();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (const AFootballPlayerController* Controller = Cast<AFootballPlayerController>(PlayerOwner); Controller && Viewport)
	{
		SAssignNew(Stickers, SMatchHUD).Controller(Controller).Icons(Icons).Coin(Coin);
		Viewport->AddViewportWidgetContent(Stickers.ToSharedRef(), BehindMenus);
	}
}

void AFootballHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (Stickers && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Stickers.ToSharedRef());
	}
	Stickers.Reset();
	Super::EndPlay(Reason);
}

void AFootballHUD::DrawHUD()
{
	Super::DrawHUD();

	const AMatchState* Match = AMatchState::In(this);
	if (!Match || !Match->IsSetUp() || Match->IsInLobby() || !Canvas || !Canvas->SceneView)
	{
		return;
	}
	const FWholeScreen WholeScreen(*Canvas);
	Scale = Canvas->SizeY / FTouchscreen::Height;

	DrawTrail(*Match);
	if (Match->GetRules().GetPhase() == EMatchPhase::Finished)
	{
		// Nothing left to play for.
		return;
	}
	const AFootballer& Me = *Match->GetMe();
	const AFootballPlayerController* Controller = Cast<AFootballPlayerController>(PlayerOwner);
	const bool bThumbs = Controller && Controller->IsUsingTouchscreen() && Controller->GetFootballer();
	DrawLanding(*Match);
	DrawPickups(*Match);
	for (const AFootballer* Each : Match->GetPlayers())
	{
		DrawPowerRings(*Match, *Each);
	}
	if (Match->HasTeams())
	{
		DrawTeams(*Match, Me);
	}
	DrawPassSpot(Me);

	// The stick only aims while they stand over a shot. Before that it would show where they are running.
	const FThumbPlay* Thumbs = bThumbs ? &Controller->GetThumbPlay() : nullptr;
	const bool bAiming = !Thumbs || Thumbs->IsShooting() || Thumbs->GetMain() == EThumbMove::Smash;
	DrawPlayerAids(*Match, Me, Thumbs ? Thumbs->GetAim() : Me.GetIntent().AimPoint, bAiming);
}

void AFootballHUD::DrawTrail(const AMatchState& Match)
{
	constexpr double SlowBall = 700.0;
	constexpr double FastBall = 2400.0;

	const double Heat = FMath::GetMappedRangeValueClamped(FVector2D(SlowBall, FastBall), FVector2D(0.0, 1.0), Match.GetBall()->GetState().Velocity.Size());
	if (Heat <= 0.0 || Match.GetBall()->GetState().bOnFire)
	{
		// A burning ball leaves flames instead.
		return;
	}
	const double Thickness = 9.0 * Match.GetBall()->GetTuning().Radius / UJustFootballSettings::Get().Ball.Radius;
	const TArray<FVector>& Trail = Match.GetBall()->GetTrail();
	for (int32 Index = 1; Index < Trail.Num(); ++Index)
	{
		const double Age = static_cast<double>(Index) / Trail.Num();
		WorldLine(Trail[Index - 1], Trail[Index], Fade(FLinearColor::White, Age * 0.7 * Heat), 1.0 + Thickness * Age);
	}
}

void AFootballHUD::DrawLanding(const AMatchState& Match)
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
	const double Mark = 26.0 + Ball.GetSwell();
	InkedRing(Spot, Mark, FLinearColor::White, 3.0);
	Ring(Spot, Mark + 90.0 * Closing, Fade(FLinearColor::White, 0.45), 2.0);
}

void AFootballHUD::DrawPassSpot(const AFootballer& Me)
{
	if (const TOptional<FVector>& Spot = Me.GetPassSpot())
	{
		const double Pulse = 0.5 + 0.5 * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 6.0);
		const FVector At(Spot->X, Spot->Y, 2.0);
		InkedRing(At, 95.0 + 12.0 * Pulse, FootballLook::GoldColour, 9.0);
		InkedRing(At, 45.0, FLinearColor::White, 6.0);
	}
}

void AFootballHUD::DrawTeams(const AMatchState& Match, const AFootballer& Me)
{
	const double Pulse = 0.5 + 0.5 * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 9.0);
	const AFootballer* Receiver = Me.IsDribbling() ? Me.FindReceiver() : nullptr;
	for (const AFootballer* Player : Match.GetPlayers())
	{
		const FVector Feet(Player->GetFeet().X, Player->GetFeet().Y, 2.0);
		if (Player != &Me)
		{
			Ring(Feet, 48.0 * Player->GetSize(), Fade(Bright(FootballLook::TeamColour(Player->GetTeam())), 0.5), 2.5);
		}
		if (Player == Receiver)
		{
			InkedRing(Feet, (62.0 + 8.0 * Pulse) * Player->GetSize(), FLinearColor::White, 4.0);
		}
	}
}

void AFootballHUD::DrawPlayerAids(const AMatchState& Match, const AFootballer& Player, const FVector& Aim, bool bShowAim)
{
	const FVector Feet(Player.GetFeet().X, Player.GetFeet().Y, 2.0);
	const FLinearColor Colour = Bright(FootballLook::TeamColour(Player.GetTeam()));
	Ring(Feet, 48.0 * Player.GetSize(), Fade(Colour, 0.55), 2.5);

	// Aim reticle, lying on whatever surface the cursor is over.
	FVector Normal = FVector::UpVector;
	if (Aim.Z > 1.0)
	{
		Normal = FMath::Abs(FMath::Abs(Aim.X) - Match.GetArena().HalfLength) < 1.0 ? FVector::ForwardVector : FVector::RightVector;
	}
	const FVector Lifted = Aim + (Normal == FVector::UpVector ? FVector(0.0, 0.0, 2.0) : FVector::ZeroVector);
	if (bShowAim)
	{
		InkedRing(Lifted, 34.0, Colour, 3.5, 1.0, Normal);
		InkedRing(Lifted, 7.0, FLinearColor::White, 3.0, 1.0, Normal);
	}

	// Strike meter closes around the aim point, jump meter around the feet. Gold means let go now.
	if (const TOptional<FChargeReading> Strike = Player.GetStrikeCharge())
	{
		const FLinearColor Meter = Strike->bPerfect ? FootballLook::GoldColour : FLinearColor::White;
		InkedRing(Lifted, Strike->bPerfect ? 58.0 : 50.0, Meter, Strike->bPerfect ? 10.0 : 6.0, Strike->Power, Normal);
		InkedRing(Feet, Strike->bPerfect ? 76.0 : 66.0, Meter, Strike->bPerfect ? 10.0 : 5.0, Strike->Power);
	}
	if (const TOptional<FChargeReading> Jump = Player.GetJumpCharge())
	{
		const FLinearColor Meter = Jump->bPerfect ? FootballLook::GoldColour : FLinearColor(0.35f, 1.0f, 0.55f);
		InkedRing(Feet, Jump->bPerfect ? 96.0 : 86.0, Meter, Jump->bPerfect ? 10.0 : 6.0, Jump->Power);
	}
}

void AFootballHUD::DrawPickups(const AMatchState& Match)
{
	if (Match.GetRules().GetPhase() != EMatchPhase::Playing)
	{
		return;
	}
	for (const FPowerUpDrop& Waiting : Match.GetPowerUps().GetDrops())
	{
		const double Pulse = 0.75 + 0.25 * FMath::Sin(Waiting.Age * 6.0);
		InkedRing(FVector(Waiting.Location.X, Waiting.Location.Y, 2.0), 50.0 + 7.0 * Pulse, Bright(FootballLook::PowerUpColour(Waiting.Kind)), 4.0);
	}
}

void AFootballHUD::DrawPowerRings(const AMatchState& Match, const AFootballer& Player)
{
	constexpr double Spacing = 11.0;
	constexpr int32 MagnetRings = 3;
	constexpr double MagnetRingReach = 330.0;

	const FVector Feet(Player.GetFeet().X, Player.GetFeet().Y, 2.0);
	double Radius = 60.0 * Player.GetSize();
	for (const FActivePowerUp& PowerUp : Match.GetPowerUps().GetActive())
	{
		if (Football::PowerUpTarget(PowerUp.Kind) == EPowerUpTarget::Everyone || !Football::PowerUpActsOn(PowerUp.Kind, PowerUp.Owner, Player.GetSeat()))
		{
			continue;
		}
		const FLinearColor Colour = Bright(FootballLook::PowerUpColour(PowerUp.Kind));
		Ring(Feet, Radius, Fade(Colour, 0.95), 5.0, PowerUp.TimeLeft / PowerUp.Duration);
		Radius += Spacing;

		if (PowerUp.Kind == EPowerUp::Magnet)
		{
			for (int32 Index = 0; Index < MagnetRings; ++Index)
			{
				const double In = FMath::Frac(PowerUp.TimeLeft * 0.9 + static_cast<double>(Index) / MagnetRings);
				Ring(Feet, Radius + MagnetRingReach * In, Fade(Colour, 0.8 * (1.0 - In)), 3.0);
			}
		}
	}
}

void AFootballHUD::Ring(const FVector& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction, const FVector& Normal)
{
	constexpr int32 Segments = 40;

	/** Any less is a speck, not part of a circle. */
	constexpr double Least = 0.03;
	if (Fraction < Least)
	{
		return;
	}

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

void AFootballHUD::InkedRing(const FVector& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction, const FVector& Normal)
{
	constexpr double Edge = 5.0;
	Ring(Centre, Radius, StickerLook::Ink, Thickness + Edge, Fraction, Normal);
	Ring(Centre, Radius, Colour, Thickness, Fraction, Normal);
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
