#pragma once

#include "CoreMinimal.h"
#include "Ball/BallPhysics.h"
#include "Core/FootballTypes.h"
#include "GameFramework/Character.h"
#include "Player/ChargeMeter.h"
#include "Player/TouchSolver.h"
#include "Footballer.generated.h"

class AMatchBall;
class UFootballerAvatar;
enum class EAvatarAction : uint8;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnSuperJump, AFootballer*);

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

	void Setup(EFootballTeam InTeam, AMatchBall* InBall);
	void SetRival(AFootballer* InRival) { Rival = InRival; }
	void SetIntent(const FFootballerIntent& NewIntent) { Intent = NewIntent; }
	void SetStyleChain(int32 Value) { StyleChain = Value; }

	/** Frozen players ignore their controls. */
	void SetFrozen(bool bInFrozen);
	void ResetAt(const FVector& Location, const FRotator& Rotation);

	/** Knocked off balance: slow and unable to act for a moment. */
	void Stumble();
	void Celebrate(bool bWon);

	virtual void Tick(float DeltaTime) override;

	EFootballTeam GetTeam() const { return Team; }
	const FFootballerIntent& GetIntent() const { return Intent; }
	FVector GetFeet() const;
	FBallBody GetBallBody() const;
	bool IsDribbling() const { return bDribbling; }

	/** True while lunging, recovering or stumbling. */
	bool IsBusy() const { return Lunge != ELunge::None || StumbleLeft > 0.0; }
	bool IsAirborne() const;

	/** Unset when nothing is charging. */
	TOptional<FChargeReading> GetStrikeCharge() const;
	TOptional<FChargeReading> GetJumpCharge() const;
	double GetStamina() const { return Stamina; }
	const UFootballerAvatar* GetAvatar() const { return Avatar; }

	FOnSuperJump OnSuperJump;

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

	void TickStamina(double DeltaTime);
	void TickMovement(double DeltaTime);
	void TickJump(double DeltaTime);
	void TickSwing(double DeltaTime);
	void TickLunge(double DeltaTime);
	void TickDribble(double DeltaTime);
	void TickAvatar(double DeltaTime);

	/** Acts out a move with whichever foot is nearer the ball. */
	void ActOut(EAvatarAction Action);
	double StrikingFoot() const;
	bool HasBackToAim() const;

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
