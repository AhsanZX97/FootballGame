#include "AI/FootballBrain.h"

namespace
{
	/** Ball height the AI is happy to play at. */
	constexpr double PlayableHeight = 130.0;
	constexpr double TouchRange = 125.0;
	constexpr double TapHold = 0.05;

	struct FIntercept
	{
		FVector Point = FVector::ZeroVector;
		double Time = 0.0;
	};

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

	/** The first moment a player running flat out could meet the ball at a playable height. */
	FIntercept FindIntercept(const FBrainPlayer& Player, FBallState Ball, const FBallTuning& BallTuning, const UJustFootballSettings& Settings)
	{
		constexpr double Slice = 0.1;
		constexpr double Horizon = 2.5;

		for (double Time = 0.0; Time < Horizon; Time += Slice)
		{
			const double Distance = FMath::Max(0.0, FVector::Dist2D(Player.Feet, Ball.Position) - Settings.Footballer.DribbleDistance);
			if (Ball.Position.Z < PlayableHeight && Distance <= Settings.Footballer.SprintSpeed * Player.Speed * Time + 1.0)
			{
				return {Ball.Position, Time};
			}
			BallPhysics::Advance(Ball, Slice, BallTuning, Settings.Arena);
		}
		return {Ball.Position, Horizon};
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
}

FFootballerIntent FFootballBrain::Think(const FBrainView& View, const UJustFootballSettings& Settings)
{
	const FIntercept Mine = FindIntercept(View.Self, View.Ball, View.BallTuning, Settings);
	const FIntercept Theirs = FindIntercept(View.Rival, View.Ball, View.BallTuning, Settings);

	const bool bRivalOnBall = View.Possession == Football::Opponent(View.Team)
		&& FVector::Dist2D(View.Rival.Feet, View.Ball.Position) < TouchRangeOf(View.Rival) * 1.4;
	const bool bOnBall = View.Possession == View.Team && FVector::Dist2D(View.Self.Feet, View.Ball.Position) < TouchRangeOf(View.Self);
	const bool bAttack = bOnBall || (!bRivalOnBall && Mine.Time <= Theirs.Time);

	FFootballerIntent Intent = View.Ball.bIced ? WaitForThaw(View, Settings) : bAttack ? Attack(View, Mine.Point, Settings) : Defend(View, Settings);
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

FFootballerIntent FFootballBrain::Attack(const FBrainView& View, const FVector& MeetPoint, const UJustFootballSettings& Settings)
{
	const FVector Goal = -OwnGoal(View.Team, Settings.Arena);
	const FVector& Ball = View.Ball.Position;
	const double BallDistance = FVector::Dist2D(View.Self.Feet, Ball);

	FFootballerIntent Intent;
	Intent.AimPoint = Goal;

	if (BallDistance > TouchRangeOf(View.Self) || Ball.Z > PlayableHeight)
	{
		Intent.Move = DirectionTo(View.Self.Feet, MeetPoint);
		if (FVector::Dist2D(View.Self.Feet, MeetPoint) < 30.0)
		{
			Intent.Move = FVector2D::ZeroVector;
		}
		Intent.bSprint = BallDistance > 300.0 && View.Self.Stamina > 25.0;

		// Start loading a volley while a lifted ball drops into range.
		const bool bDropping = Ball.Z > PlayableHeight && View.Ball.Velocity.Z < 0.0 && BallDistance < 220.0;
		if (Play == EPlay::None && !View.Self.bBusy && bDropping && FVector::Dist2D(Ball, Goal) < View.Skill.ShootingRange)
		{
			const double DropTime = FMath::Max(0.15, (Ball.Z - 90.0) / FMath::Max(100.0, -View.Ball.Velocity.Z));
			StartPlay(EPlay::Shoot, PickShotTarget(View, Settings), DropTime, View.Now);
		}
		return Intent;
	}

	// On the ball: head for goal, drifting around the rival and away from the walls.
	const FVector2D ToGoal = DirectionTo(View.Self.Feet, Goal);
	const double RivalAhead = FVector2D::DotProduct(FVector2D(View.Rival.Feet - View.Self.Feet), ToGoal);
	const double RivalDistance = FVector::Dist2D(View.Self.Feet, View.Rival.Feet);
	const bool bBlocked = RivalAhead > 0.0 && RivalDistance < 420.0;

	FVector2D Heading = ToGoal;
	if (bBlocked)
	{
		Heading += FVector2D(-ToGoal.Y, ToGoal.X) * WeaveSign;
	}
	if (FMath::Abs(View.Self.Feet.Y) > Settings.Arena.HalfWidth * 0.75)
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

	const double Range = FVector::Dist2D(Ball, Goal);
	const bool bLaneOpen = DistanceToLane(View.Rival.Feet, Ball, Goal) > 110.0;
	const bool bFlair = Random.FRand() < View.Skill.Flair;

	if (Range < View.Skill.ShootingRange && (bLaneOpen || Range < 600.0))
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

	const FVector Home = OwnGoal(View.Team, Settings.Arena);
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
	else if (BallDistance < TouchRangeOf(View.Self) && Ball.Z < PlayableHeight)
	{
		StartPlay(EPlay::Poke, View.Skill.bClearsWide ? View.FindClearance() : -Home, TapHold, View.Now);
	}
	else if (bGoalSide && BallDistance < 300.0 && Ball.Z < 60.0 && View.Self.Stamina > 45.0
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

	const FVector Home = OwnGoal(View.Team, Settings.Arena);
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

	if (!View.PowerUp.IsSet())
	{
		return false;
	}
	const FVector Home = OwnGoal(View.Team, Settings.Arena);
	const double Run = FVector::Dist2D(View.Self.Feet, *View.PowerUp);
	if (bOnBall)
	{
		// A chance to shoot is worth more.
		return Run < DetourWithBall && FVector::Dist2D(View.Ball.Position, -Home) > View.Skill.ShootingRange;
	}
	const bool bInDanger = View.Possession == Football::Opponent(View.Team) && FVector::Dist2D(View.Ball.Position, Home) < DangerZone;
	return !bInDanger && Run < Detour && Run / View.Self.Speed < FVector::Dist2D(View.Rival.Feet, *View.PowerUp) / View.Rival.Speed;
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

	const FVector Home = OwnGoal(View.Team, Settings.Arena);
	const FVector& Ball = View.Ball.Position;
	const bool bShaping = Ball.Z > Lifted || (View.Rival.bWindingUp && FVector::Dist2D(View.Self.Feet, Ball) > Challenge);
	if (!View.Skill.bGuardsGoal || !bShaping || View.Possession != Football::Opponent(View.Team) || FVector::Dist2D(Ball, Home) < TooClose)
	{
		return;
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
	for (double Time = 0.0; Time < Horizon && !bOnTarget; Time += Slice)
	{
		if (!PassesMe.IsSet() && (Ball.Position.X - View.Self.Feet.X) * GoalSide >= 0.0)
		{
			PassesMe = Ball.Position;
			PassTime = Time;
		}
		BallPhysics::Advance(Ball, Slice, View.BallTuning, Settings.Arena);
		bOnTarget = BallPhysics::GoalFor(Ball, View.BallTuning, Settings.Arena).IsSet();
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
		StartPlay(EPlay::Lunge, -OwnGoal(View.Team, Settings.Arena), TapHold, View.Now);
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
	if (Play == EPlay::Trick)
	{
		Intent.Skill = PlaySkill;
		Intent.Move = bCoping ? -PlayTilt : PlayTilt;
	}
	Intent.bLungeHeld = Play == EPlay::Lunge;
}

FVector FFootballBrain::PickShotTarget(const FBrainView& View, const UJustFootballSettings& Settings)
{
	const FVector Goal = -OwnGoal(View.Team, Settings.Arena);
	const double Corner = Settings.Arena.GoalHalfWidth - 55.0;

	// Away from the rival, with error that grows with distance.
	const double Side = View.Rival.Feet.Y > 0.0 ? -1.0 : 1.0;
	const double Error = View.Skill.AimError * FMath::Min(1.0, FVector::Dist2D(View.Ball.Position, Goal) / View.Skill.ShootingRange);
	return FVector(
		Goal.X,
		Side * Corner + Random.FRandRange(-Error, Error),
		FMath::Max(20.0, Random.FRandRange(30.0, 190.0) + Random.FRandRange(-Error, Error) * 0.5));
}
