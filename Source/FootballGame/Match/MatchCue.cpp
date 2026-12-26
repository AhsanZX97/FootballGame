#include "Match/MatchCue.h"

FMatchCue FMatchCue::MakeSound(EMatchSound Sound, double Volume, double Pitch, const FVector& Location)
{
	FMatchCue Cue;
	Cue.Sound = Sound;
	Cue.Amount = Volume;
	Cue.Pitch = Pitch;
	Cue.Location = Location;
	return Cue;
}

FMatchCue FMatchCue::MakePopup(const FText& Text, const FLinearColor& Colour, const FVector& Location, double Size)
{
	FMatchCue Cue;
	Cue.Kind = EMatchCue::Popup;
	Cue.Text = Text;
	Cue.Colour = Colour;
	Cue.Location = Location;
	Cue.Amount = Size;
	return Cue;
}

FMatchCue FMatchCue::MakeBurst(const FVector& Location, const FLinearColor& Colour, double Strength)
{
	FMatchCue Cue;
	Cue.Kind = EMatchCue::Burst;
	Cue.Colour = Colour;
	Cue.Location = Location;
	Cue.Amount = Strength;
	return Cue;
}

FMatchCue FMatchCue::MakeShockwave(const FVector& Ground, const FLinearColor& Colour, double Radius)
{
	FMatchCue Cue;
	Cue.Kind = EMatchCue::Shockwave;
	Cue.Colour = Colour;
	Cue.Location = Ground;
	Cue.Amount = Radius;
	return Cue;
}

FMatchCue FMatchCue::MakeShake(double Strength)
{
	FMatchCue Cue;
	Cue.Kind = EMatchCue::Shake;
	Cue.Amount = Strength;
	return Cue;
}

FMatchCue FMatchCue::MakeNotice(EPowerUp PowerUp, int32 Seat)
{
	FMatchCue Cue;
	Cue.Kind = EMatchCue::Notice;
	Cue.PowerUp = PowerUp;
	Cue.Seat = Seat;
	return Cue;
}
