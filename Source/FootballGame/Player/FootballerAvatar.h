#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "Locker/Appearance.h"
#include "Player/FootballerClips.h"
#include "Player/FootballerStyling.h"
#include "FootballerAvatar.generated.h"

class UAnimSequence;
class UFootballerAnimInstance;
class UStaticMeshComponent;
enum class EWardrobe : uint8;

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

/**
 * The footballer you see. Works out which clips to play from what the player is doing. Never affects the rules.
 * This component is the head, which everything else moves with: clothes bend with its bones, and hair, hats and
 * the rest hang from them.
 */
UCLASS(ClassGroup = (Football))
class FOOTBALLGAME_API UFootballerAvatar : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UFootballerAvatar();

	void Build(const FAppearance& Look);

	/** Changes into another look. Cheap enough to do every frame while somebody drags a slider. */
	void Wear(const FAppearance& Look);
	const FAppearance& GetWorn() const { return Worn; }

	/** Lays a see-through material over the whole footballer. Null takes it off. */
	void Cover(UMaterialInterface* Material);

	/** The clothes, and the things that hang from bones, that are on at the moment. */
	TArray<USkeletalMeshComponent*> GetClothes() const;
	TArray<UStaticMeshComponent*> GetPieces() const;

	/** Acts out a move at once. None drops whatever is playing. */
	void Play(EAvatarAction NewAction, double Foot = 1.0);

	/** Hurries or slows what is left of the move, so that it is over this many seconds after it began. */
	void FinishAt(double Seconds);
	void Animate(double DeltaTime, const FAvatarMotion& Motion);

	/** Wobbles like jelly, for a sudden change of size. */
	void Jiggle() { SinceJiggle = 0.0; }

	/** Turns head over heels once, forwards or backwards, in TumbleTime. */
	static constexpr double TumbleTime = 0.62;
	void Tumble(bool bForwards);

	/** Knocked that way in the world: tips over that way, then back the other, until they have their balance again. */
	void Sway(const FVector& Way, double Seconds);

	EAvatarAction GetAction() const { return Current.Action; }

private:
	/** A one-off move that is playing or fading out. */
	struct FMove
	{
		EAvatarAction Action = EAvatarAction::None;
		const UAnimSequence* Clip = nullptr;
		double Time = 0.0;
		double Weight = 0.0;

		/** Seconds since it began, and how fast it plays. */
		double Age = 0.0;
		double Rate = 1.0;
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

	void WearClothes(const FAppearance& Look);
	void WearHair(const FAppearance& Look);
	void WearItems(TConstArrayView<FWornItem> Items, EWardrobe Kind);
	void DrawFace(const FExpression& Expression);
	void SpreadCover();

	/** Puts a model in one of the places for them, or takes it out if there is no model. Returns it if there is one. */
	USkeletalMeshComponent* PutOn(FName Place, USkeletalMesh* Model);
	UStaticMeshComponent* Hang(FName Place, UStaticMesh* Model, FName Bone, const FTransform& Where);

	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequence>> Clips;
	UPROPERTY() TObjectPtr<UFootballerAnimInstance> Pose;

	/** By the place they are worn. */
	UPROPERTY() TMap<FName, TObjectPtr<USkeletalMeshComponent>> Clothes;
	UPROPERTY() TMap<FName, TObjectPtr<UStaticMeshComponent>> Pieces;
	UPROPERTY() TObjectPtr<UMaterialInterface> Covering;
	UPROPERTY() FAppearance Worn;

	FMove Current;
	FMove Previous;

	/** 0..1 through a full stride. */
	double Stride = 0.0;
	double Clock = 0.0;
	double NextBlink = 2.0;

	double SinceJiggle = 10.0;
	double SinceTumble = 10.0;
	double TumbleSign = 1.0;
	double SinceSway = 10.0;
	double SwayTime = 1.0;
	FVector SwayWay = FVector::ForwardVector;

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
	FRotator Gaze = FRotator::ZeroRotator;
	FExpression Face;
};
