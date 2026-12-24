#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "Core/FootballTypes.h"
#include "CoreMinimal.h"
#include "Player/FootballerClips.h"
#include "FootballerAvatar.generated.h"

class UAnimSequence;
class UFootballerAnimInstance;

/** What the body is doing this frame, apart from one-off moves. */
struct FAvatarMotion
{
	/** Both relative to the chest: X forward, Y right, Z up. The ball is measured from the eyes. */
	FVector LocalVelocity = FVector::ZeroVector;
	FVector LocalBall = FVector::ForwardVector;

	bool bAirborne = false;
	bool bCrouched = false;

	/** Unset when not loading, otherwise 0..1. */
	TOptional<double> StrikeCharge;
	TOptional<double> JumpCharge;

	/** The foot a strike would use: DribbleFoot::Left or DribbleFoot::Right. */
	double Foot = 1.0;

	/** In the air with their back to the aim: a strike now is a bicycle kick. */
	bool bBackToAim = false;
};

/** The footballer you see. Works out which clips to play from what the player is doing. Never affects the rules. */
UCLASS(ClassGroup = (Football))
class FOOTBALLGAME_API UFootballerAvatar : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UFootballerAvatar();

	void Build(EFootballTeam Team);

	/** Acts out a move at once. None drops whatever is playing. */
	void Play(EAvatarAction NewAction, double Foot = 1.0);
	void Animate(double DeltaTime, const FAvatarMotion& Motion);

	/** Wobbles like jelly, for a sudden change of size. */
	void Jiggle() { SinceJiggle = 0.0; }

	/** Turns head over heels once, forwards or backwards. */
	void Tumble(bool bForwards);

	EAvatarAction GetAction() const { return Current.Action; }

private:
	/** A one-off move that is playing or fading out. */
	struct FMove
	{
		EAvatarAction Action = EAvatarAction::None;
		const UAnimSequence* Clip = nullptr;
		double Time = 0.0;
		double Weight = 0.0;
	};

	void Lay(FName Clip, double Time, double Weight, bool bUpperBodyOnly = false);

	/** Whole body when standing. On the run the legs keep running. */
	void LayStance(FName Clip, double Weight);

	void AddRunning(double DeltaTime, const FVector& LocalVelocity);
	void AddStances(double DeltaTime, const FAvatarMotion& Motion);
	void AddMoves(double DeltaTime);
	void TurnHead(double DeltaTime, const FVector& LocalBall);
	void MakeFaces(double DeltaTime, const FAvatarMotion& Motion);
	void Contort(double DeltaTime);

	const UAnimSequence* Find(FName Clip) const;

	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequence>> Clips;
	UPROPERTY() TObjectPtr<UFootballerAnimInstance> Pose;

	FMove Current;
	FMove Previous;

	/** 0..1 through a full stride. */
	double Stride = 0.0;
	double Clock = 0.0;
	double NextBlink = 2.0;

	double SinceJiggle = 10.0;
	double SinceTumble = 10.0;
	double TumbleSign = 1.0;

	/** 1 standing still, 0 on the move. */
	double Standing = 1.0;

	// Each of these eases towards what the player is doing, so nothing snaps.
	FVector Velocity = FVector::ZeroVector;
	double Crouch = 0.0;
	double WindUp = 0.0;
	double Coil = 0.0;
	double InAir = 0.0;
	double SinceLanding = 10.0;
	double StrikeFoot = 1.0;
	bool bOverhead = false;
	bool bWasAirborne = false;
	FRotator Look = FRotator::ZeroRotator;
	TMap<FName, double> Face;
};
