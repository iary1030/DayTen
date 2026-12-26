#pragma once

#include "CoreMinimal.h"
#include "../../FND/Contracts/FNDContractsTypes.h"
#include "../../FND/DataConfig/FNDDataConfigTypes.h"

/**
 * Pure CORE-Endgame victory predicate (08 GDD sections 3.1/4).
 * Double condition prevents a "100% display but a site not recovered" mismatch.
 * Produces no IF snapshot.
 */
namespace DTEndgameLogic
{
	inline bool IsVictory(const FIF3CityState& City, const FDayTenTuning& Tuning)
	{
		const int32 SiteCount = FMath::Max(1, Tuning.CitySiteCount);
		return City.RebuildRate >= 1.0 - Tuning.CityVictoryEpsilon &&
			City.RecoveredSites >= SiteCount;
	}
}
