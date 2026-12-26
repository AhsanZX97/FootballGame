#include "Locker/Appearance.h"
#include "Misc/AutomationTest.h"
#include "Online/Lobby.h"
#include "Online/LobbySave.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FLobbySpec, "JustFootball.Lobby",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FLobbySpec)

void FLobbySpec::Define()
{
	Describe("names", [this]()
	{
		It("trims what was typed and keeps it short enough to show", [this]()
		{
			TestEqual("trimmed", Lobby::TidyName(TEXT("  Ace  "), TEXT("Nobody")), FString(TEXT("Ace")));
			TestEqual("cut", Lobby::TidyName(FString::ChrN(80, 'x'), TEXT("Nobody")).Len(), Lobby::LongestName);
		});

		It("uses another name when nothing readable was typed", [this]()
		{
			TestEqual("spaces", Lobby::TidyName(TEXT("   "), TEXT("Nobody")), FString(TEXT("Nobody")));
			TestEqual("line breaks and tabs", Lobby::TidyName(TEXT("\n\t\r"), TEXT("Nobody")), FString(TEXT("Nobody")));
		});

		It("leaves no line breaks in the middle", [this]()
		{
			TestEqual("one line", Lobby::TidyName(TEXT("Ace\nHigh"), TEXT("Nobody")), FString(TEXT("Ace High")));
		});
	});

	Describe("settings", [this]()
	{
		It("only allows an odd number of goals, so that somebody always wins", [this]()
		{
			for (const int32 Asked : {-3, 0, 1, 2, 3, 4, 6, 8, 5000})
			{
				FLobbySettings Settings;
				Settings.BestOf = Asked;
				Settings.Tidy(TEXT("Ace"));
				TestTrue(FString::Printf(TEXT("%d becomes one on offer"), Asked), Lobby::BestOfChoices.Contains(Settings.BestOf));
			}
		});

		It("keeps a length that is on offer", [this]()
		{
			FLobbySettings Settings;
			Settings.BestOf = 7;
			Settings.Tidy(TEXT("Ace"));
			TestEqual("best of 7", Settings.BestOf, 7);
		});

		It("plays for longer when there are more players, unless the host says otherwise", [this]()
		{
			FLobbySettings Settings;
			Settings.SetMode(EMatchMode::TwoVsTwo);
			TestEqual("best of 5", Settings.BestOf, 5);
			Settings.BestOf = 7;
			Settings.SetMode(EMatchMode::TwoVsTwo);
			TestEqual("still theirs", Settings.BestOf, 7);
			Settings.SetMode(EMatchMode::OneVsOne);
			TestEqual("best of 3", Settings.BestOf, 3);
		});

		It("puts the guest beside the host or across from them", [this]()
		{
			FLobbySettings Settings;
			TestTrue("a 1v1 is always against each other", Football::TeamOf(Settings.GetGuestSeat()) == EFootballTeam::Away && !Settings.AreTogether());
			Settings.SetMode(EMatchMode::TwoVsTwo);
			TestTrue("together", Football::TeamOf(Settings.GetGuestSeat()) == EFootballTeam::Home && Settings.GetGuestSeat() != 0 && Settings.AreTogether());
			Settings.bTogether = false;
			TestTrue("against", Football::TeamOf(Settings.GetGuestSeat()) == EFootballTeam::Away && !Settings.AreTogether());
		});

		It("does not believe in a mode it has never heard of", [this]()
		{
			FLobbySettings Settings;
			Settings.Mode = static_cast<EMatchMode>(200);
			Settings.Tidy(TEXT("Ace"));
			TestTrue("a 1v1", Settings.Mode == EMatchMode::OneVsOne);
		});

		It("names a lobby after its host until they name it", [this]()
		{
			FLobbySettings Settings;
			Settings.Tidy(TEXT("Ace"));
			TestEqual("after the host", Settings.Name, FString(TEXT("Ace's lobby")));
			Settings.Name = TEXT("Sunday league");
			Settings.Tidy(TEXT("Ace"));
			TestEqual("theirs", Settings.Name, FString(TEXT("Sunday league")));
		});
	});

	Describe("passwords", [this]()
	{
		It("lets anybody in when there is none", [this]()
		{
			TestTrue("nothing typed", Lobby::IsPassword(TEXT(""), Lobby::Scramble(TEXT(""))));
			TestTrue("something typed anyway", Lobby::IsPassword(TEXT(""), Lobby::Scramble(TEXT("guess"))));
		});

		It("only lets in people who know it", [this]()
		{
			TestTrue("right", Lobby::IsPassword(TEXT("Tikka7"), Lobby::Scramble(TEXT("Tikka7"))));
			TestFalse("wrong case", Lobby::IsPassword(TEXT("Tikka7"), Lobby::Scramble(TEXT("tikka7"))));
			TestFalse("nothing typed", Lobby::IsPassword(TEXT("Tikka7"), Lobby::Scramble(TEXT(""))));
			TestFalse("sent as it is", Lobby::IsPassword(TEXT("Tikka7"), TEXT("Tikka7")));
		});

		It("can send any password in an address", [this]()
		{
			const FString Sent = Lobby::Scramble(TEXT("a?b=c&d #é"));
			TestFalse("something is sent", Sent.IsEmpty());
			for (const TCHAR Letter : Sent)
			{
				TestTrue("only letters and digits", FChar::IsAlnum(Letter) && Letter < 128);
			}
		});
	});

	Describe("addresses", [this]()
	{
		It("accepts what people type", [this]()
		{
			TestEqual("numbers", Lobby::TidyAddress(TEXT(" 192.168.1.20 ")).Get(FString()), FString(TEXT("192.168.1.20")));
			TestEqual("a port", Lobby::TidyAddress(TEXT("192.168.1.20:7778")).Get(FString()), FString(TEXT("192.168.1.20:7778")));
			TestEqual("a name", Lobby::TidyAddress(TEXT("home.example.com")).Get(FString()), FString(TEXT("home.example.com")));
		});

		It("turns down anything that is not an address", [this]()
		{
			for (const TCHAR* Typed : {TEXT(""), TEXT("   "), TEXT("1.2.3.4?game=Other"), TEXT("/Game/Maps/Arena1v1"), TEXT("two words"), TEXT("1.2.3.4:"), TEXT("1.2.3.4:99999"), TEXT(":7777"), TEXT("a:b:c")})
			{
				TestFalse(Typed, Lobby::TidyAddress(Typed).IsSet());
			}
		});

		It("picks the host's address on the same network", [this]()
		{
			const TArray<FString> Theirs = {TEXT("169.254.123.155"), TEXT("10.8.0.4"), TEXT("192.168.1.124")};
			TestEqual("same network", Lobby::NearestAddress(Theirs, {TEXT("192.168.1.30")}), FString(TEXT("192.168.1.124")));
			TestEqual("through a vpn", Lobby::NearestAddress(Theirs, {TEXT("10.8.0.9")}), FString(TEXT("10.8.0.4")));
		});

		It("goes straight to a host on the same computer", [this]()
		{
			TestEqual("this computer", Lobby::NearestAddress({TEXT("169.254.1.1"), TEXT("192.168.1.124")}, {TEXT("192.168.1.124")}), FString(TEXT("127.0.0.1")));
		});

		It("avoids addresses that lead nowhere when it has to guess", [this]()
		{
			TestEqual("the real one", Lobby::NearestAddress({TEXT("169.254.123.155"), TEXT("192.168.1.124")}, {TEXT("172.16.0.2")}), FString(TEXT("192.168.1.124")));
			TestEqual("no choice", Lobby::NearestAddress({}, {TEXT("172.16.0.2")}), FString());
		});
	});

	Describe("explaining what went wrong", [this]()
	{
		It("says something different, and readable, for each reason to be turned away", [this]()
		{
			TSet<FString> Said;
			for (const TCHAR* Reason : {Lobby::WrongPassword, Lobby::Full, Lobby::HostLeft, TEXT("whatever the engine says")})
			{
				const FString Text = Lobby::Explain(Reason).ToString();
				TestFalse(Reason, Text.IsEmpty() || Text.Contains(Reason));
				Said.Add(Text);
			}
			TestEqual("all different", Said.Num(), 4);
		});
	});

	Describe("kits", [this]()
	{
		It("changes the visitor's kit only when the two could be mixed up", [this]()
		{
			const FAppearance Host = Looks::Default(EFootballTeam::Home);
			const FAppearance Different = Looks::Default(EFootballTeam::Away);
			TestTrue("left alone", Looks::InAwayKit(Different, Host) == Different);

			FAppearance Same = Host;
			Same.Height = 0.5f;
			const FAppearance Changed = Looks::InAwayKit(Same, Host);
			TestFalse("another shirt", Changed.ShirtColour == Host.ShirtColour);
			TestEqual("the same person", Changed.Height, 0.5f);
		});
	});

	Describe("what is remembered", [this]()
	{
		AfterEach([this]() { ULobbySave::Forget(); });

		It("starts with a made-up name, not one from the computer", [this]()
		{
			ULobbySave::Forget();
			const FString Name = ULobbySave::Load()->PlayerName;
			TestTrue("made up", Name.StartsWith(TEXT("Player ")));
			TestFalse("not the account's", Name.Contains(FPlatformProcess::UserName()));
			TestEqual("the same next time", ULobbySave::Load()->PlayerName, Name);
		});

		It("keeps the name, the settings and the last address", [this]()
		{
			ULobbySave* Save = ULobbySave::Load();
			Save->PlayerName = TEXT("Ace");
			Save->Settings.BestOf = 5;
			Save->Settings.bPowerUps = false;
			Save->Address = TEXT("192.168.1.20");
			TestTrue("stored", Save->Store());

			const ULobbySave* Again = ULobbySave::Load();
			TestEqual("name", Again->PlayerName, FString(TEXT("Ace")));
			TestEqual("goals", Again->Settings.BestOf, 5);
			TestFalse("power-ups", Again->Settings.bPowerUps);
			TestEqual("address", Again->Address, FString(TEXT("192.168.1.20")));
		});
	});
}

#endif
