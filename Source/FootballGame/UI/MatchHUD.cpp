#include "UI/MatchHUD.h"
#include "Ball/MatchBall.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Match/MatchState.h"
#include "Player/Footballer.h"
#include "Player/FootballPlayerController.h"
#include "UI/StickerPainter.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	using FP = FStickerPainter;

	/** For letters on something dark or busy. */
	const FStickerPaint Chalk = {FLinearColor::White, FLinearColor::White, StickerLook::Hex(0x9FB6D2)};
	const FStickerPaint Gloom = {StickerLook::Hex(0xA9BBD6), StickerLook::Hex(0x8296B5), StickerLook::Hex(0x51658A)};

	/** Where the headline goes: over the goal, with room for a line under it. */
	constexpr double HeadlineY = 285.0;
	constexpr double QuipBelow = 122.0;

	/** The two sides are on screen this long before the first kickoff. */
	constexpr double VersusTime = 1.3;

	/** Team and power-up colours are tuned for paint. On screen they need lifting to be readable. */
	FLinearColor Bright(const FLinearColor& Colour)
	{
		return FMath::Lerp(Colour, FLinearColor::White, 0.28f);
	}

	/** Whether a button sends the ball at the aim, so it is worth showing. */
	bool IsAimed(EThumbMove Move)
	{
		return Move == EThumbMove::Shoot || Move == EThumbMove::Smash;
	}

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
		FStickerPaint Paint;
	};

	FThumbFace FaceOf(EThumbMove Move)
	{
		static const FStickerPaint Orange = {StickerLook::Hex(0xFFB347), StickerLook::Hex(0xF57C1F), StickerLook::Hex(0xB04A08)};
		switch (Move)
		{
		case EThumbMove::Shoot: return {LOCTEXT("TouchShoot", "SHOOT"), HudLook::PaintOf(EFootballTeam::Home)};
		case EThumbMove::Smash: return {LOCTEXT("TouchSmash", "SMASH!"), HudLook::Gold};
		case EThumbMove::Tackle: return {LOCTEXT("TouchTackle", "TACKLE"), HudLook::Red};
		case EThumbMove::Save: return {LOCTEXT("TouchSave", "SAVE!"), HudLook::Red};
		case EThumbMove::Trick: return {LOCTEXT("TouchTrick", "SKILL"), Orange};
		case EThumbMove::Jump: return {LOCTEXT("TouchJump", "JUMP"), HudLook::Green};
		}
		return {};
	}

	/** A key of the keyboard from the top, with a little of its front showing. Returns how wide it is. */
	double PaintKey(FP& Paint, const FText& Key, const FVector2D& Left, double Tall, int32 TextSize)
	{
		const double Grow = TextSize / 11.0;
		const FVector2D Size(FMath::Max(Tall, FP::WidthOfPrint(Key, TextSize) + 16.0 * Grow), Tall);
		const FVector2D At = Left - FVector2D(0.0, Tall * 0.5);
		Paint.Box(At, Size, StickerLook::Ink, 7.0 * Grow);
		Paint.Box(At + FVector2D(2.0 * Grow), Size - FVector2D(4.0 * Grow), StickerLook::Hex(0xA9C6E4), 5.0 * Grow);
		Paint.Box(At + FVector2D(2.0 * Grow), Size - FVector2D(4.0, 7.0) * Grow, FLinearColor::White, 5.0 * Grow);
		Paint.Print(Key, At + FVector2D(Size.X * 0.5, Size.Y * 0.5 - 1.5 * Grow), TextSize, StickerLook::Ink, FP::EAlign::Centre);
		return Size.X;
	}

	/** Letters that pop up one after another and then ride a gentle wave. */
	FP::FLetter Popping(int32 Index, double T)
	{
		constexpr double Apart = 0.045;
		const double Mine = T - Index * Apart;
		return {FVector2D(0.0, 7.0 * FMath::Sin(T * 5.0 - Index * 0.7) * Bounce::Ramp(Mine, 0.3, 0.3)), 14.0 * Bounce::Slam(Mine) * Bounce::Ramp(Mine, 0.0, 0.01), FVector2D(Bounce::Pop(Mine))};
	}

	/** Letters that fall from above one after another, land flat on their feet and bounce. */
	FP::FLetter Falling(int32 Index, double T)
	{
		constexpr double Apart = 0.07;
		constexpr double From = 620.0;
		constexpr double Landing = 0.24;
		const double Mine = T - Index * Apart;
		const double Squash = 0.3 * Bounce::Shake(Mine - Landing, 0.45);
		const double Rock = 5.0 * FMath::Sin(T * 7.0 + Index * 1.9) * Bounce::Ramp(Mine, 0.7, 0.4);
		return {FVector2D(0.0, -From * Bounce::Drop(Mine) + 34.0 * FMath::Max(0.0, Squash)), Rock, FVector2D(1.0 + Squash, 1.0 - Squash)};
	}

	/** The same, but then they lose heart. */
	FP::FLetter Sagging(int32 Index, double T)
	{
		FP::FLetter Letter = Falling(Index, T);
		const double Sag = FMath::SmoothStep(0.0, 1.0, Bounce::Ramp(T, 0.75, 0.7));
		Letter.Turn = Sag * (FMath::Lerp(-15.0, 15.0, Bounce::Chance(Index * 7 + 3)) + 2.0 * FMath::Sin(T * 2.0 + Index));
		Letter.Offset.Y += Sag * 30.0 * Bounce::Chance(Index * 5 + 1);
		return Letter;
	}

	/** Each power-up announces itself in its own silly way. */
	FP::FLetter Antics(EPowerUp Kind, double T)
	{
		switch (Kind)
		{
		case EPowerUp::Giant: return {{}, 0.0, FVector2D(1.0 + 0.16 * Bounce::Ramp(T, 0.25, 0.5) + 0.03 * FMath::Sin(T * 9.0))};
		case EPowerUp::Turbo: return {{4.0 * FMath::Sin(T * 61.0), 0.0}, 0.0};
		case EPowerUp::Fireball: return {{0.0, 3.0 * FMath::Sin(T * 37.0)}, 0.8 * FMath::Sin(T * 29.0)};
		case EPowerUp::Magnet: return {{16.0 * FMath::Sin(T * 6.0), 0.0}, 0.0};
		case EPowerUp::Shrink: return {{}, 0.0, FVector2D(1.0 - 0.2 * Bounce::Ramp(T, 0.3, 0.5))};
		case EPowerUp::Dizzy: return {{12.0 * FMath::Cos(T * 5.0), 8.0 * FMath::Sin(T * 5.0)}, 5.0 * FMath::Sin(T * 4.0)};
		case EPowerUp::BeachBall: return {{0.0, -26.0 * FMath::Abs(FMath::Sin(T * 6.0))}, 2.0 * FMath::Sin(T * 6.0)};
		case EPowerUp::MoonGravity: return {{0.0, -16.0 * FMath::Sin(T * 2.4)}, 2.5 * FMath::Sin(T * 1.7)};
		case EPowerUp::Freeze: break;
		}
		return {};
	}
}

void SMatchHUD::Construct(const FArguments& Args)
{
	Controller = Args._Controller;
	Icons = Args._Icons;
	Coin = Args._Coin;
	SetCanTick(true);
	ForceVolatile(true);
	SetVisibility(EVisibility::HitTestInvisible);
}

const AMatchState* SMatchHUD::FindMatch() const
{
	const AMatchState* Match = Controller.IsValid() ? AMatchState::In(Controller.Get()) : nullptr;
	return Match && Match->IsSetUp() && !Match->IsInLobby() && Match->GetMe() ? Match : nullptr;
}

void SMatchHUD::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	SLeafWidget::Tick(Geometry, CurrentTime, DeltaTime);
	const AMatchState* Match = FindMatch();
	if (!Match)
	{
		return;
	}
	const double Now = Match->GetWorld()->GetAudioTimeSeconds();
	const double Passed = FMath::Max(0.0, Now - Clock);
	Clock = Now;

	const FMatchRules& Rules = Match->GetRules();
	const EMatchPhase Current = Rules.GetPhase();
	Phase.Watch(static_cast<int32>(Current), Passed);
	Scores[0].Watch(Rules.GetScore(EFootballTeam::Home), Passed);
	Scores[1].Watch(Rules.GetScore(EFootballTeam::Away), Passed);
	Style.Watch(Match->GetStyle().Value(), Passed);
	Tired.Watch(Match->GetMe()->GetStamina() <= 1.0, Passed);
	if (const FTutorial* Tutorial = Match->GetTutorial())
	{
		Lesson.Watch(Tutorial->GetLesson(), Passed);
	}

	Cheered += Passed;
	const bool bOurs = Football::Opponent(Rules.GetKickoffTeam()) == Match->GetMyTeam();
	const bool bNews = Current == EMatchPhase::GoalScored || Current == EMatchPhase::Finished;
	if (bNews && bOurs && Phase.GetAge() == 0.0)
	{
		Cheered = 0.0;
	}
}

int32 SMatchHUD::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	const AMatchState* Match = FindMatch();
	if (!Match)
	{
		return Layer;
	}
	FStickerPainter Paint(Geometry, Out, Layer, Icons.Get(), Coin.Get());
	const FScene Scene = {Paint, *Match, *Controller, *Match->GetMe(), Controller->IsUsingTouchscreen() && Controller->GetFootballer(),
		Controller->GetTouchscreen().GetSafeLeft(), Controller->GetTouchscreen().GetSafeRight()};

	const EMatchPhase Current = Match->GetRules().GetPhase();
	const bool bOver = Current == EMatchPhase::Finished;
	if (!Controller->GetPauseMenu())
	{
		PaintBackdrop(Scene);
	}
	PaintGlow(Scene);
	PaintPickups(Scene);
	if (Match->HasTeams() && !bOver)
	{
		PaintPeople(Scene);
	}
	PaintPopups(Scene);
	if (!bOver)
	{
		PaintStyle(Scene);
		Scene.bThumbs ? PaintThumbs(Scene) : PaintStamina(Scene);
	}
	Match->GetTutorial() ? PaintTutorial(Scene) : PaintScore(Scene);
	PaintPowerUps(Scene);
	PaintNotice(Scene);
	const bool bHelp = !bOver && !IsIntroducing(*Match);
	if (bHelp && Scene.bThumbs)
	{
		PaintThumbHelp(Scene);
	}
	else if (bHelp && Controller->GetFootballer())
	{
		PaintKeys(Scene);
	}

	// The pause menu has a headline of its own.
	if (!Controller->GetPauseMenu())
	{
		switch (Current)
		{
		case EMatchPhase::Kickoff: PaintKickoff(Scene); break;
		case EMatchPhase::Playing: PaintPlay(Scene); break;
		case EMatchPhase::GoalScored: PaintGoal(Scene); break;
		case EMatchPhase::Finished: PaintResult(Scene); break;
		}
	}
	return Paint.GetLayer();
}

TOptional<FVector2D> SMatchHUD::Project(const FVector& Spot) const
{
	int32 Width = 0;
	int32 Height = 0;
	Controller->GetViewportSize(Width, Height);
	FVector2D Pixel;
	if (Height > 0 && UGameplayStatics::ProjectWorldToScreen(Controller.Get(), Spot, Pixel))
	{
		return Pixel * (FStickerPainter::Height / Height);
	}
	return {};
}

SMatchHUD::FSpot SMatchHUD::Hold(const FScene& Scene, const FVector& Spot, const FMargin& Margin) const
{
	FSpot Found;
	const double Width = Scene.Paint.GetWidth();
	FVector2D Aim;
	if (const TOptional<FVector2D> Seen = Project(Spot))
	{
		Aim = *Seen;
	}
	else
	{
		// Behind the camera: off the bottom, on whichever side it is.
		const APlayerCameraManager& Camera = *Scene.Controller.PlayerCameraManager;
		Aim = FVector2D(Width * 0.5 + FVector::DotProduct(Spot - Camera.GetCameraLocation(), Camera.GetCameraRotation().RotateVector(FVector::RightVector)), FStickerPainter::Height * 1.2);
	}
	Found.At.X = FMath::Clamp(Aim.X, Scene.SafeLeft + Margin.Left, Width - Scene.SafeRight - Margin.Right);
	Found.At.Y = FMath::Clamp(Aim.Y, static_cast<double>(Margin.Top), FStickerPainter::Height - Margin.Bottom);
	Found.bInView = Found.At.Equals(Aim, 1.0);
	Found.Way = (Aim - Found.At).GetSafeNormal();
	return Found;
}

void SMatchHUD::PaintGlow(const FScene& Scene) const
{
	constexpr double Depth = 190.0;
	constexpr double Strength = 0.5;
	constexpr double SettleTime = 0.8;

	const FActivePowerUp* Newest = nullptr;
	for (const FActivePowerUp& PowerUp : Scene.Match.GetPowerUps().GetActive())
	{
		if (Football::PowerUpActsOn(PowerUp.Kind, PowerUp.Owner, Scene.Match.GetMySeat()))
		{
			Newest = &PowerUp;
		}
	}
	if (Newest)
	{
		// A flash when it lands, then a steady glow that dies away with it.
		const double Age = Newest->Duration - Newest->TimeLeft;
		const double Flash = 1.0 - Bounce::Ramp(Age, 0.0, SettleTime);
		const double Pulse = 0.85 + 0.15 * FMath::Sin(Age * 5.0);
		const double Alpha = Strength * Pulse * (1.0 + 0.6 * Flash) * FMath::Clamp(Newest->TimeLeft, 0.0, 1.0);
		Scene.Paint.Glow(Depth * (1.0 + Flash), FootballLook::PowerUpColour(Newest->Kind).CopyWithNewOpacity(static_cast<float>(Alpha)));
	}
}

void SMatchHUD::PaintPickups(const FScene& Scene) const
{
	constexpr double LabelHeight = 165.0;
	constexpr double Badge = 46.0;
	constexpr double PointerGap = 26.0;

	if (Scene.Match.GetRules().GetPhase() != EMatchPhase::Playing)
	{
		return;
	}
	FStickerPainter& Paint = Scene.Paint;
	for (const FPowerUpDrop& Waiting : Scene.Match.GetPowerUps().GetDrops())
	{
		const FSpot Spot = Hold(Scene, Waiting.Location + FVector(0.0, 0.0, LabelHeight), FMargin(100.0, 40.0, 100.0, 170.0));
		const double Beat = FMath::Sin(Waiting.Age * 6.0);
		const FLinearColor Colour = FootballLook::PowerUpColour(Waiting.Kind);
		const FStickerPainter::FHold Popped(Paint, Spot.At, 4.0 * Beat, FVector2D(Bounce::Pop(Waiting.Age) * (1.0 + 0.04 * Beat)));
		if (Spot.bInView)
		{
			Paint.Words(Football::PowerUpName(Waiting.Kind).ToUpper(), Spot.At, 20, Bright(Colour));
		}
		else
		{
			Paint.Arrow(Spot.At + Spot.Way * (Badge + PointerGap), Spot.Way, 22.0, Bright(Colour));
			Paint.Button(Spot.At, Badge, HudLook::PaintOf(Colour), false);
			Paint.Icon(Waiting.Kind, Spot.At - FVector2D(0.0, 2.0), Badge * 1.5);
		}
	}
}

void SMatchHUD::PaintPeople(const FScene& Scene) const
{
	constexpr double OverHead = 45.0;
	constexpr double TagHeight = 46.0;
	constexpr int32 NameSize = 18;
	constexpr int32 ShoutSize = 20;

	FStickerPainter& Paint = Scene.Paint;
	const double Hop = 6.0 * FMath::Abs(FMath::Sin(Clock * 4.0));

	/** Somebody asking for the ball: a speech bubble that will not keep still. */
	const auto Shout = [&](const FVector2D& Tip)
	{
		const FText Says = LOCTEXT("Calling", "PASS IT!");
		const FVector2D Size(FStickerPainter::WidthOf(Says, ShoutSize) + 44.0, 62.0);
		const FVector2D At = Tip - FVector2D(Size.X * 0.5, Size.Y + 20.0);
		const FStickerPainter::FHold Hold(Paint, Tip, 5.0 * FMath::Sin(Clock * 17.0), FVector2D(1.0 + 0.05 * FMath::Sin(Clock * 12.0)));
		Paint.Arrow(Tip, FVector2D(0.0, 1.0), 24.0, HudLook::Paper);
		Paint.Card(At, Size, HudLook::Paper, 26.0, 4.0);
		Paint.Words(Says, At + Size * 0.5, ShoutSize, HudLook::Gold.Top);
	};

	for (const AFootballer* Player : Scene.Match.GetPlayers())
	{
		if (!Player->IsMateOf(Scene.Me))
		{
			continue;
		}
		const FSpot Spot = Hold(Scene, Player->GetFeet() + FVector(0.0, 0.0, Player->GetBallBody().Height + OverHead), FMargin(110.0, 90.0, 110.0, 170.0));
		if (Player->IsCalling())
		{
			Shout(Spot.At);
			continue;
		}
		const FLobbyPlayer* Person = Scene.Match.GetOtherIn(Player->GetSeat());
		const FText Name = Person ? FText::FromString(Person->Name) : LOCTEXT("Mate", "MATE");
		const FStickerPaint& Team = HudLook::PaintOf(Player->GetTeam());
		const FVector2D Size(FStickerPainter::WidthOf(Name, NameSize) + 30.0, TagHeight);
		const FVector2D Way = Spot.bInView ? FVector2D(0.0, 1.0) : Spot.Way;
		const FVector2D Middle = Spot.At - FVector2D(0.0, TagHeight * 0.5 + 12.0);
		Paint.Arrow(Middle + Way * (FMath::Abs(Way.X) * Size.X * 0.5 + FMath::Abs(Way.Y) * TagHeight * 0.5 + 13.0), Way, 15.0, Team.Bottom);
		Paint.Plate(Middle - Size * 0.5, Size, Team, 16.0, 3.0);
		Paint.Words(Name, Middle - FVector2D(0.0, 2.0), NameSize, FLinearColor::White);
	}

	if (const TOptional<FVector2D> Head = Project(Scene.Me.GetFeet() + FVector(0.0, 0.0, Scene.Me.GetBallBody().Height + OverHead * 0.6)))
	{
		if (Scene.Me.IsCalling())
		{
			Shout(*Head);
		}
		else
		{
			Paint.Arrow(*Head - FVector2D(0.0, Hop), FVector2D(0.0, 1.0), 20.0, HudLook::Gold.Top);
		}
	}
}

void SMatchHUD::PaintPopups(const FScene& Scene) const
{
	constexpr double Life = 1.3;
	constexpr double Rise = 70.0;
	constexpr double LineHeight = 46.0;
	constexpr double LineWidth = 240.0;
	constexpr double LeaveFrom = 1.1;
	constexpr double MostTilt = 9.0;
	constexpr int32 TextSize = 24;

	// Newest first, so it keeps its place and older ones move up out of its way.
	FStickerPainter& Paint = Scene.Paint;
	TArray<FVector2D> Taken;
	const TArray<FMatchPopup>& Popups = Scene.Match.GetPopups();
	for (int32 Index = Popups.Num() - 1; Index >= 0; --Index)
	{
		const FMatchPopup& Popup = Popups[Index];
		const TOptional<FVector2D> Seen = Project(Popup.Location + FVector(0.0, 0.0, Rise * FMath::Sqrt(Popup.Age / Life)));
		if (!Seen)
		{
			continue;
		}
		FVector2D Spot = *Seen;
		const double Tall = LineHeight * Popup.Size;
		for (const FVector2D& Other : Taken)
		{
			if (FMath::Abs(Spot.X - Other.X) < LineWidth && FMath::Abs(Spot.Y - Other.Y) < Tall)
			{
				Spot.Y = Other.Y - Tall;
			}
		}
		Taken.Add(Spot);

		// It leaves the way it came, and is never quite straight.
		const double Size = Bounce::Pop(Popup.Age * 1.3) * (1.0 - FMath::Square(Bounce::Ramp(Popup.Age, LeaveFrom, Life - LeaveFrom)));
		const double Tilt = MostTilt * (2.0 * Bounce::Chance(GetTypeHash(FIntVector(Popup.Location))) - 1.0);
		const FStickerPainter::FHold Hold(Paint, Spot, Tilt, FVector2D(Size));
		const FText Text = Popup.Text.ToUpper();
		const int32 Points = FMath::RoundToInt32(TextSize * Popup.Size);
		if (Popup.Size > 1.f)
		{
			const double Across = FStickerPainter::WidthOf(Text, Points) * 0.5;
			const FStickerPainter::FHold Flat(Paint, Spot, 0.0, FVector2D(1.0, 0.5));
			Paint.Burst(Spot, Across * 1.5, 14, HudLook::PaintOf(Popup.Colour), 9.0);
		}
		Paint.Words(Text, Spot, Points, Popup.Size > 1.f ? FLinearColor::White : FMath::Lerp(Popup.Colour, FLinearColor::White, 0.45f));
	}
}

void SMatchHUD::PaintScore(const FScene& Scene) const
{
	// Top left, because the middle of the screen is where the goal is.
	constexpr double Top = 24.0;
	constexpr double BoardHeight = 100.0;
	constexpr double Radius = 30.0;
	constexpr double Lip = 8.0;
	constexpr int32 NameSize = 19;
	constexpr double Pip = 29.0;
	const FVector2D Tile(74.0, 108.0);

	FStickerPainter& Paint = Scene.Paint;
	const AMatchState& Match = Scene.Match;
	const FMatchRules& Rules = Match.GetRules();
	const EFootballTeam Mine = Match.GetMyTeam();
	const bool bNamed = Match.IsOnline() && !Match.HasTeams();
	const double BoardWidth = bNamed ? 640.0 : 470.0;
	const FVector2D At(Scene.SafeLeft + 26.0, Top);
	const FVector2D Middle = At + FVector2D(BoardWidth, BoardHeight) * 0.5;

	// The whole board jumps for a goal.
	const double SinceGoal = FMath::Min(Scores[0].GetAge(), Scores[1].GetAge());
	const FStickerPainter::FHold Jump(Paint, At + FVector2D(BoardWidth * 0.3, 30.0), 3.0 * Bounce::Shake(SinceGoal, 0.8), FVector2D(1.0 + 0.2 * (1.0 - Bounce::Ramp(SinceGoal, 0.0, 0.7))));

	const double Inset = Paint.Card(At, FVector2D(BoardWidth, BoardHeight), StickerLook::Ink, Radius);
	const FVector2D Half(BoardWidth * 0.5 - Inset, BoardHeight - Inset * 2.0);
	for (const double Side : {-1.0, 1.0})
	{
		const EFootballTeam Team = Side < 0.0 ? Mine : Football::Opponent(Mine);
		const FStickerPaint& Kit = HudLook::PaintOf(Team);
		const FVector2D From(Side < 0.0 ? At.X + Inset : Middle.X, At.Y + Inset);
		Paint.Box(From, Half, Kit.Lip, Radius - Inset);
		Paint.Gradient(From, Half - FVector2D(0.0, Lip), Kit.Top, Kit.Bottom, Radius - Inset);
	}
	for (const double Side : {-1.0, 1.0})
	{
		const EFootballTeam Team = Side < 0.0 ? Mine : Football::Opponent(Mine);
		const double Since = Scores[Football::TeamIndex(Team)].GetAge();
		const FText Name = Match.HasTeams() ? (Team == EFootballTeam::Home ? LOCTEXT("HomeTeam", "HOME") : LOCTEXT("AwayTeam", "AWAY"))
			: Team == Mine ? LOCTEXT("You", "YOU") : Match.IsOnline() ? FText::FromString(Match.GetOther().Name) : LOCTEXT("Rival", "RIVAL");

		// Beside the number, over a football for every goal it takes to win.
		const double Room = BoardWidth * 0.5 - Tile.X - Inset - 6.0;
		const FVector2D Label(Middle.X + Side * (Tile.X + 2.0 + Room * 0.5), Middle.Y);
		Paint.Words(Name, Label - FVector2D(0.0, 17.0), FStickerPainter::SizeToFit(Name, NameSize, Room - 6.0), FLinearColor::White);
		const int32 Needed = Match.GetTuning().GoalsToWin();
		for (int32 Goal = 0; Goal < Needed; ++Goal)
		{
			const FVector2D Spot = Label + FVector2D((Goal - (Needed - 1) * 0.5) * (Pip + 3.0), 20.0);
			Paint.Disc(Spot, Pip * 0.36, StickerLook::Ink.CopyWithNewOpacity(0.45f));
			if (Goal < Rules.GetScore(Team))
			{
				const bool bNew = Goal == Rules.GetScore(Team) - 1;
				Paint.Icon(EHudIcon::Football, Spot, Pip * (bNew ? Bounce::Pop(Since) : 1.0));
			}
		}

		const FVector2D Centre = Middle + FVector2D(Side * (Tile.X * 0.5 - 2.0), 0.0);
		const FStickerPainter::FHold Bump(Paint, Centre, Side * 2.0 + 14.0 * Bounce::Shake(Since, 0.9), FVector2D(1.0 + 0.45 * (1.0 - Bounce::Ramp(Since, 0.0, 0.5))));
		Paint.Card(Centre - Tile * 0.5, Tile, HudLook::Paper, 20.0, 4.0);
		Paint.Print(FText::AsNumber(Rules.GetScore(Team)), Centre - FVector2D(0.0, 2.0), 50, StickerLook::Ink, FStickerPainter::EAlign::Centre);
	}
}

void SMatchHUD::PaintPowerUps(const FScene& Scene) const
{
	constexpr double RowHeight = 66.0;
	constexpr double WarningTime = 1.8;
	const FVector2D Size(396.0, 52.0);

	FStickerPainter& Paint = Scene.Paint;
	double Y = 146.0;
	for (const FActivePowerUp& PowerUp : Scene.Match.GetPowerUps().GetActive())
	{
		const double Age = PowerUp.Duration - PowerUp.TimeLeft;
		const double Panic = PowerUp.TimeLeft < WarningTime ? 1.0 - PowerUp.TimeLeft / WarningTime : 0.0;
		const FVector2D At(Scene.SafeLeft + 48.0 - 480.0 * Bounce::Slam(Age) + 5.0 * Panic * FMath::Sin(Clock * 60.0), Y);
		const FStickerPaint Colours = HudLook::PaintOf(FootballLook::PowerUpColour(PowerUp.Kind));

		const double Inset = Paint.Card(At, Size, StickerLook::Ink, Size.Y * 0.5, 4.0);
		const FVector2D Bar((Size.X - Inset * 2.0) * PowerUp.TimeLeft / PowerUp.Duration, Size.Y - Inset * 2.0);
		Paint.Gradient(At + FVector2D(Inset), Bar, Colours.Top, Colours.Bottom, Bar.Y * 0.5);

		const double Middle = At.Y + Size.Y * 0.5;
		Paint.Words(Football::PowerUpName(PowerUp.Kind).ToUpper(), FVector2D(At.X + 46.0, Middle - 1.0), 18, FLinearColor::White, FStickerPainter::EAlign::Left);

		const FText Whose = PowerUp.Owner == Scene.Match.GetMySeat() ? LOCTEXT("YoursTag", "YOU")
			: Football::TeamOf(PowerUp.Owner) == Scene.Match.GetMyTeam() ? LOCTEXT("Mate", "MATE") : LOCTEXT("TheirsTag", "RIVAL");
		const FVector2D TagSize(FStickerPainter::WidthOf(Whose, 15) + 26.0, 42.0);
		const FVector2D TagAt(At.X + Size.X - TagSize.X * 0.6, Middle - TagSize.Y * 0.5);
		Paint.Plate(TagAt, TagSize, HudLook::PaintOf(Football::TeamOf(PowerUp.Owner)), 14.0, 3.0);
		Paint.Words(Whose, TagAt + TagSize * 0.5 - FVector2D(0.0, 2.0), 15, FLinearColor::White);

		const FVector2D Badge(At.X + 6.0, Middle);
		const FStickerPainter::FHold Hold(Paint, Badge, 9.0 * FMath::Sin(Clock * (4.0 + 16.0 * Panic)), FVector2D(Bounce::Pop(Age)));
		Paint.Icon(PowerUp.Kind, Badge, 78.0);
		Y += RowHeight;
	}
}

void SMatchHUD::PaintNotice(const FScene& Scene) const
{
	constexpr double LeaveFrom = 2.0;
	constexpr double LeaveTime = 0.35;
	constexpr double PlateHeight = 104.0;

	/** What the badge takes up at the left, before there is room for words. */
	constexpr double Beside = 146.0;
	constexpr double BadgeAt = 34.0;

	/** Below the player, because the goal and the rival are above. */
	constexpr double MiddleY = 872.0;

	const AMatchState& Match = Scene.Match;
	const TOptional<FPowerUpNotice>& Notice = Match.GetNotice();
	if (!Notice.IsSet() || Match.GetRules().GetPhase() != EMatchPhase::Playing)
	{
		return;
	}
	FStickerPainter& Paint = Scene.Paint;
	const double Age = Notice->Age;
	const bool bMine = Notice->By == Match.GetMySeat();
	const EFootballTeam Team = Football::TeamOf(Notice->By);
	const bool bOurs = Team == Match.GetMyTeam();
	const int32 NameSize = Scene.bThumbs ? 34 : 42;
	const FText Name = Football::PowerUpName(Notice->Kind).ToUpper();
	const double NameWidth = FStickerPainter::WidthOf(Name, NameSize);
	const FVector2D Size(NameWidth + Beside + 40.0, PlateHeight);
	const FText Blurb = Match.HasTeams() ? Football::PowerUpTeamBlurb(Notice->Kind, Notice->By, Match.GetMySeat()) : Football::PowerUpBlurb(Notice->Kind, bMine);
	const FVector2D BlurbSize(FStickerPainter::WidthOfPrint(Blurb, 18) + 64.0, 52.0);
	const double Whole = FMath::Max(Size.X, Beside + BlurbSize.X - 32.0);

	// Yours comes in from your side, theirs from the other. It leaves by falling off the bottom.
	const double Side = bOurs ? -1.0 : 1.0;
	const double Late = Bounce::Slam(Age);
	const double Leaving = Bounce::Ramp(Age, LeaveFrom, LeaveTime);
	const FStickerPainter::FLetter Act = Antics(Notice->Kind, Age);
	const FVector2D Centre = FVector2D(Paint.GetWidth() * 0.5 + BadgeAt * 0.5 + Side * Late * 1400.0, MiddleY + 420.0 * FMath::Square(Leaving)) + Act.Offset;
	const FStickerPainter::FHold Hold(Paint, Centre, -2.0 + Act.Turn + 18.0 * Leaving * Side, Act.Stretch);

	const FVector2D At = Centre - FVector2D(Whole, PlateHeight) * 0.5;
	const FVector2D BlurbAt = At + FVector2D(Beside - 32.0, PlateHeight - 8.0);
	Paint.Card(BlurbAt, BlurbSize, HudLook::Paper, 20.0, 4.0);
	Paint.Print(Blurb, BlurbAt + BlurbSize * 0.5 + FVector2D(0.0, 3.0), 18, StickerLook::Ink, FStickerPainter::EAlign::Centre);

	const FText Who = bMine ? LOCTEXT("YouGot", "YOU GOT")
		: bOurs ? LOCTEXT("MateGot", "TEAMMATE GOT") : Match.HasTeams() ? LOCTEXT("RivalsGot", "RIVALS GOT") : LOCTEXT("RivalGot", "RIVAL GOT");
	const FVector2D WhoSize(FStickerPainter::WidthOf(Who, 18) + 40.0, 54.0);
	const FVector2D WhoAt = At + FVector2D(Beside - 26.0, -38.0);
	{
		const FStickerPainter::FHold Tilt(Paint, WhoAt, -3.0);
		Paint.Plate(WhoAt, WhoSize, HudLook::PaintOf(Team), 18.0, 4.0);
		Paint.Words(Who, WhoAt + FVector2D(WhoSize.X * 0.5, 20.0), 18, FLinearColor::White);
	}
	Paint.Plate(At, Size, HudLook::PaintOf(FootballLook::PowerUpColour(Notice->Kind)), 34.0, 6.0);
	Paint.Words(Name, At + FVector2D(Beside + NameWidth * 0.5, PlateHeight * 0.5 - 4.0), NameSize, FLinearColor::White);

	const FVector2D Badge = At + FVector2D(BadgeAt, PlateHeight * 0.5);
	const FStickerPainter::FHold Popped(Paint, Badge, 0.0, FVector2D(Bounce::Pop(Age - 0.12)));
	Paint.Burst(Badge, 88.0, 13, {FLinearColor::White, StickerLook::Hex(0xDDF0FF)}, Age * 40.0);
	Paint.Icon(Notice->Kind, Badge, 142.0 + 10.0 * FMath::Sin(Age * 11.0));
}

void SMatchHUD::PaintStyle(const FScene& Scene) const
{
	constexpr double Y = 938.0;
	constexpr double ChipHeight = 58.0;
	constexpr double ChipEdge = 40.0;
	constexpr double Gap = 6.0;
	constexpr double CountRadius = 40.0;

	/** The spikes reach over the last trick otherwise. */
	constexpr double BeforeCount = 16.0;
	constexpr int32 TextSize = 20;

	const FStyleChain& Chain = Scene.Match.GetStyle();
	if (Chain.Value() == 0)
	{
		return;
	}

	// The latest few. The number has all of them.
	const int32 Most = Scene.bThumbs ? 3 : 5;
	const TConstArrayView<EStyleMove> Moves = MakeArrayView(Chain.GetMoves()).Right(Most);
	double Whole = Chain.Value() > 1 ? CountRadius * 2.0 + BeforeCount : 0.0;
	for (const EStyleMove Move : Moves)
	{
		Whole += FStickerPainter::WidthOf(Football::StyleMoveName(Move), TextSize) + ChipEdge + Gap;
	}

	FStickerPainter& Paint = Scene.Paint;
	const FStickerPaint& Kit = HudLook::PaintOf(Chain.GetOwner());
	double X = (Paint.GetWidth() - Whole) * 0.5;
	for (int32 Index = 0; Index < Moves.Num(); ++Index)
	{
		const FText Name = Football::StyleMoveName(Moves[Index]);
		const FVector2D Size(FStickerPainter::WidthOf(Name, TextSize) + ChipEdge, ChipHeight);
		const FVector2D Centre(X + Size.X * 0.5, Y);
		const bool bNew = Index == Moves.Num() - 1;
		const FStickerPainter::FHold Hold(Paint, Centre, Index % 2 ? 2.0 : -2.0, FVector2D(bNew ? Bounce::Pop(Style.GetAge()) : 1.0));
		Paint.Plate(Centre - Size * 0.5, Size, Kit, 18.0, 4.0);
		Paint.Words(Name, Centre - FVector2D(0.0, 3.0), TextSize, FLinearColor::White);
		X += Size.X + Gap;
	}
	if (Chain.Value() > 1)
	{
		const FVector2D Centre(X + BeforeCount + CountRadius, Y);
		const double Swell = 1.0 + 0.7 * (1.0 - Bounce::Ramp(Style.GetAge(), 0.0, 0.35)) + 0.05 * FMath::Sin(Clock * 9.0);
		const FStickerPainter::FHold Hold(Paint, Centre, 10.0 * Bounce::Shake(Style.GetAge()), FVector2D(Swell));
		Paint.Burst(Centre, CountRadius, 11, HudLook::Gold, Clock * 25.0);
		Paint.Words(FText::Format(INVTEXT("x{0}"), Chain.Value()), Centre, 24, FLinearColor::White);
	}
}

void SMatchHUD::PaintStamina(const FScene& Scene) const
{
	constexpr double LowStamina = 0.35;
	const FVector2D Size(350.0, 38.0);

	FStickerPainter& Paint = Scene.Paint;
	const double Fraction = FMath::Clamp(Scene.Me.GetStamina() / UJustFootballSettings::Get().Footballer.MaxStamina, 0.0, 1.0);
	const bool bLow = Fraction < LowStamina;
	const double Panic = bLow ? 1.0 - Fraction / LowStamina : 0.0;
	const FVector2D At(Paint.GetWidth() * 0.5 - Size.X * 0.5 + 10.0 + 4.0 * Panic * FMath::Sin(Clock * 47.0), 1006.0);

	const double Inset = Paint.Card(At, Size, StickerLook::Ink, Size.Y * 0.5, 4.0);
	const FVector2D Bar((Size.X - Inset * 2.0) * Fraction, Size.Y - Inset * 2.0);
	const FStickerPaint& Colours = bLow ? HudLook::Red : HudLook::Green;
	Paint.Gradient(At + FVector2D(Inset), Bar, Colours.Top, Colours.Bottom, Bar.Y * 0.5);
	Paint.Box(At + FVector2D(Inset + 10.0, Inset + 3.0), FVector2D(Bar.X - 20.0, 4.0), FLinearColor::White.CopyWithNewOpacity(0.4f), 2.0);

	const FVector2D Bolt(At.X, At.Y + Size.Y * 0.5);
	const FStickerPainter::FHold Hold(Paint, Bolt, 12.0 * Panic * FMath::Sin(Clock * 31.0) + 20.0 * Bounce::Shake(Tired.GetAge()));
	Paint.Icon(EPowerUp::Turbo, Bolt, 66.0);
}

void SMatchHUD::PaintThumbs(const FScene& Scene) const
{
	constexpr double TextRatio = 0.27;
	constexpr double LoneLetterRatio = 0.6;
	constexpr double WidestText = 1.55;
	constexpr double SmallestText = 16.0;

	FStickerPainter& Paint = Scene.Paint;
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	const FTouchscreen& Screen = Scene.Controller.GetTouchscreen();
	const FThumbPlay& Play = Scene.Controller.GetThumbPlay();
	const EThumbMove Main = Play.GetMain();
	const bool bSmash = Main == EThumbMove::Smash;
	const bool bLunge = Main == EThumbMove::Tackle || Main == EThumbMove::Save;

	// Getting up from one lunge has to be paid for before the next.
	const double Rested = bLunge ? FMath::Clamp(Scene.Me.GetStamina() / Settings.Footballer.LungeCost, 0.0, 1.0) : 1.0;

	const auto DrawButton = [&Paint, &Screen](EThumbButton Button, const FThumbFace& Face, double Swell, bool bReady)
	{
		const FTouchscreen::FCircle Circle = Screen.GetButton(Button);
		const double Radius = Circle.Radius + Swell;
		const bool bDown = Screen.IsDown(Button);
		Paint.Button(Circle.Centre, Radius, bReady ? Face.Paint : HudLook::Grey, bDown);
		if (!Face.Label.IsEmpty())
		{
			const double Ratio = Face.Label.ToString().Len() == 1 ? LoneLetterRatio : TextRatio;
			const int32 Size = FStickerPainter::SizeToFit(Face.Label, FMath::RoundToInt32(FMath::Max(SmallestText, Radius * Ratio)), Radius * WidestText);
			Paint.Words(Face.Label, Circle.Centre + FVector2D(0.0, Radius * (bDown ? 0.06 : -0.03)), Size, FLinearColor::White);
		}
	};

	// The meters go round the outside of the buttons, where a thumb does not cover them.
	const auto DrawMeter = [&Paint, &Screen](EThumbButton Button, const FLinearColor& Colour, double Thickness, double Fraction)
	{
		constexpr double Gap = 16.0;
		constexpr double Rim = 9.0;
		const FTouchscreen::FCircle Circle = Screen.GetButton(Button);
		Paint.Hoop(Circle.Centre, Circle.Radius + Gap, StickerLook::Ink, Thickness + Rim, Fraction);
		Paint.Hoop(Circle.Centre, Circle.Radius + Gap, Colour, Thickness, Fraction);
	};
	const auto DrawCharge = [&DrawMeter](EThumbButton Button, const TOptional<FChargeReading>& Charge)
	{
		if (Charge.IsSet())
		{
			DrawMeter(Button, Charge->bPerfect ? HudLook::Gold.Top : FLinearColor::White, Charge->bPerfect ? 24.0 : 14.0, Charge->Power);
		}
	};

	const double Beat = 0.5 + 0.5 * FMath::Sin(Clock * 14.0);
	if (bSmash)
	{
		const FTouchscreen::FCircle Circle = Screen.GetButton(EThumbButton::Main);
		Paint.Rays(Circle.Centre, Circle.Radius * 1.9, 14, HudLook::Gold.Top.CopyWithNewOpacity(0.9f), Clock * 60.0);
	}
	if (IsAimed(Main))
	{
		DrawCharge(EThumbButton::Main, Scene.Me.GetStrikeCharge());
	}
	if (Rested < 1.0)
	{
		DrawMeter(EThumbButton::Main, FaceOf(Main).Paint.Top, 14.0, Rested);
	}
	DrawCharge(EThumbButton::Second, Scene.Me.GetJumpCharge());

	DrawButton(EThumbButton::Main, FaceOf(Main), bSmash ? 10.0 * Beat : 0.0, Rested >= 1.0);
	FThumbFace Second = FaceOf(Play.GetSecond());
	if (Play.GetSecond() == EThumbMove::Trick)
	{
		Second.Label = Football::StyleMoveName(Football::StyleMoveFor(Play.GetTrick())).ToUpper();
	}
	DrawButton(EThumbButton::Second, Second, 0.0, true);
	if (Screen.HasPassing())
	{
		// Also there without the ball at their feet, for passing first time, but then it is not the thing to do.
		const bool bCall = Scene.Me.GetMateOnBall() != nullptr;
		DrawButton(EThumbButton::Pass, bCall ? FThumbFace{LOCTEXT("TouchCall", "CALL"), HudLook::Gold} : FThumbFace{LOCTEXT("TouchPass", "PASS"), HudLook::Green}, 0.0, Play.IsToPass());
	}
	DrawButton(EThumbButton::Help, {LOCTEXT("TouchHelp", "?"), HudLook::PaintOf(EFootballTeam::Home)}, 0.0, true);
	DrawButton(EThumbButton::Pause, {FText::GetEmpty(), HudLook::PaintOf(EFootballTeam::Home)}, 0.0, true);

	// Two bars, as the font has no sign for pause.
	const FVector2D Bar(11.0, 34.0);
	const FVector2D Pause = Screen.GetButton(EThumbButton::Pause).Centre - FVector2D(0.0, 2.0);
	for (const double Side : {-1.0, 1.0})
	{
		constexpr double Rim = 4.0;
		const FVector2D At = Pause + FVector2D(Side * 11.0, 0.0) - Bar * 0.5;
		Paint.Box(At - FVector2D(Rim), Bar + FVector2D(Rim * 2.0), StickerLook::Ink, 7.0);
		Paint.Box(At, Bar, FLinearColor::White, 4.0);
	}

	constexpr double ThumbSize = 64.0;
	const float Shown = Screen.IsStickDown() ? 1.f : 0.7f;
	const FVector2D Stick = Screen.GetStickCentre();
	const double Reach = Settings.Touchscreen.StickRadius;
	Paint.Disc(Stick, Reach, StickerLook::Ink.CopyWithNewOpacity(0.32f * Shown));
	Paint.Hoop(Stick, Reach, StickerLook::Ink.CopyWithNewOpacity(Shown), 15.0);
	Paint.Hoop(Stick, Reach, FLinearColor::White.CopyWithNewOpacity(Shown), 7.0);
	Paint.Button(Screen.GetStickThumb(), ThumbSize, {FLinearColor::White, StickerLook::Hex(0xD5E3F2), StickerLook::Hex(0x9FB6D2)}, false);

	if (bSmash)
	{
		// The ball is what to look at.
		constexpr double Halo = 46.0;
		if (const TOptional<FVector2D> Ball = Project(Scene.Match.GetBall()->GetState().Position))
		{
			Paint.Hoop(*Ball, Halo + 10.0 * Beat, StickerLook::Ink, 16.0);
			Paint.Hoop(*Ball, Halo + 10.0 * Beat, HudLook::Gold.Top, 9.0);
		}
	}

	if (Play.IsShooting())
	{
		// The way it will go, bend and all, getting smaller toward the goal.
		constexpr double Gap = 75.0;
		constexpr double Nearest = 11.0;
		constexpr double Furthest = 6.0;
		constexpr double Rim = 4.0;
		const TOptional<FChargeReading> Charge = Scene.Me.GetStrikeCharge();
		const FLinearColor Colour = Charge && Charge->bPerfect ? HudLook::Gold.Top : FLinearColor::White;
		const TArray<FVector> Way = Scene.Me.ForeseeStrike(Gap);
		for (int32 Index = 0; Index < Way.Num(); ++Index)
		{
			if (const TOptional<FVector2D> Dot = Project(Way[Index]))
			{
				const double Radius = FMath::Lerp(Nearest, Furthest, static_cast<double>(Index) / Way.Num());
				Paint.Disc(*Dot, Radius + Rim, StickerLook::Ink);
				Paint.Disc(*Dot, Radius, Colour);
			}
		}
	}

	constexpr double MarkSize = 34.0;
	const TOptional<FVector2D> Aim = Play.IsShooting() || bSmash ? Project(Play.GetAim()) : TOptional<FVector2D>();
	if (Aim)
	{
		Paint.Hoop(*Aim, MarkSize, StickerLook::Ink, 12.0);
		Paint.Hoop(*Aim, MarkSize, FLinearColor::White, 5.0);
		Paint.Disc(*Aim, 10.0, StickerLook::Ink);
		Paint.Disc(*Aim, 6.0, FLinearColor::White);
	}
}

void SMatchHUD::PaintKeys(const FScene& Scene) const
{
	constexpr double RowHeight = 28.0;
	constexpr double KeyHeight = 24.0;
	constexpr double Edge = 26.0;
	constexpr double Bottom = 1080.0 - 24.0;
	constexpr int32 TextSize = 11;

	FStickerPainter& Paint = Scene.Paint;
	const auto DrawKey = [&Paint](const FText& Key, const FVector2D& At, double Tall) { return PaintKey(Paint, Key, At, Tall, TextSize); };
	const double Left = Scene.SafeLeft + Edge;
	if (!Scene.Controller.IsHelpVisible())
	{
		const FText Label = LOCTEXT("ShowHelp", "Controls");
		const FVector2D Size(FStickerPainter::WidthOfPrint(Label, 13) + 74.0, 50.0);
		const FVector2D At(Left, Bottom - Size.Y);
		Paint.Card(At, Size, HudLook::Paper, 20.0, 4.0);
		const double Key = DrawKey(LOCTEXT("KeyHelp", "H"), At + FVector2D(18.0, Size.Y * 0.5), 26.0);
		Paint.Print(Label, At + FVector2D(Key + 28.0, Size.Y * 0.5), 13);
		return;
	}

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
		{LOCTEXT("KeyHelp", "H"), LOCTEXT("HideHelp", "Hide this")},
	};
	if (Scene.Match.HasTeams())
	{
		// Next to the other things right click does.
		constexpr int32 BeforeLunge = 10;
		Rows.Insert({LOCTEXT("KeyPass", "Right click"), LOCTEXT("DoPass", "Pass, or call for it if your teammate has it")}, BeforeLunge);
	}

	constexpr double Heading = 46.0;
	constexpr double KeyColumn = 176.0;
	const FVector2D Size(566.0, RowHeight * Rows.Num() + Heading + 36.0);
	const FVector2D At(Left, Bottom - Size.Y);
	Paint.Card(At, Size, HudLook::Paper, 30.0);
	double Y = At.Y + 40.0;
	Paint.Icon(EHudIcon::Football, FVector2D(At.X + 40.0, Y), 38.0);
	Paint.Print(FText::Format(LOCTEXT("HelpGoal", "First to {0} {0}|plural(one=goal,other=goals) wins. Grab the power-ups!"), Scene.Match.GetTuning().GoalsToWin()), FVector2D(At.X + 68.0, Y), 14);
	Y += Heading - 8.0;
	for (const FRow& Row : Rows)
	{
		DrawKey(Row.Key, FVector2D(At.X + 24.0, Y), KeyHeight);
		Paint.Print(Row.Action, FVector2D(At.X + 24.0 + KeyColumn, Y - 1.0), TextSize);
		Y += RowHeight;
	}
}

void SMatchHUD::PaintThumbHelp(const FScene& Scene) const
{
	if (!Scene.Controller.IsHelpVisible())
	{
		return;
	}
	struct FRow
	{
		FThumbFace Face;
		FText Action;
	};
	TArray<FRow> Rows = {
		{{LOCTEXT("HelpRun", "LEFT THUMB"), HudLook::Grey}, LOCTEXT("DoRun", "Run. Grab the power-ups")},
		{FaceOf(EThumbMove::Shoot), LOCTEXT("DoShoot", "Aim with the stick, slide to bend it")},
		{FaceOf(EThumbMove::Trick), LOCTEXT("DoTrick", "Tap for a trick. Hold to lift the ball...")},
		{FaceOf(EThumbMove::Smash), LOCTEXT("DoSmash", "...and tap to volley it in")},
		{FaceOf(EThumbMove::Tackle), LOCTEXT("DoTackle", "Win it back. Hold to chase")},
	};
	if (Scene.Match.HasTeams())
	{
		constexpr int32 AfterShoot = 2;
		Rows.Insert({{LOCTEXT("TouchPass", "PASS"), HudLook::Green}, LOCTEXT("DoTouchPass", "Tap. Or call for it if they have it")}, AfterShoot);
	}

	// It has to fit above the button for passing, when there is one.
	FStickerPainter& Paint = Scene.Paint;
	const double RowHeight = Scene.Match.HasTeams() ? 41.0 : 47.0;
	constexpr double PanelWidth = 740.0;
	constexpr double Heading = 48.0;
	constexpr double LabelWidth = 176.0;
	constexpr int32 TextSize = 17;
	const FVector2D Size(PanelWidth, RowHeight * Rows.Num() + Heading + 28.0);
	const FVector2D At(Paint.GetWidth() - Scene.SafeRight - PanelWidth - 26.0, 122.0);
	Paint.Card(At, Size, HudLook::Paper, 30.0);
	double Y = At.Y + 36.0;
	Paint.Icon(EHudIcon::Football, FVector2D(At.X + 46.0, Y + 2.0), 44.0);
	Paint.Print(FText::Format(LOCTEXT("TouchGoal", "First to {0} {0}|plural(one=goal,other=goals) wins"), Scene.Match.GetTuning().GoalsToWin()), FVector2D(At.X + 78.0, Y), 19);
	Y += Heading;
	for (const FRow& Row : Rows)
	{
		const FVector2D Label(LabelWidth, 40.0);
		const FVector2D LabelAt(At.X + 24.0, Y - Label.Y * 0.5);
		Paint.Plate(LabelAt, Label, Row.Face.Paint, 15.0, 3.0);
		Paint.Words(Row.Face.Label, LabelAt + Label * 0.5 - FVector2D(0.0, 2.0), FStickerPainter::SizeToFit(Row.Face.Label, 16, LabelWidth - 20.0), FLinearColor::White);
		Paint.Print(Row.Action, FVector2D(At.X + 24.0 + LabelWidth + 16.0, Y), TextSize);
		Y += RowHeight;
	}
}

void SMatchHUD::PaintTutorial(const FScene& Scene) const
{
	constexpr double Edge = 30.0;
	constexpr double TitleY = 50.0;
	constexpr double FirstRow = 118.0;
	constexpr double RowHeight = 62.0;
	constexpr double KeyHeight = 46.0;
	constexpr double KeyGap = 18.0;
	constexpr double Pip = 40.0;
	constexpr int32 TitleSize = 32;
	constexpr int32 KeySize = 20;
	constexpr int32 TextSize = 22;

	if (Scene.Match.GetRules().GetPhase() != EMatchPhase::Playing)
	{
		return;
	}
	struct FRow
	{
		/** A key, or a button on a touchscreen, and then how to use it. */
		FThumbFace Face;
		FText Action;
	};
	FText Title;
	TArray<FRow> Rows;
	const ELesson Now = Scene.Match.GetTutorial()->GetLesson();
	switch (Now)
	{
	case ELesson::Run:
		Title = LOCTEXT("LessonRun", "Run to the ball");
		Rows = {Scene.bThumbs ? FRow{{LOCTEXT("HelpRun", "LEFT THUMB"), HudLook::Grey}, LOCTEXT("LearnRunThumb", "Push the way you want to go")}
			: FRow{{LOCTEXT("KeyMove", "WASD")}, LOCTEXT("LearnRun", "Up, left, down and right")}};
		break;

	case ELesson::Trick:
		Title = LOCTEXT("LessonTrick", "Do a trick");
		if (Scene.bThumbs)
		{
			// What the button says changes, but it is always the orange one.
			Rows = {{FaceOf(EThumbMove::Trick), LOCTEXT("LearnTrickThumb", "Tap the orange button")}};
			break;
		}
		Rows = {{{LOCTEXT("KeyFlick", "E")}, LOCTEXT("LearnTrick", "Tap it as you run")}};
		break;

	case ELesson::Pass:
		Title = LOCTEXT("LessonPass", "Pass to the ring");
		Rows = {Scene.bThumbs ? FRow{{LOCTEXT("TouchPass", "PASS"), HudLook::Green}, LOCTEXT("LearnPass", "In a 2v2 it finds your teammate")}
			: FRow{{LOCTEXT("KeyPass", "Right click")}, LOCTEXT("LearnPass", "In a 2v2 it finds your teammate")}};
		break;

	case ELesson::Tackle:
		Title = LOCTEXT("LessonTackle", "Tackle the ball");
		Rows = {{Scene.bThumbs ? FaceOf(EThumbMove::Tackle) : FThumbFace{LOCTEXT("KeyTackle", "Right click")}, LOCTEXT("LearnTackle", "Wins it back off a rival")}};
		break;

	case ELesson::Jump:
		Title = LOCTEXT("LessonJump", "Jump!");
		Rows = {{Scene.bThumbs ? FaceOf(EThumbMove::Jump) : FThumbFace{LOCTEXT("KeyJump", "Space")}, LOCTEXT("LearnJump", "Stops high shots. Hold to go higher")}};
		break;

	case ELesson::Score:
		Title = LOCTEXT("LessonScore", "Score a goal");
		if (Scene.bThumbs)
		{
			Rows = {{{LOCTEXT("HelpRun", "LEFT THUMB"), HudLook::Grey}, LOCTEXT("LearnAim", "Aim at the goal")}, {FaceOf(EThumbMove::Shoot), LOCTEXT("LearnShoot", "Hold, and let go on gold")}};
			break;
		}
		Rows = {{{LOCTEXT("KeyMouse", "Mouse")}, LOCTEXT("LearnAim", "Aim at the goal")}, {{LOCTEXT("KeyStrike", "Left click")}, LOCTEXT("LearnShoot", "Hold, and let go on gold")}};
		break;
	}

	FStickerPainter& Paint = Scene.Paint;
	double KeyColumn = 0.0;
	double Widest = 0.0;
	for (const FRow& Row : Rows)
	{
		KeyColumn = FMath::Max(KeyColumn, FStickerPainter::WidthOfPrint(Row.Face.Label, KeySize) + 40.0);
		Widest = FMath::Max(Widest, FStickerPainter::WidthOfPrint(Row.Action, TextSize));
	}
	const double Pips = FTutorial::LessonCount * Pip;
	const double Inner = FMath::Max(KeyColumn + KeyGap + Widest, FStickerPainter::WidthOfPrint(Title, TitleSize) + 40.0 + Pips);
	const FVector2D Size(Inner + Edge * 2.0, FirstRow + RowHeight * (Rows.Num() - 0.5) + 16.0);
	const FVector2D At(Scene.SafeLeft + 26.0, 24.0);

	// Pops up afresh for every lesson.
	const double T = FMath::Min(Lesson.GetAge(), Phase.GetAge());
	const FStickerPainter::FHold Hold(Paint, At + Size * 0.5, 3.0 * Bounce::Shake(T), FVector2D(Bounce::Pop(T)));
	Paint.Card(At, Size, HudLook::Paper, 34.0, 6.0);
	Paint.Print(Title, At + FVector2D(Edge, TitleY), TitleSize);

	// A football for each lesson that is behind them.
	for (int32 Index = 0; Index < FTutorial::LessonCount; ++Index)
	{
		const FVector2D Spot = At + FVector2D(Size.X - Edge - Pips + Pip * (Index + 0.5), TitleY);
		Paint.Disc(Spot, Pip * 0.36, StickerLook::Ink.CopyWithNewOpacity(0.2f));
		if (Index < static_cast<int32>(Now))
		{
			Paint.Icon(EHudIcon::Football, Spot, Pip);
		}
	}
	double Y = At.Y + FirstRow;
	for (const FRow& Row : Rows)
	{
		const FVector2D Key(At.X + Edge, Y);
		if (Scene.bThumbs)
		{
			const FVector2D Plate(KeyColumn, KeyHeight);
			Paint.Plate(Key - FVector2D(0.0, KeyHeight * 0.5), Plate, Row.Face.Paint, 16.0, 3.0);
			Paint.Words(Row.Face.Label, Key + FVector2D(KeyColumn * 0.5, -2.0), FStickerPainter::SizeToFit(Row.Face.Label, KeySize, KeyColumn - 22.0), FLinearColor::White);
		}
		else
		{
			PaintKey(Paint, Row.Face.Label, Key, KeyHeight, KeySize);
		}
		Paint.Print(Row.Action, FVector2D(Key.X + KeyColumn + KeyGap, Y - 1.0), TextSize);
		Y += RowHeight;
	}
	PaintPointers(Scene);
}

void SMatchHUD::PaintPointers(const FScene& Scene) const
{
	constexpr double ArrowSize = 34.0;
	constexpr double OverBall = 55.0;
	constexpr double OverButton = 34.0;

	/** There is no need to point at a ball that is on its way to the goal. */
	constexpr double SlowBall = 700.0;

	FStickerPainter& Paint = Scene.Paint;
	const ELesson Now = Scene.Match.GetTutorial()->GetLesson();
	const FVector2D Down(0.0, 1.0);
	const FVector2D Hop(0.0, 14.0 * FMath::Abs(FMath::Sin(Clock * 5.0)));

	const FBallState& Ball = Scene.Match.GetBall()->GetState();
	const bool bHasBall = Scene.Me.IsDribbling();
	TOptional<FVector> Target;
	if (!bHasBall && Now != ELesson::Jump && Ball.Velocity.Size() < SlowBall)
	{
		Target = Ball.Position + FVector(0.0, 0.0, OverBall);
	}
	else if (bHasBall && Scene.Me.GetPassSpot())
	{
		Target = *Scene.Me.GetPassSpot() + FVector(0.0, 0.0, OverBall);
	}
	else if (bHasBall && Now == ELesson::Score)
	{
		const FArenaTuning& Arena = Scene.Match.GetArena();
		Target = FVector(Football::AttackSign(Scene.Me.GetTeam()) * Arena.HalfLength, 0.0, Arena.GoalHeight);
	}
	if (Target)
	{
		const FSpot Spot = Hold(Scene, *Target, FMargin(90.0, 90.0, 90.0, 90.0));
		const FVector2D Way = Spot.bInView ? Down : Spot.Way;
		Paint.Arrow(Spot.At - Way * Hop.Y, Way, ArrowSize, HudLook::Gold.Top);
	}

	if (!Scene.bThumbs)
	{
		return;
	}
	const FTouchscreen& Screen = Scene.Controller.GetTouchscreen();
	const auto PointAt = [&](const FVector2D& Centre, double Radius) { Paint.Arrow(Centre - FVector2D(0.0, Radius + OverButton) - Hop, Down, ArrowSize, HudLook::Gold.Top); };
	if (Now == ELesson::Run && !Screen.IsStickDown())
	{
		PointAt(Screen.GetStickCentre(), UJustFootballSettings::Get().Touchscreen.StickRadius);
	}
	else if (Now == ELesson::Tackle || Now == ELesson::Jump || (Now != ELesson::Run && bHasBall))
	{
		const EThumbButton Button = Now == ELesson::Trick || Now == ELesson::Jump ? EThumbButton::Second : Now == ELesson::Pass ? EThumbButton::Pass : EThumbButton::Main;
		const FTouchscreen::FCircle Circle = Screen.GetButton(Button);
		if (!Screen.IsDown(Button))
		{
			PointAt(Circle.Centre, Circle.Radius);
		}
	}
}

bool SMatchHUD::IsIntroducing(const AMatchState& Match) const
{
	const FMatchRules& Rules = Match.GetRules();
	return !Match.GetTutorial() && Rules.GetPhase() == EMatchPhase::Kickoff && Rules.GetScore(EFootballTeam::Home) + Rules.GetScore(EFootballTeam::Away) == 0 && Phase.GetAge() < VersusTime;
}

void SMatchHUD::PaintVersus(const FScene& Scene) const
{
	constexpr double Top = 330.0;
	constexpr double Bottom = 600.0;
	constexpr double Slant = 50.0;
	constexpr double Leaving = 0.24;
	constexpr int32 NameSize = 82;

	FStickerPainter& Paint = Scene.Paint;
	const AMatchState& Match = Scene.Match;
	const double T = Phase.GetAge();
	const double Out = FMath::Square(Bounce::Ramp(T, VersusTime, Leaving));
	if (Out >= 1.0)
	{
		return;
	}
	const double Middle = Paint.GetWidth() * 0.5;
	const EFootballTeam Mine = Match.GetMyTeam();
	for (const double Side : {-1.0, 1.0})
	{
		const EFootballTeam Team = Side < 0.0 ? Mine : Football::Opponent(Mine);
		const FStickerPaint& Kit = HudLook::PaintOf(Team);
		const double Shift = Side * (Bounce::Slam(T) + Out) * (Middle + 300.0);
		const double Far = Middle + Side * (Middle + 700.0) + Shift;

		// The two halves meet along a slope. Wider ones behind make the edges.
		const auto Slab = [&](double Edge) -> TArray<FVector2D>
		{
			const double Near = Middle + Shift - Side * Edge;
			return {{Far, Top - Edge}, {Near + Slant, Top - Edge}, {Near - Slant, Bottom + Edge}, {Far, Bottom + Edge}};
		};
		Paint.Shape(Slab(20.0), FLinearColor::White);
		Paint.Shape(Slab(12.0), StickerLook::Ink);
		Paint.Shape(Slab(0.0), Kit.Top, Kit.Bottom);

		// Lines rushing outward, for speed.
		constexpr int32 Lines = 7;
		for (int32 Index = 0; Index < Lines; ++Index)
		{
			const double Along = FMath::Frac(T * (1.1 + Bounce::Chance(Index)) + Bounce::Chance(Index + 40));
			const double Long = 130.0 + 220.0 * Bounce::Chance(Index + 80);
			const double X = Middle + Shift + Side * (110.0 + Along * Middle);
			Paint.Box(FVector2D(Side < 0.0 ? X - Long : X, Top + 24.0 + Index * (Bottom - Top - 48.0) / (Lines - 1) - 3.0), FVector2D(Long, 6.0), FLinearColor::White.CopyWithNewOpacity(0.22f), 3.0);
		}

		const FText Name = Match.HasTeams() ? (Team == EFootballTeam::Home ? LOCTEXT("HomeTeam", "HOME") : LOCTEXT("AwayTeam", "AWAY"))
			: Team == Mine ? LOCTEXT("You", "YOU") : Match.IsOnline() ? FText::FromString(Match.GetOther().Name) : LOCTEXT("Rival", "RIVAL");
		const FVector2D At(Middle + Side * (Middle * 0.5 + 60.0) + Shift, (Top + Bottom) * 0.5 - 6.0);
		Paint.Headline(Name, At, FStickerPainter::SizeToFit(Name, NameSize, Middle - 260.0), Chalk, [T](int32 Index)
		{
			return FStickerPainter::FLetter{FVector2D(0.0, 9.0 * FMath::Sin(T * 9.0 - Index * 0.8)), 0.0};
		});
	}

	const FVector2D Clash(Middle, (Top + Bottom) * 0.5);
	const double Size = Bounce::Pop(T - 0.13) * (1.0 - Out);
	if (Size > 0.0)
	{
		const FStickerPainter::FHold Hold(Paint, Clash, 12.0 * Bounce::Shake(T - 0.13, 0.7), FVector2D(Size));
		Paint.Burst(Clash, 165.0, 14, HudLook::Gold, T * 30.0);
		Paint.Headline(LOCTEXT("Versus", "VS"), Clash - FVector2D(0.0, 6.0), 84, Chalk, [](int32 Index) { return FStickerPainter::FLetter{FVector2D(0.0, Index ? 8.0 : -8.0), Index ? 6.0 : -6.0}; });
	}

	const FText Where = FText::Format(LOCTEXT("WhereAndHowMany", "{0}.  First to {1}!"), Venues::Title(Match.GetVenue()), Match.GetTuning().GoalsToWin());
	const FVector2D Card(FStickerPainter::WidthOfPrint(Where, 26) + 80.0, 76.0);
	const FVector2D Sign(Middle, Bottom + 84.0);
	const FStickerPainter::FHold Hold(Paint, Sign, -2.0 + 6.0 * Bounce::Shake(T - 0.35), FVector2D(Bounce::Pop(T - 0.35) * (1.0 - Out)));
	Paint.Card(Sign - Card * 0.5, Card, HudLook::Paper, 28.0);
	Paint.Print(Where, Sign, 26, StickerLook::Ink, FStickerPainter::EAlign::Centre);
}

void SMatchHUD::PaintQuip(const FScene& Scene, const FVector2D& Centre, double T) const
{
	constexpr int32 TextSize = 25;
	const FText Quip = Scene.Match.GetQuip();
	if (T <= 0.0 || Quip.IsEmpty())
	{
		return;
	}
	const FVector2D Size(FStickerPainter::WidthOfPrint(Quip, TextSize) + 72.0, 72.0);
	const FStickerPainter::FHold Hold(Scene.Paint, Centre, -2.5 + 9.0 * Bounce::Shake(T), FVector2D(Bounce::Pop(T)));
	Scene.Paint.Card(Centre - Size * 0.5, Size, HudLook::Paper, 26.0);
	Scene.Paint.Print(Quip, Centre, TextSize, StickerLook::Ink, FStickerPainter::EAlign::Centre);
}

void SMatchHUD::PaintKickoff(const FScene& Scene) const
{
	const FMatchRules& Rules = Scene.Match.GetRules();
	const bool bFirst = !Scene.Match.GetTutorial() && Rules.GetScore(EFootballTeam::Home) + Rules.GetScore(EFootballTeam::Away) == 0;
	const double T = Phase.GetAge() - (bFirst ? VersusTime + 0.1 : 0.1);
	if (bFirst)
	{
		PaintVersus(Scene);
	}
	if (T > 0.0)
	{
		// The first one has been introduced already, and only has a moment left.
		FStickerPainter& Paint = Scene.Paint;
		const FVector2D Centre(Paint.GetWidth() * 0.5, HeadlineY);
		const FText Headline = Scene.Match.GetHeadline();
		Paint.Headline(Headline, Centre, FStickerPainter::SizeToFit(Headline, 96, Paint.GetWidth() * 0.62), Scene.Match.GetQuip().IsEmpty() ? Chalk : HudLook::Gold, [T](int32 Index) { return Popping(Index, T); });
		PaintQuip(Scene, Centre + FVector2D(0.0, QuipBelow), T - 0.4);
	}
}

void SMatchHUD::PaintPlay(const FScene& Scene) const
{
	constexpr double LeaveFrom = 0.42;
	constexpr double LeaveTime = 0.22;
	const FText Headline = Scene.Match.GetHeadline();
	const double T = Phase.GetAge();
	const double Out = Bounce::Ramp(T, LeaveFrom, LeaveTime);
	if (Headline.IsEmpty() || Out >= 1.0)
	{
		return;
	}

	// Bursts out of the screen, and is gone before it can be in the way.
	FStickerPainter& Paint = Scene.Paint;
	const FVector2D Centre(Paint.GetWidth() * 0.5, 215.0);
	const FStickerPainter::FHold Hold(Paint, Centre, 7.0 * Bounce::Shake(T), FVector2D(Bounce::Pop(T * 1.6 + 0.05) + 1.1 * Out * Out), 1.0 - Out);
	{
		const FStickerPainter::FHold Flat(Paint, Centre, 0.0, FVector2D(1.0, 0.55));
		Paint.Burst(Centre, 330.0, 20, HudLook::Red, 8.0 * FMath::Sin(T * 20.0));
	}
	Paint.Headline(Headline, Centre - FVector2D(0.0, 6.0), 88, HudLook::Gold, [T](int32 Index) { return FStickerPainter::FLetter{FVector2D::ZeroVector, 6.0 * FMath::Sin(T * 16.0 + Index * 1.3)}; });
}

void SMatchHUD::PaintGoal(const FScene& Scene) const
{
	FStickerPainter& Paint = Scene.Paint;
	const double T = Phase.GetAge();
	const EFootballTeam Scorer = Football::Opponent(Scene.Match.GetRules().GetKickoffTeam());
	const bool bOurs = Scorer == Scene.Match.GetMyTeam();
	const FVector2D Centre(Paint.GetWidth() * 0.5, HeadlineY);
	const FText Headline = Scene.Match.GetHeadline();
	Paint.Headline(Headline, Centre, FStickerPainter::SizeToFit(Headline, 138, Paint.GetWidth() * 0.7), HudLook::PaintOf(Scorer), [T, bOurs](int32 Index) { return bOurs ? Falling(Index, T) : Sagging(Index, T); });
	PaintQuip(Scene, Centre + FVector2D(0.0, QuipBelow + 34.0), T - 0.75);
}

void SMatchHUD::PaintResult(const FScene& Scene) const
{
	constexpr double IconY = 118.0;

	FStickerPainter& Paint = Scene.Paint;
	const double Width = Paint.GetWidth();
	const double T = Phase.GetAge();
	const bool bWon = Football::Opponent(Scene.Match.GetRules().GetKickoffTeam()) == Scene.Match.GetMyTeam();
	const FVector2D Centre(Width * 0.5, HeadlineY + 8.0);
	const FVector2D Badge(Width * 0.5, IconY);
	const FText Headline = Scene.Match.GetHeadline();
	if (bWon)
	{
		Paint.Headline(Headline, Centre, 118, HudLook::Gold, [T](int32 Index) { return Falling(Index, T); });
		const FStickerPainter::FHold Hold(Paint, Badge, 9.0 * FMath::Sin(T * 3.0), FVector2D(Bounce::Pop(T - 0.8)));
		Paint.Icon(EHudIcon::Crown, Badge + FVector2D(0.0, -8.0 * FMath::Abs(FMath::Sin(T * 5.0))), 176.0);
	}
	else
	{
		Paint.Headline(Headline, Centre, 112, Gloom, [T](int32 Index) { return Sagging(Index, T); });
		const FStickerPainter::FHold Hold(Paint, Badge, 0.0, FVector2D(Bounce::Pop(T - 0.8)));
		Paint.Icon(EHudIcon::Cloud, Badge + FVector2D(18.0 * FMath::Sin(T * 1.6), 0.0), 176.0);
	}
	PaintQuip(Scene, Centre + FVector2D(0.0, QuipBelow + 26.0), T - 1.0);
	PaintPay(Scene);
}

void SMatchHUD::PaintPay(const FScene& Scene) const
{
	constexpr double FirstLine = 0.7;
	constexpr double PerLine = 0.3;
	constexpr double ChipY = 648.0;
	constexpr double TotalY = 736.0;
	constexpr double SavedY = 800.0;
	constexpr double ChipHeight = 60.0;
	constexpr double Gap = 14.0;
	constexpr int32 LineSize = 20;
	constexpr int32 TotalSize = 46;
	constexpr double CoinSize = 82.0;

	FStickerPainter& Paint = Scene.Paint;
	const double T = Phase.GetAge();
	const TArray<FPayLine>& Pay = Scene.Match.GetPay();
	const int32 Shown = FMath::Clamp(FMath::FloorToInt32((T - FirstLine) / PerLine) + 1, 0, Pay.Num());
	if (Shown == 0)
	{
		return;
	}

	// Every line has its place from the start, so that none of them move over for the next.
	const auto Coins = [](const FPayLine& Line) { return FText::Format(INVTEXT("+{0}"), Line.Coins); };
	TArray<double> Widths;
	double Whole = -Gap;
	for (const FPayLine& Line : Pay)
	{
		Widths.Add(FStickerPainter::WidthOfPrint(PayName(Line), LineSize) + FStickerPainter::WidthOf(Coins(Line), LineSize) + 58.0);
		Whole += Widths.Last() + Gap;
	}
	const double Middle = Paint.GetWidth() * 0.5;
	const double Fit = FMath::Min(1.0, (Paint.GetWidth() - Scene.SafeLeft - Scene.SafeRight - 60.0) / Whole);
	const FVector2D Purse(Middle - 100.0, TotalY);
	double X = Middle - Whole * 0.5 * Fit;
	TArray<FVector2D> From;
	for (int32 Index = 0; Index < Shown; ++Index)
	{
		const FVector2D Size(Widths[Index], ChipHeight);
		const FVector2D Centre(X + Size.X * 0.5 * Fit, ChipY);
		const double Since = T - FirstLine - PerLine * Index;
		const FStickerPainter::FHold Hold(Paint, Centre, (Index % 2 ? 1.5 : -1.5) + 8.0 * Bounce::Shake(Since), FVector2D(Bounce::Pop(Since) * Fit));
		const FVector2D At = Centre - Size * 0.5;
		Paint.Card(At, Size, HudLook::Paper, 24.0, 4.0);
		Paint.Print(PayName(Pay[Index]), At + FVector2D(24.0, ChipHeight * 0.5), LineSize);
		Paint.Words(Coins(Pay[Index]), At + FVector2D(Size.X - 18.0, ChipHeight * 0.5), LineSize, HudLook::Gold.Top, FStickerPainter::EAlign::Right);
		From.Add(Centre);
		X += (Size.X + Gap) * Fit;
	}

	// The total jumps for each, as its coins arrive.
	const double SinceLine = FMath::Fmod(T - FirstLine, PerLine);
	const double Hop = Shown < Pay.Num() || T - FirstLine < PerLine * Pay.Num() ? 0.18 * (1.0 - SinceLine / PerLine) : 0.0;
	const FText Total = FText::Format(INVTEXT("+{0}"), MatchPay::Total(MakeArrayView(Pay).Left(Shown)));
	{
		const double Wide = CoinSize + 14.0 + FStickerPainter::WidthOf(Total, TotalSize);
		const FStickerPainter::FHold Hold(Paint, FVector2D(Middle, TotalY), 0.0, FVector2D(1.0 + Hop));
		Paint.Coin(FVector2D(Middle - Wide * 0.5 + CoinSize * 0.5, TotalY), CoinSize);
		Paint.Words(Total, FVector2D(Middle - Wide * 0.5 + CoinSize + 14.0, TotalY), TotalSize, HudLook::Gold.Top, FStickerPainter::EAlign::Left);
	}

	constexpr int32 PerChip = 5;
	constexpr double Flight = 0.4;
	for (int32 Index = 0; Index < From.Num(); ++Index)
	{
		for (int32 Each = 0; Each < PerChip; ++Each)
		{
			const double Way = (T - FirstLine - PerLine * Index - 0.05 * Each) / Flight;
			if (Way > 0.0 && Way < 1.0)
			{
				const double Arc = 90.0 * (Bounce::Chance(Index * 10 + Each) - 0.5) * 2.0;
				const FVector2D At = FMath::Lerp(From[Index], Purse, Way * Way) + FVector2D(Arc, -40.0) * FMath::Sin(UE_DOUBLE_PI * Way);
				Paint.Coin(At, 34.0);
			}
		}
	}
	if (Shown == Pay.Num())
	{
		Paint.Words(FText::Format(LOCTEXT("CoinsNow", "You have {0}"), Scene.Match.GetCoins()), FVector2D(Middle, SavedY), 20, FLinearColor::White);
	}
}

void SMatchHUD::PaintBackdrop(const FScene& Scene) const
{
	constexpr int32 Bits = 150;
	constexpr int32 Drops = 90;
	constexpr double RaysFrom = 1.5;
	constexpr double RaysTime = 0.7;

	FStickerPainter& Paint = Scene.Paint;
	const FMatchRules& Rules = Scene.Match.GetRules();
	const FVector2D Screen(Paint.GetWidth(), FStickerPainter::Height);
	const FVector2D Headline(Screen.X * 0.5, HeadlineY);
	const bool bOver = Rules.GetPhase() == EMatchPhase::Finished;
	const bool bOurs = Football::Opponent(Rules.GetKickoffTeam()) == Scene.Match.GetMyTeam();
	const double T = Phase.GetAge();
	if (Rules.GetPhase() == EMatchPhase::GoalScored)
	{
		const double Flash = 1.0 - Bounce::Ramp(T, 0.0, 0.16);
		Paint.Box(FVector2D::ZeroVector, Screen, FLinearColor::White.CopyWithNewOpacity(static_cast<float>(0.55 * Flash)));
	}
	if (bOurs && (bOver || Rules.GetPhase() == EMatchPhase::GoalScored))
	{
		// They stay up for a win, and make way for the next kickoff after any other goal.
		const double Shown = bOver ? 0.5 : 0.62 * (1.0 - Bounce::Ramp(T, RaysFrom, RaysTime));
		Paint.Rays(Headline, 1300.0 * Bounce::Ramp(T, 0.0, 0.25), 15, HudLook::Gold.Top.CopyWithNewOpacity(static_cast<float>(Shown)), T * 16.0);
	}
	else if (bOver)
	{
		// Their own private bad weather.
		const float Dark = static_cast<float>(Bounce::Ramp(T, 0.0, 0.8));
		Paint.Box(FVector2D::ZeroVector, Screen, StickerLook::Ink.CopyWithNewOpacity(0.38f * Dark));
		TArray<FConfettiBit> Weather;
		for (int32 Index = 0; Index < Drops; ++Index)
		{
			Weather.Add(Confetti::Drop(Index, T, Screen.X));
		}
		Paint.Rain(Weather, StickerLook::Hex(0x9BD4FF).CopyWithNewOpacity(0.75f * Dark));
	}
	if (Cheered >= Confetti::Life)
	{
		return;
	}
	const FLinearColor Colours[] = {HudLook::Gold.Top, HudLook::Green.Top, HudLook::Red.Top, HudLook::PaintOf(EFootballTeam::Home).Top, StickerLook::Hex(0xFF8AD8), FLinearColor::White};
	TArray<FConfettiBit> Air;
	for (int32 Index = 0; Index < Bits; ++Index)
	{
		Air.Add(Confetti::Bit(Index, Cheered, Screen.X));
	}
	Paint.Paper(Air, Colours);
}

#undef LOCTEXT_NAMESPACE
