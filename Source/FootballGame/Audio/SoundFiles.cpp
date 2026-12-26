#include "Audio/SoundFiles.h"

namespace
{
	template <typename T>
	FString NameOf(const TCHAR* Kind, T Sound)
	{
		return Kind + StaticEnum<T>()->GetNameStringByValue(static_cast<int64>(Sound));
	}

	FString PathOf(const FString& Name)
	{
		return FString::Printf(TEXT("/Game/Audio/%s.%s"), *Name, *Name);
	}

	/** What is heard over and over has a few takes, or it would sound like a machine. */
	int32 CountTakes(EMatchSound Sound)
	{
		switch (Sound)
		{
		case EMatchSound::Kick:
		case EMatchSound::Bounce:
		case EMatchSound::Wall:
			return 3;
		case EMatchSound::PowerKick:
		case EMatchSound::Post:
			return 2;
		default:
			return 1;
		}
	}
}

TArray<FString> SoundFiles::Of(EMatchSound Sound)
{
	const FString Name = NameOf(TEXT("SFX_"), Sound);
	TArray<FString> Paths = {PathOf(Name)};
	for (int32 Take = 2; Take <= CountTakes(Sound); ++Take)
	{
		Paths.Add(PathOf(FString::Printf(TEXT("%s_%d"), *Name, Take)));
	}
	return Paths;
}

FString SoundFiles::Of(EMenuSound Sound)
{
	return PathOf(NameOf(TEXT("UI_"), Sound));
}

FString SoundFiles::Of(EMusicTrack Track)
{
	return PathOf(NameOf(TEXT("MUS_"), Track));
}
