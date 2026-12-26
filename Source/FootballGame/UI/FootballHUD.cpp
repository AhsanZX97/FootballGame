#include "UI/FootballHUD.h"
#include "Ball/MatchBall.h"
#include "CanvasItem.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Match/MatchState.h"
#include "Player/Footballer.h"
#include "Player/FootballPlayerController.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	/** Shared with the touchscreen, so that buttons are drawn where they are pressed. */
	constexpr double DesignHeight = FTouchscreen::Height;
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

	/** Whether a button sends the ball at the aim, so it is worth showing. */
	bool IsAimed(EThumbMove Move)
	{
		return Move == EThumbMove::Shoot || Move == EThumbMove::Smash;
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

	FText PayName(const FPayLine& Line)
	{
		switch (Line.For)
		{
		case EPayFor::Win: return LOCTEXT("PayWin", "Win");
		case EPayFor::Loss: return LOCTEXT("PayLoss", "Match played");
		case EPayFor::Goals: return FText::Format(LOCTEXT("PayGoals", "{0} {0}|plural(one=goal,other=goals)"), Line.Count);
		case EPayFor::Tricks: return FText::Format(LOCTEXT("PayTricks", "{0} {0}|plural(one=trick,other=tricks)"), Line.Count);
		case EPayFor::Online: return LOCTEXT("PayOnline", "Online bonus");
		case EPayFor::FirstWinOfDay: return LOCTEXT("PayFirstWin", "First win of the day");
		}
		return FText::GetEmpty();
	}

	struct FThumbFace
	{
		FText Label;
		FLinearColor Colour;
	};

	FThumbFace FaceOf(EThumbMove Move)
	{
		switch (Move)
		{
		case EThumbMove::Shoot: return {LOCTEXT("TouchShoot", "SHOOT"), Bright(FootballLook::HomeColour)};
		case EThumbMove::Smash: return {LOCTEXT("TouchSmash", "SMASH!"), FootballLook::GoldColour};
		case EThumbMove::Tackle: return {LOCTEXT("TouchTackle", "TACKLE"), FLinearColor(1.0f, 0.3f, 0.25f)};
		case EThumbMove::Save: return {LOCTEXT("TouchSave", "SAVE!"), FLinearColor(1.0f, 0.3f, 0.25f)};
		case EThumbMove::Trick: return {LOCTEXT("TouchTrick", "SKILL"), FLinearColor(1.0f, 0.62f, 0.15f)};
		case EThumbMove::Jump: return {LOCTEXT("TouchJump", "JUMP"), FLinearColor(0.35f, 1.0f, 0.55f)};
		}
		return {};
	}
}

AFootballHUD::AFootballHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> CoinPicture(TEXT("/Game/UI/T_Coin.T_Coin"));
	Typeface = Roboto.Object;
	Coin = CoinPicture.Object;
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
	Scale = Canvas->SizeY / DesignHeight;
	Width = Canvas->SizeX / Scale;

	const AFootballer& Player = *Match->GetMe();
	const AFootballPlayerController* Controller = Cast<AFootballPlayerController>(PlayerOwner);
	SafeLeft = Controller ? Controller->GetTouchscreen().GetSafeLeft() : 0.0;
	SafeRight = Controller ? Controller->GetTouchscreen().GetSafeRight() : 0.0;
	const bool bTouch = Controller && Controller->IsUsingTouchscreen() && Controller->GetFootballer();
	DrawEdgeGlow(*Match);
	DrawTrail(*Match);
	DrawLanding(*Match);
	for (const AFootballer* Each : Match->GetPlayers())
	{
		DrawPowerRings(*Match, *Each);
	}
	if (Match->HasTeams())
	{
		DrawTeams(*Match, Player);
	}
	if (Match->GetRules().GetPhase() != EMatchPhase::Finished)
	{
		DrawPlayerAids(Player, !bTouch || IsAimed(Controller->GetThumbPlay().GetMain()));
	}
	DrawPickups(*Match);
	DrawPopups(*Match);
	DrawScore(*Match);
	DrawActivePowerUps(*Match);
	DrawStyle(*Match);
	DrawNotice(*Match);
	if (bTouch)
	{
		DrawTouchscreen(*Controller, Player);
	}
	else
	{
		DrawStamina(Player);
	}
	DrawHeadline(*Match, bTouch);
	DrawPay(*Match);
	if (Controller && Controller->IsHelpVisible())
	{
		bTouch ? DrawTouchHelp(*Match) : DrawHelp(*Match);
	}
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
	Ring(Spot, Mark, Fade(FLinearColor::White, 0.9), 3.0);
	Ring(Spot, Mark + 90.0 * Closing, Fade(FLinearColor::White, 0.45), 2.0);
}

void AFootballHUD::DrawTeams(const AMatchState& Match, const AFootballer& Me)
{
	constexpr double RingSize = 48.0;
	constexpr double OverHead = 60.0;

	for (const AFootballer* Player : Match.GetPlayers())
	{
		if (Player != &Me)
		{
			Ring(FVector(Player->GetFeet().X, Player->GetFeet().Y, 2.0), RingSize * Player->GetSize(), Fade(Bright(FootballLook::TeamColour(Player->GetTeam())), 0.5), 2.5);
		}
		if (Player->IsMateOf(Me))
		{
			DrawMate(Match, Me, *Player);
		}
	}

	const FVector Head = Canvas->Project(Me.GetFeet() + FVector(0.0, 0.0, Me.GetBallBody().Height + OverHead * 0.4));
	if (Head.Z > 0.0 && Match.GetRules().GetPhase() != EMatchPhase::Finished)
	{
		Pointer(FVector2D(Head) / Scale, 15.0, FLinearColor::White);
		if (Me.IsCalling())
		{
			Write(LOCTEXT("Calling", "PASS IT!"), Head.X / Scale, Head.Y / Scale - 58.0, 26, FootballLook::GoldColour, EAlign::Centre);
		}
	}
}

void AFootballHUD::DrawMate(const AMatchState& Match, const AFootballer& Me, const AFootballer& Mate)
{
	constexpr double OverHead = 45.0;
	constexpr double SideMargin = 90.0;
	constexpr double TopMargin = 150.0;
	constexpr double BottomMargin = 150.0;
	constexpr int32 NameSize = 20;

	const double Pulse = 0.5 + 0.5 * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 9.0);
	const FLinearColor Colour = Bright(FootballLook::TeamColour(Mate.GetTeam()));
	const bool bWouldGetIt = Me.IsDribbling() && Me.FindReceiver() == &Mate;
	if (bWouldGetIt)
	{
		Ring(FVector(Mate.GetFeet().X, Mate.GetFeet().Y, 2.0), (62.0 + 8.0 * Pulse) * Mate.GetSize(), Fade(FLinearColor::White, 0.9), 4.0);
	}

	const FVector Screen = Canvas->Project(Mate.GetFeet() + FVector(0.0, 0.0, Mate.GetBallBody().Height + OverHead));
	FVector2D Spot(Screen.X / Scale, Screen.Y / Scale);
	if (Screen.Z <= 0.0)
	{
		// Behind the camera: off the bottom, on whichever side they are.
		const FVector Offset = Mate.GetFeet() - PlayerOwner->PlayerCameraManager->GetCameraLocation();
		Spot = FVector2D(Width * 0.5 + FVector::DotProduct(Offset, PlayerOwner->PlayerCameraManager->GetCameraRotation().RotateVector(FVector::RightVector)), DesignHeight);
	}
	const FVector2D Held(FMath::Clamp(Spot.X, SafeLeft + SideMargin, Width - SafeRight - SideMargin), FMath::Clamp(Spot.Y, TopMargin, DesignHeight - BottomMargin));
	const bool bOutOfSight = !Held.Equals(Spot, 1.0);

	const FLobbyPlayer* Person = Match.GetOtherIn(Mate.GetSeat());
	const FText Name = Person ? FText::FromString(Person->Name) : LOCTEXT("Mate", "MATE");
	const FText Says = Mate.IsCalling() ? LOCTEXT("Calling", "PASS IT!") : Name;
	const int32 Size = Mate.IsCalling() ? 28 : NameSize;
	if (bOutOfSight)
	{
		const double Half = FMath::Max(48.0, Says.ToString().Len() * Size * 0.31 + 14.0);
		Panel(Held.X - Half, Held.Y - 34.0, Half * 2.0, 40.0, PanelColour);
		Panel(Held.X - Half, Held.Y + 6.0, Half * 2.0, 4.0, Colour);
	}
	Write(Says, Held.X, Held.Y - Size * 1.5, Size, Mate.IsCalling() ? FootballLook::GoldColour : Colour, EAlign::Centre);
}

void AFootballHUD::DrawPlayerAids(const AFootballer& Player, bool bShowAim)
{
	const FVector Feet(Player.GetFeet().X, Player.GetFeet().Y, 2.0);
	const FLinearColor Colour = Bright(FootballLook::TeamColour(Player.GetTeam()));
	Ring(Feet, 48.0 * Player.GetSize(), Fade(Colour, 0.55), 2.5);

	// Aim reticle, lying on whatever surface the cursor is over.
	const FArenaTuning& Arena = AMatchState::In(this)->GetArena();
	const FVector Aim = Player.GetIntent().AimPoint;
	FVector Normal = FVector::UpVector;
	if (Aim.Z > 1.0)
	{
		Normal = FMath::Abs(FMath::Abs(Aim.X) - Arena.HalfLength) < 1.0 ? FVector::ForwardVector : FVector::RightVector;
	}
	const FVector Lifted = Aim + (Normal == FVector::UpVector ? FVector(0.0, 0.0, 2.0) : FVector::ZeroVector);
	if (bShowAim)
	{
		Ring(Lifted, 34.0, Fade(Colour, 0.95), 3.5, 1.0, Normal);
		Ring(Lifted, 7.0, FLinearColor::White, 3.0, 1.0, Normal);
	}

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

void AFootballHUD::DrawPopups(const AMatchState& Match)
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

void AFootballHUD::DrawPickups(const AMatchState& Match)
{
	constexpr double LabelHeight = 160.0;
	constexpr double Margin = 130.0;
	constexpr double TextSize = 24.0;

	if (Match.GetRules().GetPhase() != EMatchPhase::Playing)
	{
		return;
	}
	for (const FPowerUpDrop& Waiting : Match.GetPowerUps().GetDrops())
	{
		const FVector Screen = Canvas->Project(Waiting.Location + FVector(0.0, 0.0, LabelHeight));
		FVector2D Spot(Screen.X / Scale, Screen.Y / Scale);
		if (Screen.Z <= 0.0)
		{
			// Behind the camera: off the bottom, on whichever side it is.
			const FVector Offset = Waiting.Location - PlayerOwner->PlayerCameraManager->GetCameraLocation();
			const double Side = FVector::DotProduct(Offset, PlayerOwner->PlayerCameraManager->GetCameraRotation().RotateVector(FVector::RightVector));
			Spot = FVector2D(Width * 0.5 + Side, DesignHeight);
		}
		const FVector2D Held(FMath::Clamp(Spot.X, SafeLeft + Margin, Width - SafeRight - Margin), FMath::Clamp(Spot.Y, 20.0, DesignHeight - 130.0));
		const bool bOutOfSight = !Held.Equals(Spot, 1.0);

		const FLinearColor Colour = Bright(FootballLook::PowerUpColour(Waiting.Kind));
		const FText Name = Football::PowerUpName(Waiting.Kind).ToUpper();
		const double Half = Name.ToString().Len() * TextSize * 0.31 + 16.0;
		const double Pulse = 0.75 + 0.25 * FMath::Sin(Waiting.Age * 6.0);
		Panel(Held.X - Half, Held.Y - 4.0, Half * 2.0, 38.0, PanelColour);
		Panel(Held.X - Half, Held.Y + 34.0, Half * 2.0, 4.0, Fade(Colour, Pulse));
		Write(Name, Held.X, Held.Y, TextSize, Colour, EAlign::Centre);
		if (bOutOfSight)
		{
			Write(LOCTEXT("OutOfSight", "OUT OF VIEW"), Held.X, Held.Y + 42.0, 14, Fade(Muted, Pulse), EAlign::Centre);
		}
		else
		{
			Ring(FVector(Waiting.Location.X, Waiting.Location.Y, 2.0), 50.0 + 7.0 * Pulse, Fade(Colour, 0.9), 3.0);
		}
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

void AFootballHUD::DrawActivePowerUps(const AMatchState& Match)
{
	const double Left = SafeLeft + 28.0;
	constexpr double BoardWidth = 400.0;
	constexpr double RowHeight = 44.0;
	constexpr double WarningTime = 1.8;

	double Y = 134.0;
	for (const FActivePowerUp& PowerUp : Match.GetPowerUps().GetActive())
	{
		const FLinearColor Colour = FootballLook::PowerUpColour(PowerUp.Kind);
		const bool bEnding = PowerUp.TimeLeft < WarningTime && FMath::Frac(PowerUp.TimeLeft * 5.0) < 0.4;
		Panel(Left, Y, BoardWidth, RowHeight - 6.0, PanelColour);
		Panel(Left, Y, 10.0, RowHeight - 6.0, FootballLook::TeamColour(Football::TeamOf(PowerUp.Owner)));
		Panel(Left + 10.0, Y, (BoardWidth - 10.0) * PowerUp.TimeLeft / PowerUp.Duration, RowHeight - 6.0, Fade(Colour, bEnding ? 0.2 : 0.6));
		Write(Football::PowerUpName(PowerUp.Kind).ToUpper(), Left + 26.0, Y + 5.0, 21, FLinearColor::White);
		const FText Tag = PowerUp.Owner == Match.GetMySeat() ? LOCTEXT("YoursTag", "YOU")
			: Football::TeamOf(PowerUp.Owner) == Match.GetMyTeam() ? LOCTEXT("Mate", "MATE") : LOCTEXT("TheirsTag", "RIVAL");
		Write(Tag, Left + BoardWidth - 16.0, Y + 9.0, 15, Muted, EAlign::Right);
		Y += RowHeight;
	}
}

void AFootballHUD::DrawNotice(const AMatchState& Match)
{
	constexpr double SlideIn = 0.16;
	constexpr double FadeFrom = 2.0;
	constexpr double FadeTime = 0.4;

	/** Below the player, because the goal and the rival are above. */
	constexpr double Top = 812.0;
	constexpr double BannerWidth = 760.0;
	constexpr double BannerHeight = 158.0;

	const TOptional<FPowerUpNotice>& Notice = Match.GetNotice();
	if (!Notice.IsSet() || Match.GetRules().GetPhase() != EMatchPhase::Playing)
	{
		return;
	}
	const bool bMine = Notice->By == Match.GetMySeat();
	const bool bOurs = Football::TeamOf(Notice->By) == Match.GetMyTeam();
	const FLinearColor Colour = FootballLook::PowerUpColour(Notice->Kind);
	const double Arrive = FMath::InterpEaseOut(0.0, 1.0, FMath::Clamp(Notice->Age / SlideIn, 0.0, 1.0), 3.0);
	const double Alpha = Arrive * (1.0 - FMath::Clamp((Notice->Age - FadeFrom) / FadeTime, 0.0, 1.0));

	// Yours comes in from your side, theirs from the other.
	const double Middle = Width * 0.5 + (1.0 - Arrive) * (bOurs ? -500.0 : 500.0);
	const double Left = Middle - BannerWidth * 0.5;
	Panel(Left, Top, BannerWidth, BannerHeight, Fade(PanelColour, 0.78 * Alpha));
	Panel(Left, Top, BannerWidth, 7.0, Fade(Colour, Alpha));
	Panel(Left, Top + BannerHeight - 7.0, BannerWidth, 7.0, Fade(Colour, Alpha));

	const FText Who = bMine ? LOCTEXT("YouGot", "YOU GOT")
		: bOurs ? LOCTEXT("MateGot", "TEAMMATE GOT") : Match.HasTeams() ? LOCTEXT("RivalsGot", "RIVALS GOT") : LOCTEXT("RivalGot", "RIVAL GOT");
	const FText Blurb = Match.HasTeams() ? Football::PowerUpTeamBlurb(Notice->Kind, Notice->By, Match.GetMySeat()) : Football::PowerUpBlurb(Notice->Kind, bMine);
	const FLinearColor WhoColour = Bright(FootballLook::TeamColour(Football::TeamOf(Notice->By)));
	const int32 NameSize = FMath::RoundToInt32(FMath::Lerp(96.0, 66.0, Arrive));
	Write(Who, Middle, Top + 14.0, 20, Fade(WhoColour, Alpha), EAlign::Centre);
	Write(Football::PowerUpName(Notice->Kind).ToUpper(), Middle, Top + 32.0, NameSize, Fade(Bright(Colour), Alpha), EAlign::Centre);
	Write(Blurb, Middle, Top + 116.0, 23, Fade(FLinearColor::White, Alpha), EAlign::Centre);
}

void AFootballHUD::DrawEdgeGlow(const AMatchState& Match)
{
	constexpr int32 Bands = 14;
	constexpr double BandWidth = 11.0;
	constexpr double Strength = 0.3;
	constexpr double SettleTime = 0.8;

	const FActivePowerUp* Newest = nullptr;
	for (const FActivePowerUp& PowerUp : Match.GetPowerUps().GetActive())
	{
		if (Football::PowerUpActsOn(PowerUp.Kind, PowerUp.Owner, Match.GetMySeat()))
		{
			Newest = &PowerUp;
		}
	}
	if (!Newest)
	{
		return;
	}

	// A flash when it lands, then a steady glow that dies away with it.
	const double Age = Newest->Duration - Newest->TimeLeft;
	const double Flash = 1.0 - FMath::Clamp(Age / SettleTime, 0.0, 1.0);
	const double Pulse = 0.85 + 0.15 * FMath::Sin(Age * 5.0);
	const double Alpha = Strength * Pulse * (1.0 + Flash) * FMath::Clamp(Newest->TimeLeft, 0.0, 1.0);
	const FLinearColor Colour = FootballLook::PowerUpColour(Newest->Kind);
	for (int32 Band = 0; Band < Bands; ++Band)
	{
		const double Inset = Band * BandWidth;
		const FLinearColor Shade = Fade(Colour, Alpha * FMath::Square(1.0 - static_cast<double>(Band) / Bands));
		Panel(Inset, Inset, Width - Inset * 2.0, BandWidth, Shade);
		Panel(Inset, DesignHeight - Inset - BandWidth, Width - Inset * 2.0, BandWidth, Shade);
		Panel(Inset, Inset + BandWidth, BandWidth, DesignHeight - (Inset + BandWidth) * 2.0, Shade);
		Panel(Width - Inset - BandWidth, Inset + BandWidth, BandWidth, DesignHeight - (Inset + BandWidth) * 2.0, Shade);
	}
}

void AFootballHUD::DrawScore(const AMatchState& Match)
{
	// Top left, because the middle of the screen is where the goal is.
	const double Left = SafeLeft + 28.0;
	const double BoardWidth = Match.IsOnline() && !Match.HasTeams() ? 620.0 : 400.0;
	const double Middle = Left + BoardWidth * 0.5;
	const FMatchRules& Rules = Match.GetRules();
	const EFootballTeam Mine = Match.GetMyTeam();
	const EFootballTeam Theirs = Football::Opponent(Mine);

	constexpr double Edge = 28.0;
	constexpr int32 NameSize = 24;
	const double NameSpace = BoardWidth * 0.5 - Edge - 72.0;
	const auto TeamName = [](EFootballTeam Team) { return Team == EFootballTeam::Home ? LOCTEXT("HomeTeam", "HOME") : LOCTEXT("AwayTeam", "AWAY"); };
	const FText You = Match.HasTeams() ? TeamName(Mine) : LOCTEXT("You", "YOU");
	const FText Rival = Match.HasTeams() ? TeamName(Theirs) : Match.IsOnline() ? FText::FromString(Match.GetOther().Name) : LOCTEXT("Rival", "RIVAL");
	const int32 RivalSize = SizeToFit(Rival, NameSize, NameSpace);

	Panel(Left, 24.0, BoardWidth, 100.0, PanelColour);
	Panel(Left, 24.0, 10.0, 100.0, FootballLook::TeamColour(Mine));
	Panel(Left + BoardWidth - 10.0, 24.0, 10.0, 100.0, FootballLook::TeamColour(Theirs));
	Write(You, Left + Edge, 46.0, NameSize, FLinearColor::White);
	Write(Rival, Left + BoardWidth - Edge, 46.0 + (NameSize - RivalSize) * 0.6, RivalSize, FLinearColor::White, EAlign::Right);
	Write(FText::AsNumber(Rules.GetScore(Mine)), Middle - 42.0, 28.0, 50, FLinearColor::White, EAlign::Centre);
	Write(INVTEXT("-"), Middle, 30.0, 42, Muted, EAlign::Centre);
	Write(FText::AsNumber(Rules.GetScore(Theirs)), Middle + 42.0, 28.0, 50, FLinearColor::White, EAlign::Centre);
	Write(FText::Format(LOCTEXT("BestOf", "Best of {0}"), Match.GetTuning().BestOf), Middle, 95.0, 17, Muted, EAlign::Centre);
}

void AFootballHUD::DrawStyle(const AMatchState& Match)
{
	const FStyleChain& Style = Match.GetStyle();
	if (Style.Value() == 0)
	{
		return;
	}
	TArray<FText> Names;
	for (const EStyleMove Move : Style.GetMoves())
	{
		Names.Add(Football::StyleMoveName(Move));
	}
	Write(FText::Join(INVTEXT("  +  "), Names), Width * 0.5, 940.0, 30, Bright(FootballLook::TeamColour(Style.GetOwner())), EAlign::Centre);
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

void AFootballHUD::DrawHeadline(const AMatchState& Match, bool bTouch)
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
		const FLobbyPlayer& Rival = Match.GetOther();
		const bool bWaiting = Match.GetMyself().bAgain;
		if (bWaiting || Rival.bAgain)
		{
			const FText Name = FText::FromString(Rival.Name);
			Write(FText::Format(bWaiting ? LOCTEXT("WaitingRematch", "Waiting for {0}") : LOCTEXT("RivalRematch", "{0} wants a rematch"), Name), Width * 0.5, bWaiting ? 440.0 : 484.0, 28, FootballLook::GoldColour, EAlign::Centre);
		}
		if (!bWaiting)
		{
			Write(bTouch ? LOCTEXT("TapRematch", "Tap for a rematch") : LOCTEXT("PressR", "Press R for a rematch"), Width * 0.5, 440.0, 28, FLinearColor::White, EAlign::Centre);
		}
	}
}

void AFootballHUD::DrawPay(const AMatchState& Match)
{
	constexpr double FirstLine = 0.4;
	constexpr double PerLine = 0.3;
	constexpr double BoardWidth = 400.0;
	constexpr double RowHeight = 40.0;
	constexpr int32 TotalSize = 58;
	constexpr double CoinSize = 62.0;

	const TArray<FPayLine>& Pay = Match.GetPay();
	const int32 Shown = FMath::Clamp(FMath::FloorToInt32((Match.GetRules().GetPhaseTime() - FirstLine) / PerLine) + 1, 0, Pay.Num());
	if (Match.GetRules().GetPhase() != EMatchPhase::Finished || Shown == 0)
	{
		return;
	}

	// Where the power-ups in force were, which a match ends by clearing away.
	const double Left = SafeLeft + 28.0;
	double Y = 134.0;
	Panel(Left, Y, BoardWidth, RowHeight * Shown + 16.0, PanelColour);
	Y += 12.0;
	for (const FPayLine& Line : MakeArrayView(Pay).Left(Shown))
	{
		Write(PayName(Line), Left + 28.0, Y, 21, FLinearColor::White);
		Write(FText::Format(INVTEXT("+{0}"), Line.Coins), Left + BoardWidth - 28.0, Y, 21, FootballLook::GoldColour, EAlign::Right);
		Y += RowHeight;
	}

	const double Middle = Width * 0.5;
	Picture(*Coin, Middle - CoinSize - 12.0, 544.0, CoinSize);
	Write(FText::Format(INVTEXT("+{0}"), MatchPay::Total(MakeArrayView(Pay).Left(Shown))), Middle, 540.0, TotalSize, FootballLook::GoldColour);
	if (Shown == Pay.Num())
	{
		Write(FText::Format(LOCTEXT("CoinsNow", "You have {0}"), Match.GetCoins()), Middle, 618.0, 24, FLinearColor::White, EAlign::Centre);
	}
}

void AFootballHUD::DrawTouchscreen(const AFootballPlayerController& Controller, const AFootballer& Player)
{
	constexpr double TextRatio = 0.36;
	constexpr double SmallestText = 22.0;

	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	const FTouchscreen& Screen = Controller.GetTouchscreen();
	const EThumbMove Main = Controller.GetThumbPlay().GetMain();
	const bool bSmash = Main == EThumbMove::Smash;
	const bool bLunge = Main == EThumbMove::Tackle || Main == EThumbMove::Save;

	// Getting up from one lunge has to be paid for before the next.
	const double Rested = bLunge ? FMath::Clamp(Player.GetStamina() / Settings.Footballer.LungeCost, 0.0, 1.0) : 1.0;

	const auto DrawButton = [this, &Screen](EThumbButton Button, const FThumbFace& Face, double Swell, double Strength)
	{
		constexpr double WidestText = 1.7;

		const FTouchscreen::FCircle Circle = Screen.GetButton(Button);
		const double Radius = Circle.Radius + Swell;
		const bool bDown = Screen.IsDown(Button);
		Disc(Circle.Centre, Radius, bDown ? Fade(Face.Colour, 0.6 * Strength) : Fade(PanelColour, 0.45));
		Hoop(Circle.Centre, Radius, Fade(Face.Colour, (bDown ? 1.0 : 0.85) * Strength), 7.0);

		const int32 Size = SizeToFit(Face.Label, FMath::RoundToInt32(FMath::Max(SmallestText, Radius * TextRatio)), Radius * WidestText);
		Write(Face.Label, Circle.Centre.X, Circle.Centre.Y - Size * 0.6, Size, Fade(FLinearColor::White, 0.95 * Strength), EAlign::Centre);
	};
	const double Beat = 0.5 + 0.5 * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 14.0);
	DrawButton(EThumbButton::Main, FaceOf(Main), bSmash ? 10.0 * Beat : 0.0, Rested < 1.0 ? 0.4 : 1.0);

	const EThumbMove Second = Controller.GetThumbPlay().GetSecond();
	FThumbFace SecondFace = FaceOf(Second);
	if (Second == EThumbMove::Trick)
	{
		SecondFace.Label = Football::StyleMoveName(Football::StyleMoveFor(Controller.GetThumbPlay().GetTrick())).ToUpper();
	}
	DrawButton(EThumbButton::Second, SecondFace, 0.0, 1.0);
	if (Screen.HasPassing())
	{
		// Also there without the ball at their feet, for passing first time, but then it is not the thing to do.
		const bool bCall = Player.GetMateOnBall() != nullptr;
		const FThumbFace Face = bCall ? FThumbFace{LOCTEXT("TouchCall", "CALL"), FootballLook::GoldColour} : FThumbFace{LOCTEXT("TouchPass", "PASS"), FLinearColor(0.35f, 1.0f, 0.55f)};
		DrawButton(EThumbButton::Pass, Face, 0.0, Player.IsOurBall() ? 1.0 : 0.4);
	}
	DrawButton(EThumbButton::Help, {LOCTEXT("TouchHelp", "?"), Muted}, 0.0, 0.8);
	DrawButton(EThumbButton::Pause, {FText::GetEmpty(), Muted}, 0.0, 0.8);

	// Two bars, as the font has no sign for pause.
	constexpr double BarWidth = 8.0;
	constexpr double BarHeight = 32.0;
	const FVector2D Pause = Screen.GetButton(EThumbButton::Pause).Centre;
	for (const double Side : {-1.0, 1.0})
	{
		Panel(Pause.X + Side * BarWidth - BarWidth * 0.5, Pause.Y - BarHeight * 0.5, BarWidth, BarHeight, Fade(FLinearColor::White, 0.8));
	}

	// The meters go round the outside of the buttons, where a thumb does not cover them.
	constexpr double MeterGap = 18.0;
	const auto DrawMeter = [this, &Screen](EThumbButton Button, const FLinearColor& Colour, double Thickness, double Fraction)
	{
		const FTouchscreen::FCircle Circle = Screen.GetButton(Button);
		Hoop(Circle.Centre, Circle.Radius + MeterGap, Colour, Thickness, Fraction);
	};
	const auto DrawCharge = [&DrawMeter](EThumbButton Button, const TOptional<FChargeReading>& Charge)
	{
		if (Charge.IsSet())
		{
			DrawMeter(Button, Charge->bPerfect ? FootballLook::GoldColour : FLinearColor::White, Charge->bPerfect ? 22.0 : 13.0, Charge->Power);
		}
	};
	if (IsAimed(Main))
	{
		DrawCharge(EThumbButton::Main, Player.GetStrikeCharge());
	}
	if (Rested < 1.0)
	{
		DrawMeter(EThumbButton::Main, FaceOf(Main).Colour, 13.0, Rested);
	}
	DrawCharge(EThumbButton::Second, Player.GetJumpCharge());

	constexpr double ThumbSize = 62.0;
	const double Shown = Screen.IsStickDown() ? 1.0 : 0.55;
	const FVector2D Stick = Screen.GetStickCentre();
	Disc(Stick, Settings.Touchscreen.StickRadius, Fade(PanelColour, 0.45 * Shown));
	Hoop(Stick, Settings.Touchscreen.StickRadius, Fade(FLinearColor::White, 0.7 * Shown), 5.0);
	Disc(Screen.GetStickThumb(), ThumbSize, Fade(FLinearColor::White, 0.65 * Shown));

	if (bSmash)
	{
		// The ball is what to look at.
		constexpr double Halo = 44.0;
		const FVector Ball = Canvas->Project(MatchBallAt());
		if (Ball.Z > 0.0)
		{
			Hoop(FVector2D(Ball) / Scale, Halo + 10.0 * Beat, FootballLook::GoldColour, 7.0);
		}
	}

	constexpr double MarkSize = 34.0;
	const FVector Aim = Canvas->Project(Player.GetIntent().AimPoint);
	if (IsAimed(Main) && Aim.Z > 0.0)
	{
		const FVector2D At = FVector2D(Aim) / Scale;
		Hoop(At, MarkSize, Fade(FLinearColor::Black, 0.5), 8.0);
		Hoop(At, MarkSize, FLinearColor::White, 4.0);
		Disc(At, 6.0, FLinearColor::White);
	}
}

FVector AFootballHUD::MatchBallAt() const
{
	return AMatchState::In(this)->GetBall()->GetState().Position;
}

void AFootballHUD::DrawHelp(const AMatchState& Match)
{
	struct FRow
	{
		FText Key;
		FText Action;
	};
	TArray<FRow> Rows = {
		{LOCTEXT("KeyMouse", "Mouse"), LOCTEXT("DoMouse", "Aim every touch, and pick the foot you dribble on")},
		{LOCTEXT("KeyMove", "WASD"), LOCTEXT("DoMove", "Move. Held as you strike: bend, drive or knuckle")},
		{LOCTEXT("KeyStrike", "Left click"), LOCTEXT("DoStrike", "Tap to pass, hold to shoot. Release on gold")},
		{LOCTEXT("KeyFlick", "E"), LOCTEXT("DoFlick", "Flick the ball up. Hold for a flatter flick")},
		{LOCTEXT("KeyStepOver", "E + A or D"), LOCTEXT("DoStepOver", "Step-over that way. Press E twice for an elastico")},
		{LOCTEXT("KeyRoulette", "E + W"), LOCTEXT("DoRoulette", "Roulette: spin past your rival")},
		{LOCTEXT("KeyDragBack", "E + S"), LOCTEXT("DoDragBack", "Drag the ball back and turn")},
		{LOCTEXT("KeyBallRoll", "Shift + E + A or D"), LOCTEXT("DoBallRoll", "Roll the ball across")},
		{LOCTEXT("KeyFakeShot", "Left click + E"), LOCTEXT("DoFakeShot", "Pull out of a shot you are holding")},
		{LOCTEXT("KeyJump", "Space"), LOCTEXT("DoJump", "Hold to charge a jump. Strike in the air")},
		{LOCTEXT("KeyLunge", "Right click"), LOCTEXT("DoLunge", "Slide tackle, or dive to save")},
		{LOCTEXT("KeyClose", "Shift"), LOCTEXT("DoClose", "Face the cursor, legs shut. Tricks do not fool you")},
		{LOCTEXT("KeySprint", "Ctrl / 2x WASD"), LOCTEXT("DoSprint", "Sprint")},
		{LOCTEXT("KeyCamera", "C / Wheel"), LOCTEXT("DoCamera", "Camera / zoom")},
		{LOCTEXT("KeyTouch", "T"), LOCTEXT("DoTouch", "Touch controls, with the mouse as a finger")},
		{LOCTEXT("KeyPause", "Esc"), LOCTEXT("DoPause", "Pause, or go back to the menu")},
	};
	if (Match.HasTeams())
	{
		// Next to the other things right click does.
		constexpr int32 BeforeLunge = 10;
		Rows.Insert({LOCTEXT("KeyPass", "Right click"), LOCTEXT("DoPass", "Pass, or call for it if your teammate has it")}, BeforeLunge);
	}
	constexpr double RowHeight = 27.0;
	const double Height = RowHeight * Rows.Num() + 84.0;
	double Y = DesignHeight - Height - 28.0;

	Panel(28.0, Y, 545.0, Height, PanelColour);
	Y += 12.0;
	Write(FText::Format(LOCTEXT("HelpGoal", "First to {0} {0}|plural(one=goal,other=goals) wins. Grab the power-ups, or hit them with the ball"), Match.GetTuning().GoalsToWin()), 44.0, Y, 15, FootballLook::GoldColour);
	Y += 32.0;
	for (const FRow& Row : Rows)
	{
		Write(Row.Key, 44.0, Y, 15, FLinearColor::White);
		Write(Row.Action, 186.0, Y, 15, Muted);
		Y += RowHeight;
	}
	Write(LOCTEXT("HideHelp", "H to hide"), 44.0, Y + 4.0, 13, Fade(Muted, 0.7));
}

void AFootballHUD::DrawTouchHelp(const AMatchState& Match)
{
	struct FRow
	{
		FText Label;
		FLinearColor Colour;
		FText Action;
	};
	TArray<FRow> Rows = {
		{LOCTEXT("HelpRun", "LEFT THUMB"), FLinearColor::White, LOCTEXT("DoRun", "Run. Grab the power-ups")},
		{FaceOf(EThumbMove::Shoot).Label, FaceOf(EThumbMove::Shoot).Colour, LOCTEXT("DoShoot", "Tap. Hold for power, slide to aim")},
		{FaceOf(EThumbMove::Trick).Label, FaceOf(EThumbMove::Trick).Colour, LOCTEXT("DoTrick", "Tap for a trick. Hold to lift the ball...")},
		{FaceOf(EThumbMove::Smash).Label, FaceOf(EThumbMove::Smash).Colour, LOCTEXT("DoSmash", "...and tap to volley it in")},
		{FaceOf(EThumbMove::Tackle).Label, FaceOf(EThumbMove::Tackle).Colour, LOCTEXT("DoTackle", "Win it back. Hold to chase")},
	};
	if (Match.HasTeams())
	{
		constexpr int32 AfterShoot = 2;
		Rows.Insert({LOCTEXT("TouchPass", "PASS"), FLinearColor(0.35f, 1.0f, 0.55f), LOCTEXT("DoTouchPass", "Tap. Or call for it if they have it")}, AfterShoot);
	}
	// It has to fit above the button for passing, when there is one.
	const double RowHeight = Match.HasTeams() ? 34.0 : 42.0;
	const double Edge = Match.HasTeams() ? 7.0 : 14.0;
	constexpr double PanelWidth = 640.0;
	constexpr double Margin = 28.0;
	constexpr double Heading = 48.0;
	const double Height = RowHeight * Rows.Num() + Heading + 2.0 * Edge;
	const double Left = Width - SafeRight - PanelWidth - Margin;
	double Y = Match.HasTeams() ? 126.0 : 134.0;

	Panel(Left, Y, PanelWidth, Height, PanelColour);
	Y += Edge;
	Write(FText::Format(LOCTEXT("TouchGoal", "First to {0} {0}|plural(one=goal,other=goals) wins"), Match.GetTuning().GoalsToWin()), Left + 20.0, Y, 24, FootballLook::GoldColour);
	Y += Heading;
	for (const FRow& Row : Rows)
	{
		Write(Row.Label, Left + 20.0, Y, 24, Row.Colour);
		Write(Row.Action, Left + 210.0, Y, 24, FLinearColor::White);
		Y += RowHeight;
	}
}

int32 AFootballHUD::SizeToFit(const FText& Text, int32 Size, double Widest) const
{
	const FSlateFontInfo Font(Typeface, FMath::Max(6, FMath::RoundToInt32(Size * Scale * 0.75)), TEXT("Bold"));
	const double TextWidth = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font).X / Scale;
	return TextWidth > Widest ? FMath::FloorToInt32(Size * Widest / TextWidth) : Size;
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

void AFootballHUD::Pointer(const FVector2D& Tip, double Size, const FLinearColor& Colour)
{
	const FVector2D Point = Tip * Scale;
	const FVector2D Side(Size * Scale, 0.0);
	const FVector2D Up(0.0, -Size * 1.1 * Scale);
	FCanvasTriangleItem Item(Point, Point + Up + Side, Point + Up - Side, GWhiteTexture);
	Item.SetColor(Colour);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AFootballHUD::Picture(const UTexture2D& Texture, double X, double Y, double Size)
{
	FCanvasTileItem Tile(FVector2D(X, Y) * Scale, Texture.GetResource(), FVector2D(Size, Size) * Scale, FLinearColor::White);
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

void AFootballHUD::Disc(const FVector2D& Centre, double Radius, const FLinearColor& Colour)
{
	constexpr int32 Sides = 48;

	FCanvasNGonItem Item(Centre * Scale, FVector2D(Radius * Scale), Sides, Colour);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AFootballHUD::Hoop(const FVector2D& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction)
{
	constexpr int32 Segments = 48;

	const int32 Count = FMath::CeilToInt32(Segments * FMath::Clamp(Fraction, 0.0, 1.0));
	const auto PointAt = [&](int32 Index)
	{
		// Clockwise from the top.
		const double Angle = UE_DOUBLE_TWO_PI * Fraction * Index / FMath::Max(1, Count);
		return (Centre + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius) * Scale;
	};
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FCanvasLineItem Line{PointAt(Index), PointAt(Index + 1)};
		Line.SetColor(Colour);
		Line.LineThickness = Thickness * Scale;
		Line.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Line);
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
