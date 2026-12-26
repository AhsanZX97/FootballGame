#include "Audio/Volumes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FString UVolumeSave::FileName()
{
	FString Name = GIsAutomationTesting ? TEXT("VolumeTest") : TEXT("Volume");
	FString Copy;
	if (FParse::Value(FCommandLine::Get(), TEXT("JFSave="), Copy))
	{
		Name += Copy;
	}
	return Name;
}

UVolumeSave* UVolumeSave::Load()
{
	UVolumeSave* Save = Cast<UVolumeSave>(UGameplayStatics::LoadGameFromSlot(FileName(), 0));
	if (!Save)
	{
		return NewObject<UVolumeSave>();
	}
	for (const EVolume Which : {EVolume::Music, EVolume::Sounds})
	{
		float& Level = Save->Volumes.Of(Which);
		Level = FMath::IsFinite(Level) ? FMath::Clamp(Level, 0.f, 1.f) : FVolumes().Of(Which);
	}
	return Save;
}

bool UVolumeSave::Store() const
{
	return UGameplayStatics::SaveGameToSlot(const_cast<UVolumeSave*>(this), FileName(), 0);
}

void UVolumeSave::Forget()
{
	UGameplayStatics::DeleteGameInSlot(FileName(), 0);
}
