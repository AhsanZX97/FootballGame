#include "Match/Tutorial.h"
#include "FootballGame.h"
#include "Kismet/GameplayStatics.h"
#include "Match/Venue.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FMatchTuning FTutorial::Hurry(FMatchTuning Tuning)
{
	Tuning.BestOf = 1;
	Tuning.KickoffDelay = 1.3f;
	Tuning.CelebrationTime = 2.f;
	return Tuning;
}

FVector FTutorial::PassSpot(const FVector& From, const FArenaTuning& Arena)
{
	constexpr double Ahead = 600.0;
	constexpr double Across = 300.0;

	/** Leaves room to run onto the ball and shoot. */
	constexpr double BeforeGoal = 450.0;
	return FVector(FMath::Min(From.X + Ahead, Arena.HalfLength - BeforeGoal), From.Y > 0.0 ? -Across : Across, 0.0);
}

bool FTutorial::Learn(ELesson Done)
{
	if (Done != Lesson || Lesson == ELesson::Score)
	{
		return false;
	}
	Lesson = static_cast<ELesson>(static_cast<uint8>(Lesson) + 1);
	return true;
}

FString UTutorialSave::FileName()
{
	FString Name = GIsAutomationTesting ? TEXT("TutorialTest") : TEXT("Tutorial");
	FString Copy;
	if (FParse::Value(FCommandLine::Get(), TEXT("JFSave="), Copy))
	{
		Name += Copy;
	}
	return Name;
}

bool UTutorialSave::IsNeeded()
{
	const UTutorialSave* Save = Cast<UTutorialSave>(UGameplayStatics::LoadGameFromSlot(FileName(), 0));
	return !(Save && Save->bSeen) && !UVenueSave::Exists();
}

void UTutorialSave::NoteSeen()
{
	UTutorialSave* Save = NewObject<UTutorialSave>();
	Save->bSeen = true;
	if (!UGameplayStatics::SaveGameToSlot(Save, FileName(), 0))
	{
		UE_LOG(LogJustFootball, Warning, TEXT("Could not save that the tutorial has been seen, so it may start by itself again"));
	}
}

void UTutorialSave::Forget()
{
	UGameplayStatics::DeleteGameInSlot(FileName(), 0);
}
