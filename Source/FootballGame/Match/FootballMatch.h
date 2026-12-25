#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "GameFramework/GameModeBase.h"
#include "Match/MatchRules.h"
#include "Match/PowerUps.h"
#include "Match/StyleChain.h"
#include "FootballMatch.generated.h"

class AFootballAIController;
class AFootballer;
class AMatchBall;
class APowerUpEffects;
class APowerUpPickup;
class USoundBase;
struct FAppearance;
struct FBallStep;
struct FBallTouch;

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

/** Runs a 1v1: spawns the players and ball, listens to what happens and drives the rules. */
UCLASS()
class FOOTBALLGAME_API AFootballMatch : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFootballMatch();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Starts again from 0-0. Only does anything once the match is over. */
	void Rematch();

	const FMatchRules& GetRules() const { return Rules; }
	const FStyleChain& GetStyle() const { return Style; }
	const FPowerUps& GetPowerUps() const { return PowerUps; }
	const TArray<FMatchPopup>& GetPopups() const { return Popups; }

	/** The latest power-up to be taken. Unset once it is old news. */
	const TOptional<FPowerUpNotice>& GetNotice() const { return Notice; }

	/** Puts a power-up on the pitch, for staging a moment. They also arrive on their own. */
	void DropPowerUp(EPowerUp Kind, const FVector& Location);

	/** Big centre-screen message for the current moment. Empty if there is none. */
	FText GetHeadline() const { return Headline; }
	FLinearColor GetHeadlineColour() const { return HeadlineColour; }

	AMatchBall* GetBall() const { return Ball; }
	AFootballer* GetPlayer(EFootballTeam Team) const { return Team == EFootballTeam::Home ? Home : Away; }

private:
	AFootballer* SpawnPlayer(EFootballTeam Team, const FAppearance& Look);
	void GiveToAI(AFootballer* Self, AFootballer* Rival, int32 Seed);
	void LoadSounds();

	void EnterPhase();
	void SetUpKickoff();

	/** Goes easy on somebody playing with their thumbs, and slows down while they leap into a smash. */
	void HelpThumbs();

	void TickPowerUps(double DeltaTime);
	void TakePowerUps();

	/** Passes on what the power-ups in force do, and matches the bubbles on the pitch to the ones waiting. */
	void ApplyPowerUps();
	void ShowPickups();
	void AddStyle(EFootballTeam Team, TConstArrayView<EStyleMove> Moves);
	void AddPopup(const FText& Text, const FLinearColor& Colour, const FVector& Location);
	void PlaySfx(USoundBase* Sound, double Volume = 1.0, double Pitch = 1.0) const;

	/** Runs the game at Scale speed for a moment of real time. */
	void SlowTime(double Scale, double RealSeconds);
	void ShakeCamera(double Strength) const;

	void OnBallTouched(const FBallTouch& Touch);
	void OnBallBounced(const FBallStep& Step);
	void OnNutmeg(AFootballer* Attacker, AFootballer* Victim);
	void OnBlasted(AFootballer* Attacker, AFootballer* Victim);
	void OnTrampled(AFootballer* Trampler, AFootballer* Victim);
	void OnGoal(EFootballTeam Scorer);
	void OnSuperJump(AFootballer* Player);

	UPROPERTY() TObjectPtr<AMatchBall> Ball;
	UPROPERTY() TObjectPtr<AFootballer> Home;
	UPROPERTY() TObjectPtr<AFootballer> Away;
	UPROPERTY() TArray<TObjectPtr<AFootballAIController>> Brains;
	UPROPERTY() TObjectPtr<APowerUpEffects> Effects;

	/** By the id of the power-up they show. */
	UPROPERTY() TMap<int32, TObjectPtr<APowerUpPickup>> Pickups;

	UPROPERTY() TObjectPtr<USoundBase> KickSound;
	UPROPERTY() TObjectPtr<USoundBase> PowerKickSound;
	UPROPERTY() TObjectPtr<USoundBase> BounceSound;
	UPROPERTY() TObjectPtr<USoundBase> WallSound;
	UPROPERTY() TObjectPtr<USoundBase> PostSound;
	UPROPERTY() TObjectPtr<USoundBase> StyleSound;
	UPROPERTY() TObjectPtr<USoundBase> GoalSound;
	UPROPERTY() TObjectPtr<USoundBase> WhistleSound;

	FMatchRules Rules;
	FStyleChain Style;
	FPowerUps PowerUps;
	TOptional<FPowerUpNotice> Notice;
	TArray<FMatchPopup> Popups;
	FText Headline;
	FLinearColor HeadlineColour = FLinearColor::White;

	/** Both sides played by the AI, for watching and for testing. Open the map with ?game=Match?Autoplay. */
	bool bAutoplay = false;

	/** Plain football, for testing the basics. Open the map with ?game=Match?NoPowerUps. */
	bool bNoPowerUps = false;
	bool bTouch = false;
	double SlowTimeLeft = 0.0;
};
