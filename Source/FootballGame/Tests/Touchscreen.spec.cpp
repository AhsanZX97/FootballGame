#include "Misc/AutomationTest.h"
#include "Player/Touchscreen.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FTouchscreenSpec, "JustFootball.Touchscreen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static constexpr int32 LeftThumb = 0;
	static constexpr int32 RightThumb = 1;
	const FVector2D OnStick = FVector2D(300, 800);
	const FVector2D OnGrass = FVector2D(1250, 500);

	FTouchscreenTuning Tuning;
	FTouchscreen Screen;

	FVector2D Middle(EThumbButton Button) const { return Screen.GetButton(Button).Centre; }

	/** Presses the stick and pushes it this many radiuses. */
	FThumbReading Push(const FVector2D& Radiuses)
	{
		Screen.Press(LeftThumb, OnStick);
		Screen.Drag(LeftThumb, OnStick + Radiuses * Tuning.StickRadius, Tuning);
		return Screen.Read(Tuning);
	}
END_DEFINE_SPEC(FTouchscreenSpec)

void FTouchscreenSpec::Define()
{
	BeforeEach([this]()
	{
		Tuning = FTouchscreenTuning();
		Screen = FTouchscreen();
	});

	Describe("the stick", [this]()
	{
		It("stands still until the thumb moves, wherever it lands", [this]()
		{
			Screen.Press(LeftThumb, FVector2D(120, 400));
			TestTrue("still", Screen.Read(Tuning).Move.IsZero());
			TestTrue("the stick is under the thumb", Screen.GetStickCentre().Equals(FVector2D(120, 400)));
		});

		It("runs flat out up the pitch when pushed all the way up", [this]()
		{
			const FThumbReading Thumbs = Push(FVector2D(0, -1));
			TestTrue("full pace, straight up", Thumbs.Move.Equals(FVector2D(0, 1), 0.01));
			TestTrue("sprinting", Thumbs.bSprint);
		});

		It("walks when pushed part of the way", [this]()
		{
			const FThumbReading Thumbs = Push(FVector2D(0.5, 0));
			TestTrue("slower to the right", Thumbs.Move.X > 0.2 && Thumbs.Move.X < 0.7);
			TestFalse("not sprinting", Thumbs.bSprint);
		});

		It("ignores a wobble", [this]()
		{
			TestTrue("still", Push(FVector2D(0.1, 0.05)).Move.IsZero());
		});

		It("runs no faster for being pushed past the edge", [this]()
		{
			TestTrue("full pace", FMath::IsNearlyEqual(Push(FVector2D(1.5, 0)).Move.Size(), 1.0, 0.01));
		});

		It("follows a thumb that goes too far, so turning back is quick", [this]()
		{
			Push(FVector2D(4, 0));
			Screen.Drag(LeftThumb, OnStick + FVector2D(1.0, 0) * Tuning.StickRadius, Tuning);
			TestTrue("already running the other way", Screen.Read(Tuning).Move.X < -0.9);
		});

		It("stops when the thumb lifts", [this]()
		{
			Push(FVector2D(1.5, 0));
			Screen.Lift(LeftThumb);
			const FThumbReading Thumbs = Screen.Read(Tuning);
			TestTrue("still", Thumbs.Move.IsZero());
			TestFalse("not sprinting", Thumbs.bSprint);
		});
	});

	Describe("the buttons", [this]()
	{
		It("say which one was pressed", [this]()
		{
			Screen.SetPassing(true);
			for (int32 Index = 0; Index < static_cast<int32>(EThumbButton::Count); ++Index)
			{
				const EThumbButton Button = static_cast<EThumbButton>(Index);
				TestTrue(FString::Printf(TEXT("button %d"), Index), Screen.Press(RightThumb, Middle(Button)) == Button);
				TestTrue(FString::Printf(TEXT("button %d is held"), Index), Screen.Read(Tuning).Holds(Button));
				Screen.Lift(RightThumb);
				TestFalse(FString::Printf(TEXT("button %d is let go"), Index), Screen.Read(Tuning).Holds(Button));
			}
		});

		It("stay on screen and apart on phones, tablets and monitors", [this]()
		{
			for (const double Width : {1440.0, 1920.0, 2400.0})
			{
				Screen.SetWidth(Width);
				for (int32 Index = 0; Index < static_cast<int32>(EThumbButton::Count); ++Index)
				{
					const FTouchscreen::FCircle Circle = Screen.GetButton(static_cast<EThumbButton>(Index));
					TestTrue("across", Circle.Centre.X - Circle.Radius > Width * 0.5 && Circle.Centre.X + Circle.Radius < Width);
					TestTrue("down", Circle.Centre.Y - Circle.Radius > 0.0 && Circle.Centre.Y + Circle.Radius < FTouchscreen::Height);
					for (int32 Other = 0; Other < Index; ++Other)
					{
						const FTouchscreen::FCircle Neighbour = Screen.GetButton(static_cast<EThumbButton>(Other));
						TestTrue("apart", FVector2D::Distance(Circle.Centre, Neighbour.Centre) > Circle.Radius + Neighbour.Radius);
					}
				}
			}
		});

		It("keep clear of a phone's camera hole, whichever way round it is held", [this]()
		{
			constexpr double Hole = 120.0;
			Screen.SetWidth(2378.0);
			const double Resting = Screen.GetStickCentre().X;
			const double Edge = Middle(EThumbButton::Help).X;
			Screen.SetSafeArea(Hole, 0.0);
			TestEqual("the stick moves in", Screen.GetStickCentre().X, Resting + Hole);
			TestEqual("the buttons stay", Middle(EThumbButton::Help).X, Edge);
			Screen.SetSafeArea(0.0, Hole);
			TestEqual("the stick stays", Screen.GetStickCentre().X, Resting);
			TestEqual("the buttons move in", Middle(EThumbButton::Help).X, Edge - Hole);
			TestTrue("and work where they are drawn", Screen.Press(RightThumb, Middle(EThumbButton::Second)) == EThumbButton::Second);
		});

		It("do not need looking for: anywhere else on the right is the big one", [this]()
		{
			TestTrue("open grass", Screen.Press(RightThumb, OnGrass) == EThumbButton::Main);
			TestTrue("held", Screen.Read(Tuning).Holds(EThumbButton::Main));
		});

		It("ignore a palm on the stick's side", [this]()
		{
			Push(FVector2D(0, -1));
			TestFalse("nothing pressed", Screen.Press(RightThumb, FVector2D(150, 900)).IsSet());
			TestTrue("still running", Screen.Read(Tuning).Move.Y > 0.9);
		});

		It("notice a tap that is over before it is read, once", [this]()
		{
			Screen.Press(RightThumb, Middle(EThumbButton::Second));
			Screen.Lift(RightThumb);
			TestTrue("seen", Screen.Read(Tuning).Holds(EThumbButton::Second));
			TestFalse("and forgotten", Screen.Read(Tuning).Holds(EThumbButton::Second));
		});

		It("work while the other thumb runs", [this]()
		{
			Screen.Press(RightThumb, Middle(EThumbButton::Second));
			const FThumbReading Thumbs = Push(FVector2D(0, -1));
			TestTrue("pressed", Thumbs.Holds(EThumbButton::Second));
			TestTrue("and running", Thumbs.Move.Y > 0.9);
		});
	});

	Describe("the pass button", [this]()
	{
		It("is only there with somebody to pass to", [this]()
		{
			TestTrue("without, that is the big button", Screen.Press(RightThumb, Middle(EThumbButton::Pass)) == EThumbButton::Main);
			Screen.LiftAll();
			Screen.SetPassing(true);
			TestTrue("with", Screen.Press(RightThumb, Middle(EThumbButton::Pass)) == EThumbButton::Pass);
			TestTrue("held", Screen.Read(Tuning).Holds(EThumbButton::Pass));
			TestFalse("not a shot", Screen.Read(Tuning).Holds(EThumbButton::Main));
		});

		It("does not take over any of the big one", [this]()
		{
			Screen.SetPassing(true);
			const FTouchscreen::FCircle Main = Screen.GetButton(EThumbButton::Main);
			for (int32 Degrees = 0; Degrees < 360; Degrees += 5)
			{
				Screen.LiftAll();
				const FVector2D Edge = Main.Centre + FVector2D(Main.Radius - 1.0, 0.0).GetRotated(Degrees);
				if (Screen.Press(RightThumb, Edge) != EThumbButton::Main)
				{
					AddError(FString::Printf(TEXT("something else is in the way at %d degrees"), Degrees));
				}
			}
		});
	});

	Describe("swiping on the big button", [this]()
	{
		It("only counts once the thumb has really moved", [this]()
		{
			Screen.Press(RightThumb, Middle(EThumbButton::Main));
			TestTrue("just pressed", Screen.Read(Tuning).Swipe.IsZero());
			Screen.Drag(RightThumb, Middle(EThumbButton::Main) + FVector2D(Tuning.SwipeSlip * 0.8, 0), Tuning);
			TestTrue("a slip", Screen.Read(Tuning).Swipe.IsZero());
		});

		It("follows a slide from wherever the thumb landed", [this]()
		{
			Screen.Press(RightThumb, OnGrass);
			Screen.Drag(RightThumb, OnGrass + FVector2D(-Tuning.SwipeReach, -(Tuning.SwipeSlip + Tuning.SwipeReach) * 0.5), Tuning);
			TestTrue("left and up", Screen.Read(Tuning).Swipe.Equals(FVector2D(-1.0, 0.5), 0.01));
		});

		It("does not let a swipe one way wander off the other", [this]()
		{
			Screen.Press(RightThumb, OnGrass);
			Screen.Drag(RightThumb, OnGrass + FVector2D(Tuning.SwipeReach, Tuning.SwipeSlip * 0.8), Tuning);
			TestTrue("only across", Screen.Read(Tuning).Swipe.Equals(FVector2D(1.0, 0.0), 0.01));
		});

		It("goes no further than all the way", [this]()
		{
			Screen.Press(RightThumb, OnGrass);
			Screen.Drag(RightThumb, OnGrass + FVector2D(900, 900), Tuning);
			TestTrue("held in", Screen.Read(Tuning).Swipe.Equals(FVector2D(1.0, -1.0), 0.01));
		});
	});

	It("lets go of everything at once", [this]()
	{
		Push(FVector2D(1, 0));
		Screen.Press(RightThumb, Middle(EThumbButton::Main));
		Screen.LiftAll();
		const FThumbReading Thumbs = Screen.Read(Tuning);
		TestTrue("standing", Thumbs.Move.IsZero());
		TestFalse("not kicking", Thumbs.Holds(EThumbButton::Main));
	});
}

#endif
