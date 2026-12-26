#include "Online/MatchLobbies.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "FootballGame.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"
#include "Match/FootballMatch.h"
#include "Match/MatchState.h"
#include "Online/EpicLobbies.h"
#include "Online/EpicLogin.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystemUtils.h"
#include "SocketSubsystem.h"
#include "UI/MainMenuMode.h"

namespace
{
	constexpr TCHAR Arena[] = TEXT("/Game/Maps/Arena1v1");
	constexpr int32 UsualPort = 7777;
	constexpr double SearchSeconds = 2.0;

	// What a lobby says about itself.
	const FName NameKey(TEXT("JF_NAME"));
	const FName HostKey(TEXT("JF_HOST"));
	const FName BestOfKey(TEXT("JF_BESTOF"));
	const FName ModeKey(TEXT("JF_MODE"));
	const FName PowerUpsKey(TEXT("JF_POWERUPS"));
	const FName LockedKey(TEXT("JF_LOCKED"));
	const FName FullKey(TEXT("JF_FULL"));
	const FName AddressesKey(TEXT("JF_ADDRESSES"));

	/** Makes Unreal listen at an address rather than through Epic. The name is Unreal's. */
	const TCHAR* const NearbyOnly = TEXT("bIsLanMatch");

	/** A phone that goes to sleep stops the game, and the other player loses it. */
	void KeepAwake(bool bAwake)
	{
		FPlatformApplicationMisc::ControlScreensaver(bAwake ? FGenericPlatformApplicationMisc::Disable : FGenericPlatformApplicationMisc::Enable);
	}

	/** The one that finds games on the local network. FEpicLobbies finds them anywhere. */
	IOnlineSessionPtr Sessions(const UObject* Context)
	{
		return Online::GetSessionInterface(Context->GetWorld(), FName(TEXT("Null")));
	}

	/** Every address this computer goes by. It is likely to have more than one, and cannot tell which others can reach. */
	TArray<FString> OwnAddresses()
	{
		TArray<TSharedPtr<FInternetAddr>> Adapters;
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalAdapterAddresses(Adapters);
		TArray<FString> Addresses;
		for (const TSharedPtr<FInternetAddr>& Adapter : Adapters)
		{
			const FString Address = Adapter->ToString(false);
			if (Address.Contains(TEXT(".")) && !Address.Contains(TEXT(":")) && !Address.StartsWith(TEXT("127.")))
			{
				Addresses.AddUnique(Address);
			}
		}
		return Addresses;
	}

	FOnlineSessionSettings Describe(const FLobbySettings& Lobby, const FString& HostName, bool bFull)
	{
		FOnlineSessionSettings Session;
		Session.bIsLANMatch = true;
		Session.bShouldAdvertise = true;
		Session.bAllowJoinInProgress = true;
		Session.NumPublicConnections = 2;

		const auto Say = [&Session](FName Key, const auto& Value) { Session.Set(Key, Value, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing); };
		Say(NameKey, Lobby.Name);
		Say(HostKey, HostName);
		Say(BestOfKey, Lobby.BestOf);
		Say(ModeKey, static_cast<int32>(Lobby.Mode));
		Say(PowerUpsKey, Lobby.bPowerUps);
		Say(LockedKey, Lobby.bLocked);
		Say(FullKey, bFull);
		Say(AddressesKey, FString::Join(OwnAddresses(), TEXT(",")));
		return Session;
	}
}

UMatchLobbies& UMatchLobbies::Get(const UObject* Context)
{
	return *Context->GetWorld()->GetGameInstance()->GetSubsystem<UMatchLobbies>();
}

void UMatchLobbies::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GEngine->OnNetworkFailure().AddUObject(this, &UMatchLobbies::OnNetworkFailure);
	GEngine->OnTravelFailure().AddUObject(this, &UMatchLobbies::OnTravelFailure);
}

void UMatchLobbies::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().RemoveAll(this);
		GEngine->OnTravelFailure().RemoveAll(this);
	}
	Super::Deinitialize();
}

void UMatchLobbies::Host(bool bInThumbs)
{
	if (bOpening)
	{
		return;
	}
	bOpening = true;
	bThumbs = bInThumbs;
	UEpicLogin::Get(this).WhenSettled([Weak = MakeWeakObjectPtr(this)]()
	{
		if (UMatchLobbies* Lobbies = Weak.Get())
		{
			Lobbies->OpenLobby();
		}
	});
}

void UMatchLobbies::OpenLobby()
{
	bOpening = false;
	bWasOnline = true;
	KeepAwake(true);
	FString Options = FString::Printf(TEXT("listen?game=%s?Online%s"), *AFootballMatch::StaticClass()->GetPathName(), bThumbs ? TEXT("?Touch") : TEXT(""));
	if (!UEpicLogin::Get(this).GetLobbies())
	{
		Options += FString(TEXT("?")) + NearbyOnly;
	}
	UGameplayStatics::OpenLevel(this, Arena, true, Options);
}

bool UMatchLobbies::IsHostingOnline() const
{
	return GetWorld()->GetNetMode() == NM_ListenServer && !GetWorld()->URL.HasOption(NearbyOnly) && UEpicLogin::Get(this).GetLobbies();
}

bool UMatchLobbies::IsAdvertisedOnline() const
{
	return IsHostingOnline() && UEpicLogin::Get(this).GetLobbies()->IsAdvertised();
}

void UMatchLobbies::Advertise(const FLobbySettings& Settings, const FString& HostName, bool bFull)
{
	if (IsHostingOnline())
	{
		UEpicLogin::Get(this).GetLobbies()->Advertise({Settings, HostName, bFull});
		return;
	}
	const IOnlineSessionPtr Service = Sessions(this);
	if (!Service)
	{
		return;
	}
	FOnlineSessionSettings Session = Describe(Settings, HostName, bFull);
	const bool bWorked = Service->GetNamedSession(NAME_GameSession) ? Service->UpdateSession(NAME_GameSession, Session) : Service->CreateSession(0, NAME_GameSession, Session);
	if (!bWorked)
	{
		// It can still be joined by its address.
		UE_LOG(LogJustFootball, Warning, TEXT("Nobody nearby will be able to find this lobby"));
	}
}

void UMatchLobbies::StopAdvertising()
{
	if (FEpicLobbies* Epic = UEpicLogin::Get(this).GetLobbies())
	{
		Epic->StopAdvertising();
	}
	if (const IOnlineSessionPtr Service = Sessions(this); Service && Service->GetNamedSession(NAME_GameSession))
	{
		Service->DestroySession(NAME_GameSession);
	}
}

TArray<FFoundLobby> UMatchLobbies::GetFound() const
{
	TArray<FFoundLobby> All = Nearby;
	if (const FEpicLobbies* Epic = UEpicLogin::Get(this).GetLobbies())
	{
		All.Append(Epic->GetFound());
	}
	return All;
}

void UMatchLobbies::Search()
{
	if (FEpicLobbies* Epic = UEpicLogin::Get(this).GetLobbies())
	{
		Epic->Search();
	}
	const IOnlineSessionPtr Service = Sessions(this);
	if (!Service || IsSearching())
	{
		return;
	}
	Searching = MakeShared<FOnlineSessionSearch>();
	Searching->bIsLanQuery = true;
	Searching->MaxSearchResults = 50;
	Searching->TimeoutInSeconds = SearchSeconds;
	SearchHandle = Service->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &UMatchLobbies::OnSearched));
	if (!Service->FindSessions(0, Searching.ToSharedRef()))
	{
		OnSearched(false);
	}
}

void UMatchLobbies::OnSearched(bool bWorked)
{
	const IOnlineSessionPtr Service = Sessions(this);
	const TSharedPtr<FOnlineSessionSearch> Search = MoveTemp(Searching);
	Searching.Reset();
	if (!Service || !Search)
	{
		return;
	}
	Service->ClearOnFindSessionsCompleteDelegate_Handle(SearchHandle);

	Nearby.Reset();
	const TArray<FString> Mine = OwnAddresses();
	for (const FOnlineSessionSearchResult& Result : Search->SearchResults)
	{
		const FOnlineSessionSettings& Said = Result.Session.SessionSettings;
		FFoundLobby Lobby;
		FString Connect;
		bool bFull = false;
		Said.Get(FullKey, bFull);
		if (bFull || !Said.Get(NameKey, Lobby.Settings.Name) || !Service->GetResolvedConnectString(Result, NAME_GamePort, Connect))
		{
			// Full, or some other game altogether.
			continue;
		}
		Said.Get(HostKey, Lobby.Host);
		Said.Get(BestOfKey, Lobby.Settings.BestOf);
		int32 Mode = 0;
		Said.Get(ModeKey, Mode);
		Lobby.Settings.Mode = static_cast<EMatchMode>(Mode);
		Said.Get(PowerUpsKey, Lobby.Settings.bPowerUps);
		Said.Get(LockedKey, Lobby.Settings.bLocked);

		// Anybody on the network can put anything in one of these.
		Lobby.Host = Lobby::TidyName(Lobby.Host, TEXT("?"));
		Lobby.Settings.Tidy(Lobby.Host);

		FString Addresses;
		Said.Get(AddressesKey, Addresses);
		TArray<FString> Theirs;
		Addresses.ParseIntoArray(Theirs, TEXT(","));
		FString Usual;
		FString Port;
		if (!Connect.Split(TEXT(":"), &Usual, &Port, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
		{
			Usual = Connect;
			Port = FString::FromInt(UsualPort);
		}
		const FString Best = Theirs.IsEmpty() ? Usual : Lobby::NearestAddress(Theirs, Mine);
		if (const TOptional<FString> Address = Lobby::TidyAddress(Best + TEXT(":") + Port))
		{
			Lobby.Address = *Address;
			Nearby.Add(Lobby);
		}
	}
	UE_LOG(LogJustFootball, Log, TEXT("Found %d lobbies nearby"), Nearby.Num());
}

void UMatchLobbies::Join(const FString& Address, const FString& Password, bool bInThumbs)
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player)
	{
		return;
	}
	bThumbs = bInThumbs;
	bWasOnline = true;
	Message = FText::GetEmpty();
	JoinedAddress = Address;

	// By the time they are back on the menu, any of these may have gone.
	Nearby.Reset();
	if (FEpicLobbies* Epic = UEpicLogin::Get(this).GetLobbies())
	{
		Epic->ForgetFound();
	}
	KeepAwake(true);
	bTriedPassword = !Password.IsEmpty();
	const FString Secret = Password.IsEmpty() ? FString() : TEXT("?Password=") + Lobby::Scramble(Password);
	Player->ClientTravel(Address + Secret, TRAVEL_Absolute);
}

void UMatchLobbies::StopJoining()
{
	GEngine->CancelAllPending();
}

bool UMatchLobbies::IsJoining() const
{
	const FWorldContext* Context = GEngine->GetWorldContextFromWorld(GetWorld());
	return Context && (Context->PendingNetGame || !Context->TravelURL.IsEmpty());
}

void UMatchLobbies::Leave(const FText& Why)
{
	if (!Why.IsEmpty())
	{
		Message = Why;
	}
	const FString Menu = FString::Printf(TEXT("game=%s%s"), *AMainMenuMode::StaticClass()->GetPathName(), bThumbs ? TEXT("?Touch") : TEXT(""));
	UGameplayStatics::OpenLevel(this, Arena, true, Menu);
}

FText UMatchLobbies::TakeMessage()
{
	const FText Taken = Message;
	Message = FText::GetEmpty();
	return Taken;
}

bool UMatchLobbies::TakeWasOnline()
{
	KeepAwake(false);
	const bool bTaken = bWasOnline;
	bWasOnline = false;
	return bTaken;
}

FString UMatchLobbies::GetOwnAddress(const UWorld& World)
{
	const TArray<FString> Mine = OwnAddresses();
	if (Mine.IsEmpty())
	{
		return FString();
	}
	UNetDriver* Driver = World.GetNetDriver();
	const TSharedPtr<const FInternetAddr> Local = Driver ? Driver->GetLocalAddr() : nullptr;
	const int32 Port = Local ? Local->GetPort() : UsualPort;
	const FString Address = Lobby::NearestAddress(Mine, {});
	return Port == UsualPort ? Address : FString::Printf(TEXT("%s:%d"), *Address, Port);
}

void UMatchLobbies::OnNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Error)
{
	// A host hears about it here when somebody leaves, which is no trouble. AFootballMatch deals with that.
	if (!Driver || !Driver->ServerConnection || (World && World != GetWorld()))
	{
		return;
	}
	UE_LOG(LogJustFootball, Log, TEXT("Lost the host: %s %s"), ENetworkFailure::ToString(Type), *Error);
	const bool bArrived = Driver->NetDriverName == NAME_GameNetDriver;
	const bool bOtherVersion = Type == ENetworkFailure::OutdatedClient || Type == ENetworkFailure::OutdatedServer;
	if (!bArrived && Error == Lobby::WrongPassword)
	{
		LockedAddress = JoinedAddress;
		Message = bTriedPassword ? Lobby::Explain(Error) : FText::GetEmpty();
		return;
	}
	if (AMatchState* Match = AMatchState::In(this); bArrived && Match)
	{
		Match->RivalLeft();
	}
	Message = Lobby::Explain(bOtherVersion ? Lobby::OtherVersion : bArrived ? Lobby::HostLeft : *Error);
}

void UMatchLobbies::OnTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error)
{
	UE_LOG(LogJustFootball, Log, TEXT("Could not get there: %s %s"), ETravelFailure::ToString(Type), *Error);
	if (bWasOnline && Message.IsEmpty())
	{
		Message = Lobby::Explain(Error);
	}
}
