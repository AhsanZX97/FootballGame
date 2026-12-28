#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Feedback.generated.h"

struct FFeedbackTuning;

/** What somebody thinks of the game. */
UENUM()
enum class EMood : uint8
{
	Bad,
	Okay,
	Great
};

/** When to ask for feedback: hardly ever, and never once they have sent some. */
USTRUCT()
struct FOOTBALLGAME_API FFeedbackAsk
{
	GENERATED_BODY()

	/** Whether to ask now, at the end of a match. */
	bool IsDue(const FDateTime& Now, const FFeedbackTuning& Tuning) const;

	void NoteMatch() { ++Matches; }

	/** Being asked counts as an answer. If they felt like it, they would. */
	void NoteAsked(const FDateTime& Now);
	void NoteSent() { bSent = true; }

	/** Finished ones. */
	UPROPERTY() int32 Matches = 0;
	UPROPERTY() int32 Asks = 0;
	UPROPERTY() int32 MatchesWhenAsked = 0;
	UPROPERTY() FDateTime LastAsked = FDateTime(0);
	UPROPERTY() bool bSent = false;
};

/** What somebody sent. */
USTRUCT()
struct FOOTBALLGAME_API FFeedback
{
	GENERATED_BODY()

	UPROPERTY() FGuid Id;
	UPROPERTY() EMood Mood = EMood::Okay;
	UPROPERTY() FString Comment;

	/** Which build of the game, as Google Play counts them. */
	UPROPERTY() int32 Version = 0;
	UPROPERTY() FString Device;
	UPROPERTY() int32 Matches = 0;
};

/** Whether they have been asked for feedback, on disk, and what they sent if it is still waiting for the internet. */
UCLASS()
class FOOTBALLGAME_API UFeedbackSave : public USaveGame
{
	GENERATED_BODY()

public:
	/** Never null. */
	static UFeedbackSave* Load();

	/** Logs if it could not be written. */
	void Store() const;
	static void Forget();

	/** They have finished another match. */
	static void NoteMatch();

	UPROPERTY() FFeedbackAsk Ask;
	UPROPERTY() TArray<FFeedback> Unsent;
};

/** Sends what players think to a Google Form, so there is no server. The answers are at docs.google.com/forms, in the account the game is published with. */
namespace Feedback
{
	/** Letters in a comment. */
	constexpr int32 Longest = 500;

	/** Now if possible, and otherwise the next time the game is opened. */
	FOOTBALLGAME_API void Send(EMood Mood, const FString& Comment);

	/** Tries again with whatever has not arrived yet. */
	FOOTBALLGAME_API void SendWaiting();

	/** The answers as a browser would send them. */
	FOOTBALLGAME_API FString ToForm(const FFeedback& Written);
	FOOTBALLGAME_API void Post(const FFeedback& Written, TFunction<void(bool bArrived)> OnDone);
}
