#include "Community/Reminders.h"
#include "Core/JustFootballSettings.h"
#include "Core/SaveFile.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FootballGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CoreDelegates.h"

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJavaEnv.h"
#include "Android/AndroidPlatformMisc.h"
#include "AndroidPermissionCallbackProxy.h"
#include "AndroidPermissionFunctionLibrary.h"
#include "Kismet/BlueprintPlatformLibrary.h"
#include "Tasks/Pipe.h"
#endif

#define LOCTEXT_NAMESPACE "JustFootball"

TArray<FReminder> Reminders::Plan(const FDateTime& Now, const FReminderTuning& Tuning, int32 WinBonus)
{
	const TPair<FText, FText> Lines[] = {
		{LOCTEXT("ReminderBonus", "Your win bonus is back"), LOCTEXT("ReminderBonusBody", "The first win today pays +{0} coins.")},
		{LOCTEXT("ReminderCage", "The cage is open"), LOCTEXT("ReminderCageBody", "Got a couple of minutes? That's a whole match.")},
		{LOCTEXT("ReminderRival", "Your rival has been practising"), LOCTEXT("ReminderRivalBody", "Go and show them how it's done.")},
		{LOCTEXT("ReminderCoins", "+{0} coins for one win"), LOCTEXT("ReminderCoinsBody", "Today's bonus is still up for grabs.")},
		{LOCTEXT("ReminderKickabout", "Fancy a kickabout?"), LOCTEXT("ReminderKickaboutBody", "First to two goals takes it.")},
		{LOCTEXT("ReminderKit", "That new kit won't buy itself"), LOCTEXT("ReminderKitBody", "Win once today for an extra {0} coins.")},
		{LOCTEXT("ReminderBall", "The ball misses you"), LOCTEXT("ReminderBallBody", "Come and give it a kick.")},
	};

	const FTimespan TimeOfDay = FMath::Clamp(Now.GetTimeOfDay(), FTimespan(Tuning.Earliest, 0, 0), FTimespan(Tuning.Latest, 0, 0));
	TArray<FReminder> Plan;
	for (int32 Day = 1; Day <= Tuning.Days; ++Day)
	{
		const FDateTime Date = Now.GetDate() + FTimespan::FromDays(Day);

		// By the date, so that somebody who plays every day does not get the first one every day.
		const TPair<FText, FText>& Line = Lines[static_cast<int32>(Date.GetJulianDay()) % UE_ARRAY_COUNT(Lines)];
		Plan.Add({Date + TimeOfDay, FText::Format(Line.Key, WinBonus), FText::Format(Line.Value, WinBonus)});
	}
	return Plan;
}

UReminderSave* UReminderSave::Load()
{
	UReminderSave* Save = Cast<UReminderSave>(UGameplayStatics::LoadGameFromSlot(SaveFile::NameOf(TEXT("Reminders")), 0));
	return Save ? Save : NewObject<UReminderSave>();
}

bool UReminderSave::Store() const
{
	return UGameplayStatics::SaveGameToSlot(const_cast<UReminderSave*>(this), SaveFile::NameOf(TEXT("Reminders")), 0);
}

void UReminderSave::Forget()
{
	UGameplayStatics::DeleteGameInSlot(SaveFile::NameOf(TEXT("Reminders")), 0);
}

#if PLATFORM_ANDROID
namespace
{
	const FString Permission = TEXT("android.permission.POST_NOTIFICATIONS");

	/** Before Android 13 any app may send notifications, and there is nothing to ask. */
	bool HasToAsk()
	{
		constexpr int32 Android13 = 33;
		return FAndroidMisc::GetAndroidBuildVersion() >= Android13;
	}

	/** Whether the phone would still put the question to them. After two refusals it says no by itself. */
	bool WouldAsk()
	{
		JNIEnv* Env = FAndroidApplication::GetJavaEnv();
		const jobject Activity = FAndroidApplication::GetGameActivityThis();
		const auto Class = NewScopedJavaObject(Env, Env->GetObjectClass(Activity));
		const jmethodID Method = Env->GetMethodID(*Class, "shouldShowRequestPermissionRationale", "(Ljava/lang/String;)Z");
		const auto Name = FJavaHelper::ToJavaString(Env, Permission);
		return Env->CallBooleanMethod(Activity, Method, *Name);
	}

	/** Opens the page of the phone's settings about this game's notifications. */
	void OpenPhoneSettings()
	{
		JNIEnv* Env = FAndroidApplication::GetJavaEnv();
		const jobject Activity = FAndroidApplication::GetGameActivityThis();
		const auto ActivityClass = NewScopedJavaObject(Env, Env->GetObjectClass(Activity));
		const auto IntentClass = NewScopedJavaObject(Env, Env->FindClass("android/content/Intent"));
		const auto Package = NewScopedJavaObject(Env, static_cast<jstring>(Env->CallObjectMethod(Activity, Env->GetMethodID(*ActivityClass, "getPackageName", "()Ljava/lang/String;"))));
		const auto Action = FJavaHelper::ToJavaString(Env, TEXT("android.settings.APP_NOTIFICATION_SETTINGS"));
		const auto Extra = FJavaHelper::ToJavaString(Env, TEXT("android.provider.extra.APP_PACKAGE"));
		const auto Intent = NewScopedJavaObject(Env, Env->NewObject(*IntentClass, Env->GetMethodID(*IntentClass, "<init>", "(Ljava/lang/String;)V"), *Action));
		NewScopedJavaObject(Env, Env->CallObjectMethod(*Intent, Env->GetMethodID(*IntentClass, "putExtra", "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/Intent;"), *Extra, *Package));
		Env->CallVoidMethod(Activity, Env->GetMethodID(*ActivityClass, "startActivity", "(Landroid/content/Intent;)V"), *Intent);
		if (Env->ExceptionCheck())
		{
			// A phone without that page. The switch stays off, which is the truth.
			Env->ExceptionDescribe();
			Env->ExceptionClear();
		}
	}
}
#endif

UReminders* UReminders::In(const UObject* Context)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<UReminders>() : nullptr;
}

void UReminders::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bWanted = UReminderSave::Load()->bWanted;
	CheckAllowed();
	PutOff();
	BackInFront = FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddUObject(this, &UReminders::OnBackInFront);
#if PLATFORM_ANDROID
	Answered = UAndroidPermissionCallbackProxy::GetInstance()->OnPermissionsGrantedDelegate.AddWeakLambda(this, [this](const TArray<FString>&, const TArray<bool>&) { CheckAllowed(); });
#endif
}

void UReminders::Deinitialize()
{
	FCoreDelegates::ApplicationHasEnteredForegroundDelegate.Remove(BackInFront);
#if PLATFORM_ANDROID
	UAndroidPermissionCallbackProxy::GetInstance()->OnPermissionsGrantedDelegate.Remove(Answered);
#endif
	Super::Deinitialize();
}

void UReminders::AskOnce()
{
	if (!UReminderSave::Load()->bAsked && !bAllowed)
	{
		AskPhone();
	}
}

void UReminders::TurnOn(bool bOn)
{
	bWanted = bOn;
	UReminderSave* Save = UReminderSave::Load();
	Save->bWanted = bWanted;
	if (!Save->Store())
	{
		UE_LOG(LogJustFootball, Warning, TEXT("Could not save whether to send reminders"));
	}
	PutOff();
	if (bWanted && !bAllowed)
	{
		AskPhone();
	}
}

void UReminders::AskPhone()
{
#if PLATFORM_ANDROID
	UReminderSave* Save = UReminderSave::Load();
	if (Save->bAsked && !WouldAsk())
	{
		OpenPhoneSettings();
		return;
	}
	Save->bAsked = true;
	Save->Store();
	UAndroidPermissionFunctionLibrary::AcquirePermissions({Permission});
#endif
}

void UReminders::CheckAllowed()
{
#if PLATFORM_ANDROID
	bAllowed = !HasToAsk() || UAndroidPermissionFunctionLibrary::CheckPermission(Permission);
#else
	bAllowed = true;
#endif
}

void UReminders::OnBackInFront()
{
	// They may have been to the phone's settings.
	CheckAllowed();
	PutOff();
}

void UReminders::PutOff()
{
#if PLATFORM_ANDROID
	// Even without permission, so that they are there if it is given later. The phone only shows them if they are allowed.
	const UJustFootballSettings& Settings = UJustFootballSettings::Get();
	TArray<FReminder> Plan;
	if (bWanted)
	{
		Plan = Reminders::Plan(FDateTime::Now(), Settings.Reminders, Settings.Money.FirstWinOfDay);
	}

	// The phone writes a file for each of them, which is too slow for the game to wait for.
	static UE::Tasks::FPipe Pipe(TEXT("Reminders"));
	Pipe.Launch(TEXT("PutOffReminders"), [Plan = MoveTemp(Plan)]()
	{
		UBlueprintPlatformLibrary::ClearAllLocalNotifications();
		for (const FReminder& Reminder : Plan)
		{
			UBlueprintPlatformLibrary::ScheduleLocalNotificationAtTime(Reminder.When, true, Reminder.Title, Reminder.Body, FText::GetEmpty(), TEXT("Reminder"));
		}
		UE_LOG(LogJustFootball, Log, TEXT("%d reminders planned"), Plan.Num());
	});
#endif
}

#undef LOCTEXT_NAMESPACE
