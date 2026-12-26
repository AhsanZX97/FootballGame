#include "Online/Lobby.h"
#include "Algo/AllOf.h"
#include "Core/JustFootballSettings.h"
#include "Misc/SecureHash.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	const TCHAR* ThisComputer = TEXT("127.0.0.1");

	/** Given out by Windows to an adapter that is not connected to anything. */
	const TCHAR* DeadEnd = TEXT("169.254.");

	/** How many of the first numbers two addresses share. */
	int32 SharedParts(const FString& A, const FString& B)
	{
		TArray<FString> PartsA;
		TArray<FString> PartsB;
		A.ParseIntoArray(PartsA, TEXT("."));
		B.ParseIntoArray(PartsB, TEXT("."));
		int32 Shared = 0;
		while (Shared < PartsA.Num() && Shared < PartsB.Num() && PartsA[Shared] == PartsB[Shared])
		{
			++Shared;
		}
		return Shared;
	}
}

void FLobbySettings::Tidy(const FString& HostName)
{
	const FString Default = FText::Format(LOCTEXT("LobbyOf", "{0}'s lobby"), FText::FromString(HostName)).ToString();
	Name = Lobby::TidyName(Name, Default, Lobby::LongestLobbyName);

	const int32 Asked = BestOf;
	BestOf = Lobby::BestOfChoices[0];
	for (const int32 Choice : Lobby::BestOfChoices)
	{
		BestOf = Choice <= Asked ? Choice : BestOf;
	}
	if (static_cast<int32>(Mode) >= Football::ModeCount)
	{
		Mode = EMatchMode::OneVsOne;
	}
}

void FLobbySettings::SetMode(EMatchMode NewMode)
{
	if (Mode != NewMode)
	{
		Mode = NewMode;
		BestOf = UJustFootballSettings::Get().GetBestOf(Mode);
	}
}

FString Lobby::TidyName(const FString& Typed, const FString& Otherwise, int32 Longest)
{
	FString Name = Typed;
	for (TCHAR& Letter : Name.GetCharArray())
	{
		Letter = Letter != 0 && (FChar::IsControl(Letter) || FChar::IsWhitespace(Letter)) ? TEXT(' ') : Letter;
	}
	Name = Name.TrimStartAndEnd().Left(Longest).TrimEnd();
	return Name.IsEmpty() ? Otherwise : Name;
}

FString Lobby::Scramble(const FString& Password)
{
	if (Password.IsEmpty())
	{
		return FString();
	}
	const FTCHARToUTF8 Letters(*(TEXT("JustFootball:") + Password));
	return FSHA1::HashBuffer(Letters.Get(), Letters.Length()).ToString();
}

bool Lobby::IsPassword(const FString& Password, const FString& Scrambled)
{
	return Password.IsEmpty() || Scramble(Password).Equals(Scrambled, ESearchCase::IgnoreCase);
}

TOptional<FString> Lobby::TidyAddress(const FString& Typed)
{
	constexpr int32 HighestPort = 65535;

	const FString Address = Typed.TrimStartAndEnd();
	FString Computer = Address;
	FString Port;
	if (Address.Split(TEXT(":"), &Computer, &Port))
	{
		const bool bNumber = !Port.IsEmpty() && Port.Len() <= 5 && Algo::AllOf(Port, [](TCHAR Digit) { return FChar::IsDigit(Digit); });
		if (!bNumber || FCString::Atoi(*Port) < 1 || FCString::Atoi(*Port) > HighestPort)
		{
			return {};
		}
	}
	const auto Belongs = [](TCHAR Letter) { return Letter < 128 && (FChar::IsAlnum(Letter) || Letter == '.' || Letter == '-'); };
	return !Computer.IsEmpty() && Algo::AllOf(Computer, Belongs) ? Address : TOptional<FString>();
}

FString Lobby::NearestAddress(TConstArrayView<FString> Theirs, TConstArrayView<FString> Mine)
{
	FString Nearest;
	int32 Best = TNumericLimits<int32>::Min();
	for (const FString& Address : Theirs)
	{
		if (Mine.Contains(Address))
		{
			return ThisComputer;
		}
		int32 Score = 0;
		for (const FString& Own : Mine)
		{
			Score = FMath::Max(Score, SharedParts(Address, Own));
		}
		Score -= Score == 0 && Address.StartsWith(DeadEnd) ? 1 : 0;
		if (Score > Best)
		{
			Best = Score;
			Nearest = Address;
		}
	}
	return Nearest;
}

FText Lobby::Explain(const FString& Reason)
{
	if (Reason == WrongPassword)
	{
		return LOCTEXT("ProblemPassword", "That is not the password");
	}
	if (Reason == Full)
	{
		return LOCTEXT("ProblemFull", "That lobby is full");
	}
	if (Reason == HostLeft)
	{
		return LOCTEXT("ProblemHostLeft", "Lost touch with the host");
	}
	if (Reason == OtherVersion)
	{
		return LOCTEXT("ProblemVersion", "They have a different version of the game");
	}
	return LOCTEXT("ProblemOther", "Could not reach the lobby");
}

#undef LOCTEXT_NAMESPACE
