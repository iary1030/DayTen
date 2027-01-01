#pragma once

#include "CoreMinimal.h"
#include "../../FND/Contracts/FNDContractsTypes.h"
#include "../../FND/DataConfig/FNDDataConfigTypes.h"

/**
 * CORE-Survival (L1, docs/architecture/01-meta-persistence-and-survival-extension.md).
 * Sole authority for the player's survival numbers; reads IF-1..IF-6 without
 * producing any new IF. Kept free of UObject/World so fixed-step decay and the
 * fatal-funnel context can be unit-tested directly.
 */

/** Survival-only tunables (D45). Temperature base/bounds/rate live in FDayTenTuning. */
struct FDTSurvivalTuning
{
	double MaxHP = 100.0;
	double LethalTempLow = 36.0;
	double LethalTempHigh = 40.0;
	double HungerDecayPerGameDay = 0.08; // d_hunger, architecture range 0.04..0.10
	double ThirstDecayPerGameDay = 0.14; // d_thirst, architecture range 0.08..0.20
};

/** Internal death context (NOT an IF field; persisted in RunSlot on run end). */
struct FDeathContext
{
	FName CauseTag = NAME_None;
	int32 Day = 0;
	FName Phase = NAME_None;
	int32 PhaseDay = 0;
	double RelevantValue = 0.0;
	FEntityId SourceId;
	uint64 Tick = 0;
	/** Optional combat source level for E05/E06/E11; -1 when unknown (not an IF). */
	int32 SourceEnemyLevel = -1;
};

/** Mutable survival state owned exclusively by CORE-Survival. */
struct FDTSurvivalState
{
	double HP = 100.0;
	double BodyTemperatureIndex = 38.0; // dimensionless index, displayed without a unit
	double Satiation = 1.0;             // [0,1]
	double Thirst = 1.0;                // [0,1]
	bool bDead = false;
	FDeathContext Death;
};

/** Fixed priority for same-slice lethal causes (architecture section 3.2). */
enum class EDTSurvivalLethalCause : uint8
{
	None,
	Thirst,
	Hunger,
	BodyTempLow,
	BodyTempHigh,
	HP
};
