#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Online/EpicLogin.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Signs in for real, so it needs the internet and Config/EpicKeys.ini. Not part of the logic tests. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEpicLoginTest, "JustFootball.EpicLogin.signs in without an account",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FEpicLoginTest::RunTest(const FString&)
{
	if (!TestTrue("built with the keys", UEpicLogin::HasKeys()))
	{
		return false;
	}
	UEpicLogin::Get(AutomationCommon::GetAnyGameWorld()).SignIn();
	const auto Settled = []()
	{
		return UEpicLogin::Get(AutomationCommon::GetAnyGameWorld()).GetState() != EEpicLogin::SigningIn;
	};
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand(Settled, [this]() { AddError(TEXT("Epic never answered")); return true; }, 45.f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		TestTrue("signed in", UEpicLogin::Get(AutomationCommon::GetAnyGameWorld()).GetState() == EEpicLogin::SignedIn);
		return true;
	}));
	return true;
}

#endif
