#pragma once

#include "CoreMinimal.h"
#include "eos_common.h"

/**
 * Something Epic will answer later. Its SDK takes a plain function and a pointer: give it TEpicCall<...>::Answer and
 * a new one of these. It deletes itself once answered, which may be after whoever asked has gone, so Then should check.
 */
template <typename InfoType>
struct TEpicCall
{
	explicit TEpicCall(TFunction<void(const InfoType&)> InThen) : Then(MoveTemp(InThen)) {}

	static void EOS_CALL Answer(const InfoType* Info)
	{
		// It also reports that it is trying again.
		if (EOS_EResult_IsOperationComplete(Info->ResultCode))
		{
			const TUniquePtr<TEpicCall> Call(static_cast<TEpicCall*>(Info->ClientData));
			Call->Then(*Info);
		}
	}

	TFunction<void(const InfoType&)> Then;
};
