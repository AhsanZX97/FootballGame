#include "Misc/AutomationTest.h"
#include "Online/ControlStream.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FControlStreamSpec, "JustFootball.ControlStream",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static constexpr double Frame = 1.0 / 60.0;

	FControlSender Sender;
	FControlReceiver Receiver;

	static FControlFrame Make(uint32 Number, bool bStrike = false, float StrikeHeld = 0.f)
	{
		FControlFrame Made;
		Made.Number = Number;
		Made.Duration = static_cast<float>(Frame);
		Made.Intent.Move = FVector2D(1.0, 0.0);
		Made.Intent.AimPoint = FVector(Number, 0.0, 0.0);
		Made.Intent.bStrikeHeld = bStrike;
		Made.StrikeHeld = StrikeHeld;
		return Made;
	}
END_DEFINE_SPEC(FControlStreamSpec)

void FControlStreamSpec::Define()
{
	BeforeEach([this]()
	{
		Sender = FControlSender();
		Receiver = FControlReceiver();
	});

	Describe("the host's end", [this]()
	{
		It("does what the newest frame says", [this]()
		{
			Receiver.Receive({Make(1), Make(2), Make(3)});
			TestTrue("something new", Receiver.Next(Frame));
			TestEqual("newest", Receiver.Get().Number, 3u);
		});

		It("takes no nonsense from another computer", [this]()
		{
			FControlFrame Broken = Make(1);
			Broken.Intent.AimPoint.X = std::numeric_limits<double>::quiet_NaN();
			FControlFrame Endless = Make(2);
			Endless.StrikeHeld = std::numeric_limits<float>::infinity();
			FControlFrame Bent = Make(2);
			Bent.Intent.Curl = std::numeric_limits<float>::quiet_NaN();
			Receiver.Receive({Broken, Endless, Bent});
			TestFalse("nothing worth playing", Receiver.Next(Frame));

			FControlFrame Fast = Make(3);
			Fast.Intent.Move = FVector2D(30.0, 40.0);
			Receiver.Receive({Fast});
			TestTrue("something to play", Receiver.Next(Frame));
			TestNearlyEqual("no faster than anybody else", Receiver.Get().Intent.Move.Size(), 1.0, 1e-6);
		});

		It("carries on when nothing arrives in time", [this]()
		{
			Receiver.Receive({Make(1)});
			Receiver.Next(Frame);
			TestFalse("nothing new", Receiver.Next(Frame));
			TestEqual("still running", Receiver.Get().Intent.Move, FVector2D(1.0, 0.0));
		});

		It("sees a quick tap even when it all arrives at once", [this]()
		{
			Receiver.Receive({Make(1), Make(2, true), Make(3, false, 0.02f), Make(4)});
			Receiver.Next(Frame);
			TestTrue("pressed", Receiver.Get().Intent.bStrikeHeld);
			Receiver.Next(Frame);
			TestFalse("released", Receiver.Get().Intent.bStrikeHeld);
			TestEqual("held for as long as it really was", Receiver.Get().StrikeHeld, 0.02f);
			Receiver.Next(Frame);
			TestEqual("caught up", Receiver.Get().Number, 4u);
		});

		It("sees every trick, even one straight after another", [this]()
		{
			const auto Trick = [](uint32 Number, ESkill Skill)
			{
				FControlFrame Made = Make(Number);
				Made.Intent.Skill = Skill;
				return Made;
			};
			Receiver.Receive({Make(1), Trick(2, ESkill::StepOver), Trick(3, ESkill::None), Trick(4, ESkill::Elastico), Trick(5, ESkill::None)});
			for (const ESkill Expected : {ESkill::StepOver, ESkill::None, ESkill::Elastico, ESkill::None})
			{
				TestTrue("something new", Receiver.Next(Frame));
				TestEqual("in turn", Receiver.Get().Intent.Skill, Expected);
			}
		});

		It("ignores repeats and anything that arrives late", [this]()
		{
			Receiver.Receive({Make(5)});
			Receiver.Next(Frame);
			Receiver.Receive({Make(3, true), Make(5, true)});
			TestFalse("nothing new", Receiver.Next(Frame));
			TestFalse("not pressed", Receiver.Get().Intent.bStrikeHeld);
		});

		It("puts frames that arrive out of order back in order", [this]()
		{
			Receiver.Receive({Make(3, false, 0.5f)});
			Receiver.Receive({Make(2, true, 0.4f)});
			Receiver.Next(Frame);
			TestTrue("still held", Receiver.Get().Intent.bStrikeHeld);
			Receiver.Next(Frame);
			TestFalse("then released", Receiver.Get().Intent.bStrikeHeld);
		});

		It("lets go of everything, without kicking, when the joiner goes quiet", [this]()
		{
			Receiver.Receive({Make(1, true, 0.3f)});
			Receiver.Next(Frame);
			bool bLetGo = false;
			for (int32 Index = 0; Index < 60; ++Index)
			{
				bLetGo |= Receiver.Next(Frame);
			}
			TestTrue("told so", bLetGo);
			TestFalse("button up", Receiver.Get().Intent.bStrikeHeld);
			TestEqual("nothing charged", Receiver.Get().StrikeHeld, 0.f);
			TestTrue("standing still", Receiver.Get().Intent.Move.IsZero());
		});

		It("knows how far into the joiner's frame it has played", [this]()
		{
			Receiver.Receive({Make(1)});
			Receiver.Next(Frame);
			TestNearlyEqual("one frame", Receiver.GetAge(), Frame, 1e-6);
			Receiver.Next(Frame);
			TestNearlyEqual("two", Receiver.GetAge(), Frame * 2.0, 1e-6);
			Receiver.Receive({Make(2), Make(3)});
			Receiver.Next(Frame * 2.0);
			TestNearlyEqual("no further than the joiner has", Receiver.GetAge(), Frame, 1e-6);
		});

		It("starts from nothing when somebody else joins", [this]()
		{
			Receiver.Receive({Make(900)});
			Receiver.Next(Frame);
			Receiver = FControlReceiver();
			Receiver.Receive({Make(1)});
			TestTrue("their first frame counts", Receiver.Next(Frame));
		});
	});

	Describe("the joiner's end", [this]()
	{
		It("sends no more often than it needs to", [this]()
		{
			constexpr double FastFrame = 1.0 / 240.0;
			int32 Packets = 0;
			int32 Frames = 0;
			for (uint32 Number = 1; Number <= 240; ++Number)
			{
				Sender.Add(Make(Number));
				const TArray<FControlFrame> Packet = Sender.Take(FastFrame);
				Packets += Packet.IsEmpty() ? 0 : 1;
				Frames += Packet.Num();
			}
			TestTrue("about 60 a second", Packets > 50 && Packets < 66);
			TestTrue("and little in each", Frames < Packets * 3);
		});

		It("sends a press or release at once", [this]()
		{
			Sender.Add(Make(1));
			Sender.Take(Frame);
			Sender.Add(Make(2, true));
			TestEqual("no waiting", Sender.Take(0.001).Num(), 1);
		});

		It("says at once when the thumb is up and the shot is only waiting, or is called off", [this]()
		{
			Sender.Add(Make(1, true));
			Sender.Take(Frame);
			FControlFrame Waits = Make(2, true);
			Waits.Intent.bStrikeWaits = true;
			Sender.Add(Waits);
			TestTrue("waiting", !Sender.Take(0.001).IsEmpty());
			FControlFrame Off = Make(3, true);
			Off.Intent.bStrikeWaits = true;
			Off.Intent.bCallOff = true;
			Sender.Add(Off);
			TestTrue("called off", !Sender.Take(0.001).IsEmpty());
		});

		It("gets every kick through a bad connection, just as it was played", [this]()
		{
			FRandomStream Luck(7);
			TArray<TArray<FControlFrame>> OnTheWay;
			TArray<float> Kicked;
			TArray<float> Arrived;
			bool bWasHeld = false;
			for (uint32 Number = 1; Number <= 3600; ++Number)
			{
				// A kick about twice a second, from a tap to a full charge.
				const uint32 Phase = Number % 30;
				const uint32 Length = 1 + Number / 30 % 20;
				const bool bHeld = Phase < Length;
				const bool bReleased = Phase == Length;
				const float Held = bHeld || bReleased ? static_cast<float>(Phase * Frame) : 0.f;
				if (bReleased)
				{
					Kicked.Add(Held);
				}
				Sender.Add(Make(Number, bHeld, Held));
				if (const TArray<FControlFrame> Packet = Sender.Take(Frame); !Packet.IsEmpty() && Luck.FRand() > 0.15f)
				{
					OnTheWay.Add(Packet);
				}

				// Packets come in clumps.
				if (Luck.FRand() < 0.6f)
				{
					for (const TArray<FControlFrame>& Packet : OnTheWay)
					{
						Receiver.Receive(Packet);
					}
					OnTheWay.Reset();
				}
				if (Receiver.Next(Frame) && bWasHeld && !Receiver.Get().Intent.bStrikeHeld)
				{
					Arrived.Add(Receiver.Get().StrikeHeld);
				}
				bWasHeld = Receiver.Get().Intent.bStrikeHeld;
			}
			TestTrue("nearly all of them", Arrived.Num() >= Kicked.Num() - 1);
			for (const float Held : Arrived)
			{
				TestTrue("with the right power", Kicked.Contains(Held));
			}
		});
	});
}

#endif
