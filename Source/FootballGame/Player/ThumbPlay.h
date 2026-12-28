#pragma once

#include "CoreMinimal.h"
#include "AI/BallClaim.h"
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
	EThumbMove GetMain() const { return Main.Says.Get(EThumbMove::Shoot); }
	EThumbMove GetSecond() const { return Second.Says.Get(EThumbMove::Trick); }

	/** Whether there is a ball to pass, or to call for. */
	bool IsToPass() const { return Claim.IsToPass(); }

	/** Which trick the small button would do, while it does tricks. */
	ESkill GetTrick() const { return NextTrick; }

	bool IsSmashing() const { return Doing == EThumbMove::Smash; }
	bool IsShooting() const { return Doing == EThumbMove::Shoot; }

	/** Where the ball is meant to go, which is not always where they face on the way. */
	const FVector& GetAim() const { return AimAt; }

	/** The best moment to leap at a ball in the air. Unset if it cannot be reached. */
	static TOptional<FSmashPlan> FindSmash(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Whether there is the stamina to go to ground and get straight back up. */
	static bool CanLunge(const FBrainPlayer& Self, const UJustFootballSettings& Settings);

private:
	/** What a button says, and what it said until a moment ago. */
	struct FSign
	{
		TOptional<EThumbMove> Says;
		EThumbMove Said = EThumbMove::Shoot;
		double ChangedAt = -1.0;

		void Say(EThumbMove Move, double At, double Grace);

		/**
		 * What a thumb coming down on it is after. Just after it changes between attack and defence that is what it said
		 * before, and it says so again. Only a shot at goal cannot wait.
		 */
		EThumbMove Press(double At, double Grace);
	};

	void ReadMoment(const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings);
	void Start(EThumbMove Move, const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings);
	void Stop();

	/** Lets go of the button, which is what plays the ball, and holds the aim and the bend while the foot swings. */
	void LetFly(const FBrainView& View);

	/**
	 * Stands still over the ball for as long as it takes to wind up, while the stick aims. Anywhere else it first goes to
	 * the ball, or waits for one that is coming.
	 */
	void Shoot(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Smash(const FBrainView& View, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Tackle(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Save(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Trick(const FBrainView& View, bool bHeld, const UJustFootballSettings& Settings, FFootballerIntent& Intent);
	void Jump(bool bHeld, FFootballerIntent& Intent);

	/** The rival most in the way of a shot. */
	static const FBrainPlayer& FindKeeper(const FBrainView& View);

	/** Where the stick points during a shot, or the corner it picks for a smash. Otherwise the corner away from the rival. */
	void Aim(const FBrainView& View, const FThumbReading& Thumbs, const FVector2D& Stick, const UJustFootballSettings& Settings);

	/** Where on the walls a shot goes with the stick held there: spread across the goal, and exactly that way if it is far from it. */
	static FVector FollowStick(const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings);

	/** The trick for the moment, which is always one on the ground. Stick is where they are running, in world space. */
	ESkill PickTrick(const FBrainView& View, const FVector2D& Stick, const UJustFootballSettings& Settings) const;

	/** Where to flick the ball: over the rival, or up in front to be smashed. */
	static FVector PickFlick(const FBrainView& View, const UJustFootballSettings& Settings);

	/** Bends a run toward something worth running to. */
	static FVector2D Steer(const FBrainView& View, const FVector2D& Move, const UJustFootballSettings& Settings);

	FBallClaim Claim;
	FSign Main;
	FSign Second;
	TOptional<EThumbMove> Doing;

	/** Pressed, and nothing has come of it yet. */
	bool bMainWaiting = false;
	bool bSecondWaiting = false;
	bool bMainWasHeld = false;
	bool bSecondWasHeld = false;
	bool bPassWasHeld = false;

	FVector AimAt = FVector::ZeroVector;
	double Side = 1.0;

	/** The bend and the height the thumb has asked for by sliding on the button. Stays as it lifts. */
	FVector2D Swipe = FVector2D::ZeroVector;

	/** When the thumb last had hold of the button. */
	double HeldAt = 0.0;

	/** Since when they have been standing ready for the shot they are taking. */
	double PlantedAt = 0.0;

	/** The touch just played keeps its aim until then, while the foot swings. */
	double FollowThroughEnds = -1.0;
	FVector FollowThroughAim = FVector::ZeroVector;
	float FollowThroughCurl = 0.f;
	bool bFollowThroughPlanted = false;
	double RootedUntil = 0.0;

	FSmashPlan Plan;
	bool bLeapt = false;

	/** Where they were running as they went for a smash, and whether the stick has moved since. Only then is it aiming. */
	FVector2D RunningWay = FVector2D::ZeroVector;
	bool bPointing = false;

	ESkill NextTrick = ESkill::StepOver;

	/** The one being done, where a flick goes, and the way to come out of the others. */
	ESkill Tricking = ESkill::None;
	FVector TrickAim = FVector::ZeroVector;
	FVector2D TrickWay = FVector2D::ZeroVector;
	bool bAsked = false;

	/** Moves on to a different way past each time, as nobody falls for the same one twice in a row. */
	int32 TimesPast = 0;
};
