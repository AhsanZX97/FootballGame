#pragma once

#include "CoreMinimal.h"
#include "Core/FootballTypes.h"
#include "GameFramework/GameModeBase.h"
#include "Match/MatchRules.h"
#include "Match/StyleChain.h"
#include "FootballMatch.generated.h"

class AFootballAIController;
class AFootballer;
class AMatchBall;
class USoundBase;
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
	const TArray<FMatchPopup>& GetPopups() const { return Popups; }

	/** Big centre-screen message for the current moment. Empty if there is none. */
	FText GetHeadline() const { return Headline; }
	FLinearColor GetHeadlineColour() const { return HeadlineColour; }

	AMatchBall* GetBall() const { return Ball; }
	AFootballer* GetPlayer(EFootballTeam Team) const { return Team == EFootballTeam::Home ? Home : Away; }

private:
	AFootballer* SpawnPlayer(EFootballTeam Team);
	void GiveToAI(AFootballer* Self, AFootballer* Rival, int32 Seed);
	void LoadSounds();

	void EnterPhase();
	void SetUpKickoff();
	void AddStyle(EFootballTeam Team, TConstArrayView<EStyleMove> Moves);
	void AddPopup(const FText& Text, const FLinearColor& Colour, const FVector& Location);
	void PlaySfx(USoundBase* Sound, double Volume = 1.0, double Pitch = 1.0) const;

	/** Runs the game at Scale speed for a moment of real time. */
	void SlowTime(double Scale, double RealSeconds);

	void OnBallTouched(const FBallTouch& Touch);
	void OnBallBounced(const FBallStep& Step);
	void OnNutmeg(AFootballer* Attacker, AFootballer* Victim);
	void OnGoal(EFootballTeam Scorer);
	void OnSuperJump(AFootballer* Player);

	UPROPERTY() TObjectPtr<AMatchBall> Ball;
	UPROPERTY() TObjectPtr<AFootballer> Home;
	UPROPERTY() TObjectPtr<AFootballer> Away;
	UPROPERTY() TArray<TObjectPtr<AFootballAIController>> Brains;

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
	TArray<FMatchPopup> Popups;
	FText Headline;
	FLinearColor HeadlineColour = FLinearColor::White;

	/** Both sides played by the AI, for watching and for testing. Open the map with ?Autoplay. */
	bool bAutoplay = false;
	double SlowTimeLeft = 0.0;
};
