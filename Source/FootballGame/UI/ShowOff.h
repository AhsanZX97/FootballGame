#pragma once

#include "CoreMinimal.h"

/** Something for the footballer on the menu to do right now. */
enum class EShowOffCue : uint8
{
	None,
	Cheer,

	/** The start and the end of a flip. */
	TakeOff,
	Land
};

/** What the player's footballer gets up to on the main menu: a flip or a cheer now and then, and whenever they are tapped. */
class FOOTBALLGAME_API FShowOff
{
public:
	EShowOffCue Tick(double DeltaTime);

	/** They have been tapped. False if they are too busy to do anything about it. */
	bool Poke();

	/** Back to standing still, with a while to go until the next one. */
	void Stop();

	bool IsBusy() const { return Act != EAct::None; }
	bool IsInAir() const;

	/** How far their feet are above the pitch. */
	double GetHeight() const;

	/** 0..1 as they crouch to take off, and unset the rest of the time. */
	TOptional<double> GetCrouch() const;

private:
	enum class EAct : uint8
	{
		None,
		Cheer,
		Flip
	};

	void Begin();

	EAct Act = EAct::None;
	EAct Next = EAct::Flip;

	/** Seconds since they started on that, or since the last one was over. */
	double Since = 0.0;

	/** The cue it starts with has been given. */
	bool bCued = false;
	bool bHasShown = false;
};
