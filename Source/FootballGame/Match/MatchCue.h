#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "Engine/NetSerialization.h"
#include "MatchCue.generated.h"

UENUM()
enum class EMatchSound : uint8
{
	Kick,
	PowerKick,
	Bounce,
	Wall,
	Post,
	Whistle,
	FullTime,

	// How it sounds depends on whose goal, or whose match, it was.
	Goal,
	Conceded,
	Won,
	Lost,

	Style,
	SuperJump,
	PowerUpReady,
	PowerUpTaken,
	Freeze,
	Blasted,
	Flattened,

	/** Into the lobby. */
	Joined
};

UENUM()
enum class EMatchCue : uint8
{
	/** Amount is the volume. It comes from Location, or nowhere in particular if that is zero. */
	Sound,

	/** Text that floats up from Location. Amount is how big, and anything over 1 goes off with a bang. */
	Popup,

	/** Amount is the strength. */
	Burst,

	/** Amount is the radius, in cm. */
	Shockwave,

	/** Amount is the strength. */
	Shake,

	/** Whoever is in Seat has taken PowerUp. */
	Notice
};

/** Something to see or hear once. A host sends these on, so that both players get the whole show. */
USTRUCT()
struct FMatchCue
{
	GENERATED_BODY()

	static FMatchCue MakeSound(EMatchSound Sound, double Volume = 1.0, double Pitch = 1.0, const FVector& Location = FVector::ZeroVector);
	static FMatchCue MakePopup(const FText& Text, const FLinearColor& Colour, const FVector& Location, double Size = 1.0);

	/** For what deserves a bang. */
	static constexpr double BigPopup = 1.35;
	static FMatchCue MakeBurst(const FVector& Location, const FLinearColor& Colour, double Strength = 1.0);
	static FMatchCue MakeShockwave(const FVector& Ground, const FLinearColor& Colour, double Radius);
	static FMatchCue MakeShake(double Strength);
	static FMatchCue MakeNotice(EPowerUp PowerUp, int32 Seat);

	UPROPERTY() EMatchCue Kind = EMatchCue::Sound;
	UPROPERTY() EMatchSound Sound = EMatchSound::Kick;
	UPROPERTY() EPowerUp PowerUp = EPowerUp::Giant;
	UPROPERTY() int32 Seat = 0;
	UPROPERTY() FText Text;
	UPROPERTY() FLinearColor Colour = FLinearColor::White;
	UPROPERTY() FVector_NetQuantize Location;
	UPROPERTY() float Amount = 1.f;
	UPROPERTY() float Pitch = 1.f;
};
