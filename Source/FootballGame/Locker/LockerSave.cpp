#include "Locker/LockerSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FString ULockerSave::FileName()
{
	FString Name = GIsAutomationTesting ? TEXT("LockerTest") : TEXT("Locker");
	FString Copy;
	if (FParse::Value(FCommandLine::Get(), TEXT("JFSave="), Copy))
	{
		Name += Copy;
	}
	return Name;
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
	Save->Wallet.TakeBack(Save->Worn);
	Save->Presets.SetNum(PresetCount);
	for (FSavedLook& Preset : Save->Presets)
	{
		Preset.Look.Tidy();
		if (!Save->bHasPrices)
		{
			Save->Wallet.TakeBack(Preset.Look);
		}
	}
	Save->bHasPrices = true;
	return Save;
}

bool ULockerSave::Store() const
{
	return UGameplayStatics::SaveGameToSlot(const_cast<ULockerSave*>(this), FileName(), 0);
}
