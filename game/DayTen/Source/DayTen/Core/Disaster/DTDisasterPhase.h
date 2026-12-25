#pragma once

#include "CoreMinimal.h"
#include "../../FND/Contracts/FNDContractsTypes.h"

/**
 * Pure 34-day disaster phase logic (06 GDD section 3.1).
 * Day 0 stockpile; heat 1-10; respite 11-12; flood 13-22; respite 23-24;
 * ice 25-34; day 35 and after: zombie apocalypse (disaster ends, clock.t continues).
 * No timing is accumulated here: the day index and phase come from FND-Clock.
 */
struct FDTDisasterPhaseState
{
	static constexpr int32 StockpileDay = 0;
	static constexpr int32 HeatEndDay = 10;
	static constexpr int32 Respite1EndDay = 12;
	static constexpr int32 FloodEndDay = 22;
	static constexpr int32 Respite2EndDay = 24;
	static constexpr int32 IceEndDay = 34;
	static constexpr int32 ZombieApocalypseStartDay = 35;
	static constexpr int32 DisasterCycleDays = 34;

	static EDisasterType TypeForDay(int32 DayIndex);
	static float RemainingDays(int32 DayIndex, float DayPhase);
	static bool IsRespite(EDisasterType Type);

	/** Build IF-2 purely from a clock slice; no world or timer required. */
	static FIF2DisasterState MakeSnapshot(const FGameTimeSlice& Slice);
};
