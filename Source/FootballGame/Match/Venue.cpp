#include "Match/Venue.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

EVenue Venues::Next(EVenue Last)
{
	return static_cast<EVenue>((static_cast<int32>(Last) + 1) % Count);
}

TOptional<EVenue> Venues::Named(const FString& Name)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (StaticEnum<EVenue>()->GetNameStringByValue(Index).Equals(Name, ESearchCase::IgnoreCase))
		{
			return static_cast<EVenue>(Index);
		}
	}
	return {};
}

FString UVenueSave::FileName()
{
	FString Name = GIsAutomationTesting ? TEXT("VenueTest") : TEXT("Venue");
	FString Copy;
	if (FParse::Value(FCommandLine::Get(), TEXT("JFSave="), Copy))
	{
		Name += Copy;
	}
	return Name;
}

UVenueSave* UVenueSave::Load()
{
	UVenueSave* Save = Cast<UVenueSave>(UGameplayStatics::LoadGameFromSlot(FileName(), 0));
	return Save ? Save : NewObject<UVenueSave>();
}

bool UVenueSave::Store() const
{
	return UGameplayStatics::SaveGameToSlot(const_cast<UVenueSave*>(this), FileName(), 0);
}

void UVenueSave::Forget()
{
	UGameplayStatics::DeleteGameInSlot(FileName(), 0);
}
