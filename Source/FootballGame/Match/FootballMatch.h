#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "GameFramework/GameModeBase.h"
#include "Match/MatchState.h"
#include "FootballMatch.generated.h"

class AFootballAIController;
class AFootballer;
class AFootballPlayerController;
class AMatchBall;
struct FBallTouch;

/**
 * Runs a match: listens to what happens on the pitch and drives the rules. Everything there is to see is in AMatchState.
 * Open the map with ?game=Match for a 1v1 or ?game=Match?Mode=2v2 for two on each side, and with
 * ?listen?game=Match?Online to host a lobby for somebody on another computer. The computer plays whoever nobody else does.
 * With ?game=Match?Tutorial there is nobody else, and FTutorial shows them the way to their first goal.
 */
UCLASS()
class FOOTBALLGAME_API AFootballMatch : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFootballMatch();

	/** Leaves whatever is going on for a match against the computer, or for the tutorial. With bThumbs, the menus afterwards are a phone's. */
	static void Open(const UObject* Context, EMatchMode Mode, bool bThumbs);
	static void OpenTutorial(const UObject* Context, bool bThumbs);

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void Logout(AController* Exiting) override;
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;

	/** Starts again from 0-0. Only does anything once the match is over. */
	void Rematch();

	/** Against somebody else, there is only a rematch once both have asked for one. */
	void AskForRematch(bool bByHost);

	/** Lets somebody who has connected into the lobby. */
	void Welcome(AFootballPlayerController* Joiner, const FString& Name, const FString& Look);

	/** What the host has chosen, and the password they want, if any. Only while in the lobby. */
	void ChangeSettings(FLobbySettings Settings, const FString& NewPassword);
	const FString& GetPassword() const { return Password; }

	/** The host has pressed start. Does nothing until there is somebody to play. */
	void StartFromLobby();
	bool CanStart() const;
	void ReturnToLobby();

	const FMatchRules& GetRules() const { return State->GetRules(); }
	const FStyleChain& GetStyle() const { return State->GetStyle(); }
	const FPowerUps& GetPowerUps() const { return State->GetPowerUps(); }
	const TArray<FMatchPopup>& GetPopups() const { return State->GetPopups(); }
	const TOptional<FPowerUpNotice>& GetNotice() const { return State->GetNotice(); }
	FText GetHeadline() const { return State->GetHeadline(); }
	AMatchBall* GetBall() const { return State->GetBall(); }
	const TArray<TObjectPtr<AFootballer>>& GetPlayers() const { return State->GetPlayers(); }
	AFootballer* GetPlayer(int32 Seat) const { return State->GetPlayer(Seat); }
	AFootballer* GetPlayer(EFootballTeam Team) const { return State->GetPlayer(Team); }

	/** Puts a power-up on the pitch, for staging a moment. They also arrive on their own. */
	void DropPowerUp(EPowerUp Kind, const FVector& Location);

private:
	void OpenLobby();
	void KickOff();

	/** Goes to wherever the next match should be. They take turns, unless the map was opened with one in mind. */
	void ChooseVenue();

	/** A match has started here, so the next is somewhere else. */
	void NoteVenue() const;
	void EnterPhase();

	/** Gives the computer everybody that nobody is playing, and takes the rest back from it. */
	void Staff();
	void DismissAI();

	/** Whether somebody is playing them, rather than the computer. */
	bool IsPerson(const AFootballer& Player) const;

	void Meet(AFootballer* Player);
	void ForgetRematch();

	/** Goes easy on somebody playing with their thumbs, and slows down while they leap into a smash. */
	void HelpThumbs();

	void TickPowerUps(double DeltaTime);
	void TakePowerUps();
	void AddStyle(EFootballTeam Team, TConstArrayView<EStyleMove> Moves);

	/** They have just done what a lesson asks for, whether or not it is the one they are on. */
	void Teach(ELesson Done);
	void TickTutorial();

	void OnBallTouched(const FBallTouch& Touch);
	void OnNutmeg(AFootballer* Attacker, AFootballer* Victim);
	void OnBlasted(AFootballer* Attacker, AFootballer* Victim);
	void OnTrampled(AFootballer* Trampler, AFootballer* Victim);
	void OnFooled(AFootballer* Attacker, AFootballer* Victim, ESkill Skill);
	void OnGoal(EFootballTeam Scorer);
	void OnSuperJump(AFootballer* Player);
	void OnSkill(AFootballer* Player);
	void OnPass(AFootballer* Player);

	UPROPERTY() TObjectPtr<AMatchState> State;
	UPROPERTY() TArray<TObjectPtr<AFootballAIController>> Brains;

	/** Whoever has joined. Null until somebody has. */
	UPROPERTY() TObjectPtr<AFootballPlayerController> Visitor;

	/** Everybody played by the AI, for watching and for testing. Open the map with ?game=Match?Autoplay. */
	bool bAutoplay = false;

	/** Plain football, for testing the basics. Open the map with ?game=Match?NoPowerUps. */
	bool bNoPowerUps = false;
	bool bTouch = false;
	bool bOnline = false;
	bool bTutorial = false;

	/** The ball has gone in the wrong goal in the tutorial, where that only means starting again from the middle. */
	bool bBallAstray = false;

	/** What the map was opened with. A lobby can change it. */
	EMatchMode Mode = EMatchMode::OneVsOne;

	/** Always play here, for trying one out and for testing. Open the map with ?game=Match?Venue=Park. */
	TOptional<EVenue> FixedVenue;
	FString Password;
};
