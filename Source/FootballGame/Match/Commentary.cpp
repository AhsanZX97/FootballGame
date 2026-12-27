#include "Match/Commentary.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	FText OneOf(TConstArrayView<FText> Lines, uint32 Pick)
	{
		return Lines[Pick % Lines.Num()];
	}
}

FCall Commentary::ForKickoff(const FStanding& Standing)
{
	const FText MatchPoint = LOCTEXT("MatchPoint", "MATCH POINT!");
	if (Standing.IsMatchPointToMe() && Standing.IsMatchPointToThem())
	{
		return {LOCTEXT("NextGoalWins", "NEXT GOAL WINS!"), LOCTEXT("NoPressure", "No pressure")};
	}
	if (Standing.IsMatchPointToMe())
	{
		return {MatchPoint, LOCTEXT("MatchPointMine", "One more and it is yours")};
	}
	if (Standing.IsMatchPointToThem())
	{
		return {MatchPoint, LOCTEXT("MatchPointTheirs", "Do not let the next one in!")};
	}

	const FText Ready = LOCTEXT("Ready", "READY?");
	if (Standing.Mine + Standing.Theirs == 0)
	{
		return {Ready, FText::GetEmpty()};
	}
	return {Ready, Standing.Mine > Standing.Theirs ? LOCTEXT("Ahead", "More of the same, please")
		: Standing.Mine < Standing.Theirs ? LOCTEXT("Behind", "Time for a comeback") : LOCTEXT("Level", "All square")};
}

FCall Commentary::ForGoal(const FStanding& Standing, bool bMine, int32 Tricks, uint32 Pick)
{
	static const FText Plain[] = {
		LOCTEXT("GoalTopBins", "Top bins!"),
		LOCTEXT("GoalGetIn", "Get in!"),
		LOCTEXT("GoalFrame", "Frame that one!"),
		LOCTEXT("GoalNet", "The net needs a lie down"),
		LOCTEXT("GoalMum", "Tell your mum!"),
		LOCTEXT("GoalPhysics", "Physics is furious"),
	};
	static const FText Fancy[] = {
		LOCTEXT("GolazoFilthy", "Absolutely filthy!"),
		LOCTEXT("GolazoShowOff", "What a show-off!"),
		LOCTEXT("GolazoMuseum", "Straight to the museum!"),
		LOCTEXT("GolazoLegal", "Is that even legal?"),
	};
	static const FText Conceded[] = {
		LOCTEXT("ConcededOof", "Oof!"),
		LOCTEXT("ConcededMoved", "The goal moved, honest"),
		LOCTEXT("ConcededWind", "Blame the wind"),
		LOCTEXT("ConcededSpeak", "We will not speak of this"),
		LOCTEXT("ConcededSun", "The sun was in your eyes"),
	};

	const bool bGolazo = Tricks >= GolazoTricks;
	const FText Headline = bGolazo ? LOCTEXT("Golazo", "GOLAZO!") : LOCTEXT("Goal", "GOAL!");
	if (Standing.IsOver())
	{
		return {Headline, bMine ? LOCTEXT("GoalWinner", "That is the winner!") : LOCTEXT("GoalLoser", "And that is that")};
	}
	return {Headline, OneOf(!bMine ? MakeArrayView(Conceded) : bGolazo ? MakeArrayView(Fancy) : MakeArrayView(Plain), Pick)};
}

FCall Commentary::ForResult(const FStanding& Standing, uint32 Pick)
{
	static const FText Thrashing[] = {
		LOCTEXT("WinEasy", "Not even close!"),
		LOCTEXT("WinSheet", "Clean sheet, dirty boots"),
		LOCTEXT("WinMercy", "Have some mercy!"),
	};
	static const FText CloseWin[] = {
		LOCTEXT("WinDoubt", "Never in doubt. Honest!"),
		LOCTEXT("WinThriller", "What a thriller!"),
		LOCTEXT("WinNails", "No fingernails left"),
	};
	static const FText Win[] = {
		LOCTEXT("WinCage", "Boss of the cage!"),
		LOCTEXT("WinFridge", "Put it on the fridge!"),
		LOCTEXT("WinParade", "Book the parade!"),
	};
	static const FText Thrashed[] = {
		LOCTEXT("LoseClose", "We will say it was close"),
		LOCTEXT("LoseShape", "The ball is the round one"),
		LOCTEXT("LoseBoots", "Were the boots on the right feet?"),
	};
	static const FText CloseLoss[] = {
		LOCTEXT("LoseSoClose", "So close!"),
		LOCTEXT("LoseRobbed", "Robbed!"),
		LOCTEXT("LoseCount", "Ask for a recount"),
	};
	static const FText Loss[] = {
		LOCTEXT("LoseAgain", "Again. Right now."),
		LOCTEXT("LoseBlame", "Blame the boots"),
		LOCTEXT("LoseWarmUp", "That was the warm-up"),
	};

	const bool bWon = Standing.Mine > Standing.Theirs;
	const bool bClose = FMath::Abs(Standing.Mine - Standing.Theirs) == 1;
	const bool bToNil = FMath::Min(Standing.Mine, Standing.Theirs) == 0;
	const auto Say = [&](TConstArrayView<FText> Close, TConstArrayView<FText> ToNil, TConstArrayView<FText> Otherwise)
	{
		return OneOf(bClose ? Close : bToNil ? ToNil : Otherwise, Pick);
	};
	return bWon ? FCall{LOCTEXT("Win", "YOU WIN!"), Say(CloseWin, Thrashing, Win)} : FCall{LOCTEXT("Lose", "YOU LOSE!"), Say(CloseLoss, Thrashed, Loss)};
}

FCall Commentary::ForTutorial()
{
	return {LOCTEXT("WarmUp", "WARM-UP!"), LOCTEXT("WarmUpQuip", "Just you, a ball and a goal")};
}

FCall Commentary::ForTutorialOver()
{
	return {LOCTEXT("AllSet", "ALL SET!"), LOCTEXT("AllSetQuip", "Now try all that on a rival")};
}

#undef LOCTEXT_NAMESPACE
