#pragma once

#include "CoreMinimal.h"
#include "Ball/BallPhysics.h"
#include "GameFramework/Actor.h"
#include "Match/PowerUps.h"
#include "Online/PastMoments.h"
#include "Player/TouchSolver.h"
#include "MatchBall.generated.h"

class AFootballer;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
struct FBallSnapshot;

/** Something a player did to the ball. */
struct FBallTouch
{
	AFootballer* Player = nullptr;
	ETouchKind Kind = ETouchKind::Body;
	bool bPerfect = false;
	bool bScramble = false;
	FStyleMoves Moves;

	/** Kicks and tackles are deliberate. Dribbling and being hit by the ball are not. */
	bool bDeliberate = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBallTouched, const FBallTouch&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBallBounced, const FBallStep&);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnBallNutmeg, AFootballer* /*Attacker*/, AFootballer* /*Victim*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnBallBlasted, AFootballer* /*Attacker*/, AFootballer* /*Victim*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBallInGoal, EFootballTeam /*Scorer*/);

/**
 * The ball. It runs its own simulation instead of Chaos, so shots can be solved to land
 * on the cursor and the AI can look ahead with exactly the same maths.
 */
UCLASS()
class FOOTBALLGAME_API AMatchBall : public AActor
{
	GENERATED_BODY()

public:
	AMatchBall();

	virtual void Tick(float DeltaTime) override;

	void AddPlayer(AFootballer* Player);
	void RemovePlayer(AFootballer* Player);

	/** Everybody on the pitch with it. */
	const TArray<TWeakObjectPtr<AFootballer>>& GetPlayers() const { return Players; }

	/** The pitch it is on. Anything that looks ahead or needs to know where the walls are has to use this, not the settings. */
	void SetArena(const FArenaTuning& NewArena) { Arena = NewArena; }
	const FArenaTuning& GetArena() const { return Arena; }

	/** Puts the ball down, dead, with nobody in possession. */
	void PlaceAt(const FVector& Location);

	/** A deliberate touch: the ball leaves with the solved velocity and spin. For is who it was played to, if anybody. */
	void Strike(AFootballer* Player, const FTouchResult& Touch, AFootballer* For = nullptr);

	/** Gently herds the ball toward Goal at up to Grip cm/s^2. The higher Rate is, the harder it hurries when it is a way off. */
	void Dribble(AFootballer* Player, const FVector& Goal, double Grip, double DeltaTime, double Rate = 9.0);

	/** Draws the ball toward a point, for a player with a magnet. */
	void Attract(const FVector& Point, double Pull, double TopSpeed, double DeltaTime);

	FBallSnapshot Report() const;

	/** For the joiner: takes on what the host says the ball is doing, Lead seconds after the snapshot. Drawn gliding there. */
	void Adopt(const FBallSnapshot& Snapshot, const FBallState& Now, double Lead);

	/** Moves the ball a little without anybody touching it. */
	void Nudge(const FVector& By);

	/** A ball that freezes loses all its pace, and drops when it thaws. */
	void SetPowers(const FBallPowers& NewPowers);

	/** Stuck in a block of ice, where nobody can play it. */
	bool IsIced() const { return State.bIced; }

	/** Lets the ball go through somebody. They cannot touch it again until it is clear of them. */
	void SlipPast(AFootballer* Player);

	/** How the ball behaves right now. Anything that looks ahead has to use this, not the settings. */
	const FBallTuning& GetTuning() const { return Tuning; }

	/** How much bigger than usual the ball's radius is, in cm. */
	double GetSwell() const;

	const FBallState& GetState() const { return State; }
	AFootballer* GetLastToucher() const { return LastToucher.Get(); }

	/** Who a pass is on its way to. Nobody once anybody has touched it, or if it has clearly gone astray. */
	AFootballer* GetMeantFor() const;

	/** Seconds since the last deliberate touch. */
	double GetTimeSinceKick() const { return TimeSinceKick; }

	bool HasLanding() const { return bHasLanding; }
	const FVector& GetLanding() const { return Landing; }
	double GetLandingTime() const { return LandingTime; }

	/** Recent positions, newest last. */
	const TArray<FVector>& GetTrail() const { return Trail; }

	FOnBallTouched OnTouched;
	FOnBallBounced OnBounced;
	FOnBallNutmeg OnNutmeg;
	FOnBallBlasted OnBlasted;
	FOnBallInGoal OnGoal;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void TickPowers(double DeltaTime);
	void CollideWithPlayers();
	void PaintPatches(bool bRainbow);
	void UpdateLook(double DeltaTime);
	AFootballer* FindPlayer(int32 Seat) const;

	UPROPERTY(VisibleAnywhere, Category = "Ball")
	TObjectPtr<USceneComponent> Pivot;

	UPROPERTY(VisibleAnywhere, Category = "Ball")
	TObjectPtr<UStaticMeshComponent> Skin;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Patches;

	TArray<TWeakObjectPtr<AFootballer>> Players;
	TWeakObjectPtr<AFootballer> LastToucher;
	TWeakObjectPtr<AFootballer> MeantFor;

	/** A player the ball has gone through cannot touch it again until it is clear of them. */
	TWeakObjectPtr<AFootballer> Beaten;
	double BeatenTime = 0.0;

	FArenaTuning Arena;
	FBallPowers Powers;
	FBallTuning Tuning;

	/** Eases toward the size the powers ask for. */
	double Size = 1.0;
	bool bIsRainbow = false;

	FBallState State;
	FGlide Glide;
	double TimeSinceKick = 10.0;
	bool bRushedKick = false;
	bool bWallSinceKick = false;
	bool bInGoal = false;

	bool bHasLanding = false;
	FVector Landing = FVector::ZeroVector;
	double LandingTime = 0.0;
	TArray<FVector> Trail;
};
