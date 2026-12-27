#pragma once

#include "Core/JustFootballSettings.h"
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Tutorial.generated.h"

/** What somebody new is shown, in this order. */
enum class ELesson : uint8
{
	/** To the ball. */
	Run,
	Trick,

	/** To a ring on the pitch, which stands in for a teammate. */
	Pass,

	/** Defending. The ball is there to be won, but they have to picture the rival. */
	Tackle,
	Jump,

	/** The last one. The goal ends the match, and the tutorial with it. */
	Score
};

/**
 * How far somebody has got with the tutorial, which is a match with nobody else on the pitch. A lesson is over as soon as
 * they have done what it asks, so it takes no longer than they need. AFootballMatch says what they do, and SMatchHUD shows
 * the lesson they are on.
 */
struct FOOTBALLGAME_API FTutorial
{
	static constexpr int32 LessonCount = static_cast<int32>(ELesson::Score) + 1;

	/** Far enough from the player to need a run, and a little to the side so that it takes some steering. */
	static FVector BallSpot() { return FVector(150.0, 220.0, 0.0); }

	/** Where to pass to: up the pitch from the player and over to the other side, but never in the goal. */
	static FVector PassSpot(const FVector& From, const FArenaTuning& Arena);

	/** The usual match, but over with the first goal and with less waiting around. */
	static FMatchTuning Hurry(FMatchTuning Tuning);

	ELesson GetLesson() const { return Lesson; }

	/** They have just done this. True if it was what they were being asked for, and there is another lesson now. */
	bool Learn(ELesson Done);

private:
	ELesson Lesson = ELesson::Run;
};

/** Whether they have had the tutorial, on disk, so that it only ever starts by itself once. */
UCLASS()
class FOOTBALLGAME_API UTutorialSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Whether to start it unasked: they have not seen it, and have never played a match either. */
	static bool IsNeeded();
	static void NoteSeen();
	static void Forget();

	UPROPERTY() bool bSeen = false;

private:
	/** Tests, and copies of the game started with -JFSave=Two, have a file of their own. */
	static FString FileName();
};
