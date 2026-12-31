#include "AI/FootballBrain.h"
#include "AI/BallClaim.h"
#include "Player/Tackling.h"
#include "Player/TouchSolver.h"

namespace
{
	constexpr double TouchRange = 125.0;
	constexpr double TapHold = 0.05;

	double TouchRangeOf(const FBrainPlayer& Player)
	{
		return TouchRange * Player.Size;
	}

	FVector OwnGoal(EFootballTeam Team, const FArenaTuning& Arena)
	{
		return FVector(-Football::AttackSign(Team) * Arena.HalfLength, 0.0, 0.0);
	}

	FVector2D DirectionTo(const FVector& From, const FVector& To)
	{
		return FVector2D(To - From).GetSafeNormal();
	}

	/** How soon a teammate is on a ball. They are taken to be leaving it if they are not on their way. */
	double Eagerness(const FBrainPlayer& Player, const FIntercept& Meet, const FFootballerTuning& Tuning)
	{
		constexpr double OnIt = 200.0;
		constexpr double Coming = 100.0;
		constexpr double Reluctance = 0.4;

		// Intercepts come in slices, so the distance tells apart two that are level.
		const FVector Way = Meet.Point - Player.Feet;
		const bool bLeavingIt = Way.Size2D() > OnIt && FVector::DotProduct(Player.Velocity, Way.GetSafeNormal2D()) < Coming;
		return Meet.Time + 0.1 * Way.Size2D() / Tuning.SprintSpeed + (bLeavingIt ? Reluctance : 0.0);
	}

	/** Whether a slide would get to the ball. From behind, it is on its way out of reach. */
	bool CanSlideTo(const FBrainView& View, bool bGoalSide, const FFootballerTuning& Tuning)
	{
		constexpr double Range = 300.0;
		constexpr double Low = 60.0;

		/** The share of a slide's top speed that it keeps up, and of its reach that is left for a ball on the ground. */
		constexpr double Steady = 0.8;
		constexpr double Spread = 0.85;

		const FVector Way = View.Ball.Position - View.Self.Feet;
		const double Escaping = FVector::DotProduct(View.Ball.Velocity, Way.GetSafeNormal2D());
		const double Closing = (Tuning.SlideSpeed * Steady - Escaping) * Tuning.SlideTime;
		return Way.Size2D() < Range && View.Ball.Position.Z < Low && (bGoalSide || Way.Size2D() < Closing + Tuning.SlideReach * Spread);
	}

	/** Shortest distance from Point to the straight line between Start and End, on the ground. */
	double DistanceToLane(const FVector& Point, const FVector& Start, const FVector& End)
	{
		const FVector Flat(1.0, 1.0, 0.0);
		return FMath::PointDistToSegment(Point * Flat, Start * Flat, End * Flat);
	}
}

FVector FBrainView::FindClearance() const
{
	constexpr double Forward = 400.0;
	constexpr double Sideways = 400.0;

	const double Side = Rival.Feet.Y > Ball.Position.Y ? -1.0 : 1.0;
	return Ball.Position + FVector(Football::AttackSign(Team) * Forward, Side * Sideways, 0.0);
}

bool FBrainView::IsShielded() const
{
	const FFootballerTuning& Tuning = UJustFootballSettings::Get().Footballer;

	// As it will be by the time they get there.
	const double Slide = FMath::Max(0.0, FVector::Dist2D(Self.Feet, Ball.Position) - Tuning.SlideReach) / Tuning.SlideSpeed;
	const FVector BallThen = Ball.Position + Ball.Velocity * Slide;
	for (const FBrainPlayer* Each : GetRivals())
	{
		if (Tackling::IsInTheWay(Each->Feet + Each->Velocity * Slide, Tuning.BodyRadius * Each->Size, Self.Feet, BallThen))
		{
			return true;
		}
	}
	return false;
}

TArray<const FBrainPlayer*, TInlineAllocator<4>> FBrainView::GetRivals() const
{
	TArray<const FBrainPlayer*, TInlineAllocator<4>> Rivals = {&Rival};
	for (const FBrainPlayer& Other : OtherRivals)
	{
		Rivals.Add(&Other);
	}
	return Rivals;
}

const FBrainPlayer* FBrainView::GetMateOnBall() const
{
	constexpr double OnBall = 1.4;

	if (Possession != Team)
	{
		return nullptr;
	}
	const double Mine = FVector::Dist2D(Self.Feet, Ball.Position);
	for (const FBrainPlayer& Mate : Mates)
	{
		const double Theirs = FVector::Dist2D(Mate.Feet, Ball.Position);
		if (Theirs < TouchRangeOf(Mate) * OnBall && Theirs < Mine)
		{
			return &Mate;
		}
	}
	return nullptr;
}

bool FBrainView::HasBall() const
{
	constexpr double Near = 160.0;
	constexpr double Low = 60.0;

	return Drill == EDrill::None && Possession != Football::Opponent(Team) && !GetMateOnBall()
		&& FVector::Dist2D(Self.Feet, Ball.Position) < Near * Self.Size && Ball.Position.Z < Low + BallTuning.Radius;
}

double FBrainView::RoomAt(const FVector& Spot) const
{
	double Room = TNumericLimits<double>::Max();
	for (const FBrainPlayer* Each : GetRivals())
	{
		Room = FMath::Min(Room, FVector::Dist2D(Each->Feet, Spot));
	}
	return Room;
}

double FBrainView::RoomAlong(const FVector& From, const FVector& To) const
{
	double Room = TNumericLimits<double>::Max();
	for (const FBrainPlayer* Each : GetRivals())
	{
		Room = FMath::Min(Room, DistanceToLane(Each->Feet, From, To));
	}
	return Room;
}

void FFootballBrain::Reset()
{
	Play = EPlay::None;
	PlayTilt = FVector2D::ZeroVector;
	FollowThroughEnds = -1.0;
	NextDecision = 0.0;
	ShotSeenAt = -1.0;
	SetAt = -1.0;
	DizzySince = -1.0;
	bPouncing = false;
	bCoping = false;
	bHolding = false;
	SupportUntil = -1.0;
	bStaysBack = false;
	bWasOurs = false;
	GotBallAt.Reset();
	Role = ERole::Defend;
}

FFootballerIntent FFootballBrain::Think(const FBrainView& View, const UJustFootballSettings& Settings)
{
	/** How often it leaves the attacking to a teammate. */
	constexpr double Cautious = 0.3;

	TArray<const FBrainPlayer*, TInlineAllocator<8>> Everybody = {&View.Self};
	Everybody.Append(View.GetRivals());
	const int32 FirstMate = Everybody.Num();
	for (const FBrainPlayer& Mate : View.Mates)
	{
		Everybody.Add(&Mate);
	}
	const FIntercepts Meets = BallRace::Run(Everybody, View, Settings.Footballer);
	const FIntercept& Mine = Meets[0];
	double TheirTime = Meets[1].Time;
	for (int32 Index = 2; Index < FirstMate; ++Index)
	{
		TheirTime = FMath::Min(TheirTime, Meets[Index].Time);
	}
	TArray<double, TInlineAllocator<4>> MateTimes;
	for (int32 Index = FirstMate; Index < Everybody.Num(); ++Index)
	{
		MateTimes.Add(Eagerness(*Everybody[Index], Meets[Index], Settings.Footballer));
	}

	const bool bOurs = View.Possession == View.Team;
	if (bOurs && !bWasOurs)
	{
		bStaysBack = Random.FRand() < Cautious;
	}
	bWasOurs = bOurs;

	const bool bOnBall = bOurs && !View.GetMateOnBall() && FVector::Dist2D(View.Self.Feet, View.Ball.Position) < TouchRangeOf(View.Self);
	if (!bOnBall)
	{
		GotBallAt.Reset();
	}
	else if (!GotBallAt)
	{
		GotBallAt = View.Now;
	}
	FFootballerIntent Intent;
	const ERole WasDoing = Role;
	Role = PickRole(View, bOnBall, Mine.Time, TheirTime, MateTimes);
	if (Role != WasDoing && WasDoing == ERole::Support)
	{
		// It has seen a pass coming, and had time to think about it.
		NextDecision = FMath::Min(NextDecision, View.Now + View.Skill.ReactionTime * 0.5);
	}
	switch (Role)
	{
	case ERole::Attack: Intent = View.Ball.bIced ? WaitForThaw(View, Settings) : Attack(View, Mine.Point, Settings); break;
	case ERole::Defend: Intent = View.Ball.bIced ? WaitForThaw(View, Settings) : Defend(View, Settings); break;
	case ERole::Support: Intent = Support(View, Settings); break;
	case ERole::Cover: Intent = Cover(View, Settings); break;
	}
	if (Play == EPlay::None && !View.Self.bBusy && WantsPowerUp(View, bOnBall, Settings))
	{
		Intent.Move = DirectionTo(View.Self.Feet, *View.PowerUp);
		Intent.bSprint = View.Self.Stamina > 25.0;
	}
	if (Play == EPlay::None && !View.Self.bBusy)
	{
		GuardGoal(View, Settings, Intent);
		TrySave(View, Settings, Intent);
	}
	if (View.Self.bBusy && View.Skill.bClearsWide)
	{
		Intent.AimPoint = View.FindClearance();
	}
	CopeWithDizziness(View, Intent);
	ContinuePlay(View, Settings, Intent);
	return Intent;
}

FFootballBrain::ERole FFootballBrain::PickRole(const FBrainView& View, bool bOnBall, double MyTime, double TheirTime, TConstArrayView<double> MateTimes) const
{
	/** Being on the wrong side of the ball, or not coming, is as bad as being this much further from it. */
	constexpr double Beaten = 260.0;
	constexpr double Idle = 220.0;
	constexpr double Pressing = 260.0;
	constexpr double Coming = 100.0;

	if (View.bPassedTo)
	{
		// Whoever might get to it first, it only gets there if they come for it.
		return ERole::Attack;
	}
	bool bRivalOnBall = false;
	for (const FBrainPlayer* Each : View.GetRivals())
	{
		bRivalOnBall |= View.Possession == Football::Opponent(View.Team) && FVector::Dist2D(Each->Feet, View.Ball.Position) < TouchRangeOf(*Each) * 1.4;
	}
	if (View.Mates.IsEmpty() || bOnBall)
	{
		return bOnBall || (!bRivalOnBall && MyTime <= TheirTime) ? ERole::Attack : ERole::Defend;
	}
	if (View.GetMateOnBall())
	{
		return ERole::Support;
	}

	const FVector Home = OwnGoal(View.Team, View.Arena);
	const FVector& Ball = View.Ball.Position;
	if (bRivalOnBall || View.Ball.bIced)
	{
		// One closes it down, and the rest cover.
		const auto Trouble = [&](const FBrainPlayer& Player, bool bCanTell)
		{
			const double Gap = FVector::Dist2D(Player.Feet, Ball);
			const bool bBeaten = FVector::Dist2D(Player.Feet, Home) > FVector::Dist2D(Ball, Home);
			const bool bIdle = bCanTell && Gap > Pressing && FVector::DotProduct(Player.Velocity, (Ball - Player.Feet).GetSafeNormal2D()) < Coming;
			return Gap + (bBeaten ? Beaten : 0.0) + (bIdle ? Idle : 0.0);
		};
		const double Mine = Trouble(View.Self, false);
		for (const FBrainPlayer& Mate : View.Mates)
		{
			const double Theirs = Trouble(Mate, true);
			if (Theirs < Mine || (Theirs == Mine && Mate.Seat < View.Self.Seat))
			{
				return View.Possession == View.Team ? ERole::Support : ERole::Cover;
			}
		}
		return ERole::Defend;
	}

	for (int32 Index = 0; Index < MateTimes.Num(); ++Index)
	{
		if (MateTimes[Index] < MyTime || (MateTimes[Index] == MyTime && View.Mates[Index].Seat < View.Self.Seat))
		{
			return View.Possession == View.Team || MateTimes[Index] < TheirTime ? ERole::Support : ERole::Cover;
		}
	}
	return MyTime <= TheirTime ? ERole::Attack : ERole::Defend;
}

FFootballerIntent FFootballBrain::GoTo(const FBrainView& View, const FVector& Spot) const
{
	constexpr double Arrive = 60.0;
	constexpr double Hurry = 260.0;

	const FVector2D Way(Spot - View.Self.Feet);
	FFootballerIntent Intent;
	Intent.AimPoint = View.Ball.Position;
	Intent.Move = Way.GetSafeNormal() * FMath::Min(1.0, Way.Size() / Arrive);
	Intent.bSprint = Way.Size() > Hurry && View.Self.Stamina > 25.0;
	return Intent;
}

FVector FFootballBrain::FindSupport(const FBrainView& View, const FVector& Now, bool bStayBack, const UJustFootballSettings& Settings)
{
	constexpr double Aheads[] = {-450.0, -200.0, 100.0, 400.0, 700.0, 1000.0};
	constexpr double Widths[] = {-0.72, -0.36, 0.0, 0.36, 0.72};
	constexpr int32 BehindBall = 2;
	constexpr double Margin = 170.0;

	/** Close enough for a crisp pass, and far enough away that one rival cannot mark them both. */
	constexpr double Nearest = 430.0;
	constexpr double Furthest = 1050.0;
	constexpr double Room = 420.0;

	const FVector& Ball = View.Ball.Position;
	const FVector Goal = -OwnGoal(View.Team, View.Arena);
	const double Sign = Football::AttackSign(View.Team);
	const auto Score = [&](const FVector& Spot)
	{
		const double Distance = FVector::Dist2D(Spot, Ball);
		const double Range = FVector::Dist2D(Spot, Goal);
		double Worth = FMath::Min(View.RoomAt(Spot), Room) * 0.9;
		Worth += View.RoomAlong(Ball, Spot) > Settings.Touch.LaneWidth * 1.3 ? 260.0 : 0.0;
		Worth += Range < View.Skill.ShootingRange ? 120.0 + (View.RoomAlong(Spot, Goal) > Settings.Touch.LaneWidth ? 160.0 : 0.0) : 0.0;
		Worth += (Spot.X - Ball.X) * Sign * 0.12;
		Worth -= FMath::Max(0.0, Nearest - Distance) * 1.2 + FMath::Max(0.0, Distance - Furthest) * 0.6;
		Worth -= FVector::Dist2D(Spot, View.Self.Feet) * 0.22;

		// Out of the way of a shot.
		Worth -= DistanceToLane(Spot, Ball, Goal) < 150.0 ? 220.0 : 0.0;
		return Worth;
	};

	constexpr double GoingThere = 70.0;
	FVector Best = Now;
	double Most = Now.IsZero() ? -TNumericLimits<double>::Max() : Score(Now) + GoingThere;
	for (int32 Index = 0; Index < (bStayBack ? BehindBall : static_cast<int32>(UE_ARRAY_COUNT(Aheads))); ++Index)
	{
		for (const double Width : Widths)
		{
			const FVector Spot(
				FMath::Clamp(Ball.X + Sign * Aheads[Index], -View.Arena.HalfLength + Margin, View.Arena.HalfLength - Margin),
				Width * View.Arena.HalfWidth, 0.0);
			const double Worth = Score(Spot);
			if (Worth > Most)
			{
				Most = Worth;
				Best = Spot;
			}
		}
	}
	return Best;
}

FFootballerIntent FFootballBrain::Support(const FBrainView& View, const UJustFootballSettings& Settings)
{
	constexpr double ThinkAgain = 0.45;

	if (View.Now >= SupportUntil)
	{
		const bool bGoing = SupportUntil > 0.0 && View.Now - SupportUntil < ThinkAgain;
		SupportSpot = FindSupport(View, bGoing ? SupportSpot : FVector::ZeroVector, bStaysBack, Settings);
		SupportUntil = View.Now + ThinkAgain;
	}
	const FFootballerIntent Intent = GoTo(View, SupportSpot);
	if (Play != EPlay::None || View.Self.bBusy || View.Now < NextDecision)
	{
		return Intent;
	}
	NextDecision = View.Now + View.Skill.ReactionTime + Random.FRandRange(0.2, 0.7);

	// Lets them know about a real chance.
	constexpr double AllAlone = 330.0;
	constexpr double SpeakUp = 0.5;
	const FVector Goal = -OwnGoal(View.Team, View.Arena);
	const bool bChance = FVector::Dist2D(View.Self.Feet, Goal) < View.Skill.ShootingRange && View.RoomAt(View.Self.Feet) > AllAlone
		&& View.RoomAlong(View.Self.Feet, Goal) > Settings.Touch.LaneWidth && View.RoomAlong(View.Ball.Position, View.Self.Feet) > Settings.Touch.LaneWidth;
	if (bChance && View.GetMateOnBall() && Random.FRand() < SpeakUp)
	{
		StartPlay(EPlay::Pass, View.Ball.Position, TapHold, View.Now);
	}
	return Intent;
}

FVector FFootballBrain::FindCover(const FBrainView& View)
{
	constexpr double GoalSide = 230.0;
	constexpr double OffTheLine = 420.0;
	constexpr double Margin = 100.0;

	/** The further from goal somebody is, the more it is the goal that needs watching rather than them. */
	constexpr double Safe = 1500.0;

	const FVector Home = OwnGoal(View.Team, View.Arena);
	const FVector& Ball = View.Ball.Position;
	const FBrainPlayer* Free = nullptr;
	for (const FBrainPlayer& Each : View.OtherRivals)
	{
		if (!Free || FVector::Dist2D(Each.Feet, Home) < FVector::Dist2D(Free->Feet, Home))
		{
			Free = &Each;
		}
	}
	const FVector Guard = Home + (Ball - Home).GetSafeNormal2D() * FMath::Min(OffTheLine, FVector::Dist2D(Ball, Home) * 0.45);
	if (!Free)
	{
		return Guard;
	}

	// Leaning toward the ball as well, to get a foot to the pass.
	const FVector Mark = Free->Feet + ((Home - Free->Feet).GetSafeNormal2D() * 0.8 + (Ball - Free->Feet).GetSafeNormal2D() * 0.45) * GoalSide;
	const double Share = FMath::GetMappedRangeValueClamped(FVector2D(GoalSide, Safe), FVector2D(0.15, 0.75), FVector::Dist2D(Free->Feet, Home));
	FVector Spot = FMath::Lerp(Mark, Guard, Share);
	Spot.X = FMath::Clamp(Spot.X, -View.Arena.HalfLength + Margin, View.Arena.HalfLength - Margin);
	Spot.Y = FMath::Clamp(Spot.Y, -View.Arena.HalfWidth + Margin, View.Arena.HalfWidth - Margin);
	Spot.Z = 0.0;
	return Spot;
}

FFootballerIntent FFootballBrain::Cover(const FBrainView& View, const UJustFootballSettings& Settings)
{
	SupportUntil = -1.0;
	return GoTo(View, FindCover(View));
}

const FBrainPlayer* FFootballBrain::PickPass(const FBrainView& View, bool bBlocked, bool bCanShoot, const UJustFootballSettings& Settings)
{
	constexpr double Free = 170.0;
	constexpr double Closer = 180.0;
	constexpr double TooNear = 220.0;
	constexpr double Answer = 0.92;
	constexpr double SetUp = 0.85;

	/** Somebody this close is about to take it off them. */
	constexpr double Pressure = 230.0;

	/** It likes a touch or two first, unless somebody is asking or has a chance to score. */
	constexpr double Settle = 0.55;

	/** A ball over the top needs this far to come down, and is harder to take. */
	constexpr double Chip = 520.0;
	constexpr double ChipOdds = 0.5;

	const FVector Goal = -OwnGoal(View.Team, View.Arena);
	const FVector& Ball = View.Ball.Position;
	const bool bSettled = GotBallAt && View.Now - *GotBallAt > Settle;
	const bool bHurried = bBlocked || View.RoomAt(View.Self.Feet) < Pressure;
	const FBrainPlayer* Best = nullptr;
	double BestOdds = 0.0;
	for (const FBrainPlayer& Mate : View.Mates)
	{
		const double Range = FVector::Dist2D(Mate.Feet, Goal);
		const bool bFree = View.RoomAt(Mate.Feet) > Free;
		const bool bLaneOpen = View.RoomAlong(Ball, Mate.Feet) > Settings.Touch.LaneWidth;
		const bool bScorer = bFree && Range < View.Skill.ShootingRange && View.RoomAlong(Mate.Feet, Goal) > Settings.Touch.LaneWidth;

		double Odds = 0.0;
		if (FVector::Dist2D(Mate.Feet, Ball) < TooNear)
		{
			continue;
		}
		if (Mate.bCalling)
		{
			Odds = Answer;
		}
		else if (bCanShoot)
		{
			continue;
		}
		else if (bScorer && bLaneOpen)
		{
			Odds = SetUp;
		}
		else if (bFree && bSettled && (bHurried || Range < FVector::Dist2D(Ball, Goal) - Closer))
		{
			const double Willing = bHurried ? FMath::Min(1.0, View.Skill.Teamwork * 1.4) : View.Skill.Teamwork;
			Odds = bLaneOpen ? Willing : FVector::Dist2D(Mate.Feet, Ball) > Chip ? Willing * ChipOdds : 0.0;
		}
		if (Odds > BestOdds)
		{
			BestOdds = Odds;
			Best = &Mate;
		}
	}
	return Best && Random.FRand() < BestOdds ? Best : nullptr;
}

FFootballerIntent FFootballBrain::Attack(const FBrainView& View, const FVector& MeetPoint, const UJustFootballSettings& Settings)
{
	const FVector Goal = -OwnGoal(View.Team, View.Arena);
	const FVector& Ball = View.Ball.Position;
	const double BallDistance = FVector::Dist2D(View.Self.Feet, Ball);

	FFootballerIntent Intent;
	Intent.AimPoint = Goal;

	if (BallDistance > TouchRangeOf(View.Self) || Ball.Z > BallRace::PlayableHeight)
	{
		Intent.Move = DirectionTo(View.Self.Feet, MeetPoint);
		if (FVector::Dist2D(View.Self.Feet, MeetPoint) < 30.0)
		{
			Intent.Move = FVector2D::ZeroVector;
		}
		Intent.bSprint = BallDistance > 300.0 && View.Self.Stamina > 25.0;

		// Start loading a volley while a lifted ball drops into range.
		const bool bDropping = Ball.Z > BallRace::PlayableHeight && View.Ball.Velocity.Z < 0.0 && BallDistance < 220.0;
		if (Play == EPlay::None && !View.Self.bBusy && bDropping && FVector::Dist2D(Ball, Goal) < View.Skill.ShootingRange)
		{
			const double DropTime = FMath::Max(0.15, (Ball.Z - 90.0) / FMath::Max(100.0, -View.Ball.Velocity.Z));
			StartPlay(EPlay::Shoot, PickShotTarget(View, Settings), DropTime, View.Now);
		}
		return Intent;
	}

	// On the ball: head for goal, drifting around the rival and away from the walls.
	const FVector2D ToGoal = DirectionTo(View.Self.Feet, Goal);
	double RivalDistance = TNumericLimits<double>::Max();
	bool bBlocked = false;
	for (const FBrainPlayer* Each : View.GetRivals())
	{
		const double Gap = FVector::Dist2D(View.Self.Feet, Each->Feet);
		if (FVector2D::DotProduct(FVector2D(Each->Feet - View.Self.Feet), ToGoal) > 0.0 && Gap < FMath::Min(420.0, RivalDistance))
		{
			bBlocked = true;
			RivalDistance = Gap;
		}
	}

	FVector2D Heading = ToGoal;
	if (bBlocked)
	{
		Heading += FVector2D(-ToGoal.Y, ToGoal.X) * WeaveSign;
	}
	if (FMath::Abs(View.Self.Feet.Y) > View.Arena.HalfWidth * 0.75)
	{
		Heading.Y = -FMath::Sign(View.Self.Feet.Y);
	}
	Intent.Move = Heading.GetSafeNormal() * View.Skill.CarryPace;
	Intent.bSprint = !bBlocked && View.Self.Stamina > 40.0;

	if (Play != EPlay::None || View.Self.bBusy || View.Now < NextDecision)
	{
		return Intent;
	}
	NextDecision = View.Now + View.Skill.ReactionTime + Random.FRandRange(0.0, 0.25);

	/** Near enough to have a go with somebody in the way. */
	const double PointBlank = 600.0 * View.Arena.HalfLength / Settings.Arena.HalfLength;

	const double Range = FVector::Dist2D(Ball, Goal);
	const bool bLaneOpen = View.RoomAlong(Ball, Goal) > 110.0;
	const bool bFlair = Random.FRand() < View.Skill.Flair;
	const bool bCanShoot = Range < View.Skill.ShootingRange && (bLaneOpen || Range < PointBlank);

	if (const FBrainPlayer* Mate = View.Mates.IsEmpty() ? nullptr : PickPass(View, bBlocked, bCanShoot && bLaneOpen, Settings))
	{
		StartPlay(EPlay::Pass, Mate->Feet, TapHold, View.Now);
	}
	else if (bCanShoot)
	{
		StartPlay(EPlay::Shoot, PickShotTarget(View, Settings), Random.FRandRange(0.3, 0.7) * View.Skill.WindUp, View.Now);
	}
	else if (bBlocked && bFlair && RivalDistance < 300.0)
	{
		StartTrick(View, ToGoal);
	}
	else if (bBlocked && bFlair && Range < View.Skill.ShootingRange)
	{
		// Bend one around them.
		StartPlay(EPlay::Shoot, PickShotTarget(View, Settings), Random.FRandRange(0.4, 0.7) * View.Skill.WindUp, View.Now);
		PlayTilt = FVector2D(-ToGoal.Y, ToGoal.X) * WeaveSign;
	}
	else if (bBlocked && Random.FRand() < 0.3)
	{
		WeaveSign = -WeaveSign;
	}
	return Intent;
}

FFootballerIntent FFootballBrain::Defend(const FBrainView& View, const UJustFootballSettings& Settings)
{
	/** Anybody this close with the ball might be about to take them on. */
	constexpr double TakenOn = 330.0;

	const FVector Home = OwnGoal(View.Team, View.Arena);
	const FVector& Ball = View.Ball.Position;
	const double BallToGoal = FVector::Dist2D(Ball, Home);
	const double BallDistance = FVector::Dist2D(View.Self.Feet, Ball);

	// Hold a spot on the line between ball and goal, closing down as danger grows.
	const double Cushion = FMath::Max(90.0, FMath::Min(BallToGoal * 0.35, 480.0) * View.Skill.StandOff);
	const FVector Spot = Ball + (Home - Ball).GetSafeNormal2D() * Cushion;

	FFootballerIntent Intent;
	Intent.AimPoint = -Home;
	const double SpotDistance = FVector::Dist2D(View.Self.Feet, Spot);
	Intent.Move = SpotDistance > 25.0 ? DirectionTo(View.Self.Feet, Spot) : FVector2D::ZeroVector;
	Intent.bSprint = SpotDistance > 220.0 && View.Self.Stamina > 15.0;

	const bool bGoalSide = FVector::Dist2D(View.Self.Feet, Home) < BallToGoal;
	Intent.bCloseControl = bHolding && bGoalSide && BallDistance < TakenOn;

	if (Play != EPlay::None || View.Self.bBusy || View.Now < NextDecision)
	{
		return Intent;
	}
	NextDecision = View.Now + View.Skill.ReactionTime + Random.FRandRange(0.0, 0.2);
	bHolding = Random.FRand() < View.Skill.Composure;

	const bool bPounce = bPouncing && BallDistance < 300.0;
	bPouncing = false;
	if (bPounce)
	{
		StartPlay(EPlay::Lunge, View.Skill.bClearsWide ? View.FindClearance() : -Home, TapHold, View.Now);
	}
	else if (BallDistance < TouchRangeOf(View.Self) && Ball.Z < BallRace::PlayableHeight)
	{
		StartPlay(EPlay::Poke, View.Skill.bClearsWide ? View.FindClearance() : -Home, TapHold, View.Now);
	}
	else if (CanSlideTo(View, bGoalSide, Settings.Footballer) && View.Self.Stamina > 45.0 && !View.IsShielded()
		&& Random.FRand() < View.Skill.Aggression * 0.35)
	{
		StartPlay(EPlay::Lunge, -Home, TapHold, View.Now);
	}
	return Intent;
}

FFootballerIntent FFootballBrain::WaitForThaw(const FBrainView& View, const UJustFootballSettings& Settings)
{
	/** Right behind a ball that is there for the taking, and a slide away from one the rival has. */
	constexpr double Loose = 80.0;
	constexpr double SlideAway = 200.0;
	constexpr double Arrive = 40.0;
	constexpr double Hurry = 220.0;

	const FVector Home = OwnGoal(View.Team, View.Arena);
	const FVector& Ball = View.Ball.Position;
	Play = EPlay::None;
	bPouncing = View.Possession == Football::Opponent(View.Team);
	NextDecision = View.Now + View.Skill.ReactionTime;

	const FVector2D Way(Ball + (Home - Ball).GetSafeNormal2D() * (bPouncing ? SlideAway : Loose) - View.Self.Feet);
	FFootballerIntent Intent;
	Intent.AimPoint = -Home;
	Intent.Move = Way.GetSafeNormal() * FMath::Min(1.0, Way.Size() / Arrive);
	Intent.bSprint = Way.Size() > Hurry && View.Self.Stamina > 25.0;
	return Intent;
}

void FFootballBrain::CopeWithDizziness(const FBrainView& View, FFootballerIntent& Intent)
{
	if (!View.Self.bDizzy)
	{
		DizzySince = -1.0;
		bCoping = false;
		return;
	}
	DizzySince = DizzySince < 0.0 ? View.Now : DizzySince;
	bCoping = View.Now - DizzySince >= View.Skill.DizzyLag;
	if (bCoping)
	{
		Intent.Move = -Intent.Move;
	}
}

bool FFootballBrain::WantsPowerUp(const FBrainView& View, bool bOnBall, const UJustFootballSettings& Settings) const
{
	constexpr double DetourWithBall = 420.0;
	constexpr double Detour = 800.0;
	constexpr double DangerZone = 1000.0;

	if (!View.PowerUp.IsSet() || View.bPassedTo)
	{
		return false;
	}
	const FVector Home = OwnGoal(View.Team, View.Arena);
	const double Run = FVector::Dist2D(View.Self.Feet, *View.PowerUp);
	for (const FBrainPlayer& Mate : View.Mates)
	{
		if (FVector::Dist2D(Mate.Feet, *View.PowerUp) / Mate.Speed < Run / View.Self.Speed)
		{
			// They can have it.
			return false;
		}
	}
	if (bOnBall)
	{
		// A chance to shoot is worth more.
		return Run < DetourWithBall && FVector::Dist2D(View.Ball.Position, -Home) > View.Skill.ShootingRange;
	}
	const bool bInDanger = View.Possession == Football::Opponent(View.Team) && FVector::Dist2D(View.Ball.Position, Home) < DangerZone;
	if (bInDanger || Run >= Detour)
	{
		return false;
	}
	for (const FBrainPlayer* Each : View.GetRivals())
	{
		if (FVector::Dist2D(Each->Feet, *View.PowerUp) / Each->Speed <= Run / View.Self.Speed)
		{
			return false;
		}
	}
	return true;
}

void FFootballBrain::GuardGoal(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent)
{
	/** Any closer to the goal, or to a ball on the ground, and it is better to get stuck in. */
	constexpr double TooClose = 550.0;
	constexpr double Challenge = 330.0;

	constexpr double Lifted = 90.0;
	constexpr double Ready = 120.0;
	constexpr double OffTheLine = 150.0;
	constexpr double Arrive = 60.0;

	const FVector Home = OwnGoal(View.Team, View.Arena);
	const FVector& Ball = View.Ball.Position;
	const bool bShaping = Ball.Z > Lifted || (View.Rival.bWindingUp && FVector::Dist2D(View.Self.Feet, Ball) > Challenge);
	if (!View.Skill.bGuardsGoal || !bShaping || View.Possession != Football::Opponent(View.Team) || FVector::Dist2D(Ball, Home) < TooClose)
	{
		return;
	}
	for (const FBrainPlayer& Mate : View.Mates)
	{
		if (FVector::Dist2D(Mate.Feet, Home) < FVector::Dist2D(View.Self.Feet, Home))
		{
			// One in goal is enough.
			return;
		}
	}
	const FVector2D Way(Home + (Ball - Home).GetSafeNormal2D() * OffTheLine - View.Self.Feet);
	Intent.Move = Way.GetSafeNormal() * FMath::Min(1.0, Way.Size() / Arrive);
	Intent.bSprint = true;
	if (Way.Size() < Ready)
	{
		SetAt = View.Now;
	}
}

void FFootballBrain::TrySave(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent)
{
	constexpr double Horizon = 1.0;
	constexpr double Slice = 1.0 / 60.0;
	constexpr double ShotSpeed = 900.0;

	/** Slower than this and still so many seconds from going in, it can be run down like any other loose ball. */
	constexpr double SlowShot = 1300.0;
	constexpr double FarOff = 0.6;

	constexpr double BodyCover = 55.0;
	constexpr double LungeCover = 480.0;

	const double GoalSide = -Football::AttackSign(View.Team);
	if (View.Ball.Velocity.X * GoalSide < ShotSpeed)
	{
		ShotSeenAt = -1.0;
		return;
	}

	// Follow the shot: does it go in, and where does it pass me?
	FBallState Ball = View.Ball;
	TOptional<FVector> PassesMe;
	double PassTime = 0.0;
	bool bOnTarget = false;
	const double Watched = View.Ball.Velocity.Size2D() < SlowShot ? FarOff : Horizon;
	for (double Time = 0.0; Time < Watched && !bOnTarget; Time += Slice)
	{
		if (!PassesMe.IsSet() && (Ball.Position.X - View.Self.Feet.X) * GoalSide >= 0.0)
		{
			PassesMe = Ball.Position;
			PassTime = Time;
		}
		BallPhysics::Advance(Ball, Slice, View.BallTuning, View.Arena);
		bOnTarget = BallPhysics::GoalFor(Ball, View.BallTuning, View.Arena).IsSet();
	}
	if (!bOnTarget || !PassesMe.IsSet() || PassTime <= 0.0)
	{
		return;
	}

	if (ShotSeenAt < 0.0)
	{
		ShotSeenAt = View.Now;
	}
	// It is quicker to a shot it has been waiting for.
	constexpr double JustNow = 0.1;
	constexpr double SetReaction = 0.4;
	const bool bWasSet = SetAt >= 0.0 && ShotSeenAt - SetAt < JustNow;
	if (View.Now - ShotSeenAt < View.Skill.ReactionTime * (bWasSet ? SetReaction : 1.0))
	{
		return;
	}

	const double Offset = PassesMe->Y - View.Self.Feet.Y;
	Intent.Move = FVector2D(0.0, FMath::Abs(Offset) > 15.0 ? FMath::Sign(Offset) : 0.0);
	Intent.bSprint = true;
	if (FMath::Abs(Offset) > BodyCover && FMath::Abs(Offset) < LungeCover && PassTime < 0.55)
	{
		StartPlay(EPlay::Lunge, -OwnGoal(View.Team, View.Arena), TapHold, View.Now);
	}
}

void FFootballBrain::StartPlay(EPlay NewPlay, const FVector& Aim, double HoldTime, double Now)
{
	Play = NewPlay;
	PlayAim = Aim;
	PlayTilt = FVector2D::ZeroVector;
	PlayEnds = Now + HoldTime;
}

void FFootballBrain::StartTrick(const FBrainView& View, const FVector2D& ToGoal)
{
	constexpr ESkill Repertoire[] = {ESkill::Flick, ESkill::StepOver, ESkill::Elastico, ESkill::Roulette, ESkill::FakeShot};
	constexpr double RunOnTo = 260.0;

	ESkill Chosen = PlaySkill;
	while (Chosen == PlaySkill)
	{
		Chosen = Repertoire[Random.RandHelper(UE_ARRAY_COUNT(Repertoire))];
	}
	PlaySkill = Chosen;

	// A flick goes over the top, to be run on to.
	StartPlay(EPlay::Trick, View.Rival.Feet + FVector(ToGoal, 0.0) * RunOnTo, TapHold, View.Now);
	PlayTilt = Chosen == ESkill::Roulette ? ToGoal : (ToGoal + FVector2D(-ToGoal.Y, ToGoal.X) * WeaveSign).GetSafeNormal();
}

void FFootballBrain::ContinuePlay(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent)
{
	constexpr double FollowThrough = 0.12;

	if (Play == EPlay::None)
	{
		if (View.Now < FollowThroughEnds)
		{
			Intent.AimPoint = PlayAim;
			Intent.Move = PlayTilt;
		}
		return;
	}

	Intent.AimPoint = PlayAim;
	if (View.Now >= PlayEnds)
	{
		// Letting go of the button is what plays the ball.
		if (Play == EPlay::Shoot)
		{
			Intent.Move = PlayTilt;
			FollowThroughEnds = View.Now + FollowThrough;
		}
		Play = EPlay::None;
		NextDecision = View.Now + View.Skill.ReactionTime + FollowThrough;
		return;
	}

	Intent.bStrikeHeld = Play == EPlay::Shoot || Play == EPlay::Poke;
	if (Play == EPlay::Shoot && View.Skill.bPlants && View.Self.bDribbling)
	{
		Intent.Move = FVector2D::ZeroVector;
		Intent.bCloseControl = true;
	}
	if (Play == EPlay::Trick)
	{
		Intent.Skill = PlaySkill;
		Intent.Move = bCoping ? -PlayTilt : PlayTilt;
	}
	Intent.bLungeHeld = Play == EPlay::Lunge;
	Intent.bPassHeld = Play == EPlay::Pass;
}

FVector FFootballBrain::PickShotTarget(const FBrainView& View, const UJustFootballSettings& Settings)
{
	const FVector Goal = -OwnGoal(View.Team, View.Arena);
	const double Corner = View.Arena.GoalHalfWidth - 55.0;

	// Away from whichever rival is keeping goal, with error that grows with distance.
	const FBrainPlayer* Keeper = &View.Rival;
	for (const FBrainPlayer* Each : View.GetRivals())
	{
		Keeper = FVector::Dist2D(Each->Feet, Goal) < FVector::Dist2D(Keeper->Feet, Goal) ? Each : Keeper;
	}
	const double Side = Keeper->Feet.Y > 0.0 ? -1.0 : 1.0;
	const double Error = View.Skill.AimError * FMath::Min(1.0, FVector::Dist2D(View.Ball.Position, Goal) / View.Skill.ShootingRange);
	return FVector(
		Goal.X,
		Side * Corner + Random.FRandRange(-Error, Error),
		FMath::Max(20.0, Random.FRandRange(30.0, 190.0) + Random.FRandRange(-Error, Error) * 0.5));
}
