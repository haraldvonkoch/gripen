// Airbases from the original game (BASES table in gripen.html). Carriers come later.
#pragma once

#include "CoreMinimal.h"

struct FGripenBase
{
	FName Id;
	const TCHAR* Name;
	double Lat;
	double Lon;
	double HeadingDeg;  // runway heading, degrees true
	double Length;      // metres
	bool bRoadBase;
};

namespace GripenBases
{
	/** All bases. */
	const TArray<FGripenBase>& All();

	/** Looks up a base by id (for example "escf" for Malmen). Returns Malmen if the id is unknown. */
	const FGripenBase& Find(FName Id);
}
