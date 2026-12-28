#include "Community/Updates.h"
#include "FootballGame.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include <atomic>

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJavaEnv.h"
#endif

namespace
{
	/** Always the released game, also from the test app, which has no page of its own. A phone opens it in the Play Store app. */
	const TCHAR* const StorePage = TEXT("https://play.google.com/store/apps/details?id=com.justfootball.game");

	std::atomic<bool> bNeeded = false;
}

void Updates::Check()
{
#if PLATFORM_ANDROID
	// The Java half is in Updates_UPL.xml.
	JNIEnv* Env = FAndroidApplication::GetJavaEnv();
	const jobject Activity = FAndroidApplication::GetGameActivityThis();
	const auto Class = NewScopedJavaObject(Env, Env->GetObjectClass(Activity));
	const jmethodID Method = Env->GetMethodID(*Class, "AndroidThunkJava_CheckForUpdate", "()V");
	if (Method)
	{
		Env->CallVoidMethod(Activity, Method);
	}
	if (Env->ExceptionCheck())
	{
		Env->ExceptionDescribe();
		Env->ExceptionClear();
	}
#elif !UE_BUILD_SHIPPING
	// To see the screen on a computer.
	if (FParse::Param(FCommandLine::Get(), TEXT("JFUpdate")))
	{
		Hear(Newer);
	}
#endif
}

void Updates::Hear(int32 Answer)
{
	UE_LOG(LogJustFootball, Log, TEXT("Google Play on updates: %d"), Answer);
	if (Answer == Newer || Answer == UpToDate)
	{
		bNeeded = Answer == Newer;
	}
}

bool Updates::IsNeeded()
{
	return bNeeded;
}

void Updates::OpenStore()
{
	FPlatformProcess::LaunchURL(StorePage, nullptr, nullptr);
}

#if PLATFORM_ANDROID
JNI_METHOD void Java_com_epicgames_unreal_GameActivity_nativeHearAboutUpdate(JNIEnv*, jobject, jint Answer)
{
	Updates::Hear(Answer);
}
#endif
