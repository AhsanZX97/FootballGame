#pragma once

#include "CoreMinimal.h"

/** How full the loading bar looks. Loading only reports a few steps, so this glides from one to the next and creeps on in between. Shares are 0..1. */
class FOOTBALLLOADING_API FLoadingBar
{
public:
	/** Loading is known to have got as far as Share, and will next be heard from at Next. */
	void Reach(double Share, double Next);
	void Advance(double DeltaTime);
	double GetShown() const { return Shown; }

private:
	double Reached = 0.0;
	double Limit = 0.0;
	double Shown = 0.0;
};
