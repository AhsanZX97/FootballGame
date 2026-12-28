#pragma once

#include "CoreMinimal.h"
#include "Core/JustFootballSettings.h"

enum class EThumbButton : uint8
{
	/** The big one. Any touch on the right that is not on another button counts as this. */
	Main,
	Second,
	Help,
	Pause,

	/** Only there with a teammate to pass to. */
	Pass,
	Count
};

/** What the thumbs have asked for since the last time they were read. */
struct FThumbReading
{
	/** X is right, Y is up the pitch, length 0..1. */
	FVector2D Move = FVector2D::ZeroVector;
	bool bSprint = false;

	/** How far the thumb on the big button has slid, -1..1 each way. Y is up. Zero until it really has. */
	FVector2D Swipe = FVector2D::ZeroVector;

	bool Holds(EThumbButton Button) const { return bHeld[static_cast<int32>(Button)]; }
	void Hold(EThumbButton Button) { bHeld[static_cast<int32>(Button)] = true; }
	bool bHeld[static_cast<int32>(EThumbButton::Count)] = {};
};

/**
 * On-screen controls: a stick that appears under the left thumb, two buttons for the right one, or three with a
 * teammate to pass to, and two out of the way in the corner.
 * Everything is in 1080p pixels from the top left, like the HUD. FThumbPlay decides what the buttons do.
 */
class FOOTBALLGAME_API FTouchscreen
{
public:
	static constexpr double Height = 1080.0;

	struct FCircle
	{
		FVector2D Centre = FVector2D::ZeroVector;
		double Radius = 0.0;
	};

	/** Buttons keep their distance from the right edge, however wide the screen is. */
	void SetWidth(double InWidth) { Width = InWidth; }
	double GetWidth() const { return Width; }

	/** Whether there is anybody to pass to. Without, the button for it is not there, and pressing where it would be counts as the big one. */
	void SetPassing(bool bInPassing) { bPassing = bInPassing; }
	bool HasPassing() const { return bPassing; }

	/** How much of each side to leave empty, for a phone's camera hole or rounded corners. */
	void SetSafeArea(double InLeft, double InRight) { SafeLeft = InLeft; SafeRight = InRight; }
	double GetSafeLeft() const { return SafeLeft; }
	double GetSafeRight() const { return SafeRight; }

	/** Returns the button the finger is on, if there is one. */
	TOptional<EThumbButton> Press(int32 Finger, const FVector2D& At);
	void Drag(int32 Finger, const FVector2D& At, const FTouchscreenTuning& Tuning);
	void Lift(int32 Finger);
	void LiftAll();

	/** Called once a frame. A tap that started and ended between two reads still shows up in one. */
	FThumbReading Read(const FTouchscreenTuning& Tuning);

	FCircle GetButton(EThumbButton Button) const;
	bool IsDown(EThumbButton Button) const { return FindButton(Button) != nullptr; }

	/** Where the stick sits and where the thumb has pulled it. Both are its resting place when untouched. */
	FVector2D GetStickCentre() const;
	FVector2D GetStickThumb() const;
	bool IsStickDown() const { return FindStick() != nullptr; }

private:
	struct FFinger
	{
		bool bStick = false;
		TOptional<EThumbButton> Button;

		/** The middle of the stick, or where a thumb landed on a button. */
		FVector2D Start = FVector2D::ZeroVector;
		FVector2D At = FVector2D::ZeroVector;
	};

	const FFinger* FindStick() const;
	const FFinger* FindButton(EThumbButton Button) const;

	double Width = 1920.0;
	double SafeLeft = 0.0;
	double SafeRight = 0.0;
	bool bPassing = false;
	TMap<int32, FFinger> Fingers;
	bool bTapped[static_cast<int32>(EThumbButton::Count)] = {};
};
