#include "Community/Updates.h"
#include "Misc/AutomationTest.h"
#include "Tests/ScreenLayout.h"
#include "UI/UpdateScreen.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUpdatesSpec, "JustFootball.Updates",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	int32 Updates = 0;
	int32 Exits = 0;
	TSharedPtr<SUpdateScreen> Screen;

	void Make(bool bThumbs)
	{
		Updates = 0;
		Exits = 0;
		SAssignNew(Screen, SUpdateScreen)
			.Thumbs(bThumbs)
			.OnUpdate_Lambda([this]() { ++Updates; })
			.OnExit_Lambda([this]() { ++Exits; });
	}

	void Press(SWidget& Widget, const FKey& Key)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		Widget.OnKeyDown(FGeometry(), Event);
		Widget.OnKeyUp(FGeometry(), Event);
	}
END_DEFINE_SPEC(FUpdatesSpec)

void FUpdatesSpec::Define()
{
	Describe("what Google Play says", [this]()
	{
		BeforeEach([]() { Updates::Hear(Updates::UpToDate); });
		AfterEach([]() { Updates::Hear(Updates::UpToDate); });

		It("asks for an update once there is a newer version", [this]()
		{
			TestFalse("not before", Updates::IsNeeded());
			Updates::Hear(Updates::Newer);
			TestTrue("needed", Updates::IsNeeded());
		});

		It("lets them play again if the newer version is withdrawn", [this]()
		{
			Updates::Hear(Updates::Newer);
			Updates::Hear(Updates::UpToDate);
			TestFalse("needed", Updates::IsNeeded());
		});

		It("changes nothing when Google Play does not know", [this]()
		{
			constexpr int32 Unknown = 0;
			Updates::Hear(Unknown);
			TestFalse("nobody is kept out", Updates::IsNeeded());
			Updates::Hear(Updates::Newer);
			Updates::Hear(Unknown);
			TestTrue("nor let back in", Updates::IsNeeded());
		});
	});

	Describe("the screen", [this]()
	{
		BeforeEach([this]() { Make(true); });
		AfterEach([this]() { Screen.Reset(); });

		It("goes to Google Play as often as Update is pressed", [this]()
		{
			Press(*Screen->GetButton(), EKeys::Enter);
			Press(*Screen->GetButton(), EKeys::Enter);
			TestEqual("times", Updates, 2);
		});

		It("only goes away by leaving the game", [this]()
		{
			Press(*Screen, EKeys::Escape);
			TestEqual("exits with Escape", Exits, 0);
			Press(*Screen, EKeys::Android_Back);
			TestEqual("exits with the phone's back button", Exits, 1);
			TestEqual("updates", Updates, 0);
		});

		It("has one button, on the screen and big enough for a thumb", [this]()
		{
			int32 Buttons = 0;
			for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Screen.ToSharedRef(), FVector2D(2400.0, 1080.0)))
			{
				if (ScreenLayout::IsForPressing(*Shown.Widget))
				{
					++Buttons;
					const FSlateRect Bounds = Shown.Geometry.GetLayoutBoundingRect();
					TestTrue("on the screen", Bounds.Top >= 0.f && Bounds.Bottom <= 1080.f);
					TestTrue("tall enough", Bounds.GetSize().Y >= 120.f);
				}
			}
			TestEqual("buttons", Buttons, 1);
		});
	});
}

#endif
