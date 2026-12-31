#pragma once

#include "CoreMinimal.h"
#include "Ball/BallPhysics.h"
#include "Core/FootballTypes.h"
#include "GameFramework/Character.h"
#include "Match/PowerUps.h"
#include "Online/PastMoments.h"
#include "Player/ChargeMeter.h"
#include "Player/SkillMoves.h"
#include "Player/Tackling.h"
#include "Player/TouchSolver.h"
#include "Footballer.generated.h"

class AMatchBall;
class UFootballerAvatar;
struct FAppearance;
struct FControlFrame;
struct FFootballerSnapshot;
enum class EAvatarAction : uint8;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnSuperJump, AFootballer*);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnTrampled, AFootballer* /*Trampler*/, AFootballer* /*Victim*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnFooled, AFootballer* /*Attacker*/, AFootballer* /*Victim*/, ESkill /*Skill*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnSkill, AFootballer*);

/**
 * A player on the pitch. Does whatever its FFootballerIntent asks, whether that came from a
 * keyboard and mouse or from the AI.
 */
UCLASS()
class FOOTBALLGAME_API AFootballer : public ACharacter
{
	GENERATED_BODY()

public:
	explicit AFootballer(const FObjectInitializer& ObjectInitializer);

	void Setup(int32 InSeat, AMatchBall* InBall, const FAppearance& Look);
	void SetIntent(const FFootballerIntent& NewIntent) { Intent = NewIntent; }
	void SetStyleChain(int32 Value) { StyleChain = Value; }
	void SetPowers(const FPlayerPowers& NewPowers);

	/** Kinder handling, for somebody playing with their thumbs. */
	void SetEasy(bool bInEasy) { bEasy = bInEasy; }
	bool IsEasy() const { return bEasy; }

	/** Frozen players ignore their controls. */
	void SetFrozen(bool bInFrozen);
	void ResetAt(const FVector& Location, const FRotator& Rotation);

	/** Knocked off balance: slow and unable to act for a moment. */
	void Stumble() { Stumble(Stats.StumbleTime); }

	/** Momentum is a pace that carries them on meanwhile, whatever they want. */
	void Stumble(double Seconds, const FVector& Momentum = FVector::ZeroVector);

	/** Sent flying. False if they are encased in ice or have only just got up. */
	bool KnockDown(const FVector& Launch);

	/**
	 * Sent the wrong way by a trick, and off balance for a moment. False if they are not having it: they are
	 * standing their ground, or have fallen for that one too recently.
	 */
	bool FallFor(ESkill Skill);

	/** Holding still or in close control, and so hard to fool. */
	bool IsStandingFirm() const;
	void Celebrate(bool bWon);

	/** Turns their head to Point, or back to the ball if it is unset. */
	void LookAt(const TOptional<FVector>& Point) { LookingAt = Point; }

	/** How long each button has been held so far. */
	void NoteHeld(FControlFrame& Frame) const;

	/** For the host: does what somebody on another computer did. */
	void Obey(const FControlFrame& Frame);
	FFootballerSnapshot Report() const;

	/** A puppet just shows what a player on the host is doing. For everybody on the joiner's computer but themselves. */
	void SetPuppet(bool bInPuppet);

	/** What the puppet should look like, Lead seconds after the snapshot. */
	void Mirror(const FFootballerSnapshot& Snapshot, double Lead);

	/** For the joiner's own player: is knocked over if the host says so, and gets up from a slide when it says. Nothing on this side decides that. */
	void TakeBlows(const FFootballerSnapshot& Snapshot);

	/** Moves them a little, stopping at walls. */
	void Nudge(const FVector& By) { AddActorWorldOffset(By, true); }

	virtual void Tick(float DeltaTime) override;

	int32 GetSeat() const { return Seat; }
	EFootballTeam GetTeam() const { return Football::TeamOf(Seat); }
	bool IsMateOf(const AFootballer& Other) const { return &Other != this && Other.GetTeam() == GetTeam(); }

	/** Who a pass goes to: the teammate nearest the way they are aiming. Null for somebody on their own. */
	AFootballer* FindReceiver() const;

	/** What they could do about a pass, whether they are expecting it or not. */
	FRunner AsRunner(bool bExpectsIt) const;

	/** Somewhere to pass to with no teammate about, for the tutorial. */
	void SetPassSpot(const TOptional<FVector>& Spot) { PassSpot = Spot; }
	const TOptional<FVector>& GetPassSpot() const { return PassSpot; }

	void SetDrill(EDrill InDrill) { Drill = InDrill; }
	EDrill GetDrill() const { return Drill; }

	/** There is somebody, or somewhere, to pass to. */
	bool CanPass() const { return PassSpot.IsSet() || FindReceiver(); }

	/** The teammate who has the ball at their feet, if one of them does. */
	AFootballer* GetMateOnBall() const;

	/** Asking for the ball. */
	bool IsCalling() const { return CallLeft > 0.0; }
	const FFootballerIntent& GetIntent() const { return Intent; }
	FVector GetFeet() const;
	FBallBody GetBallBody() const;
	bool IsDribbling() const { return bDribbling; }

	/** In the middle of a trick, when nobody else can get a foot to the ball. */
	bool IsBallSafe() const;

	/** ESkill::None unless they are doing one on the ground. */
	ESkill GetSkill() const { return Trick.IsSet() ? Trick->Move.Skill : ESkill::None; }

	/** True while lunging, recovering, stumbling or frozen solid. */
	bool IsBusy() const { return Lunge != ELunge::None || StumbleLeft > 0.0 || Powers.bIced; }
	bool IsAirborne() const;

	/** Slide tackling, or getting up again afterwards. */
	bool IsSliding() const { return Lunge == ELunge::Slide; }

	/** Unset when nothing is charging. */
	TOptional<FChargeReading> GetStrikeCharge() const;
	TOptional<FChargeReading> GetJumpCharge() const;

	/** Where the ball would go if the strike they are holding were let go now, a point every Gap of the way, up to the first thing it hits. */
	TArray<FVector> ForeseeStrike(double Gap) const;
	double GetStamina() const { return Stamina; }
	UFootballerAvatar* GetAvatar() const { return Avatar; }

	const FPlayerPowers& GetPowers() const { return Powers; }

	/** How big they are right now. 1 is normal. */
	double GetSize() const { return Size; }

	/** The ball is on its way to their magnet. */
	bool IsPullingBall() const { return bPullingBall; }

	FOnSuperJump OnSuperJump;
	FOnTrampled OnTrampled;
	FOnFooled OnFooled;

	/** They have started a trick on the ground. Puppets say so as well. */
	FOnSkill OnSkill;

	/** They have played a pass, rather than a shot. */
	FOnSkill OnPass;

private:
	enum class ELunge : uint8
	{
		None,
		Slide,
		Dive
	};

	enum class EKick : uint8
	{
		Strike,
		Flick,
		Pass
	};

	/** A released strike, flick or pass, looking for the ball for a few frames. */
	struct FSwing
	{
		FChargeReading Charge;
		double TimeLeft = 0.0;
		EKick Kick = EKick::Strike;
	};

	/** Carried along by a pace that fades away evenly, and how far they have got with it. */
	struct FCoast
	{
		FVector Velocity = FVector::ZeroVector;
		double Length = 0.0;
		double Time = 0.0;

		/** How fast they reel to one side and back again on the way. */
		double Reel = 0.0;
	};

	/** A trick on the ground, and how far they have got with it. */
	struct FTrick
	{
		FSkillMove Move;
		double Time = 0.0;

		/** Straight out of another one, so the ball never comes free in between. */
		bool bFollowsOn = false;

		/** Whoever they are taking on. */
		TWeakObjectPtr<AFootballer> Marker;

		/** The rival was not behind them as it began, and so could see it. By the time it turns they may be level. */
		bool bWatched = false;

		/** The ball has gone the other way, so whoever was going to fall for it has. */
		bool bTurned = false;
	};

	bool CanAct() const { return !bFrozen && !IsBusy(); }

	/** The nearest of everybody else on the pitch who Fits. Null if nobody does. */
	AFootballer* FindOther(TFunctionRef<bool(const AFootballer&)> Fits) const;
	AFootballer* FindNearestRival() const;

	/** Whoever else has the ball at their feet. */
	AFootballer* FindCarrier() const;

	const FChargeTuning& GetStrikeTuning() const;

	void TickPowers(double DeltaTime);
	void TickStamina(double DeltaTime);
	void TickMovement(double DeltaTime);

	/** False if nothing is carrying them along. */
	bool TickCoast(double DeltaTime);
	void TickJump(double DeltaTime);
	void TickSkill(double DeltaTime);
	void TickPass(double DeltaTime);
	void TickRobbed();
	void TickSwing(double DeltaTime);
	void TickLunge(double DeltaTime);
	void TickMagnet(double DeltaTime);
	void TickDribble(double DeltaTime);
	void TickTrample();
	void TickAvatar(double DeltaTime);
	void TickPuppet(double DeltaTime);

	/** Acts out a move with whichever foot is nearer the ball. */
	void ActOut(EAvatarAction Action) { ActOut(Action, StrikingFoot()); }
	void ActOut(EAvatarAction Action, double WithFoot);
	double StrikingFoot() const;
	bool HasBackToAim() const;

	/** Lets go of every button and drops whatever they were in the middle of. */
	void DropEverything();

	/** Which way they run: where they want to go, unless they are dizzy. */
	FVector2D GetHeading() const { return Powers.bDizzy ? -Intent.Move : Intent.Move; }

	/** Adds to Held while the button is down. Returns the reading on the frame it is released. */
	TOptional<FChargeReading> TickCharge(bool bButton, double DeltaTime, double& Held, const FChargeTuning& Tuning) const;

	bool IsBallInReach() const;

	/** Up against whoever has the ball, with them between it and the slide. */
	bool IsRunningThrough() const;
	bool IsBallShielded() const;
	void PlayBall(const FSwing& Swing);

	/** How things stand as a foot gets to the ball. */
	FTouchContext Describe(const FSwing& Swing) const;
	FTouchResult SolveKick(const FSwing& Swing, const FTouchContext& Context) const;

	bool CanStart(ESkill Skill) const;
	void StartSkill(ESkill Skill);
	void EndSkill();
	void FoolRival();

	/** They can see enough of the ball to be fooled by what is done with it. */
	bool IsWatching(const AFootballer* Marker, const FVector& Front) const;

	/** The side with more room on it, or the foot the ball is on if they are in the middle of the pitch. */
	double FindOpenSide() const;

	void StartLunge();
	FVector FindLungePoint(double Speed, double Duration) const;
	void PlayLungeTouch();
	void Parry();
	void Tackle();

	/** How long the slide they are in takes from start to finish. 0 until it has got to the ball or run out. */
	double GetSlideLength() const;

	/** Lets the two of them through each other until they are apart again. Only one at a time, or nobody for none. */
	void BrushPast(AFootballer* Other);
	void StopBrushing();

	UPROPERTY(VisibleAnywhere, Category = "Football")
	TObjectPtr<UFootballerAvatar> Avatar;

	UPROPERTY()
	TObjectPtr<AMatchBall> Ball;

	int32 Seat = 0;
	FFootballerIntent Intent;
	int32 StyleChain = 0;
	bool bFrozen = false;
	bool bEasy = false;

	FPlayerPowers Powers;

	/** The player's own numbers: the settings, changed by whatever powers they have. */
	FFootballerTuning Stats;

	/** Eases toward the size the powers ask for. */
	double Size = 1.0;
	double KnockdownRespite = 0.0;

	/** When they last came out of the ice, in the world's time. */
	double ThawedAt = -100.0;
	bool bPullingBall = false;

	double Stamina = 100.0;
	bool bWinded = false;
	bool bSprinting = false;

	double StrikeHeld = 0.0;
	double FlickHeld = 0.0;
	double JumpHeld = 0.0;
	TOptional<FSwing> Swing;

	/** A fake shot uses up the button. It has to be let go before it winds up another. */
	bool bStrikeSpent = false;

	TOptional<FTrick> Trick;

	/** One that has been asked for, and how much longer it can wait for the ball. */
	ESkill SkillAsked = ESkill::None;
	ESkill SkillWaiting = ESkill::None;
	double SkillPatience = 0.0;
	double SkillRest = 0.0;

	/** When they last fell for each trick, and when one last put them off balance, in the world's time. */
	TMap<ESkill, double> Fooled;
	double FooledAt = -100.0;

	ELunge Lunge = ELunge::None;
	FVector LungeDirection = FVector::ForwardVector;
	double LungeTime = 0.0;

	/** Seconds of it before they start to get up, and then until they have. */
	double LungeActive = 0.0;
	double LungeRecovery = 0.0;
	bool bLungeTired = false;
	bool bLungeTouched = false;
	bool bLungeWasHeld = false;

	bool bPassWasHeld = false;
	double CallLeft = 0.0;

	double StumbleLeft = 0.0;
	TOptional<FCoast> Coast;
	TWeakObjectPtr<AFootballer> Brushing;
	bool bDribbling = false;

	/** A rival has just kicked it away from under them as they wound up. */
	bool bRobbed = false;

	/** Taking the pace off a pass. */
	bool bReceiving = false;

	/** The foot carrying the ball: DribbleFoot::Left or DribbleFoot::Right. */
	double Foot = 1.0;

	TOptional<FVector> LookingAt;

	/** Shows what the host says, and does nothing of its own accord. */
	bool bPuppet = false;

	/** Whether the host says that the puppet is in the middle of a trick. */
	bool bPuppetBallSafe = false;

	/** Where the puppet really is. It is drawn gliding there. */
	FVector PuppetFeet = FVector::ZeroVector;
	double PuppetYaw = 0.0;
	FGlide Glide;

	// Counted so that whoever is watching from the other computer can tell when there has been another one.
	uint8 Moves = 0;
	uint8 Blows = 0;
	EAvatarAction LastMove;
	double LastMoveFoot = 1.0;
	FVector LastLaunch = FVector::ZeroVector;
	FVector LastMomentum = FVector::ZeroVector;
	double LastStumble = 0.0;

	TOptional<FVector> PassSpot;
	EDrill Drill = EDrill::None;
};
