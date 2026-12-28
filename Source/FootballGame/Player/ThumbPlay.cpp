#include "Player/ThumbPlay.h"

namespace
{
	/** Pace while a strike is charging, and while running flat out, with a little in hand for getting going. */
	constexpr double ChargingPace = 390.0;
	constexpr double SprintPace = 800.0;

	/** How long before contact to leave the ground. */
	constexpr double LeapTime = 0.27;

	/** How far inside the post a shot into the corner goes, and how high an ordinary one is. */
	constexpr double Corner = 50.0;
	constexpr double LowShot = 70.0;

	const FVector Flat(1.0, 1.0, 0.0);

	FVector2D ToGoal(const FBrainView& View, const UJustFootballSettings& Settings)
	{
		const FVector Goal(Football::AttackSign(View.Team) * View.Arena.HalfLength, 0.0, 0.0);
		return FVector2D(Goal - View.Self.Feet).GetSafeNormal();
	}

	FVector OwnGoal(const FBrainView& View, const UJustFootballSettings& Settings)
	{
		return FVector(-Football::AttackSign(View.Team) * View.Arena.HalfLength, 0.0, 0.0);
	}

	double GapToBall(const FBrainView& View)
	{
		return FVector::Dist2D(View.Self.Feet, View.Ball.Position);
	}

	bool IsTheirs(const FBrainView& View)
	{
		return View.Possession == Football::Opponent(View.Team);
	}

	bool IsInReach(const FBrainView& View, const UJustFootballSettings& Settings)
	{
		return GapToBall(View) < Settings.Footballer.StrikeReach * View.Self.Size
			&& View.Ball.Position.Z - View.Self.Feet.Z < Settings.Footballer.BodyHeight * View.Self.Size;
	}

	/** The rival has sent it at the goal, and it has not gone past yet. */
	bool IsShotComing(const FBrainView& View)
	{
		constexpr double ShotSpeed = 900.0;
		constexpr double Slice = 1.0 / 60.0;
		constexpr double Horizon = 1.5;

		/** Near enough to the line to say, and near enough to the posts to worry about. */
		constexpr double AtTheLine = 60.0;
		constexpr double Close = 50.0;

		const double Attack = Football::AttackSign(View.Team);
		if (!IsTheirs(View) || View.Ball.Velocity.X * Attack > -ShotSpeed || (View.Ball.Position.X - View.Self.Feet.X) * Attack <= 0.0)
		{
			return false;
		}
		FBallState Ball = View.Ball;
		for (double Time = 0.0; Time < Horizon; Time += Slice)
		{
			if (Ball.Position.X * Attack < AtTheLine - View.Arena.HalfLength)
			{
				return FMath::Abs(Ball.Position.Y) < View.Arena.GoalHalfWidth + Close && Ball.Position.Z < View.Arena.GoalHeight + Close;
			}
			BallPhysics::Advance(Ball, Slice, View.BallTuning, View.Arena);
		}
		return false;
	}

	/** The rival is swinging back within range of the goal, too far away to be tackled. */
	bool IsShotBrewing(const FBrainView& View, const UJustFootballSettings& Settings)
	{
		constexpr double Range = 1400.0;
		constexpr double Tackleable = 330.0;

		return IsTheirs(View) && View.Rival.bWindingUp && GapToBall(View) > Tackleable * View.Self.Size
			&& FVector::Dist2D(View.Ball.Position, OwnGoal(View, Settings)) < Range;
	}

	/** The ball will get to them by itself, or near enough. */
	bool IsBallComing(const FBrainView& View)
	{
		constexpr double Coming = 300.0;

		return FVector2D::DotProduct(FVector2D(View.Ball.Position - View.Self.Feet).GetSafeNormal(), FVector2D(View.Ball.Velocity)) <= -Coming;
	}

	/** The way to a ball they are about to play. One that is coming at them is too fast to trap if they run at it, so they only get in its way. */
	FVector2D WayToMeet(const FBrainView& View)
	{
		constexpr double Near = 60.0;

		const FVector2D Gap(View.Ball.Position - View.Self.Feet);
		if (!IsBallComing(View))
		{
			return Gap.GetSafeNormal();
		}
		const FVector2D Course = FVector2D(View.Ball.Velocity).GetSafeNormal();
		const FVector2D Across = Gap - Course * FVector2D::DotProduct(Gap, Course);
		return Across / FMath::Max(Near, Across.Size());
	}

	bool IsAttack(EThumbMove Move)
	{
		return Move == EThumbMove::Shoot || Move == EThumbMove::Smash || Move == EThumbMove::Trick;
	}

	/** How far somebody can run in this long, if they have to charge a strike on the way. */
	double RunIn(double Time, double Charge)
	{
		return ChargingPace * FMath::Min(Time, Charge) + SprintPace * FMath::Max(0.0, Time - Charge);
	}

	/** How far round To is from From, in degrees. Positive is to the right. */
	double TurnTo(const FVector2D& From, const FVector2D& To)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(From, To), FVector2D::DotProduct(From, To)));
	}

	/** The same direction, unless the rival is standing there. Then to whichever side is clearer. */
	FVector2D Around(const FBrainView& View, const FVector2D& Way)
	{
		constexpr double LookAhead = 200.0;
		constexpr double Shoulder = 85.0;

		const FVector2D Gap(View.Rival.Feet - View.Self.Feet);
		const double Ahead = FVector2D::DotProduct(Gap, Way);
		const double Across = FVector2D::CrossProduct(Way, Gap);
		if (Ahead <= 0.0 || Ahead > LookAhead || FMath::Abs(Across) > Shoulder * View.Rival.Size)
		{
			return Way;
		}
		return (Way + FVector2D(-Way.Y, Way.X) * (Across > 0.0 ? -1.0 : 1.0)).GetSafeNormal();
	}
}

void FThumbPlay::FSign::Say(EThumbMove Move, double At, double Grace)
{
	if (!Says.IsSet() || *Says == Move)
	{
		Says = Move;
		return;
	}
	if (At - ChangedAt >= Grace)
	{
		Said = *Says;
	}
	Says = Move;
	ChangedAt = At;
}

EThumbMove FThumbPlay::FSign::Press(double At, double Grace)
{
	const bool bUrgent = Says == EThumbMove::Save || Said == EThumbMove::Save;
	if (At - ChangedAt < Grace && !bUrgent && IsAttack(Said) != IsAttack(*Says))
	{
		Says = Said;
	}
	return *Says;
}

void FThumbPlay::Reset()
{
	*this = FThumbPlay();
}

bool FThumbPlay::CanLunge(const FBrainPlayer& Self, const UJustFootballSettings& Settings)
{
	return Self.Stamina >= Settings.Footballer.LungeCost;
}

FFootballerIntent FThumbPlay::Think(const FBrainView& View, const FThumbReading& Thumbs, const FVector2D& Move, const UJustFootballSettings& Settings)
{
	const bool bMainHeld = Thumbs.Holds(EThumbButton::Main);
	const bool bSecondHeld = Thumbs.Holds(EThumbButton::Second);
	bMainWaiting = bMainHeld && (bMainWaiting || !bMainWasHeld);
	bSecondWaiting = bSecondHeld && (bSecondWaiting || !bSecondWasHeld);
	bMainWasHeld = bMainHeld;
	bSecondWasHeld = bSecondHeld;

	const bool bPassHeld = Thumbs.Holds(EThumbButton::Pass) && (View.bPassSpot || !View.Mates.IsEmpty());
	const bool bPassing = bPassHeld && !bPassWasHeld;
	bPassWasHeld = bPassHeld;

	if (View.Self.bBusy || bPassing)
	{
		// Passing pulls out of anything else, a shot included.
		Stop();
	}
	ReadMoment(View, Move, Settings);
	if (!View.Self.bBusy)
	{
		// The other button pulls out of a shot, as long as there is a ball to trick somebody with.
		const bool bCanFake = Doing == EThumbMove::Shoot && GetSecond() == EThumbMove::Trick;
		const double Grace = Settings.Touchscreen.Grace;
		if (bMainWaiting)
		{
			bMainWaiting = false;
			const EThumbMove Wanted = Main.Press(View.Now, Grace);
			if (Wanted != EThumbMove::Shoot || Doing != EThumbMove::Shoot)
			{
				// Asked for again, a shot carries on winding up. Starting over, it would never leave for somebody hammering the button.
				Start(Wanted, View, Move, Settings);
			}
		}
		else if (bSecondWaiting && (!Doing.IsSet() || bCanFake))
		{
			bSecondWaiting = false;
			Start(bCanFake ? EThumbMove::Trick : Second.Press(View.Now, Grace), View, Move, Settings);
		}
	}
	Aim(View, Thumbs, Move, Settings);

	FFootballerIntent Intent;
	Intent.Move = Steer(View, Move, Settings);
	Intent.bSprint = Thumbs.bSprint;
	Intent.AimPoint = AimAt;
	Intent.Curl = static_cast<float>(Swipe.X);
	Intent.bPassHeld = bPassHeld;
	const FVector2D TheirOwn = Intent.Move;
	if (Doing.IsSet())
	{
		switch (*Doing)
		{
		case EThumbMove::Shoot: Shoot(View, bMainHeld, Settings, Intent); break;
		case EThumbMove::Smash: Smash(View, Settings, Intent); break;
		case EThumbMove::Tackle: Tackle(View, bMainHeld, Settings, Intent); break;
		case EThumbMove::Save: Save(View, bMainHeld, Settings, Intent); break;
		case EThumbMove::Trick: Trick(View, bSecondHeld, Settings, Intent); break;
		case EThumbMove::Jump: Jump(bSecondHeld, Intent); break;
		}
	}
	if (View.Self.bDizzy && Intent.Move != TheirOwn)
	{
		// The stick is theirs to get the hang of, but a run the game makes for them has to go the right way.
		Intent.Move = -Intent.Move;
	}

	if (View.Self.bBusy)
	{
		// Sliding or diving, and a ball sent straight down the pitch could roll into an empty net.
		Intent.AimPoint = View.FindClearance();
	}
	if (View.Now < FollowThroughEnds)
	{
		constexpr double PullingBack = -0.4;

		Intent.AimPoint = FollowThroughAim;
		Intent.Curl = FollowThroughCurl;
		if (bFollowThroughPlanted || FVector2D::DotProduct(Intent.Move, FVector2D(FollowThroughAim - View.Ball.Position).GetSafeNormal()) < PullingBack)
		{
			// The stick was aiming, and must not bend it as well. Pulling back would even make it a knuckleball, which misses.
			Intent.Move = FVector2D::ZeroVector;
		}
	}
	if (View.Now < RootedUntil && !Doing.IsSet())
	{
		Intent.Move = FVector2D::ZeroVector;
	}
	return Intent;
}

void FThumbPlay::ReadMoment(const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings)
{
	const double Grace = Settings.Touchscreen.Grace;
	const auto PickMain = [this, &View, &Settings]()
	{
		if (View.Drill == EDrill::Tackle)
		{
			return EThumbMove::Tackle;
		}
		if (IsShotComing(View) || (!Claim.IsOurs() && IsShotBrewing(View, Settings)))
		{
			return EThumbMove::Save;
		}
		if (FindSmash(View, Settings).IsSet())
		{
			return EThumbMove::Smash;
		}
		// With the ball at a teammate's feet, there is only a shot to get ready for.
		return Claim.IsOurs() ? EThumbMove::Shoot : EThumbMove::Tackle;
	};

	Claim.Read(View, Settings);
	const bool bSecondBusy = Doing == EThumbMove::Trick || Doing == EThumbMove::Jump;
	if (!Doing.IsSet() || bSecondBusy)
	{
		Main.Say(PickMain(), View.Now, Grace);
	}
	if (!bSecondBusy)
	{
		Second.Say(Claim.IsMine() ? EThumbMove::Trick : EThumbMove::Jump, View.Now, Grace);
		NextTrick = PickTrick(View, Stick, Settings);
	}
}

void FThumbPlay::Start(EThumbMove Move, const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings)
{
	Stop();
	Doing = Move;
	HeldAt = View.Now;
	PlantedAt = View.Now;
	if (Move == EThumbMove::Smash)
	{
		Plan = FindSmash(View, Settings).Get(FSmashPlan());
		bLeapt = View.Self.bAirborne;
		RunningWay = Stick.GetSafeNormal();
		bPointing = false;
	}
	else if (Move == EThumbMove::Trick)
	{
		Tricking = NextTrick;
		TrickWay = Stick.IsNearlyZero() ? ToGoal(View, Settings) : Stick.GetSafeNormal();
		++TimesPast;
	}
}

void FThumbPlay::Stop()
{
	Doing.Reset();
	Swipe = FVector2D::ZeroVector;
	bLeapt = false;
	bAsked = false;
}

void FThumbPlay::LetFly(const FBrainView& View)
{
	/** As long as a swinging boot keeps looking for the ball. */
	constexpr double FollowThrough = 0.2;

	FollowThroughAim = Doing == EThumbMove::Trick ? TrickAim : AimAt;
	FollowThroughCurl = static_cast<float>(Swipe.X);
	bFollowThroughPlanted = Doing == EThumbMove::Shoot;
	FollowThroughEnds = View.Now + FollowThrough;
	Stop();
}

void FThumbPlay::Shoot(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent)
{
	/** How long to keep a shot ready for a ball that is still on its way. */
	constexpr double Patience = 0.9;

	HeldAt = bHeld ? View.Now : HeldAt;
	const bool bThere = IsInReach(View, Settings) && !View.Ball.bIced;
	if (!bThere && View.Now - HeldAt > Patience)
	{
		Intent.bCallOff = true;
		Stop();
		return;
	}
	if (!bThere && (View.Ball.bIced || !IsBallComing(View)))
	{
		// Nothing to stand over yet, so the wind-up has to wait. If it is not theirs to run to, the stick still runs.
		Intent.bCallOff = true;
		PlantedAt = View.Now;
		if (Claim.IsOurs() && !View.Ball.bIced)
		{
			Intent.Move = WayToMeet(View);
		}
		return;
	}
	if (!bHeld && bThere && (View.Self.bAirborne || View.Now - PlantedAt >= Settings.Easy.PlantTime))
	{
		RootedUntil = View.Self.bAirborne ? 0.0 : View.Now + Settings.Easy.FollowThrough;
		LetFly(View);
		return;
	}
	// Power only comes from holding the button. Otherwise a tap would get most of it for nothing, out of the wind-up.
	Intent.bStrikeHeld = true;
	Intent.bStrikeWaits = !bHeld;
	Intent.bSprint = false;
	Intent.Move = bThere ? FVector2D::ZeroVector : WayToMeet(View);
	Intent.bCloseControl = bThere;
}

TOptional<FSmashPlan> FThumbPlay::FindSmash(const FBrainView& View, const UJustFootballSettings& Settings)
{
	constexpr double Slice = 1.0 / 30.0;
	constexpr double Horizon = 1.6;

	/** Ball heights worth leaping for, and the best ones to volley and to hit overhead. */
	constexpr double Lowest = 105.0;
	constexpr double Highest = 235.0;
	constexpr double VolleyHeight = 165.0;
	constexpr double OverheadHeight = 215.0;

	/** The ball can be this far to the side and still be hit well. */
	constexpr double Stretch = 60.0;
	constexpr double TurnTime = 0.45;
	constexpr double BackwardPace = 250.0;

	const bool bRolling = View.Ball.Position.Z < Lowest * 0.5 && View.Ball.Velocity.Z < 250.0;
	if (bRolling || View.Ball.bIced)
	{
		return {};
	}

	const double Size = View.Self.Size;
	const double Charge = Settings.Easy.StrikeCharge.FillTime;
	const double Soonest = View.Self.bAirborne ? 0.05 : LeapTime;

	TOptional<FSmashPlan> Best;
	double BestCost = TNumericLimits<double>::Max();
	FBallState Ball = View.Ball;
	for (double Time = 0.0; Time < Horizon; Time += Slice)
	{
		const double Height = Ball.Position.Z;
		const double Run = FMath::Max(0.0, FVector::Dist2D(View.Self.Feet, Ball.Position) - Stretch * Size);
		if (Time >= Soonest && Height > Lowest * Size && Height < Highest * Size && Run < RunIn(Time, Charge) * View.Self.Speed)
		{
			const bool bOverhead = !View.Self.bAirborne && Time > TurnTime && Run < BackwardPace * Time;

			// Hit it sweetly, with a full swing, and soon.
			const double Cost = FMath::Abs(Height - (bOverhead ? OverheadHeight : VolleyHeight) * Size) / (100.0 * Size)
				+ FMath::Max(0.0, Charge + Slice - Time) * 1.5
				+ Time * 0.4;
			if (Cost < BestCost)
			{
				BestCost = Cost;
				Best = FSmashPlan{Ball.Position, View.Now + Time, bOverhead};
			}
		}
		BallPhysics::Advance(Ball, Slice, View.BallTuning, View.Arena);
	}
	return Best;
}

void FThumbPlay::Smash(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent)
{
	/** Further off than this and somebody else has touched it. */
	constexpr double Knocked = 60.0;
	constexpr double Contact = 0.01;

	/** A volley is hit in front of the body. An overhead kick is hit above it. */
	constexpr double Setback = 45.0;
	constexpr double Arrive = 50.0;

	double Left = Plan.At - View.Now;
	FBallState Ball = View.Ball;
	BallPhysics::Advance(Ball, FMath::Max(0.0, Left), View.BallTuning, View.Arena);
	if (FVector::Dist(Ball.Position, Plan.Point) > Knocked)
	{
		const TOptional<FSmashPlan> Again = bLeapt ? TOptional<FSmashPlan>() : FindSmash(View, Settings);
		if (!Again.IsSet())
		{
			LetFly(View);
			return;
		}
		Plan = *Again;
		Left = Plan.At - View.Now;
	}

	const FVector2D Forward = ToGoal(View, Settings);
	const FVector2D Way = FVector2D(Plan.Point - View.Self.Feet) - (Plan.bOverhead ? FVector2D::ZeroVector : Forward * Setback * View.Self.Size);
	Intent.Move = Around(View, Way.GetSafeNormal()) * FMath::Min(1.0, Way.Size() / Arrive);
	Intent.bSprint = Way.Size() > ChargingPace * Left;
	if (Left <= Contact)
	{
		LetFly(View);
		return;
	}

	const FChargeTuning& Charge = Settings.Easy.StrikeCharge;
	Intent.bStrikeHeld = Left < Charge.FillTime + Charge.PerfectWindow * 0.5;
	if (View.Self.bAirborne)
	{
		return;
	}
	if (!bLeapt && Left < LeapTime)
	{
		// Letting go of the button next frame is what leaves the ground.
		Intent.bJumpHeld = true;
		bLeapt = true;
	}
	if (Plan.bOverhead)
	{
		constexpr double Behind = 400.0;

		Intent.bCloseControl = true;
		Intent.AimPoint = View.Self.Feet - FVector(Forward, 0.0) * Behind;
	}
}

void FThumbPlay::Tackle(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent)
{
	/** How close to be before going to ground, and how long to chase after a tap. */
	constexpr double Range = 290.0;
	constexpr double Patience = 0.6;
	constexpr double LookAhead = 0.15;

	if (bHeld)
	{
		HeldAt = View.Now;
	}
	const bool bCanLunge = CanLunge(View.Self, Settings);
	if (View.HasBall() || View.Now - HeldAt > Patience)
	{
		Stop();
		return;
	}

	// A thumb that stays down waits for a way in that does not go through anybody.
	const bool bWait = bHeld && View.IsShielded();
	if (bCanLunge && !View.Ball.bIced && !bWait && GapToBall(View) < Range * View.Self.Size)
	{
		Intent.bLungeHeld = true;
		Stop();
		return;
	}
	Intent.Move = Around(View, FVector2D(View.Ball.Position + View.Ball.Velocity * LookAhead - View.Self.Feet).GetSafeNormal());
	Intent.bSprint = true;
}

void FThumbPlay::Save(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent)
{
	constexpr double Slice = 1.0 / 60.0;
	constexpr double Horizon = 1.2;

	/** Any earlier and they are on the floor before the ball arrives. */
	constexpr double DiveTime = 0.42;
	constexpr double InTheWay = 20.0;

	/** Where to wait for it, and how long to wait after a tap. */
	constexpr double OffTheLine = 170.0;
	constexpr double Patience = 0.4;

	if (bHeld || IsShotBrewing(View, Settings))
	{
		HeldAt = View.Now;
	}
	if (!IsShotComing(View))
	{
		if (!IsTheirs(View) || View.Now - HeldAt > Patience)
		{
			Stop();
			return;
		}
		constexpr double Arrive = 60.0;
		const FVector Goal = OwnGoal(View, Settings);
		const FVector2D Way(Goal + (View.Ball.Position - Goal).GetSafeNormal2D() * OffTheLine - View.Self.Feet);
		Intent.Move = Way.GetSafeNormal() * FMath::Min(1.0, Way.Size() / Arrive);
		Intent.bSprint = true;
		return;
	}

	const double Attack = Football::AttackSign(View.Team);
	FBallState Ball = View.Ball;
	double PassTime = 0.0;
	while (PassTime < Horizon && (Ball.Position.X - View.Self.Feet.X) * Attack > 0.0)
	{
		BallPhysics::Advance(Ball, Slice, View.BallTuning, View.Arena);
		PassTime += Slice;
	}

	const double Across = Ball.Position.Y - View.Self.Feet.Y;
	Intent.Move = FVector2D(0.0, FMath::Abs(Across) > InTheWay ? FMath::Sign(Across) : 0.0);
	Intent.bSprint = true;
	if (PassTime < DiveTime && CanLunge(View.Self, Settings))
	{
		Intent.bLungeHeld = true;
		Stop();
	}
}

ESkill FThumbPlay::PickTrick(const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings) const
{
	/** Close enough to pull the ball away from, and in front rather than chasing. As the cosine of the angle off the goal. */
	constexpr double FaceToFace = 300.0;
	constexpr double InFront = -0.2;
	constexpr double PullingBack = -0.5;
	constexpr ESkill WaysPast[] = {ESkill::StepOver, ESkill::Roulette, ESkill::Elastico};

	if (Doing == EThumbMove::Shoot)
	{
		return ESkill::FakeShot;
	}
	const FVector2D Forward = ToGoal(View, Settings);
	const FVector2D Gap(View.Rival.Feet - View.Self.Feet);
	const bool bFacingThem = Gap.Size() < FaceToFace && FVector2D::DotProduct(Gap.GetSafeNormal(), Forward) > InFront;
	if (bFacingThem && FVector2D::DotProduct(Stick, Forward) < PullingBack)
	{
		return ESkill::DragBack;
	}
	return WaysPast[TimesPast % UE_ARRAY_COUNT(WaysPast)];
}

FVector FThumbPlay::PickFlick(const FBrainView& View, const UJustFootballSettings& Settings)
{
	constexpr double RivalRange = 450.0;
	constexpr double RivalWidth = 170.0;
	constexpr double Beyond = 240.0;
	constexpr double InFront = 110.0;
	constexpr double RunOn = 0.6;
	constexpr double Margin = 120.0;

	const FVector Forward(ToGoal(View, Settings), 0.0);
	const FVector Gap = View.Rival.Feet - View.Self.Feet;
	const double Ahead = FVector::DotProduct(Gap, Forward);
	const bool bInTheWay = Ahead > 0.0 && Ahead < RivalRange && (Gap * Flat - Forward * Ahead).Size() < RivalWidth;

	const FVector At = bInTheWay
		? View.Rival.Feet + Forward * Beyond
		: View.Ball.Position + Forward * (InFront + FMath::Max(0.0, FVector::DotProduct(View.Self.Velocity, Forward)) * RunOn);
	const double Length = View.Arena.HalfLength - Margin;
	const double Width = View.Arena.HalfWidth - Margin;
	return FVector(FMath::Clamp(At.X, -Length, Length), FMath::Clamp(At.Y, -Width, Width), 0.0);
}

void FThumbPlay::Trick(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent)
{
	/** Longer than any of the tricks, so that the ball is lifted out of the end of one. */
	constexpr double HoldToLift = 0.65;

	/** How long to keep one ready for a ball that is still on its way. */
	constexpr double Patience = 0.9;

	if (!bAsked && !View.Self.bDribbling)
	{
		if (!Claim.IsMine() || View.Now - HeldAt > Patience)
		{
			Stop();
			return;
		}
		if (!Intent.Move.IsNearlyZero())
		{
			TrickWay = Intent.Move.GetSafeNormal();
		}
		Intent.Move = WayToMeet(View);
	}
	else if (!bAsked)
	{
		// As soon as they have it, as they are nearly always after the trick itself.
		bAsked = true;
		HeldAt = View.Now;
		Intent.Skill = Tricking;
		Intent.Move = TrickWay;
	}
	else if (Tricking == ESkill::Flick)
	{
		// It leaves as its button is let go.
		LetFly(View);
	}
	else if (!bHeld || Tricking == ESkill::FakeShot || !View.HasBall())
	{
		Stop();
	}
	else if (View.Now - HeldAt >= HoldToLift)
	{
		Tricking = ESkill::Flick;
		TrickAim = PickFlick(View, Settings);
		Intent.Skill = Tricking;
		Intent.AimPoint = TrickAim;
	}
}

void FThumbPlay::Jump(bool bHeld, FFootballerIntent& Intent)
{
	Intent.bJumpHeld = bHeld;
	if (!bHeld)
	{
		Stop();
	}
}

const FBrainPlayer& FThumbPlay::FindKeeper(const FBrainView& View)
{
	// Whoever is nearest to the middle of the goal, as seen from the ball.
	const FBrainPlayer* Keeper = &View.Rival;
	if (!View.OtherRivals.IsEmpty())
	{
		const FVector Goal(Football::AttackSign(View.Team) * View.Arena.HalfLength, 0.0, 0.0);
		const FVector& Ball = View.Ball.Position;
		double Least = TNumericLimits<double>::Max();
		for (const FBrainPlayer* Each : View.GetRivals())
		{
			const double Off = FMath::PointDistToSegment(Each->Feet * Flat, Ball * Flat, Goal);
			if (Off < Least)
			{
				Least = Off;
				Keeper = Each;
			}
		}
	}
	return *Keeper;
}

FVector FThumbPlay::FollowStick(const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings)
{
	/** The spread goes on this far past the corners: a little too much is the post, and more is a near miss. Then it eases into going exactly where they point. */
	constexpr double Overshoot = 1.5;
	constexpr double Exact = 120.0;

	const FArenaTuning& Arena = View.Arena;
	const double Attack = Football::AttackSign(View.Team);
	const FVector2D Goal(Attack * Arena.HalfLength, 0.0);
	if (Stick.IsNearlyZero())
	{
		return FVector(Goal, LowShot);
	}
	const FVector2D Ball(View.Ball.Position);
	const FVector2D Forward = (Goal - Ball).GetSafeNormal();
	const double Angle = TurnTo(Forward, Stick);
	const double Spread = Settings.Touchscreen.CornerAngle;
	const FVector2D Across(Goal.X, Attack * FMath::Clamp(Angle / Spread, -Overshoot, Overshoot) * (Arena.GoalHalfWidth - Corner));
	if (FMath::Abs(Angle) <= Spread * Overshoot)
	{
		return FVector(Across, LowShot);
	}

	// Out to whichever wall is that way.
	const double Share = FMath::GetMappedRangeValueClamped(FVector2D(Spread * Overshoot, Exact), FVector2D(0.0, 1.0), FMath::Abs(Angle));
	const FVector2D Way = Forward.GetRotated(FMath::Lerp(TurnTo(Forward, Across - Ball), Angle, Share));
	const double ToEnd = (Arena.HalfLength - Ball.X * FMath::Sign(Way.X)) / FMath::Max(UE_KINDA_SMALL_NUMBER, FMath::Abs(Way.X));
	const double ToSide = (Arena.HalfWidth - Ball.Y * FMath::Sign(Way.Y)) / FMath::Max(UE_KINDA_SMALL_NUMBER, FMath::Abs(Way.Y));
	return FVector(Ball + Way * FMath::Min(ToEnd, ToSide), LowShot);
}

void FThumbPlay::Aim(const FBrainView& View, const FThumbReading& Thumbs, const FVector2D& Stick, const UJustFootballSettings& Settings)
{
	constexpr double Undecided = 40.0;
	constexpr double BluntEdge = 0.25;
	constexpr double HighShot = 185.0;
	constexpr double BodyWidth = 90.0;

	const FArenaTuning& Arena = View.Arena;
	const double Attack = Football::AttackSign(View.Team);
	const double GoalLine = Attack * Arena.HalfLength;
	if (Doing != EThumbMove::Shoot && Doing != EThumbMove::Smash)
	{
		Swipe = FVector2D::ZeroVector;
	}
	else if (Thumbs.Holds(EThumbButton::Main))
	{
		Swipe = Thumbs.Swipe;
	}

	// Where the rival is standing, as seen from the ball.
	const FBrainPlayer& Keeper = FindKeeper(View);
	const FVector& Ball = View.Ball.Position;
	const double Depth = (Keeper.Feet.X - Ball.X) * Attack;
	const bool bBetween = Depth > 0.0;
	const double Blocked = bBetween
		? Ball.Y + (Keeper.Feet.Y - Ball.Y) * FMath::Abs(GoalLine - Ball.X) / FMath::Max(1.0, Depth)
		: Ball.Y;
	if (FMath::Abs(Blocked) > Undecided)
	{
		Side = -FMath::Sign(Blocked);
	}

	const double Range = FVector::Dist2D(Ball, FVector(GoalLine, 0.0, 0.0));
	const double Edge = FMath::GetMappedRangeValueClamped(FVector2D(Settings.Easy.SharpRange, Settings.Easy.BluntRange), FVector2D(1.0, BluntEdge), Range);
	AimAt = FVector(GoalLine, Side * (Arena.GoalHalfWidth - Corner) * Edge, LowShot);
	if (Doing == EThumbMove::Shoot)
	{
		AimAt = FollowStick(View, Stick, Settings);
	}
	else if (Doing == EThumbMove::Smash)
	{
		/** Degrees round from where they were running, and then from the goal, before the stick means anything. */
		constexpr double Turned = 25.0;
		constexpr double ToOneSide = 15.0;
		constexpr double Behind = 130.0;

		bPointing |= Stick.IsNearlyZero() || RunningWay.IsNearlyZero() || FMath::Abs(TurnTo(RunningWay, Stick)) > Turned;
		const double Angle = TurnTo(FVector2D(FVector(GoalLine, 0.0, 0.0) - Ball), Stick);
		if (bPointing && !Stick.IsNearlyZero() && FMath::Abs(Angle) > ToOneSide && FMath::Abs(Angle) < Behind)
		{
			AimAt.Y = Attack * FMath::Sign(Angle) * (Arena.GoalHalfWidth - Corner);
		}
	}
	if (Doing != EThumbMove::Shoot && bBetween && FMath::PointDistToSegment(Keeper.Feet * Flat, Ball * Flat, AimAt * Flat) < BodyWidth * Keeper.Size)
	{
		// Along the ground, getting it past them is what the stick and the swipe are for.
		AimAt.Z = HighShot;
	}
	if (Swipe.Y != 0.0)
	{
		constexpr double Lowest = 25.0;
		constexpr double UnderBar = 45.0;

		AimAt.Z = FMath::Lerp(AimAt.Z, Swipe.Y > 0.0 ? Arena.GoalHeight - UnderBar : Lowest, FMath::Abs(Swipe.Y));
	}
}

FVector2D FThumbPlay::Steer(const FBrainView& View, const FVector2D& Move, const UJustFootballSettings& Settings)
{
	constexpr double PowerUpRange = 450.0;
	constexpr double BallRange = 700.0;
	constexpr double HighBall = 130.0;
	constexpr double LookAhead = 0.5;

	/** Within about 35 degrees. */
	constexpr double NearlyPointing = 0.82;

	const FVector2D Way = Move.GetSafeNormal();
	const auto Bend = [&View, &Way, &Settings](const FVector& To, double Range) -> TOptional<FVector2D>
	{
		const FVector2D There(To - View.Self.Feet);
		const FVector2D Direction = There.GetSafeNormal();
		if (There.Size() > Range || FVector2D::DotProduct(Way, Direction) < NearlyPointing)
		{
			return {};
		}
		return FMath::Lerp(Way, Direction, static_cast<double>(Settings.Easy.SteerHelp)).GetSafeNormal();
	};

	TOptional<FVector2D> Bent;
	if (View.PowerUp.IsSet())
	{
		Bent = Bend(*View.PowerUp, PowerUpRange);
	}
	if (!Bent.IsSet() && !View.HasBall() && !View.GetMateOnBall() && View.Ball.Position.Z < HighBall)
	{
		const double Time = FMath::Min(LookAhead, GapToBall(View) / SprintPace);
		Bent = Bend(View.Ball.Position + View.Ball.Velocity * Time, BallRange);
	}
	return Bent.Get(Way) * Move.Size();
}
