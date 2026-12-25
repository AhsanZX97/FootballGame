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
	Style,
	Goal,
	Whistle
};

UENUM()
enum class EMatchCue : uint8
{
	/** Amount is the volume. */
	Sound,

	/** Text that floats up from Location. */
	Popup,

	/** Amount is the strength. */
	Burst,

	/** Amount is the radius, in cm. */
	Shockwave,

	/** Amount is the strength. */
	Shake,

	/** Team has taken PowerUp. */
	Notice
};

/** Something to see or hear once. A host sends these on, so that both players get the whole show. */
USTRUCT()
struct FMatchCue
{
	GENERATED_BODY()

	static FMatchCue MakeSound(EMatchSound Sound, double Volume = 1.0, double Pitch = 1.0);
	static FMatchCue MakePopup(const FText& Text, const FLinearColor& Colour, const FVector& Location);
	static FMatchCue MakeBurst(const FVector& Location, const FLinearColor& Colour, double Strength = 1.0);
	static FMatchCue MakeShockwave(const FVector& Ground, const FLinearColor& Colour, double Radius);
	static FMatchCue MakeShake(double Strength);
	static FMatchCue MakeNotice(EPowerUp PowerUp, EFootballTeam Team);

	UPROPERTY() EMatchCue Kind = EMatchCue::Sound;
	UPROPERTY() EMatchSound Sound = EMatchSound::Kick;
	UPROPERTY() EPowerUp PowerUp = EPowerUp::Giant;
	UPROPERTY() EFootballTeam Team = EFootballTeam::Home;
	UPROPERTY() FText Text;
	UPROPERTY() FLinearColor Colour = FLinearColor::White;
	UPROPERTY() FVector_NetQuantize Location;
	UPROPERTY() float Amount = 1.f;
	UPROPERTY() float Pitch = 1.f;
};
