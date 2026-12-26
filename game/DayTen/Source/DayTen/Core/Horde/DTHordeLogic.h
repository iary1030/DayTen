#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "../../FND/Contracts/FNDContractsTypes.h"
#include "../../FND/DataConfig/FNDDataConfigTypes.h"

/**
 * Pure CORE-Horde logic (05 GDD sections 3.1-3.4, 5).
 * No UObject, no World, no IF-5 access. IF-1 is the sole group-direction
 * interface and stays strictly independent from IF-5 attack.alert.
 */
struct FHordeState
{
	EHordePhase Phase = EHordePhase::Calm;
	int32 HordeIndex = 0;            // 1,2,3... (IF-1.DayIndex)
	int32 NextHordeDay = 0;          // next horde game day (IF-1.NextDay), seeded from Tuning
	int32 LockedHordeIndex = 0;      // azimuth/intensity locked for this horde
	bool bHasLock = false;
	float AzimuthDeg = 0.0f;         // [0,360), locked at Warning
	EHordeIntensity Intensity = EHordeIntensity::Weak;
	bool bActive = false;
};

namespace DTHordeLogic
{
	bool IsHordeDay(int32 DayIndex, const FDayTenTuning& Tuning);
	int32 HordeIndexForDay(int32 DayIndex, const FDayTenTuning& Tuning);
	int32 NextHordeDayAfter(int32 DayIndex, const FDayTenTuning& Tuning);

	/** HORDE_SIZE = BASE_SIZE * HordeScaleFactor(maxLevel), floored at 1. */
	int32 HordeSizeForMaxLevel(int32 MaxEnemyLevel, const FDayTenTuning& Tuning);

	/**
	 * Intensity thresholds on HordeScaleFactor (engineering defaults, Slice D
	 * calibration): scale < 0.60 -> Weak, < 0.85 -> Medium, else Strong.
	 * Higher enemy levels reduce the scale factor, so pressure shifts from
	 * "many weak" to "fewer strong" rather than stacking both.
	 */
	EHordeIntensity IntensityForMaxLevel(int32 MaxEnemyLevel, const FDayTenTuning& Tuning);

	/**
	 * Advances the phase machine from a clock slice. Azimuth and intensity are
	 * drawn from CompositionRng exactly once per horde index (never per tick),
	 * so identical seeds + tick orders produce identical directions.
	 */
	void Advance(FHordeState& State, const FGameTimeSlice& Slice,
		int32 MaxEnemyLevel, FRandomStream& CompositionRng,
		const FDayTenTuning& Tuning, FIF1HordeState& OutSnapshot);

	/** Builds the pure IF-1 snapshot from the current state. */
	FIF1HordeState BuildSnapshot(const FHordeState& State);
}
