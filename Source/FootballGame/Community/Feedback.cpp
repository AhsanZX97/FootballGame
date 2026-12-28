#include "Community/Feedback.h"
#include "Core/JustFootballSettings.h"
#include "Core/SaveFile.h"
#include "FootballGame.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"

bool FFeedbackAsk::IsDue(const FDateTime& Now, const FFeedbackTuning& Tuning) const
{
	if (bSent || Asks >= Tuning.MostAsks || Matches < Tuning.FirstAsk)
	{
		return false;
	}
	return Asks == 0 || (Matches - MatchesWhenAsked >= Tuning.MatchesBetween && Now - LastAsked >= FTimespan::FromDays(Tuning.DaysBetween));
}

void FFeedbackAsk::NoteAsked(const FDateTime& Now)
{
	++Asks;
	MatchesWhenAsked = Matches;
	LastAsked = Now;
}

UFeedbackSave* UFeedbackSave::Load()
{
	UFeedbackSave* Save = Cast<UFeedbackSave>(UGameplayStatics::LoadGameFromSlot(SaveFile::NameOf(TEXT("Feedback")), 0));
	return Save ? Save : NewObject<UFeedbackSave>();
}

void UFeedbackSave::Store() const
{
	if (!UGameplayStatics::SaveGameToSlot(const_cast<UFeedbackSave*>(this), SaveFile::NameOf(TEXT("Feedback")), 0))
	{
		UE_LOG(LogJustFootball, Warning, TEXT("Could not save the feedback, or that it was asked for"));
	}
}

void UFeedbackSave::Forget()
{
	UGameplayStatics::DeleteGameInSlot(SaveFile::NameOf(TEXT("Feedback")), 0);
}

void UFeedbackSave::NoteMatch()
{
	UFeedbackSave* Save = Load();
	Save->Ask.NoteMatch();
	Save->Store();
}

namespace
{
	/** Anybody can post to it, so there is nothing secret here. If it fills up with rubbish, make another form with the same questions. */
	const TCHAR* const Form = TEXT("https://docs.google.com/forms/d/e/1FAIpQLSciKYtDzk0qTQNTNCgVe-JU0sC0y5TllPgpSDJT9-RywyxY4w/formResponse");

	// What the form calls each of its questions.
	const TCHAR* const MoodEntry = TEXT("entry.24692900");
	const TCHAR* const CommentEntry = TEXT("entry.729488218");
	const TCHAR* const VersionEntry = TEXT("entry.1983262984");
	const TCHAR* const DeviceEntry = TEXT("entry.1242150888");
	const TCHAR* const MatchesEntry = TEXT("entry.2110235454");

	int32 GetVersion()
	{
		int32 Version = 0;
		GConfig->GetInt(TEXT("/Script/AndroidRuntimeSettings.AndroidRuntimeSettings"), TEXT("StoreVersion"), Version, GEngineIni);
		return Version;
	}

	FString GetDevice()
	{
#if PLATFORM_ANDROID
		return FString::Printf(TEXT("%s, Android %s"), *FPlatformMisc::GetDeviceMakeAndModel(), *FPlatformMisc::GetOSVersion());
#else
		return UGameplayStatics::GetPlatformName();
#endif
	}
}

FString Feedback::ToForm(const FFeedback& Written)
{
	const FString Mood = StaticEnum<EMood>()->GetNameStringByValue(static_cast<int64>(Written.Mood));
	const TPair<const TCHAR*, FString> Answers[] = {
		{MoodEntry, Mood},
		{CommentEntry, Written.Comment},
		{VersionEntry, FString::FromInt(Written.Version)},
		{DeviceEntry, Written.Device},
		{MatchesEntry, FString::FromInt(Written.Matches)},
	};
	return FString::JoinBy(Answers, TEXT("&"), [](const TPair<const TCHAR*, FString>& Answer) { return FString(Answer.Key) + TEXT("=") + FGenericPlatformHttp::UrlEncode(Answer.Value); });
}

void Feedback::Post(const FFeedback& Written, TFunction<void(bool bArrived)> OnDone)
{
	const TSharedRef<IHttpRequest> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Form);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/x-www-form-urlencoded"));
	Request->SetContentAsString(ToForm(Written));
	Request->OnProcessRequestComplete().BindLambda([OnDone = MoveTemp(OnDone)](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		const int32 Code = bConnected && Response ? Response->GetResponseCode() : 0;
		UE_LOG(LogJustFootball, Log, TEXT("Sending feedback: %d"), Code);
		OnDone(Code == EHttpResponseCodes::Ok);
	});
	Request->ProcessRequest();
}

void Feedback::Send(EMood Mood, const FString& Comment)
{
	/** Of those that have not arrived. */
	constexpr int32 Most = 10;

	UFeedbackSave* Save = UFeedbackSave::Load();
	FFeedback Written;
	Written.Id = FGuid::NewGuid();
	Written.Mood = Mood;
	Written.Comment = Comment.TrimStartAndEnd().Left(Longest);
	Written.Version = GetVersion();
	Written.Device = GetDevice();
	Written.Matches = Save->Ask.Matches;
	Save->Ask.NoteSent();
	Save->Unsent.Add(Written);
	Save->Unsent.RemoveAt(0, FMath::Max(0, Save->Unsent.Num() - Most));
	Save->Store();
	SendWaiting();
}

void Feedback::SendWaiting()
{
	/** One at a time, or the same one could be sent twice. */
	static bool bSending = false;

	const UFeedbackSave* Save = UFeedbackSave::Load();
	if (bSending || Save->Unsent.IsEmpty() || GIsAutomationTesting)
	{
		return;
	}
	bSending = true;
	Post(Save->Unsent[0], [Id = Save->Unsent[0].Id](bool bArrived)
	{
		bSending = false;
		if (bArrived)
		{
			UFeedbackSave* Now = UFeedbackSave::Load();
			Now->Unsent.RemoveAll([&Id](const FFeedback& Other) { return Other.Id == Id; });
			Now->Store();
			SendWaiting();
		}
	});
}
