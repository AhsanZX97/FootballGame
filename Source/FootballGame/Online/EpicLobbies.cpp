#include "Online/EpicLobbies.h"
#include "EOSShared.h"
#include "FootballGame.h"
#include "IEOSSDKManager.h"
#include "Online/EpicCall.h"
#include "eos_lobby.h"
#include "eos_sdk.h"

namespace
{
	constexpr float RetrySeconds = 5.f;
	constexpr uint32 MostResults = 50;

	const char* const NameKey = "NAME";
	const char* const HostKey = "HOST";
	const char* const BestOfKey = "BESTOF";
	const char* const ModeKey = "MODE";
	const char* const PowerUpsKey = "POWERUPS";
	const char* const LockedKey = "LOCKED";
	const char* const FullKey = "FULL";

	/** Keeps the tests' lobbies out of the real list. */
	const char* Bucket()
	{
		return GIsAutomationTesting ? "JustFootballTest" : "JustFootball";
	}

	EOS_HLobby Lobbies(const TSharedRef<IEOSPlatformHandle, ESPMode::ThreadSafe>& Platform)
	{
		return EOS_Platform_GetLobbyInterface(*Platform);
	}

	EOS_Lobby_AttributeData Say(const char* Key)
	{
		EOS_Lobby_AttributeData Data = {};
		Data.ApiVersion = 1;
		UE_EOS_CHECK_API_MISMATCH(EOS_LOBBY_ATTRIBUTEDATA_API_LATEST, 1);
		Data.Key = Key;
		return Data;
	}

	/** Data has to outlive the call, and so does Value. */
	EOS_Lobby_AttributeData Say(const char* Key, const char* Value)
	{
		EOS_Lobby_AttributeData Data = Say(Key);
		Data.Value.AsUtf8 = Value;
		Data.ValueType = EOS_ELobbyAttributeType::EOS_AT_STRING;
		return Data;
	}

	EOS_Lobby_AttributeData Say(const char* Key, int64 Value)
	{
		EOS_Lobby_AttributeData Data = Say(Key);
		Data.Value.AsInt64 = Value;
		Data.ValueType = EOS_ELobbyAttributeType::EOS_AT_INT64;
		return Data;
	}

	EOS_Lobby_AttributeData Say(const char* Key, bool bValue)
	{
		EOS_Lobby_AttributeData Data = Say(Key);
		Data.Value.AsBool = bValue ? EOS_TRUE : EOS_FALSE;
		Data.ValueType = EOS_ELobbyAttributeType::EOS_AT_BOOLEAN;
		return Data;
	}

	/** Hands what Key says to Read, if it says anything of that type. */
	void Ask(EOS_HLobbyDetails Lobby, const char* Key, EOS_ELobbyAttributeType Type, TFunctionRef<void(const EOS_Lobby_AttributeData&)> Read)
	{
		EOS_LobbyDetails_CopyAttributeByKeyOptions Options = {};
		Options.ApiVersion = 1;
		UE_EOS_CHECK_API_MISMATCH(EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST, 1);
		Options.AttrKey = Key;
		EOS_Lobby_Attribute* Said = nullptr;
		if (EOS_LobbyDetails_CopyAttributeByKey(Lobby, &Options, &Said) == EOS_EResult::EOS_Success && Said->Data && Said->Data->ValueType == Type)
		{
			Read(*Said->Data);
		}
		if (Said)
		{
			EOS_Lobby_Attribute_Release(Said);
		}
	}

	FString AskText(EOS_HLobbyDetails Lobby, const char* Key)
	{
		FString Text;
		Ask(Lobby, Key, EOS_ELobbyAttributeType::EOS_AT_STRING, [&Text](const EOS_Lobby_AttributeData& Data) { Text = UTF8_TO_TCHAR(Data.Value.AsUtf8); });
		return Text;
	}

	bool AskWhether(EOS_HLobbyDetails Lobby, const char* Key)
	{
		bool bAnswer = false;
		Ask(Lobby, Key, EOS_ELobbyAttributeType::EOS_AT_BOOLEAN, [&bAnswer](const EOS_Lobby_AttributeData& Data) { bAnswer = Data.Value.AsBool == EOS_TRUE; });
		return bAnswer;
	}

	int32 AskNumber(EOS_HLobbyDetails Lobby, const char* Key)
	{
		int32 Answer = 0;
		Ask(Lobby, Key, EOS_ELobbyAttributeType::EOS_AT_INT64, [&Answer](const EOS_Lobby_AttributeData& Data) { Answer = static_cast<int32>(FMath::Clamp<int64>(Data.Value.AsInt64, 0, 100)); });
		return Answer;
	}
}

FEpicLobbies::FEpicLobbies(const TSharedRef<IEOSPlatformHandle, ESPMode::ThreadSafe>& InPlatform, EOS_ProductUserId InUser)
	: Platform(InPlatform)
	, User(InUser)
{
}

FEpicLobbies::~FEpicLobbies()
{
	FTSTicker::RemoveTicker(Retry);
	if (Listening != EOS_INVALID_NOTIFICATIONID)
	{
		EOS_Lobby_RemoveNotifyLobbyMemberStatusReceived(Lobbies(Platform), Listening);
	}
}

void FEpicLobbies::Advertise(const FLobbyNotice& Notice)
{
	Wanted = Notice;
	Step();
}

void FEpicLobbies::StopAdvertising()
{
	Wanted.Reset();
	Step();
}

void FEpicLobbies::Step()
{
	FTSTicker::RemoveTicker(Retry);
	Retry.Reset();
	const bool bDone = Wanted == Shown && (Wanted || Id.IsEmpty());
	if (bBusy || bDone)
	{
		return;
	}
	bBusy = true;
	if (!Wanted)
	{
		Remove();
	}
	else if (Id.IsEmpty())
	{
		Create();
	}
	else
	{
		Change();
	}
}

void FEpicLobbies::Finish(const TCHAR* What, EOS_EResult Result)
{
	bBusy = false;
	if (Result == EOS_EResult::EOS_Success)
	{
		Step();
		return;
	}
	UE_LOG(LogJustFootball, Warning, TEXT("Could not %s the online lobby: %s"), What, UTF8_TO_TCHAR(EOS_EResult_ToString(Result)));

	if (Result == EOS_EResult::EOS_NotFound)
	{
		// Epic has dropped it, so the next one is new.
		Id.Reset();
	}
	Shown.Reset();
	Retry = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSPLambda(this, [this](float)
	{
		Step();
		return false;
	}), RetrySeconds);
}

void FEpicLobbies::Create()
{
	Listen();
	EOS_Lobby_CreateLobbyOptions Options = {};
	Options.ApiVersion = 10;
	UE_EOS_CHECK_API_MISMATCH(EOS_LOBBY_CREATELOBBY_API_LATEST, 10);
	Options.LocalUserId = User;
	Options.MaxLobbyMembers = 2;
	Options.PermissionLevel = EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED;
	Options.BucketId = Bucket();
	Options.bDisableHostMigration = EOS_TRUE;

	using FCall = TEpicCall<EOS_Lobby_CreateLobbyCallbackInfo>;
	EOS_Lobby_CreateLobby(Lobbies(Platform), &Options, new FCall([Weak = AsWeak()](const EOS_Lobby_CreateLobbyCallbackInfo& Info)
	{
		if (const TSharedPtr<FEpicLobbies> Self = Weak.Pin())
		{
			// Nobody can find it until it says something about the match, which comes next.
			Self->Id = Info.ResultCode == EOS_EResult::EOS_Success ? FString(UTF8_TO_TCHAR(Info.LobbyId)) : FString();
			Self->Finish(TEXT("open"), Info.ResultCode);
		}
	}), &FCall::Answer);
}

void FEpicLobbies::Change()
{
	const FLobbyNotice Notice = *Wanted;
	const FTCHARToUTF8 LobbyId(*Id);
	EOS_Lobby_UpdateLobbyModificationOptions Options = {};
	Options.ApiVersion = 1;
	UE_EOS_CHECK_API_MISMATCH(EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST, 1);
	Options.LocalUserId = User;
	Options.LobbyId = LobbyId.Get();
	EOS_HLobbyModification Changes = nullptr;
	if (const EOS_EResult Result = EOS_Lobby_UpdateLobbyModification(Lobbies(Platform), &Options, &Changes); Result != EOS_EResult::EOS_Success)
	{
		Finish(TEXT("change"), Result);
		return;
	}

	const FTCHARToUTF8 Name(*Notice.Settings.Name);
	const FTCHARToUTF8 Host(*Notice.Host);
	const EOS_Lobby_AttributeData Said[] = {
		Say(NameKey, Name.Get()),
		Say(HostKey, Host.Get()),
		Say(BestOfKey, static_cast<int64>(Notice.Settings.BestOf)),
		Say(ModeKey, static_cast<int64>(Notice.Settings.Mode)),
		Say(PowerUpsKey, Notice.Settings.bPowerUps),
		Say(LockedKey, Notice.Settings.bLocked),
		Say(FullKey, Notice.bFull),
	};
	for (const EOS_Lobby_AttributeData& Data : Said)
	{
		EOS_LobbyModification_AddAttributeOptions Add = {};
		Add.ApiVersion = 2;
		UE_EOS_CHECK_API_MISMATCH(EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST, 2);
		Add.Attribute = &Data;
		Add.Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC;
		EOS_LobbyModification_AddAttribute(Changes, &Add);
	}

	EOS_Lobby_UpdateLobbyOptions Update = {};
	Update.ApiVersion = 1;
	UE_EOS_CHECK_API_MISMATCH(EOS_LOBBY_UPDATELOBBY_API_LATEST, 1);
	Update.LobbyModificationHandle = Changes;
	using FCall = TEpicCall<EOS_Lobby_UpdateLobbyCallbackInfo>;
	EOS_Lobby_UpdateLobby(Lobbies(Platform), &Update, new FCall([Weak = AsWeak(), Notice](const EOS_Lobby_UpdateLobbyCallbackInfo& Info)
	{
		if (const TSharedPtr<FEpicLobbies> Self = Weak.Pin())
		{
			const bool bWorked = Info.ResultCode == EOS_EResult::EOS_Success || Info.ResultCode == EOS_EResult::EOS_NoChange;
			if (bWorked && !Self->Shown)
			{
				UE_LOG(LogJustFootball, Log, TEXT("The lobby is online"));
			}
			Self->Shown = Notice;
			Self->Finish(TEXT("change"), bWorked ? EOS_EResult::EOS_Success : Info.ResultCode);
		}
	}), &FCall::Answer);
	EOS_LobbyModification_Release(Changes);
}

void FEpicLobbies::Remove()
{
	const FTCHARToUTF8 LobbyId(*Id);
	EOS_Lobby_DestroyLobbyOptions Options = {};
	Options.ApiVersion = 1;
	UE_EOS_CHECK_API_MISMATCH(EOS_LOBBY_DESTROYLOBBY_API_LATEST, 1);
	Options.LocalUserId = User;
	Options.LobbyId = LobbyId.Get();
	using FCall = TEpicCall<EOS_Lobby_DestroyLobbyCallbackInfo>;
	EOS_Lobby_DestroyLobby(Lobbies(Platform), &Options, new FCall([Weak = AsWeak()](const EOS_Lobby_DestroyLobbyCallbackInfo& Info)
	{
		if (const TSharedPtr<FEpicLobbies> Self = Weak.Pin())
		{
			// If it did not work the notice is most likely gone already, and Epic takes it down when the host does anyway.
			Self->Id.Reset();
			Self->Shown.Reset();
			Self->Finish(TEXT("close"), EOS_EResult::EOS_Success);
		}
	}), &FCall::Answer);
}

void FEpicLobbies::Listen()
{
	if (Listening != EOS_INVALID_NOTIFICATIONID)
	{
		return;
	}
	Listener = MakeUnique<TWeakPtr<FEpicLobbies>>(AsWeak());
	EOS_Lobby_AddNotifyLobbyMemberStatusReceivedOptions Options = {};
	Options.ApiVersion = 1;
	UE_EOS_CHECK_API_MISMATCH(EOS_LOBBY_ADDNOTIFYLOBBYMEMBERSTATUSRECEIVED_API_LATEST, 1);
	Listening = EOS_Lobby_AddNotifyLobbyMemberStatusReceived(Lobbies(Platform), &Options, Listener.Get(), [](const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* Info)
	{
		const TSharedPtr<FEpicLobbies> Self = static_cast<TWeakPtr<FEpicLobbies>*>(Info->ClientData)->Pin();
		const bool bGone = Info->CurrentStatus == EOS_ELobbyMemberStatus::EOS_LMS_CLOSED || Info->CurrentStatus == EOS_ELobbyMemberStatus::EOS_LMS_DISCONNECTED;
		if (Self && bGone && !Self->bBusy && !Self->Id.IsEmpty() && Self->Id == UTF8_TO_TCHAR(Info->LobbyId))
		{
			// The host's connection dropped for a while, and Epic took the notice down.
			Self->Finish(TEXT("keep"), EOS_EResult::EOS_NotFound);
		}
	});
}

void FEpicLobbies::Search()
{
	if (bSearching)
	{
		return;
	}
	EOS_Lobby_CreateLobbySearchOptions Options = {};
	Options.ApiVersion = 1;
	UE_EOS_CHECK_API_MISMATCH(EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST, 1);
	Options.MaxResults = MostResults;
	EOS_HLobbySearch Results = nullptr;
	if (EOS_Lobby_CreateLobbySearch(Lobbies(Platform), &Options, &Results) != EOS_EResult::EOS_Success)
	{
		return;
	}
	const EOS_Lobby_AttributeData Conditions[] = {Say(EOS_LOBBY_SEARCH_BUCKET_ID, Bucket()), Say(FullKey, false)};
	for (const EOS_Lobby_AttributeData& Data : Conditions)
	{
		EOS_LobbySearch_SetParameterOptions Only = {};
		Only.ApiVersion = 1;
		UE_EOS_CHECK_API_MISMATCH(EOS_LOBBYSEARCH_SETPARAMETER_API_LATEST, 1);
		Only.Parameter = &Data;
		Only.ComparisonOp = EOS_EComparisonOp::EOS_CO_EQUAL;
		EOS_LobbySearch_SetParameter(Results, &Only);
	}

	bSearching = true;
	EOS_LobbySearch_FindOptions Find = {};
	Find.ApiVersion = 1;
	UE_EOS_CHECK_API_MISMATCH(EOS_LOBBYSEARCH_FIND_API_LATEST, 1);
	Find.LocalUserId = User;
	using FCall = TEpicCall<EOS_LobbySearch_FindCallbackInfo>;
	EOS_LobbySearch_Find(Results, &Find, new FCall([Weak = AsWeak(), Results](const EOS_LobbySearch_FindCallbackInfo& Info)
	{
		if (const TSharedPtr<FEpicLobbies> Self = Weak.Pin())
		{
			Self->bSearching = false;

			// Finding none counts as a failure.
			if (Info.ResultCode == EOS_EResult::EOS_Success || Info.ResultCode == EOS_EResult::EOS_NotFound)
			{
				Self->ReadResults(Results);
			}
			else
			{
				UE_LOG(LogJustFootball, Warning, TEXT("Could not look for online lobbies: %s"), UTF8_TO_TCHAR(EOS_EResult_ToString(Info.ResultCode)));
			}
		}
		EOS_LobbySearch_Release(Results);
	}), &FCall::Answer);
}

void FEpicLobbies::ReadResults(EOS_HLobbySearch Results)
{
	Found.Reset();
	EOS_LobbySearch_GetSearchResultCountOptions Count = {};
	Count.ApiVersion = 1;
	UE_EOS_CHECK_API_MISMATCH(EOS_LOBBYSEARCH_GETSEARCHRESULTCOUNT_API_LATEST, 1);
	const uint32 Total = EOS_LobbySearch_GetSearchResultCount(Results, &Count);
	for (uint32 Index = 0; Index < Total; ++Index)
	{
		EOS_LobbySearch_CopySearchResultByIndexOptions Copy = {};
		Copy.ApiVersion = 1;
		UE_EOS_CHECK_API_MISMATCH(EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST, 1);
		Copy.LobbyIndex = Index;
		EOS_HLobbyDetails Details = nullptr;
		if (EOS_LobbySearch_CopySearchResultByIndex(Results, &Copy, &Details) != EOS_EResult::EOS_Success)
		{
			continue;
		}
		EOS_LobbyDetails_GetLobbyOwnerOptions Owner = {};
		Owner.ApiVersion = 1;
		UE_EOS_CHECK_API_MISMATCH(EOS_LOBBYDETAILS_GETLOBBYOWNER_API_LATEST, 1);
		const EOS_ProductUserId Host = EOS_LobbyDetails_GetLobbyOwner(Details, &Owner);

		// One of their own is left over from a game that closed suddenly, and there is nobody in it.
		if (EOS_ProductUserId_IsValid(Host) && Host != User)
		{
			FFoundLobby& Lobby = Found.AddDefaulted_GetRef();
			Lobby.Settings.Name = AskText(Details, NameKey);
			Lobby.Settings.BestOf = AskNumber(Details, BestOfKey);
			Lobby.Settings.Mode = static_cast<EMatchMode>(AskNumber(Details, ModeKey));
			Lobby.Settings.bPowerUps = AskWhether(Details, PowerUpsKey);
			Lobby.Settings.bLocked = AskWhether(Details, LockedKey);

			// Anybody can put anything in one of these.
			Lobby.Host = Lobby::TidyName(AskText(Details, HostKey), TEXT("?"));
			Lobby.Settings.Tidy(Lobby.Host);
			Lobby.Address = FString::Printf(TEXT("[EOS:%s]"), *LexToString(Host));
		}
		EOS_LobbyDetails_Release(Details);
	}
	UE_LOG(LogJustFootball, Log, TEXT("Found %d lobbies online"), Found.Num());
}
