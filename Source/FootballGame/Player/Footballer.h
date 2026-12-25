#pragma once

#include "CoreMinimal.h"
#include "Ball/BallPhysics.h"
#include "Core/FootballTypes.h"
#include "GameFramework/Character.h"
#include "Match/PowerUps.h"
#include "Player/ChargeMeter.h"
#include "Player/TouchSolver.h"
#include "Footballer.generated.h"

class AMatchBall;
class UFootballerAvatar;
struct FAppearance;
enum class EAvatarAction : uint8;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnSuperJump, AFootballer*);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnTrampled, AFootballer* /*Trampler*/, AFootballer* /*Victim*/);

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

	void Setup(EFootballTeam InTeam, AMatchBall* InBall, const FAppearance& Look);
	void SetRival(AFootballer* InRival) { Rival = InRival; }
	void SetIntent(const FFootballerIntent& NewIntent) { Intent = NewIntent; }
	void SetStyleChain(int32 Value) { StyleChain = Value; }
	void SetPowers(const FPlayerPowers& NewPowers);

	/** Kinder handling, for somebody playing with their thumbs. */
	void SetEasy(bool bInEasy) { bEasy = bInEasy; }

	/** Frozen players ignore their controls. */
	void SetFrozen(bool bInFrozen);
	void ResetAt(const FVector& Location, const FRotator& Rotation);

	/** Knocked off balance: slow and unable to act for a moment. */
	void Stumble();

	/** Sent flying. False if they are encased in ice or have only just got up. */
	bool KnockDown(const FVector& Launch);
	void Celebrate(bool bWon);

	virtual void Tick(float DeltaTime) override;

	EFootballTeam GetTeam() const { return Team; }
	const FFootballerIntent& GetIntent() const { return Intent; }
	FVector GetFeet() const;
	FBallBody GetBallBody() const;
	bool IsDribbling() const { return bDribbling; }

	/** True while lunging, recovering, stumbling or frozen solid. */
	bool IsBusy() const { return Lunge != ELunge::None || StumbleLeft > 0.0 || Powers.bIced; }
	bool IsAirborne() const;

	/** Unset when nothing is charging. */
	TOptional<FChargeReading> GetStrikeCharge() const;
	TOptional<FChargeReading> GetJumpCharge() const;
	double GetStamina() const { return Stamina; }
	UFootballerAvatar* GetAvatar() const { return Avatar; }

	const FPlayerPowers& GetPowers() const { return Powers; }

	/** How big they are right now. 1 is normal. */
	double GetSize() const { return Size; }

	/** The ball is on its way to their magnet. */
	bool IsPullingBall() const { return bPullingBall; }

	FOnSuperJump OnSuperJump;
	FOnTrampled OnTrampled;

private:
	enum class ELunge : uint8
	{
		None,
		Slide,
		Dive
	};

	/** A released strike or flick, looking for the ball for a few frames. */
	struct FSwing
	{
		FChargeReading Charge;
		double TimeLeft = 0.0;
		bool bFlick = false;
	};

	bool CanAct() const { return !bFrozen && !IsBusy(); }
	const FChargeTuning& GetStrikeTuning() const;

	void TickPowers(double DeltaTime);
	void TickStamina(double DeltaTime);
	void TickMovement(double DeltaTime);
	void TickJump(double DeltaTime);
	void TickSwing(double DeltaTime);
	void TickLunge(double DeltaTime);
	void TickMagnet(double DeltaTime);
	void TickDribble(double DeltaTime);
	void TickTrample();
	void TickAvatar(double DeltaTime);

	/** Acts out a move with whichever foot is nearer the ball. */
	void ActOut(EAvatarAction Action);
	double StrikingFoot() const;
	bool HasBackToAim() const;

	/** Lets go of every button and drops whatever they were in the middle of. */
	void DropEverything();

	/** Which way they run: where they want to go, unless they are dizzy. */
	FVector2D GetHeading() const { return Powers.bDizzy ? -Intent.Move : Intent.Move; }

	/** Adds to Held while the button is down. Returns the reading on the frame it is released. */
	TOptional<FChargeReading> TickCharge(bool bButton, double DeltaTime, double& Held, const FChargeTuning& Tuning) const;

	bool IsBallInReach() const;
	bool IsBallShielded() const;
	void PlayBall(const FSwing& Swing);

	void StartLunge();
	FVector FindLungePoint(double Speed, double Duration) const;
	void PlayLungeTouch();

	UPROPERTY(VisibleAnywhere, Category = "Football")
	TObjectPtr<UFootballerAvatar> Avatar;

	UPROPERTY()
	TObjectPtr<AMatchBall> Ball;

	TWeakObjectPtr<AFootballer> Rival;
	EFootballTeam Team = EFootballTeam::Home;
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
	bool bPullingBall = false;

	double Stamina = 100.0;
	bool bWinded = false;
	bool bSprinting = false;

	double StrikeHeld = 0.0;
	double FlickHeld = 0.0;
	double JumpHeld = 0.0;
	TOptional<FSwing> Swing;

	ELunge Lunge = ELunge::None;
	FVector LungeDirection = FVector::ForwardVector;
	double LungeTime = 0.0;
	double LungeRecovery = 0.0;
	bool bLungeTouched = false;
	bool bLungeWasHeld = false;

	double StumbleLeft = 0.0;
	bool bDribbling = false;

	/** The foot carrying the ball: DribbleFoot::Left or DribbleFoot::Right. */
	double Foot = 1.0;
};
