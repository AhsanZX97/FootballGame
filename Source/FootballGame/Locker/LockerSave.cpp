#include "Locker/LockerSave.h"
#include "Kismet/GameplayStatics.h"

FString ULockerSave::FileName()
{
	return GIsAutomationTesting ? TEXT("LockerTest") : TEXT("Locker");
}

ULockerSave* ULockerSave::Load()
{
	ULockerSave* Save = Cast<ULockerSave>(UGameplayStatics::LoadGameFromSlot(FileName(), 0));
	if (!Save)
	{
		Save = NewObject<ULockerSave>();
		Save->Worn = Looks::Default(EFootballTeam::Home);
	}
	Save->Worn.Tidy();
	Save->Presets.SetNum(PresetCount);
	for (FSavedLook& Preset : Save->Presets)
	{
		Preset.Look.Tidy();
	}
	return Save;
}

bool ULockerSave::Store() const
{
	return UGameplayStatics::SaveGameToSlot(const_cast<ULockerSave*>(this), FileName(), 0);
}
