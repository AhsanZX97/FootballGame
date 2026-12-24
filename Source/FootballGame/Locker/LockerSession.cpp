#include "Locker/LockerSession.h"

void FLockerSession::Change(TFunctionRef<void(FAppearance&)> Edit, FName Tag)
{
	constexpr int32 LongestMemory = 100;

	FAppearance Changed = Look;
	Edit(Changed);
	Changed.Tidy();
	if (Changed == Look)
	{
		return;
	}
	if (Tag.IsNone() || Tag != LastTag)
	{
		Past.Add(Look);
		if (Past.Num() > LongestMemory)
		{
			Past.RemoveAt(0);
		}
	}
	LastTag = Tag;
	Future.Reset();
	Look = Changed;
	++Revision;
}

void FLockerSession::Undo()
{
	Step(Past, Future);
}

void FLockerSession::Redo()
{
	Step(Future, Past);
}

void FLockerSession::Step(TArray<FAppearance>& From, TArray<FAppearance>& To)
{
	if (From.IsEmpty())
	{
		return;
	}
	To.Add(Look);
	Look = From.Pop();
	LastTag = NAME_None;
	++Revision;
}
