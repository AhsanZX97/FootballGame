#include "Player/FootballInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

UFootballInput* UFootballInput::Create(UObject* Outer)
{
	UFootballInput* Input = NewObject<UFootballInput>(Outer);
	Input->Mapping = NewObject<UInputMappingContext>(Input, TEXT("Mapping"));

	const auto AddAction = [Input](const TCHAR* Name, EInputActionValueType Type, std::initializer_list<FKey> Keys)
	{
		UInputAction* Action = NewObject<UInputAction>(Input, Name);
		Action->ValueType = Type;
		for (const FKey& Key : Keys)
		{
			Input->Mapping->MapKey(Action, Key);
		}
		return Action;
	};

	// X is right, Y is up the pitch.
	Input->Move = AddAction(TEXT("Move"), EInputActionValueType::Axis2D, {});
	const auto AddMoveKey = [Input](const FKey& Key, bool bVertical, bool bNegative)
	{
		FEnhancedActionKeyMapping& Mapped = Input->Mapping->MapKey(Input->Move, Key);
		if (bVertical)
		{
			Mapped.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Input->Mapping));
		}
		if (bNegative)
		{
			Mapped.Modifiers.Add(NewObject<UInputModifierNegate>(Input->Mapping));
		}
	};
	AddMoveKey(EKeys::W, true, false);
	AddMoveKey(EKeys::S, true, true);
	AddMoveKey(EKeys::D, false, false);
	AddMoveKey(EKeys::A, false, true);

	const EInputActionValueType Button = EInputActionValueType::Boolean;
	Input->Strike = AddAction(TEXT("Strike"), Button, {EKeys::LeftMouseButton});
	Input->Flick = AddAction(TEXT("Flick"), Button, {EKeys::E});
	Input->Jump = AddAction(TEXT("Jump"), Button, {EKeys::SpaceBar});
	Input->Lunge = AddAction(TEXT("Lunge"), Button, {EKeys::RightMouseButton});
	Input->Sprint = AddAction(TEXT("Sprint"), Button, {EKeys::LeftControl});
	Input->CloseControl = AddAction(TEXT("CloseControl"), Button, {EKeys::LeftShift});
	Input->CycleCamera = AddAction(TEXT("CycleCamera"), Button, {EKeys::C});
	Input->ToggleHelp = AddAction(TEXT("ToggleHelp"), Button, {EKeys::H});
	Input->Rematch = AddAction(TEXT("Rematch"), Button, {EKeys::R});
	Input->ToggleTouchscreen = AddAction(TEXT("ToggleTouchscreen"), Button, {EKeys::T});
	Input->Pause = AddAction(TEXT("Pause"), Button, {EKeys::Escape, EKeys::Android_Back});
	Input->Zoom = AddAction(TEXT("Zoom"), EInputActionValueType::Axis1D, {EKeys::MouseWheelAxis});
	return Input;
}
