#pragma once

#include "CoreMinimal.h"
#include "Core/JustFootballSettings.h"
#include "GameFramework/Actor.h"
#include "Match/Scenery.h"
#include "Match/VenueLook.h"
#include "FootballArena.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UTextureCube;

/**
 * The cage, and wherever it is: pitch, boards, walls, goals and everything around them. It starts on the rooftop at the
 * size for a 1v1. Show moves it somewhere else, changing the lights in the map to suit, and makes room for more players.
 */
UCLASS()
class FOOTBALLGAME_API AFootballArena : public AActor
{
	GENERATED_BODY()

public:
	AFootballArena();

	void Show(EVenue NewVenue, const FArenaTuning& NewArena);
	EVenue GetVenue() const { return Venue; }
	const FArenaTuning& GetArena() const { return Arena; }

	virtual void Tick(float DeltaTime) override;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	UInstancedStaticMeshComponent* AddGroup(const TCHAR* Name);
	UBoxComponent* AddBlocker(const TCHAR* Name);

	void Build();
	void BuildPitch();
	void BuildCage(const FVenueLook& Look);
	void BuildFence();
	void BuildGoals();
	void BuildCity();
	void BuildSurroundings();
	UInstancedStaticMeshComponent* AddModel(const FString& Mesh, float Glow, float Roughness);

	/** Changes the sun, the sky and the haze, or puts them back as they are in the map. */
	void LightUp();
	FVenueLight ReadLight() const;

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> LightGrass;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DarkGrass;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Lines;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> CentreCircle;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Boards;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rails;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> GlassWalls;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Fence;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> HomeGoal;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> AwayGoal;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Nets;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rooftops;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> TallRooftops;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SkyBall;

	/** What stands around the pitch, one for each kind of thing. */
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Models;

	/** One for each line of traffic, in the same order. */
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Movers;
	TArray<FTraffic> Traffic;
	double TrafficTime = 0.0;

	UPROPERTY() TObjectPtr<UTextureCube> PhoneSky;

	/** Floor, then the four walls. These stop players; the ball does its own collision. */
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Blockers;

	EVenue Venue = EVenue::Rooftop;
	FArenaTuning Arena;

	/** The lights as they are in the map, from before they were first changed. */
	TOptional<FVenueLight> MapLight;
};
