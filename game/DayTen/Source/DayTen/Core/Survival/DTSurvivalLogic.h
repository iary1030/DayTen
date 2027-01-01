#pragma once

#include "DTSurvivalTypes.h"

/** Pure fixed-step survival rules. No UObject, no World, no real delta. */
namespace DTSurvivalLogic
{
	/** Initialise from the single tuning home (FDayTenTuning + survival defaults). */
	FDTSurvivalState MakeInitialState(const FDayTenTuning& Tuning,
		const FDTSurvivalTuning& SurvivalTuning);

	/** Saturating [0,1] decay driven purely by FGameTimeSlice game days. */
	double AdvanceDecay(double Value, double RatePerGameDay, double GameDays);

	/**
	 * Move the dimensionless body-temperature index toward IF-2 env.temp at the
	 * tuning rate (+/-2 units per game day), clamped to [Floor, Ceil].
	 */
	double AdvanceBodyTemperature(double Current, float EnvTemp, double GameDays,
		const FDayTenTuning& Tuning);

	/** Fixed-order lethal check: Thirst > Hunger > cold > heat > HP. */
	EDTSurvivalLethalCause CheckLethal(const FDTSurvivalState& State,
		const FDTSurvivalTuning& SurvivalTuning);

	/** Cause tag for a lethal cause (architecture section 4.1). */
	FName CauseTagFor(EDTSurvivalLethalCause Cause);

	/** Phase label and phase day from IF-2 type and IF-1 assault flag. */
	FName PhaseName(EDisasterType Type, int32 DayIndex, EHordePhase HordePhase);
	int32 PhaseStartDay(EDisasterType Type, int32 DayIndex);
}
