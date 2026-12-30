#include "Locker/LockerSave.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/Lookalikes.h"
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
	Save->Presets.SetNum(FMath::Max(PresetCount, Save->Presets.Num()));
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

bool ULockerSave::BuyLookalike(FName Id)
{
	if (Wallet.Owns(EWardrobe::Lookalike, Id) || !Wallet.Buy({{EWardrobe::Lookalike, Id}}))
	{
		return false;
	}
	FSavedLook* Empty = Presets.FindByPredicate([](const FSavedLook& Preset) { return !Preset.bUsed; });
	(Empty ? *Empty : Presets.AddDefaulted_GetRef()) = {true, Lookalikes::LookOf(Id)};
	return true;
}

bool ULockerSave::IsKept(const FAppearance& Look) const
{
	return Look == Looks::Default(EFootballTeam::Home) || Presets.ContainsByPredicate([&Look](const FSavedLook& Preset) { return Preset.bUsed && Preset.Look == Look; });
}

bool ULockerSave::Store() const
{
	return UGameplayStatics::SaveGameToSlot(const_cast<ULockerSave*>(this), FileName(), 0);
}
