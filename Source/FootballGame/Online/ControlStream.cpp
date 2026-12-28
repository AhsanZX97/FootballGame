#include "Online/ControlStream.h"
#include "Algo/BinarySearch.h"

namespace
{
	constexpr double SendInterval = 1.0 / 60.0;
	constexpr int32 TimesToSend = 6;

	/** With nothing from the joiner for this long, their player stops. */
	constexpr double LongSilence = 0.5;

	/** More than this waiting means that somebody is making them up. */
	constexpr int32 MostWaiting = 256;

	/** Whether it is made of real numbers. It has come from another computer, so it could hold anything. */
	bool IsSound(const FControlFrame& Frame)
	{
		return !Frame.Intent.Move.ContainsNaN() && !Frame.Intent.AimPoint.ContainsNaN() && FMath::IsFinite(Frame.Intent.Curl)
			&& FMath::IsFinite(Frame.Duration) && FMath::IsFinite(Frame.StrikeHeld) && FMath::IsFinite(Frame.FlickHeld) && FMath::IsFinite(Frame.JumpHeld);
	}
}

bool FControlFrame::HasSameButtons(const FControlFrame& Other) const
{
	return Intent.bStrikeHeld == Other.Intent.bStrikeHeld
		&& Intent.bStrikeWaits == Other.Intent.bStrikeWaits
		&& Intent.bCallOff == Other.Intent.bCallOff
		&& Intent.Skill == Other.Intent.Skill
		&& Intent.bJumpHeld == Other.Intent.bJumpHeld
		&& Intent.bLungeHeld == Other.Intent.bLungeHeld
		&& Intent.bPassHeld == Other.Intent.bPassHeld;
}

void FControlSender::Add(const FControlFrame& Frame)
{
	if (!Frame.HasSameButtons(Newest))
	{
		Presses.Add({Frame});
	}
	Newest = Frame;
}

TArray<FControlFrame> FControlSender::Take(double DeltaTime)
{
	SinceSent += DeltaTime;
	const bool bPressed = !Presses.IsEmpty() && Presses.Last().TimesSent == 0;

	// Half a frame early beats half a frame late.
	if (!bPressed && SinceSent < SendInterval - DeltaTime * 0.5)
	{
		return {};
	}
	SinceSent = 0.0;

	TArray<FControlFrame> Packet;
	for (FPress& Press : Presses)
	{
		Packet.Add(Press.Frame);
		++Press.TimesSent;
	}
	Presses.RemoveAll([](const FPress& Press) { return Press.TimesSent >= TimesToSend; });
	if (Packet.IsEmpty() || Packet.Last().Number != Newest.Number)
	{
		Packet.Add(Newest);
	}
	return Packet;
}

void FControlReceiver::Receive(TConstArrayView<FControlFrame> Frames)
{
	for (const FControlFrame& Frame : Frames)
	{
		const int32 Place = Algo::LowerBoundBy(Waiting, Frame.Number, &FControlFrame::Number);
		const bool bRepeat = Waiting.IsValidIndex(Place) && Waiting[Place].Number == Frame.Number;
		if (Frame.Number > Current.Number && !bRepeat && IsSound(Frame) && Waiting.Num() < MostWaiting)
		{
			FControlFrame& Added = Waiting.Insert_GetRef(Frame, Place);
			Added.Intent.Move = Added.Intent.Move.GetClampedToMaxSize(1.0);
		}
	}
}

bool FControlReceiver::Next(double DeltaTime)
{
	bool bFresh = false;
	bool bPressed = false;

	// Catches up, but stops at every press and release so that each one gets a frame to itself.
	while (!Waiting.IsEmpty() && !bPressed)
	{
		bPressed = !Waiting[0].HasSameButtons(Current);
		bFresh = true;
		Current = Waiting[0];
		Waiting.RemoveAt(0);
	}
	if (bFresh)
	{
		Age = FMath::Min<double>(Current.Duration, DeltaTime);
		Silence = 0.0;
		return true;
	}

	Age += DeltaTime;
	const bool bWasQuiet = Silence >= LongSilence;
	Silence += DeltaTime;
	if (bWasQuiet || Silence < LongSilence)
	{
		return false;
	}
	const FVector AimPoint = Current.Intent.AimPoint;
	Current.Intent = FFootballerIntent();
	Current.Intent.AimPoint = AimPoint;
	Current.StrikeHeld = Current.FlickHeld = Current.JumpHeld = 0.f;
	return true;
}
