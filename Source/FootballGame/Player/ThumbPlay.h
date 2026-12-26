#pragma once

#include "CoreMinimal.h"
#include "AI/FootballBrain.h"
#include "Core/FootballTypes.h"
#include "Core/JustFootballSettings.h"
#include "Player/Touchscreen.h"

/** Something a button can do. The moment decides which. */
enum class EThumbMove : uint8
{
	/** The big button. */
	Shoot,
	Smash,
	Tackle,
	Save,

	/** The small one. */
	Trick,
	Jump
};

/** Where and when to meet a ball in the air. */
struct FSmashPlan
{
	/** Ball centre at contact, and the game time it gets there. */
	FVector Point = FVector::ZeroVector;
	double At = 0.0;

	/** There is time to turn round and hit it overhead. */
	bool bOverhead = false;
};

/**
 * Plays football for somebody with two thumbs. They say where to run and when to act; this works out the
 * aim, the timing and the footwork, and fills in the same intent as a keyboard and mouse would.
 */
class FOOTBALLGAME_API FThumbPlay
{
public:
	/** Move is the stick in world space. */
	FFootballerIntent Think(const FBrainView& View, const FThumbReading& Thumbs, const FVector2D& Move, const UJustFootballSettings& Settings);
	void Reset();

	/** What the buttons would do if pressed now, or are doing already. */
	EThumbMove GetMain() const { return Main; }
	EThumbMove GetSecond() const { return Second; }

	/** Which trick the small button would do, while it does tricks. */
	ESkill GetTrick() const { return NextTrick; }

	bool IsSmashing() const { return Doing == EThumbMove::Smash; }

	/** The best moment to leap at a ball in the air. Unset if it cannot be reached. */
	static TOptional<FSmashPlan> FindSmash(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Whether there is the stamina to go to ground and get straight back up. */
	static bool CanLunge(const FBrainPlayer& Self, const UJustFootballSettings& Settings);

private:
	void ReadMoment(const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings);
	void Start(EThumbMove Move, const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings);
	void Stop();

	/** Lets go of the button, which is what plays the ball, and holds the aim while the foot swings. */
	void LetFly(const FBrainView& View, const FVector& At);

	void Shoot(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Smash(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Tackle(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Save(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Trick(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Jump(bool bHeld, FFootballerIntent& Intent);

	/** The rival most in the way of a shot. */
	static const FBrainPlayer& FindKeeper(const FBrainView& View);

	/** The corner away from the rival, or wherever in the goal the thumb is pointing. */
	void Aim(const FBrainView& View, const FThumbReading& Thumbs, const UJustFootballSettings& Settings);

	/** The trick for the moment, which is always one on the ground. Stick is where they are running, in world space. */
	ESkill PickTrick(const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings) const;

	/** Where to flick the ball: over the rival, or up in front to be smashed. */
	static FVector PickFlick(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Bends a run toward something worth running to. */
	static FVector2D Steer(const FBrainView& View, const FVector2D& Move, const UJustFootballSettings& Settings);

	EThumbMove Main = EThumbMove::Shoot;
	EThumbMove Second = EThumbMove::Trick;
	TOptional<EThumbMove> Doing;

	/** Pressed, and nothing has come of it yet. */
	bool bMainWaiting = false;
	bool bSecondWaiting = false;
	bool bMainWasHeld = false;
	bool bSecondWasHeld = false;
	bool bPassWasHeld = false;

	FVector AimAt = FVector::ZeroVector;
	double Side = 1.0;
	bool bOwnAim = false;

	/** When the thumb last had hold of the button. */
	double HeldAt = 0.0;

	/** The touch just played keeps its aim until then, while the foot swings. */
	double FollowThroughEnds = -1.0;
	FVector FollowThroughAim = FVector::ZeroVector;

	FSmashPlan Plan;
	bool bLeapt = false;

	ESkill NextTrick = ESkill::StepOver;

	/** The one being done, where a flick goes, and the way to come out of the others. */
	ESkill Tricking = ESkill::None;
	FVector TrickAim = FVector::ZeroVector;
	FVector2D TrickWay = FVector2D::ZeroVector;
	bool bAsked = false;

	/** Moves on to a different way past each time, as nobody falls for the same one twice in a row. */
	int32 TimesPast = 0;
};
