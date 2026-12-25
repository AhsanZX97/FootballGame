#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FootballArena.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UTextureCube;

/** The cage: pitch, boards, glass, goals and the rooftops around it. Rebuilt from the arena settings. */
UCLASS()
class FOOTBALLGAME_API AFootballArena : public AActor
{
	GENERATED_BODY()

public:
	AFootballArena();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	UInstancedStaticMeshComponent* AddGroup(const TCHAR* Name);
	UBoxComponent* AddBlocker(const TCHAR* Name);

	void BuildPitch();
	void BuildCage();
	void BuildGoals();
	void BuildCity();

	/** The sky light copies the real sky, which phones do not draw, so it gives them none and shadows go black. */
	void LightShadeOnPhones();

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> LightGrass;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DarkGrass;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Lines;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> CentreCircle;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Boards;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rails;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> GlassWalls;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> HomeGoal;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> AwayGoal;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Nets;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rooftops;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> TallRooftops;

	UPROPERTY() TObjectPtr<UTextureCube> PhoneSky;

	/** Floor, then the four walls. These stop players; the ball does its own collision. */
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Blockers;
};
