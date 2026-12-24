#pragma once

#include "CoreMinimal.h"
#include "Locker/Appearance.h"

/** One visit to the locker: the look being worked on, and the way back through every change made to it. */
class FOOTBALLGAME_API FLockerSession
{
public:
	explicit FLockerSession(const FAppearance& Saved) : Look(Saved), LastSaved(Saved) {}

	const FAppearance& Get() const { return Look; }

	/**
	 * Makes a change. Changes made one after another with the same tag undo as one, so that dragging a slider
	 * is a single step. Leave the tag out for a change that stands alone.
	 */
	void Change(TFunctionRef<void(FAppearance&)> Edit, FName Tag = NAME_None);

	/** The next change starts a new step, whatever its tag. */
	void FinishStep() { LastTag = NAME_None; }

	bool CanUndo() const { return !Past.IsEmpty(); }
	bool CanRedo() const { return !Future.IsEmpty(); }
	void Undo();
	void Redo();

	bool IsUnsaved() const { return !(Look == LastSaved); }
	void MarkSaved() { LastSaved = Look; }

	/** Goes up every time the look changes. */
	uint32 GetRevision() const { return Revision; }

private:
	void Step(TArray<FAppearance>& From, TArray<FAppearance>& To);

	FAppearance Look;
	FAppearance LastSaved;
	TArray<FAppearance> Past;
	TArray<FAppearance> Future;
	FName LastTag;
	uint32 Revision = 0;
};
