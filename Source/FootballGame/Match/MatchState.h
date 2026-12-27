#pragma once

#include "Core/JustFootballSettings.h"
#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Match/Commentary.h"
#include "Match/MatchCue.h"
#include "Match/MatchPay.h"
#include "Match/MatchRules.h"
#include "Match/PowerUps.h"
#include "Match/StyleChain.h"
#include "Match/Tutorial.h"
#include "Match/Venue.h"
#include "Online/Lobby.h"
#include "MatchState.generated.h"

class ACameraActor;
class AFootballer;
class AMatchBall;
class APowerUpEffects;
class APowerUpPickup;
struct FAppearance;
struct FBallStep;
struct FBallTouch;
struct FMatchSnapshot;

/** A short message shown by the HUD, floating from a point on the pitch. */
struct FMatchPopup
{
	FText Text;
	FLinearColor Colour = FLinearColor::White;
	FVector Location = FVector::ZeroVector;

	/** Over 1 goes off with a bang. */
	float Size = 1.f;
	double Age = 0.0;
};

/** Somebody has just taken a power-up. */
struct FPowerUpNotice
{
	EPowerUp Kind = EPowerUp::Giant;

	/** Their seat. */
	int32 By = 0;
	double Age = 0.0;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMatchCue, const FMatchCue&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnFootballer, AFootballer*);

/**
 * Everything about a match that can be seen or heard: the players, the ball, the score and the noise. AFootballMatch
 * decides what happens, and this shows it. Online the host and the joiner each have one, with players and a ball of
 * their own, and only the host has an AFootballMatch. UMatchLink keeps the joiner's in step.
 */
UCLASS()
class FOOTBALLGAME_API AMatchState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AMatchState();

	/** The match in the same world as Context. Null on the menu, and for a joiner until it has arrived. */
	static AMatchState* In(const UObject* Context);

	/** Puts the ball on the pitch, with as many players as the mode calls for. */
	void SetUp();
	bool IsSetUp() const { return Ball != nullptr; }

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const FMatchRules& GetRules() const { return Rules; }
	const FStyleChain& GetStyle() const { return Style; }
	const FPowerUps& GetPowerUps() const { return PowerUps; }
	const TArray<FMatchPopup>& GetPopups() const { return Popups; }

	/** The latest power-up to be taken. Unset once it is old news. */
	const TOptional<FPowerUpNotice>& GetNotice() const { return Notice; }

	/** Big centre-screen message for the current moment, and what there is to add to it. Empty if there is nothing to say. */
	FText GetHeadline() const { return Call.Headline; }
	FText GetQuip() const { return Call.Quip; }

	/** What this match has paid whoever is at this screen, and the coins that leaves them with. Empty until it is won, and if only the computer is playing. */
	const TArray<FPayLine>& GetPay() const { return Pay; }
	int32 GetCoins() const { return Coins; }

	/** The other player has gone in the middle of a match. Whoever is still here has won it if they were ahead, and is paid for their goals if not. */
	void RivalLeft();

	AMatchBall* GetBall() const { return Ball; }

	/** Everybody on the pitch, by seat. */
	const TArray<TObjectPtr<AFootballer>>& GetPlayers() const { return Players; }
	AFootballer* GetPlayer(int32 Seat) const { return Players[Seat]; }

	/** The first of a team, who is all of it in a 1v1. */
	AFootballer* GetPlayer(EFootballTeam Team) const { return GetPlayer(Football::SeatOf(Team)); }

	/** Who this screen plays as. */
	int32 GetMySeat() const { return GetNetMode() == NM_Client ? Settings.GetGuestSeat() : 0; }
	EFootballTeam GetMyTeam() const { return Football::TeamOf(GetMySeat()); }
	AFootballer* GetMe() const { return GetPlayer(GetMySeat()); }

	EMatchMode GetMode() const { return Settings.Mode; }
	bool HasTeams() const { return Football::PerSide(GetMode()) > 1; }
	const FArenaTuning& GetArena() const { return UJustFootballSettings::Get().GetArena(GetMode()); }

	/** The project's settings, but for as many goals as the mode or the host calls for. */
	FMatchTuning GetTuning() const;

	/** How far they have got with the tutorial. Null in a real match. */
	const FTutorial* GetTutorial() const { return Tutorial.GetPtrOrNull(); }

	/** Against somebody else, rather than the computer. */
	bool IsOnline() const { return GetNetMode() != NM_Standalone; }

	/** Waiting for the host to start. */
	bool IsInLobby() const { return IsOnline() && !bPlaying; }
	const FLobbySettings& GetSettings() const { return Settings; }
	const FLobbyPlayer& GetHost() const { return People[0]; }
	const FLobbyPlayer& GetGuest() const { return People[1]; }

	/** Whoever is at this screen, and whoever is at the other one. */
	const FLobbyPlayer& GetMyself() const { return GetNetMode() == NM_Client ? GetGuest() : GetHost(); }
	const FLobbyPlayer& GetOther() const { return GetNetMode() == NM_Client ? GetHost() : GetGuest(); }

	/** Whoever is at the other screen, if this seat is theirs. Null for the computer, and for whoever is at this one. */
	const FLobbyPlayer* GetOtherIn(int32 Seat) const;

	/** Where the match is. In the lobby, it is where the next one will be. */
	EVenue GetVenue() const { return Venue; }

	/** What to look at while in the lobby. */
	ACameraActor* GetLobbyCamera() const { return LobbyCamera; }

	/** Shows or plays something on every screen. With bOnlyHere the joiner is left out, because they already know. */
	void Show(const FMatchCue& Cue, bool bOnlyHere = false);

	/** Only broadcast by the host, for sending on. */
	FOnMatchCue OnCue;

	/** Somebody new is on the pitch. */
	FOnFootballer OnArrival;

	/** The noise a kick makes, which depends on how it was hit and by whom. */
	void PlayKick(const FBallTouch& Touch, bool bOnlyHere);

	/** For the joiner: takes on what the host says about everything but the players and the ball. True if it is a new phase. */
	bool Mirror(const FMatchSnapshot& Snapshot);

protected:
	virtual void BeginPlay() override;

private:
	friend class AFootballMatch;

	AFootballer* SpawnPlayer(int32 Seat);

	/** Makes the pitch and the number of players right for the mode. */
	void Assemble();
	void ShowPlace();

	/** The score, as whoever is at this screen sees it. */
	FStanding GetStanding() const;

	/** Shows the phase that the rules have just entered. */
	void EnterPhase();
	void SetUpKickoff();

	/** Passes on what the power-ups in force do, and matches the bubbles on the pitch to the ones waiting. */
	void ApplyPowerUps();
	void ShowPickups();

	/** Runs the game at Scale speed for a moment of real time. */
	void SlowTime(double Scale, double RealSeconds);

	/** For the host: out of the lobby and into the match, or back again. */
	void SetPlaying(bool bInPlaying);
	void SetHost(const FLobbyPlayer& Person) { SetPerson(0, Person); }
	void SetGuest(const FLobbyPlayer& Person) { SetPerson(1, Person); }
	void SetPerson(int32 Index, const FLobbyPlayer& Person);
	void SetSettings(const FLobbySettings& NewSettings);
	void SetVenue(EVenue NewVenue);

	/** Clears the match away, and stands whoever is here in front of the lobby's camera. */
	void ShowLobby();
	void StandInLobby();

	/** Everybody in their own clothes in a 1v1, and in their team's kit when there are teams. */
	void DressPeople();

	/** Puts the coins for this match in the wallet of whoever is at this screen. Only the first time, so nothing is paid for twice. */
	void PayUp(EMatchEnd End);

	UFUNCTION() void OnRep_Playing();
	UFUNCTION() void OnRep_People();
	UFUNCTION() void OnRep_Venue();
	UFUNCTION() void OnRep_Settings(const FLobbySettings& Before);

	void OnSkill(AFootballer* Player);
	void OnBallBounced(const FBallStep& Step);
	void OnOwnTouch(const FBallTouch& Touch);

	UPROPERTY() TObjectPtr<AMatchBall> Ball;
	UPROPERTY() TArray<TObjectPtr<AFootballer>> Players;
	UPROPERTY() TObjectPtr<APowerUpEffects> Effects;
	UPROPERTY() TObjectPtr<ACameraActor> LobbyCamera;

	/** By the id of the power-up they show. */
	UPROPERTY() TMap<int32, TObjectPtr<APowerUpPickup>> Pickups;

	/** Set before anybody is on the pitch, as there is only one of them. */
	TOptional<FTutorial> Tutorial;

	FMatchRules Rules;
	FStyleChain Style;
	FPowerUps PowerUps;
	TOptional<FPowerUpNotice> Notice;
	TArray<FMatchPopup> Popups;
	FCall Call;
	double SlowTimeLeft = 0.0;

	TArray<FPayLine> Pay;
	int32 Coins = 0;

	/** Links in the style chains that the goals at this end were scored with, so far. */
	int32 Tricks = 0;

	/** The joiner has shown the phase it was last told of. */
	bool bShownPhase = false;

	UPROPERTY(ReplicatedUsing = OnRep_Playing) bool bPlaying = false;

	/** Away from a lobby, only the mode counts. */
	UPROPERTY(ReplicatedUsing = OnRep_Settings) FLobbySettings Settings;
	UPROPERTY(ReplicatedUsing = OnRep_Venue) EVenue Venue = EVenue::Rooftop;

	/** The host, then the guest. */
	UPROPERTY(ReplicatedUsing = OnRep_People) FLobbyPlayer People[2];
};
