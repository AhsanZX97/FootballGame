#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FootballInput.generated.h"

class UInputAction;
class UInputMappingContext;

/** The default keyboard and mouse layout, built in code so it needs no input assets. */
UCLASS()
class FOOTBALLGAME_API UFootballInput : public UObject
{
	GENERATED_BODY()

public:
	static UFootballInput* Create(UObject* Outer);

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;

	UPROPERTY() TObjectPtr<UInputAction> Move;
	UPROPERTY() TObjectPtr<UInputAction> Strike;
	UPROPERTY() TObjectPtr<UInputAction> Skill;
	UPROPERTY() TObjectPtr<UInputAction> Jump;
	UPROPERTY() TObjectPtr<UInputAction> Lunge;
	UPROPERTY() TObjectPtr<UInputAction> Sprint;
	UPROPERTY() TObjectPtr<UInputAction> CloseControl;
	UPROPERTY() TObjectPtr<UInputAction> CycleCamera;
	UPROPERTY() TObjectPtr<UInputAction> Zoom;
	UPROPERTY() TObjectPtr<UInputAction> ToggleHelp;
	UPROPERTY() TObjectPtr<UInputAction> Rematch;
	UPROPERTY() TObjectPtr<UInputAction> ToggleTouchscreen;
	UPROPERTY() TObjectPtr<UInputAction> Pause;
};
