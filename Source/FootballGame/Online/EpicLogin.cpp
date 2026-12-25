#include "Online/EpicLogin.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EOSShared.h"
#include "FootballGame.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "IEOSSDKManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Online/Auth.h"
#include "Online/EpicCall.h"
#include "Online/EpicLobbies.h"
#include "Online/OnlineAsyncOpHandle.h"
#include "Online/OnlineError.h"
#include "Online/OnlineResult.h"
#include "Online/OnlineServices.h"
#include "eos_connect.h"
#include "eos_sdk.h"

namespace
{
	const TCHAR* const ConfigName = TEXT("JustFootball");

	/** After this many seconds the game carries on without it. */
	constexpr float LongestWait = 10.f;

	/** Starts Epic's SDK with this game's keys, or returns what is already running. */
	IEOSPlatformHandlePtr StartPlatform()
	{
		IEOSSDKManager* Manager = IEOSSDKManager::Get();
		if (!Manager || !Manager->IsInitialized())
		{
			return nullptr;
		}
		if (!Manager->GetPlatformConfig(ConfigName))
		{
			FEOSSDKPlatformConfig Config;
			Config.Name = ConfigName;
			Config.ProductId = TEXT(JF_EPIC_PRODUCT_ID);
			Config.SandboxId = TEXT(JF_EPIC_SANDBOX_ID);
			Config.DeploymentId = TEXT(JF_EPIC_DEPLOYMENT_ID);
			Config.ClientId = TEXT(JF_EPIC_CLIENT_ID);
			Config.ClientSecret = TEXT(JF_EPIC_CLIENT_SECRET);
			const FString Cache = Manager->GetCacheDirBase();
			Config.CacheDirectory = Cache.IsEmpty() ? FString() : Cache / ConfigName;

			// Neither is any use without an Epic account and voice chat.
			Config.bDisableOverlay = true;
			Config.bDisableSocialOverlay = true;
			Config.bEnableRTC = false;
			Manager->AddPlatformConfig(Config);
		}

		// So that Unreal's online services use the same one.
		Manager->SetDefaultPlatformConfigName(ConfigName);
		return Manager->CreatePlatform(ConfigName);
	}
}

UEpicLogin& UEpicLogin::Get(const UObject* Context)
{
	return *Context->GetWorld()->GetGameInstance()->GetSubsystem<UEpicLogin>();
}

void UEpicLogin::Deinitialize()
{
	// Shutting down answers whatever is still waiting, which must not start anything new.
	State = EEpicLogin::SignedOut;
	Waiting.Reset();
	FTSTicker::RemoveTicker(Patience);
	Lobbies.Reset();
	const TSharedPtr<IEOSPlatformHandle, ESPMode::ThreadSafe> Closing = MoveTemp(Platform);
	Platform.Reset();
	Super::Deinitialize();
}

bool UEpicLogin::HasKeys()
{
	return FCString::Strlen(TEXT(JF_EPIC_CLIENT_SECRET)) > 0;
}

void UEpicLogin::SignIn()
{
	if (!HasKeys() || State == EEpicLogin::SigningIn || State == EEpicLogin::SignedIn)
	{
		return;
	}
	State = EEpicLogin::SigningIn;
	Platform = StartPlatform();
	if (!Platform)
	{
		Fail(TEXT("Epic's SDK did not start"));
		return;
	}
	Patience = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		Fail(TEXT("no answer"));
		return false;
	}), LongestWait);

	// Two copies of the game on one computer are one player to Epic, who cannot play themself.
	const bool bNewPlayer = !UE_BUILD_SHIPPING && FParse::Param(FCommandLine::Get(), TEXT("JFNewPlayer"));
	bNewPlayer ? ForgetDevice() : MakeDeviceId();
}

void UEpicLogin::WhenSettled(TFunction<void()> Then)
{
	if (State == EEpicLogin::SigningIn)
	{
		Waiting.Add(MoveTemp(Then));
		return;
	}
	Then();
}

void UEpicLogin::Settle(EEpicLogin NewState)
{
	FTSTicker::RemoveTicker(Patience);
	State = NewState;
	for (const TFunction<void()>& Then : MoveTemp(Waiting))
	{
		Then();
	}
	Waiting.Reset();
}

void UEpicLogin::MakeDeviceId()
{
	const FTCHARToUTF8 Model(*FString(FPlatformProperties::IniPlatformName()));
	EOS_Connect_CreateDeviceIdOptions Options = {};
	Options.ApiVersion = 1;
	UE_EOS_CHECK_API_MISMATCH(EOS_CONNECT_CREATEDEVICEID_API_LATEST, 1);
	Options.DeviceModel = Model.Get();
	using FCall = TEpicCall<EOS_Connect_CreateDeviceIdCallbackInfo>;
	EOS_Connect_CreateDeviceId(EOS_Platform_GetConnectInterface(*Platform), &Options, new FCall([Weak = MakeWeakObjectPtr(this)](const EOS_Connect_CreateDeviceIdCallbackInfo& Info)
	{
		// The game may have closed by the time Epic answers.
		UEpicLogin* Login = Weak.Get();
		if (!Login || !Login->Platform)
		{
			return;
		}

		// It is only new the first time.
		if (Info.ResultCode == EOS_EResult::EOS_Success || Info.ResultCode == EOS_EResult::EOS_DuplicateNotAllowed)
		{
			Login->LogIn();
			return;
		}
		Login->Fail(FString(TEXT("no ID for this device: ")) + UTF8_TO_TCHAR(EOS_EResult_ToString(Info.ResultCode)));
	}), &FCall::Answer);
}

void UEpicLogin::ForgetDevice()
{
	EOS_Connect_DeleteDeviceIdOptions Options = {};
	Options.ApiVersion = 1;
	UE_EOS_CHECK_API_MISMATCH(EOS_CONNECT_DELETEDEVICEID_API_LATEST, 1);
	using FCall = TEpicCall<EOS_Connect_DeleteDeviceIdCallbackInfo>;
	EOS_Connect_DeleteDeviceId(EOS_Platform_GetConnectInterface(*Platform), &Options, new FCall([Weak = MakeWeakObjectPtr(this)](const EOS_Connect_DeleteDeviceIdCallbackInfo&)
	{
		if (UEpicLogin* Login = Weak.Get(); Login && Login->Platform)
		{
			Login->MakeDeviceId();
		}
	}), &FCall::Answer);
}

void UEpicLogin::LogIn()
{
	using namespace UE::Online;

	const TSharedPtr<IOnlineServices> Services = GetServices(EOnlineServices::Epic);
	const IAuthPtr Auth = Services ? Services->GetAuthInterface() : nullptr;
	if (!Auth)
	{
		Fail(TEXT("Unreal has no Epic services"));
		return;
	}
	FAuthLogin::Params Params;
	Params.PlatformUserId = FPlatformMisc::GetPlatformUserForUserIndex(0);
	Params.CredentialsType = LoginCredentialsType::ExternalAuth;
	Params.CredentialsToken.Emplace<FExternalAuthToken>(FExternalAuthToken{ExternalLoginType::DeviceIdAccessToken, FString()});
	Auth->Login(MoveTemp(Params)).OnComplete(this, [this](const TOnlineResult<FAuthLogin>& Result)
	{
		if (Result.IsError())
		{
			Fail(Result.GetErrorValue().GetLogString());
			return;
		}
		UE_LOG(LogJustFootball, Log, TEXT("Signed in to Epic"));
		Lobbies = MakeShared<FEpicLobbies>(Platform.ToSharedRef(), EOS_Connect_GetLoggedInUserByIndex(EOS_Platform_GetConnectInterface(*Platform), 0));
		Settle(EEpicLogin::SignedIn);
	});
}

void UEpicLogin::Fail(const FString& Why)
{
	UE_LOG(LogJustFootball, Warning, TEXT("Could not sign in to Epic: %s"), *Why);
	Settle(EEpicLogin::Failed);
}
