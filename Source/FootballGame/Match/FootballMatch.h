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
 * Runs a 1v1: listens to what happens on the pitch and drives the rules. Everything there is to see is in AMatchState.
 * Open the map with ?listen?game=Match?Online to host a lobby, where the rival is somebody on another computer.
 */
UCLASS()
class FOOTBALLGAME_API AFootballMatch : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFootballMatch();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void Logout(AController* Exiting) override;
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaTime) override;

	/** Starts again from 0-0. Only does anything once the match is over. */
	void Rematch();

	/** Against somebody else, there is only a rematch once both have asked for one. */
	void AskForRematch(EFootballTeam By);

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
	void GiveToAI(AFootballer* Self, AFootballer* Rival, int32 Seed);

	/** Goes easy on somebody playing with their thumbs, and slows down while they leap into a smash. */
	void HelpThumbs();

	void TickPowerUps(double DeltaTime);
	void TakePowerUps();
	void AddStyle(EFootballTeam Team, TConstArrayView<EStyleMove> Moves);

	void OnBallTouched(const FBallTouch& Touch);
	void OnNutmeg(AFootballer* Attacker, AFootballer* Victim);
	void OnBlasted(AFootballer* Attacker, AFootballer* Victim);
	void OnTrampled(AFootballer* Trampler, AFootballer* Victim);
	void OnFooled(AFootballer* Attacker, AFootballer* Victim, ESkill Skill);
	void OnGoal(EFootballTeam Scorer);
	void OnSuperJump(AFootballer* Player);

	UPROPERTY() TObjectPtr<AMatchState> State;
	UPROPERTY() TArray<TObjectPtr<AFootballAIController>> Brains;

	/** Whoever has joined. Null until somebody has. */
	UPROPERTY() TObjectPtr<AFootballPlayerController> Visitor;

	/** Both sides played by the AI, for watching and for testing. Open the map with ?game=Match?Autoplay. */
	bool bAutoplay = false;

	/** Plain football, for testing the basics. Open the map with ?game=Match?NoPowerUps. */
	bool bNoPowerUps = false;
	bool bTouch = false;
	bool bOnline = false;

	/** Always play here, for trying one out and for testing. Open the map with ?game=Match?Venue=Park. */
	TOptional<EVenue> FixedVenue;
	FString Password;
};
