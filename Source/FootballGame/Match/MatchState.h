#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Match/MatchCue.h"
#include "Match/MatchPay.h"
#include "Match/MatchRules.h"
#include "Match/PowerUps.h"
#include "Match/StyleChain.h"
#include "Match/Venue.h"
#include "Online/Lobby.h"
#include "MatchState.generated.h"

class ACameraActor;
class AFootballer;
class AMatchBall;
class APowerUpEffects;
class APowerUpPickup;
class USoundBase;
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
	double Age = 0.0;
};

/** Somebody has just taken a power-up. */
struct FPowerUpNotice
{
	EPowerUp Kind = EPowerUp::Giant;
	EFootballTeam By = EFootballTeam::Home;
	double Age = 0.0;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMatchCue, const FMatchCue&);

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

	/** Puts the ball and both players on the pitch. */
	void SetUp();
	bool IsSetUp() const { return Ball != nullptr; }
	void Dress(EFootballTeam Team, const FAppearance& Look);

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const FMatchRules& GetRules() const { return Rules; }
	const FStyleChain& GetStyle() const { return Style; }
	const FPowerUps& GetPowerUps() const { return PowerUps; }
	const TArray<FMatchPopup>& GetPopups() const { return Popups; }

	/** The latest power-up to be taken. Unset once it is old news. */
	const TOptional<FPowerUpNotice>& GetNotice() const { return Notice; }

	/** Big centre-screen message for the current moment. Empty if there is none. */
	FText GetHeadline() const { return Headline; }
	FLinearColor GetHeadlineColour() const { return HeadlineColour; }

	/** What this match has paid whoever is at this screen, and the coins that leaves them with. Empty until it is won, and if only the computer is playing. */
	const TArray<FPayLine>& GetPay() const { return Pay; }
	int32 GetCoins() const { return Coins; }

	/** The other player has gone in the middle of a match. Whoever is still here has won it if they were ahead, and is paid for their goals if not. */
	void RivalLeft();

	AMatchBall* GetBall() const { return Ball; }
	AFootballer* GetPlayer(EFootballTeam Team) const { return Team == EFootballTeam::Home ? Home : Away; }

	/** Whose side this screen is on. The joiner plays away. */
	EFootballTeam GetMyTeam() const { return GetNetMode() == NM_Client ? EFootballTeam::Away : EFootballTeam::Home; }
	AFootballer* GetMe() const { return GetPlayer(GetMyTeam()); }

	/** The project's settings, but for as many goals as the host has chosen. */
	FMatchTuning GetTuning() const;

	/** Against somebody else, rather than the computer. */
	bool IsOnline() const { return GetNetMode() != NM_Standalone; }

	/** Waiting for the host to start. */
	bool IsInLobby() const { return IsOnline() && !bPlaying; }
	const FLobbySettings& GetSettings() const { return Settings; }
	const FLobbyPlayer& GetPerson(EFootballTeam Team) const { return People[Football::TeamIndex(Team)]; }

	/** Where the match is. In the lobby, it is where the next one will be. */
	EVenue GetVenue() const { return Venue; }

	/** What to look at while in the lobby. */
	ACameraActor* GetLobbyCamera() const { return LobbyCamera; }

	/** Shows or plays something on every screen. With bOnlyHere the joiner is left out, because they already know. */
	void Show(const FMatchCue& Cue, bool bOnlyHere = false);

	/** Only broadcast by the host, for sending on. */
	FOnMatchCue OnCue;

	/** The noise a kick makes, which depends on how it was hit and by whom. */
	void PlayKick(const FBallTouch& Touch, bool bOnlyHere);

	/** For the joiner: takes on what the host says about everything but the players and the ball. True if it is a new phase. */
	bool Mirror(const FMatchSnapshot& Snapshot);

protected:
	virtual void BeginPlay() override;

private:
	friend class AFootballMatch;

	AFootballer* SpawnPlayer(EFootballTeam Team);
	void LoadSounds();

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
	void SetPerson(EFootballTeam Team, const FLobbyPlayer& Person);
	void SetSettings(const FLobbySettings& NewSettings);
	void SetVenue(EVenue NewVenue);

	/** Clears the match away, and stands whoever is here in front of the lobby's camera. */
	void ShowLobby();
	void DressPeople();

	/** Puts the coins for this match in the wallet of whoever is at this screen. Only the first time, so nothing is paid for twice. */
	void PayUp(EMatchEnd End);

	UFUNCTION() void OnRep_Playing();
	UFUNCTION() void OnRep_People();
	UFUNCTION() void OnRep_Venue();

	void OnSkill(AFootballer* Player);
	void OnBallBounced(const FBallStep& Step);
	void OnOwnTouch(const FBallTouch& Touch);

	UPROPERTY() TObjectPtr<AMatchBall> Ball;
	UPROPERTY() TObjectPtr<AFootballer> Home;
	UPROPERTY() TObjectPtr<AFootballer> Away;
	UPROPERTY() TObjectPtr<APowerUpEffects> Effects;
	UPROPERTY() TObjectPtr<ACameraActor> LobbyCamera;

	/** By the id of the power-up they show. */
	UPROPERTY() TMap<int32, TObjectPtr<APowerUpPickup>> Pickups;
	UPROPERTY() TMap<EMatchSound, TObjectPtr<USoundBase>> Sounds;

	FMatchRules Rules;
	FStyleChain Style;
	FPowerUps PowerUps;
	TOptional<FPowerUpNotice> Notice;
	TArray<FMatchPopup> Popups;
	FText Headline;
	FLinearColor HeadlineColour = FLinearColor::White;
	double SlowTimeLeft = 0.0;

	TArray<FPayLine> Pay;
	int32 Coins = 0;

	/** Links in the style chains that the goals at this end were scored with, so far. */
	int32 Tricks = 0;

	/** The joiner has shown the phase it was last told of. */
	bool bShownPhase = false;

	UPROPERTY(ReplicatedUsing = OnRep_Playing) bool bPlaying = false;
	UPROPERTY(Replicated) FLobbySettings Settings;
	UPROPERTY(ReplicatedUsing = OnRep_Venue) EVenue Venue = EVenue::Rooftop;

	/** By team. */
	UPROPERTY(ReplicatedUsing = OnRep_People) FLobbyPlayer People[2];
};
