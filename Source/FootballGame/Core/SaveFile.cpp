#include "Core/SaveFile.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FString SaveFile::NameOf(const TCHAR* What)
{
	FString Name = What;
	if (GIsAutomationTesting)
	{
		Name += TEXT("Test");
	}
	FString Copy;
	if (FParse::Value(FCommandLine::Get(), TEXT("JFSave="), Copy))
	{
		Name += Copy;
	}
	return Name;
}
