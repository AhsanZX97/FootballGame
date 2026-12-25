#include "Online/LobbySave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FString ULobbySave::FileName()
{
	FString Name = GIsAutomationTesting ? TEXT("LobbyTest") : TEXT("Lobby");
	FString Copy;
	if (FParse::Value(FCommandLine::Get(), TEXT("JFSave="), Copy))
	{
		Name += Copy;
	}
	return Name;
}

ULobbySave* ULobbySave::Load()
{
	ULobbySave* Save = Cast<ULobbySave>(UGameplayStatics::LoadGameFromSlot(FileName(), 0));
	if (!Save)
	{
		// Not the name of their account: other people see this one.
		Save = NewObject<ULobbySave>();
		Save->PlayerName = FString::Printf(TEXT("Player %d"), FMath::RandRange(100, 999));
		Save->Store();
	}
	return Save;
}

bool ULobbySave::Store() const
{
	return UGameplayStatics::SaveGameToSlot(const_cast<ULobbySave*>(this), FileName(), 0);
}

void ULobbySave::Forget()
{
	UGameplayStatics::DeleteGameInSlot(FileName(), 0);
}
