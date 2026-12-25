#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "ControlStream.generated.h"

/** One frame of the joiner's controls, on its way to the host. */
USTRUCT()
struct FControlFrame
{
	GENERATED_BODY()

	/** Counts up by one each frame, starting from 1. */
	UPROPERTY() uint32 Number = 0;

	/** How long the frame lasted for the joiner, in seconds. */
	UPROPERTY() float Duration = 0.f;
	UPROPERTY() FFootballerIntent Intent;

	// How long each button had been held when the frame began. Frames never take equally long on two machines, so
	// if the host did its own counting, a perfect kick on the joiner's screen would often not be one.
	UPROPERTY() float StrikeHeld = 0.f;
	UPROPERTY() float FlickHeld = 0.f;
	UPROPERTY() float JumpHeld = 0.f;

	/** They are playing on a touchscreen, and get the easier handling that goes with it. */
	UPROPERTY() bool bThumbs = false;

	bool HasSameButtons(const FControlFrame& Other) const;
};

/** The joiner's end. Packets get lost, so presses and releases are sent several times over. */
struct FOOTBALLGAME_API FControlSender
{
	void Add(const FControlFrame& Frame);

	/** What to send now. Empty if it can wait. */
	TArray<FControlFrame> Take(double DeltaTime);

private:
	struct FPress
	{
		FControlFrame Frame;
		int32 TimesSent = 0;
	};

	/** Frames where a button went down or up. */
	TArray<FPress> Presses;
	FControlFrame Newest;
	double SinceSent = 0.0;
};

/** The host's end. Turns frames that arrive in clumps, or not at all, into one for each of the host's own. */
struct FOOTBALLGAME_API FControlReceiver
{
	void Receive(TConstArrayView<FControlFrame> Frames);

	/** Moves on to what the joiner is doing now. False if nothing has arrived, and they are taken to be carrying on. */
	bool Next(double DeltaTime);

	const FControlFrame& Get() const { return Current; }

	/** How much of the joiner's time the host has played since that frame began. */
	double GetAge() const { return Age; }

private:
	/** Not played yet, oldest first. */
	TArray<FControlFrame> Waiting;
	FControlFrame Current;
	double Age = 0.0;
	double Silence = 0.0;
};
