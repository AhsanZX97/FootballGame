#include "AI/FootballView.h"
#include "Ball/MatchBall.h"
#include "Core/JustFootballSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/LockerSave.h"
#include "Match/FootballArena.h"
#include "Match/FootballMatch.h"
#include "Match/MatchState.h"
#include "Match/Tutorial.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Online/EpicLogin.h"
#include "Online/LobbySave.h"
#include "Online/MatchLink.h"
#include "Player/Footballer.h"
#include "Player/FootballerAvatar.h"
#include "Player/FootballPlayerController.h"
#include "Tests/AutomationCommon.h"
#include "UI/LobbyScreen.h"
#include "UI/MainMenu.h"
#include "UI/MainMenuMode.h"
#include "UI/PauseMenu.h"
#include "UI/Versus.h"
#include "UnrealClient.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Two people playing each other, for real: one copy of the game runs the host's test while another runs the joiner's.
 * Neither passes without the other. Each writes down where it showed everything, frame by frame, to compare afterwards.
 */
namespace OnlineTest
{
	const TCHAR* Password = TEXT("goal");

	/** How many goals to play for. -JFBestOf=5 gives more of a match to compare. */
	int32 BestOf()
	{
		int32 Goals = 1;
		FParse::Value(FCommandLine::Get(), TEXT("JFBestOf="), Goals);
		return Goals;
	}

	/** What the host picks for Players in the lobby: -JFPlayers=Together or Against makes it a 2v2. Both sides need telling. */
	FString Players()
	{
		FString Choice(TEXT("OneVsOne"));
		FParse::Value(FCommandLine::Get(), TEXT("JFPlayers="), Choice);
		return Choice;
	}

	bool IsTeams()
	{
		return Players() != TEXT("OneVsOne");
	}

	EFootballTeam GuestTeam()
	{
		return Players() == TEXT("Together") ? EFootballTeam::Home : EFootballTeam::Away;
	}

	APlayerController* FindController()
	{
		const UWorld* World = AutomationCommon::GetAnyGameWorld();
		return World ? World->GetFirstPlayerController() : nullptr;
	}

	TSharedPtr<SMainMenu> FindMenu()
	{
		const AMainMenuController* Controller = Cast<AMainMenuController>(FindController());
		return Controller ? Controller->GetMenu() : nullptr;
	}

	TSharedPtr<SVersus> FindVersus()
	{
		const AMainMenuController* Controller = Cast<AMainMenuController>(FindController());
		return Controller ? Controller->GetVersus() : nullptr;
	}

	AFootballPlayerController* FindPlayer()
	{
		return Cast<AFootballPlayerController>(FindController());
	}

	TSharedPtr<SLobby> FindLobby()
	{
		const AFootballPlayerController* Player = FindPlayer();
		return Player ? Player->GetLobby() : nullptr;
	}

	const AMatchState* FindMatch()
	{
		const AMatchState* Match = AMatchState::In(AutomationCommon::GetAnyGameWorld());
		return Match && Match->IsSetUp() ? Match : nullptr;
	}

	bool IsIn(EMatchPhase Phase)
	{
		const AMatchState* Match = FindMatch();
		return Match && !Match->IsInLobby() && Match->GetRules().GetPhase() == Phase;
	}

	/** The host has said the match is there, and this copy of the game is showing it. */
	bool IsAt(EVenue Venue)
	{
		TActorIterator<AFootballArena> Arena(FindMatch()->GetWorld());
		return FindMatch()->GetVenue() == Venue && Arena->GetVenue() == Venue;
	}

	void Tap(const FKey& Key)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}

	void Click(const TSharedPtr<SWidget>& Target)
	{
		if (!Target)
		{
			return;
		}
		FSlateApplication& Slate = FSlateApplication::Get();
		const FVector2D At(Target->GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5)));
		const TSet<FKey> Held = {EKeys::LeftMouseButton};
		const FModifierKeysState NoModifiers;
		Slate.SetCursorPos(At);
		Slate.ProcessMouseMoveEvent(FPointerEvent(FSlateApplicationBase::CursorPointerIndex, At, At, TSet<FKey>(), EKeys::Invalid, 0.f, NoModifiers));
		Slate.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(FSlateApplicationBase::CursorPointerIndex, At, At, Held, EKeys::LeftMouseButton, 0.f, NoModifiers));
		Slate.ProcessMouseButtonUpEvent(FPointerEvent(FSlateApplicationBase::CursorPointerIndex, At, At, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, NoModifiers));
	}

	void Type(const TSharedPtr<SWidget>& Box, const FString& Text)
	{
		Click(Box);
		for (const TCHAR Letter : Text)
		{
			FSlateApplication::Get().ProcessKeyCharEvent(FCharacterEvent(Letter, FModifierKeysState(), 0, false));
		}
	}

	void Capture(const FString& Name)
	{
		FString Folder;
		if (FParse::Value(FCommandLine::Get(), TEXT("JFShots="), Folder))
		{
			FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false);
		}
	}

	/** Plays as the computer would, but through the controls and whatever lies between them and the match. */
	void PlayByItself(int32 Seed)
	{
		AFootballPlayerController* Player = FindPlayer();
		const TSharedRef<FFootballBrain> Brain = MakeShared<FFootballBrain>(Seed);
		Player->Script = [Brain]()
		{
			const AMatchState& Match = *FindMatch();
			const UJustFootballSettings& Settings = UJustFootballSettings::Get();
			FBrainView View = Football::See(*Match.GetMe(), *Match.GetBall());
			View.Skill = Settings.Opponent;
			return Brain->Think(View, Settings);
		};
	}

	/** Either side is paid for the match by its own copy of the game, with more on top for playing somebody. */
	void CheckPay(FAutomationTestBase& Test, int32 Before)
	{
		const AMatchState& Match = *FindMatch();
		const TArray<FPayLine>& Pay = Match.GetPay();
		const FMatchRules& Rules = Match.GetRules();
		const bool bWon = Rules.GetScore(Match.GetMyTeam()) > Rules.GetScore(Football::Opponent(Match.GetMyTeam()));
		const auto Has = [&Pay](EPayFor For) { return Pay.ContainsByPredicate([For](const FPayLine& Line) { return Line.For == For; }); };
		Test.TestTrue("paid for how it went", Has(bWon ? EPayFor::Win : EPayFor::Loss));
		Test.TestTrue("and for playing online", Has(EPayFor::Online));
		if (BestOf() == 1 && bWon)
		{
			// The chain behind the only goal is still up.
			const FPayLine* Tricks = Pay.FindByPredicate([](const FPayLine& Line) { return Line.For == EPayFor::Tricks; });
			Test.TestEqual("and for each trick", Tricks ? Tricks->Count : 0, Match.GetStyle().ValueFor(Match.GetMyTeam()));
		}
		Test.TestEqual("saved", ULockerSave::Load()->Wallet.GetCoins(), Before + MatchPay::Total(Pay));
		Test.AddInfo(FString::Printf(TEXT("PAID %d"), MatchPay::Total(Pay)));
	}

	int32 CountCoins()
	{
		return ULockerSave::Load()->Wallet.GetCoins();
	}

	void ForgetCoins()
	{
		UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0);
	}

	/** What there is for being a goal up when the other player walks out, as the first win of the day. */
	int32 PayForStaying()
	{
		const FMoneyTuning& Money = UJustFootballSettings::Get().Money;
		FMatchTuning Match;
		Match.BestOf = UJustFootballSettings::Get().GetBestOf(IsTeams() ? EMatchMode::TwoVsTwo : EMatchMode::OneVsOne);
		return FMath::RoundToInt32((Match.GoalsToWin() * Money.Win + Money.Goal) * (1.f + Money.OnlineBonus)) + Money.FirstWinOfDay;
	}

	/** Only the host can: the ball goes where its copy of the game says. */
	void Score(EFootballTeam Team)
	{
		constexpr double PastTheLine = 60.0;
		FindMatch()->GetBall()->PlaceAt(FVector((FindMatch()->GetArena().HalfLength + PastTheLine) * Football::AttackSign(Team), 0.0, 0.0));
	}

	/** The match is going on with one team a goal up. */
	bool IsAhead(EFootballTeam Team)
	{
		return IsIn(EMatchPhase::Playing) && FindMatch()->GetRules().GetScore(Team) == 1;
	}

	/** Both sides see as many players as they should, on the right teams and in the right kits. */
	void CheckTeams(FAutomationTestBase& Test, int32 Seat)
	{
		const AMatchState& Match = *FindMatch();
		Test.TestEqual("players", Match.GetPlayers().Num(), IsTeams() ? 4 : 2);
		Test.TestEqual("my seat", Match.GetMySeat(), Seat);
		Test.TestEqual("the pitch", Match.GetBall()->GetArena().HalfLength, Match.GetArena().HalfLength);
		for (const AFootballer* Player : Match.GetPlayers())
		{
			const FColor Shirt = Player->GetAvatar()->GetWorn().ShirtColour;
			Test.TestFalse("on the pitch", Player->IsHidden());
			if (IsTeams())
			{
				Test.TestTrue("home is blue and away is red", Player->GetTeam() == EFootballTeam::Home ? Shirt.B > 180 && Shirt.R < 90 : Shirt.R > 180 && Shirt.B < 90);
			}
		}
	}

	/** Where everything was shown on this screen, for comparing with the other one. */
	class FRecorder
	{
	public:
		explicit FRecorder(const TCHAR* InName) : Name(InName) {}

		void Note()
		{
			const AMatchState* Match = FindMatch();
			if (!Match || Match->IsInLobby())
			{
				return;
			}
			const auto At = [](const FVector& Where) { return FString::Printf(TEXT("%.1f,%.1f,%.1f"), Where.X, Where.Y, Where.Z); };
			const UMatchLink& Link = *FindPlayer()->GetLink();
			FString Others;
			for (int32 Seat = 2; Seat < Match->GetPlayers().Num(); ++Seat)
			{
				Others += TEXT(",") + At(Match->GetPlayer(Seat)->GetFeet());
			}
			Rows.Add(FString::Printf(TEXT("%.4f,%d,%s,%s,%s,%.4f,%.1f,%d%s"), FPlatformTime::Seconds(), static_cast<int32>(Match->GetRules().GetPhase()),
				*At(Match->GetBall()->GetActorLocation()), *At(Match->GetPlayer(EFootballTeam::Home)->GetFeet()), *At(Match->GetPlayer(EFootballTeam::Away)->GetFeet()),
				Link.GetLead(), Link.GetLastError(), Link.GetBallCorrections(), *Others));
			TotalError += Link.GetLastError();
			LongestLead = FMath::Max(LongestLead, Link.GetLead());
			for (const EFootballTeam Team : {EFootballTeam::Home, EFootballTeam::Away})
			{
				const bool bNow = Match->GetPlayer(Team)->IsBallSafe();
				Tricks[static_cast<int32>(Team)] += bNow && !bTricking[static_cast<int32>(Team)];
				bTricking[static_cast<int32>(Team)] = bNow;
			}
		}

		void Write() const
		{
			FFileHelper::SaveStringArrayToFile(Rows, *(FPaths::ProjectSavedDir() / TEXT("Online") / Name + TEXT(".csv")));
		}

		double GetAverageError() const { return Rows.IsEmpty() ? 0.0 : TotalError / Rows.Num(); }
		double GetLongestLead() const { return LongestLead; }

		/** How many tricks this screen showed. Both should show about the same. */
		FString DescribeTricks() const { return FString::Printf(TEXT("TRICKS home %d away %d"), Tricks[0], Tricks[1]); }

	private:
		FString Name;
		TArray<FString> Rows;
		double TotalError = 0.0;
		double LongestLead = 0.0;
		int32 Tricks[2] = {0, 0};
		bool bTricking[2] = {false, false};
	};

	/** What a test does, one step after another. */
	class FSteps
	{
	public:
		explicit FSteps(FAutomationTestBase& InTest) : Test(InTest) {}

		void Do(TFunction<void()> Step, float Pause = 0.5f)
		{
			Add(new FFunctionLatentCommand([Step]() { Step(); return true; }));
			Add(new FWaitLatentCommand(Pause));
		}

		/** Gives up on the whole test if it never happens, as nothing after it would make sense. */
		void Until(TFunction<bool()> Ready, const TCHAR* Complaint, float Patience = 60.f)
		{
			FAutomationTestBase* Owner = &Test;
			Add(new FUntilCommand(Ready, [Owner, Complaint]()
			{
				Capture(TEXT("online_stuck"));
				Owner->AddError(Complaint);
				return true;
			}, Patience));
		}

		void OpenVersus(bool bThumbs = false)
		{
			// Somebody new would get the tutorial instead.
			UTutorialSave::NoteSeen();
			GEngine->Exec(AutomationCommon::GetAnyGameWorld(), bThumbs ? TEXT("open /Game/Maps/Arena1v1?Touch") : TEXT("open /Game/Maps/Arena1v1"));
			Until([]() { return FindMenu().IsValid(); }, TEXT("the menu never opened"));
			Do([]() {}, 1.5f);
			Do([]() { Click(FindMenu()->GetButton(EMainMenuButton::Play)); });
			Do([]() { Click(FindMenu()->GetButton(EMainMenuButton::VsHuman)); });
			Until([]() { return FindVersus().IsValid(); }, TEXT("Play vs Human never opened"));
		}

		/** Through Epic there is only the list. Without it, this types in the address of a lobby on this computer. */
		void JoinLobby()
		{
			const auto IsOnline = []() { return UEpicLogin::Get(AutomationCommon::GetAnyGameWorld()).GetState() == EEpicLogin::SignedIn; };
			Until([IsOnline]() { return FindVersus().IsValid() && (!IsOnline() || FindVersus()->Find("Lobby0").IsValid()); }, TEXT("never found the lobby"));
			Do([IsOnline]()
			{
				if (!IsOnline())
				{
					Type(FindVersus()->Find("Address"), TEXT("127.0.0.1"));
				}
			});
			Do([IsOnline]() { Click(FindVersus()->Find(IsOnline() ? "Lobby0" : "Join")); }, 0.1f);
			Until([]() { return FindLobby().IsValid() && FindMatch()->GetGuest().bHere; }, TEXT("never got into the lobby"));
		}

		void LeaveMatch()
		{
			Do([]() { FindPlayer()->OpenPauseMenu(); });
			Do([]() { Click(FindPlayer()->GetPauseMenu()->GetButton(EPauseMenuButton::MainMenu)); });
			Until([]() { return FindVersus().IsValid(); }, TEXT("leaving never went back to the menu"));
		}

	private:
		static void Add(IAutomationLatentCommand* Command) { FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShareable(Command)); }
		FAutomationTestBase& Test;
	};
}

using namespace OnlineTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOnlineHostTest, "JustFootball.Online.host",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FOnlineHostTest::RunTest(const FString&)
{
	const TSharedRef<FRecorder> Recorder = MakeShared<FRecorder>(TEXT("host"));
	const int32 Coins = ULockerSave::Load()->Wallet.GetCoins();
	ULobbySave::Forget();
	UVenueSave::Forget();
	FSteps Steps(*this);
	Steps.OpenVersus();
	Steps.Do([]() { Type(FindVersus()->Find("Name"), TEXT("Alex")); Tap(EKeys::Enter); });
	Steps.Do([]() { Capture(TEXT("online_versus")); });
	Steps.Do([]() { Click(FindVersus()->Find("Host")); });
	Steps.Until([]() { return FindLobby().IsValid(); }, TEXT("the lobby never opened"));

	Steps.Do([]() {}, 1.f);
	Steps.Do([]() { Click(FindLobby()->Find(*Players())); });
	Steps.Do([]() { Click(FindLobby()->Find(*FString::Printf(TEXT("BestOf%d"), BestOf()))); });
	Steps.Do([]() { Type(FindLobby()->Find("Password"), Password); Tap(EKeys::Enter); });
	Steps.Do([this]()
	{
		const FLobbySettings& Settings = FindMatch()->GetSettings();
		TestEqual("name", Settings.Name, FString(TEXT("Alex's lobby")));
		TestEqual("best of", Settings.BestOf, BestOf());
		TestTrue("locked", Settings.bLocked);
		TestFalse("cannot start alone", FindLobby()->CanStart());
		TestTrue("the lobby is where the match will be", IsAt(EVenue::Park));
		Capture(TEXT("online_lobby_alone"));
	});
	Steps.Until([]() { return FindLobby().IsValid() && FindLobby()->CanStart(); }, TEXT("nobody ever joined"));
	Steps.Do([this]()
	{
		TestEqual("who joined", FindMatch()->GetGuest().Name, FString(TEXT("Sam")));
	}, 1.f);
	Steps.Do([]() { Capture(TEXT("online_lobby")); });
	Steps.Do([]() { Click(FindLobby()->Find("Start")); }, 0.1f);

	Steps.Until([]() { return IsIn(EMatchPhase::Playing); }, TEXT("the match never started"));
	Steps.Do([this]() { CheckTeams(*this, 0); }, 0.f);
	Steps.Do([]() { PlayByItself(1); }, 0.f);
	Steps.Until([Recorder]() { Recorder->Note(); return IsIn(EMatchPhase::Finished); }, TEXT("nobody ever scored"), 150.f);
	Steps.Do([]() {}, 2.f);
	Steps.Do([this, Recorder, Coins]()
	{
		Recorder->Write();
		CheckPay(*this, Coins);
		AddInfo(Recorder->DescribeTricks());
		AddInfo(FString::Printf(TEXT("SCORE %d-%d"), FindMatch()->GetRules().GetScore(EFootballTeam::Home), FindMatch()->GetRules().GetScore(EFootballTeam::Away)));
		Capture(TEXT("online_host_finish"));
	}, 1.5f);

	Steps.Do([]() { Tap(EKeys::R); }, 0.3f);
	Steps.Do([this]() { TestTrue("a rematch takes two", FindMatch()->GetHost().bAgain || IsIn(EMatchPhase::Kickoff)); }, 0.f);
	Steps.Do([]() { Capture(TEXT("online_waiting")); }, 0.f);
	Steps.Until([]() { return IsIn(EMatchPhase::Playing); }, TEXT("the rematch never started"));
	Steps.Do([this]() { TestTrue("the rematch is somewhere else", IsAt(EVenue::City)); }, 0.f);
	Steps.Do([]() { Tap(EKeys::Escape); });
	Steps.Do([this]()
	{
		const TSharedPtr<SPauseMenu> Menu = FindPlayer()->GetPauseMenu();
		if (TestTrue("the pause menu", Menu.IsValid()))
		{
			TestFalse("does not stop the match", FindPlayer()->IsPaused());
			Capture(TEXT("online_pause"));
		}
	});
	Steps.Do([]() { Click(FindPlayer()->GetPauseMenu()->GetButton(EPauseMenuButton::Lobby)); });
	Steps.Until([]() { return FindLobby().IsValid(); }, TEXT("never went back to the lobby"));
	Steps.Until([]() { return FindLobby().IsValid() && !FindLobby()->CanStart(); }, TEXT("never noticed the other player leave"));
	Steps.Do([this]() { TestTrue("and the next will be somewhere else again", IsAt(EVenue::Desert)); }, 0.f);
	Steps.Do([]() { Click(FindLobby()->Find("Leave")); });
	Steps.Until([]() { return FindVersus().IsValid(); }, TEXT("leaving never went back to the menu"));
	Steps.Do([]() { ULobbySave::Forget(); });
	return true;
}

/** Somebody walks out in the middle of a match: first whoever joined, who then comes back, and then the host. Laid out for phones. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOnlineLeavingHostTest, "JustFootball.OnlineLeaving.host",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FOnlineLeavingHostTest::RunTest(const FString&)
{
	ULobbySave::Forget();
	ForgetCoins();
	FSteps Steps(*this);
	const auto Start = [&Steps]()
	{
		Steps.Until([]() { return FindLobby().IsValid() && FindLobby()->CanStart(); }, TEXT("nobody ever joined"));
		Steps.Do([]() { Capture(TEXT("online_phone_lobby")); }, 1.f);
		Steps.Do([]() { Click(FindLobby()->Find("Start")); }, 0.1f);
		Steps.Until([]() { return IsIn(EMatchPhase::Playing); }, TEXT("the match never started"));
	};
	Steps.OpenVersus(true);
	Steps.Do([]() { Capture(TEXT("online_phone_versus")); });
	Steps.Do([]() { Click(FindVersus()->Find("Host")); });
	Steps.Until([]() { return FindLobby().IsValid(); }, TEXT("the lobby never opened"));
	Steps.Do([]() {}, 1.f);
	Steps.Do([]() { Click(FindLobby()->Find(*Players())); });
	Start();
	Steps.Do([]() { Score(EFootballTeam::Home); }, 0.f);
	Steps.Until([]() { return FindLobby().IsValid(); }, TEXT("never went back to the lobby when the other player left"));
	Steps.Do([this]()
	{
		TestFalse("nobody to play", FindLobby()->CanStart());
		TestEqual("paid for being ahead when they left", CountCoins(), PayForStaying());
	}, 0.f);
	Start();
	Steps.Do([]() { Score(GuestTeam()); }, 0.f);
	Steps.Until([]() { return IsAhead(GuestTeam()); }, TEXT("the goal never counted"));
	Steps.Do([]() {}, 2.f);
	Steps.LeaveMatch();
	Steps.Do([this]() { TestEqual("nothing for walking out", CountCoins(), PayForStaying()); }, 0.f);
	Steps.Do([]() { ULobbySave::Forget(); ForgetCoins(); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOnlineLeavingJoinTest, "JustFootball.OnlineLeaving.join",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FOnlineLeavingJoinTest::RunTest(const FString&)
{
	// How the engine puts it when the host goes.
	AddExpectedError(TEXT("BroadcastNetworkFailure"), EAutomationExpectedErrorFlags::Contains, 0);
	ULobbySave::Forget();
	ForgetCoins();
	FSteps Steps(*this);
	Steps.OpenVersus(true);
	Steps.Until([]() { return FindVersus().IsValid() && FindVersus()->Find("Lobby0").IsValid(); }, TEXT("never found the lobby"));
	Steps.JoinLobby();
	Steps.Until([]() { return IsIn(EMatchPhase::Playing); }, TEXT("the match never started"));
	Steps.Do([this]() { TestTrue("still using thumbs", FindPlayer()->IsUsingTouchscreen()); }, 1.f);
	Steps.Do([]() { Capture(TEXT("online_phone_match")); });
	Steps.Until([]() { return IsAhead(EFootballTeam::Home); }, TEXT("the host's goal never arrived"));
	Steps.LeaveMatch();
	Steps.Do([this]() { TestEqual("nothing for walking out", CountCoins(), 0); }, 0.f);
	Steps.JoinLobby();
	Steps.Until([]() { return IsIn(EMatchPhase::Playing); }, TEXT("the second match never started"));
	Steps.Until([]() { return FindVersus().IsValid(); }, TEXT("never noticed the host leave"));
	Steps.Do([]() {}, 1.f);
	Steps.Do([this]()
	{
		TestFalse("not trying to get back in", FindVersus()->IsAsking());
		TestEqual("paid for being ahead when the host left", CountCoins(), PayForStaying());
		Capture(TEXT("online_phone_host_left"));
	});
	Steps.Do([]() { ULobbySave::Forget(); ForgetCoins(); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOnlineJoinTest, "JustFootball.Online.join",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FOnlineJoinTest::RunTest(const FString&)
{
	// The engine complains about being turned away, which is on purpose here.
	AddExpectedError(TEXT("WrongPassword"), EAutomationExpectedErrorFlags::Contains, 0);
	const TSharedRef<FRecorder> Recorder = MakeShared<FRecorder>(TEXT("join"));
	const int32 Coins = ULockerSave::Load()->Wallet.GetCoins();
	ULobbySave::Forget();
	FSteps Steps(*this);
	Steps.OpenVersus();
	Steps.Do([]() { Type(FindVersus()->Find("Name"), TEXT("Sam")); Tap(EKeys::Enter); });
	Steps.Until([]() { return FindVersus().IsValid() && FindVersus()->Find("Lobby0").IsValid(); }, TEXT("never found the lobby"));

	// Until the host has set the password, there is nothing to ask for.
	Steps.Do([]() {}, 6.f);
	Steps.Do([]() { Capture(TEXT("online_found")); });
	Steps.Do([]() { Click(FindVersus()->Find("Lobby0")); });
	Steps.Do([this]() { TestTrue("asks for the password", FindVersus()->IsAsking()); });
	Steps.Do([]() { Type(FindVersus()->Find("Password"), TEXT("wrong")); });
	Steps.Do([]() { Click(FindVersus()->Find("Enter")); }, 0.1f);
	Steps.Until([]() { return FindVersus().IsValid() && FindVersus()->IsAsking(); }, TEXT("the wrong password was never turned down"));
	Steps.Do([]() {}, 1.f);
	Steps.Do([]() { Capture(TEXT("online_wrong_password")); });
	Steps.Do([]() { Type(FindVersus()->Find("Password"), Password); });
	Steps.Do([]() { Click(FindVersus()->Find("Enter")); }, 0.1f);
	Steps.Until([]() { return FindLobby().IsValid() && FindMatch()->GetGuest().bHere; }, TEXT("never got into the lobby"));
	Steps.Do([this]()
	{
		TestEqual("the host", FindMatch()->GetHost().Name, FString(TEXT("Alex")));
		TestEqual("best of", FindMatch()->GetSettings().BestOf, BestOf());
		TestTrue("plays away, unless they are together", FindMatch()->GetMyTeam() == GuestTeam());
		TestTrue("sees the same place", IsAt(EVenue::Park));
	});
	Steps.Do([]() { Capture(TEXT("online_lobby_guest")); }, 0.1f);

	Steps.Until([]() { return IsIn(EMatchPhase::Playing); }, TEXT("the match never started"));
	Steps.Do([this]() { CheckTeams(*this, Players() == TEXT("Together") ? 2 : 1); }, 0.f);
	Steps.Do([]() { PlayByItself(2); }, 0.f);
	const TSharedRef<bool> bPictured = MakeShared<bool>(false);
	Steps.Until([Recorder, bPictured]()
	{
		Recorder->Note();
		if (!*bPictured && FindMatch() && IsIn(EMatchPhase::Playing) && FindMatch()->GetRules().GetPhaseTime() > 1.5)
		{
			*bPictured = true;
			Capture(TEXT("online_match_guest"));
		}
		return IsIn(EMatchPhase::Finished);
	}, TEXT("nobody ever scored"), 150.f);
	Steps.Do([]() {}, 2.f);
	Steps.Do([this, Recorder, Coins]()
	{
		Recorder->Write();
		CheckPay(*this, Coins);
		const FMatchRules& Rules = FindMatch()->GetRules();
		AddInfo(Recorder->DescribeTricks());
		AddInfo(FString::Printf(TEXT("SCORE %d-%d. On average %.1f cm out, at most %.0f ms behind"), Rules.GetScore(EFootballTeam::Home), Rules.GetScore(EFootballTeam::Away),
			Recorder->GetAverageError(), Recorder->GetLongestLead() * 1000.0));
		const EFootballTeam Mine = FindMatch()->GetMyTeam();
		const bool bWon = Rules.GetScore(Mine) > Rules.GetScore(Football::Opponent(Mine));
		TestTrue("told whether they have won", FindMatch()->GetHeadline().ToString().Contains(bWon ? TEXT("WIN") : TEXT("LOSE")));
		Capture(TEXT("online_guest_finish"));
	}, 3.f);

	Steps.Do([]() { Tap(EKeys::R); }, 0.f);
	Steps.Until([]() { return IsIn(EMatchPhase::Playing); }, TEXT("the rematch never started"));
	Steps.Do([this]() { TestTrue("somewhere else, along with the host", IsAt(EVenue::City)); }, 0.f);
	Steps.Until([]() { return FindLobby().IsValid(); }, TEXT("never went back to the lobby"));
	Steps.Do([]() {}, 1.f);
	Steps.Do([]() { Click(FindLobby()->Find("Leave")); });
	Steps.Until([]() { return FindVersus().IsValid(); }, TEXT("leaving never went back to the menu"));
	Steps.Do([]() { ULobbySave::Forget(); });
	return true;
}

#endif
