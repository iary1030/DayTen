#pragma once

#include "CoreMinimal.h"
#include "../../FND/Contracts/FNDContractsTypes.h"
#include "../../FND/DataConfig/FNDDataConfigTypes.h"
#include "DTDisasterPhase.h"

/**
 * Data Layer overlay for the three-disaster cycle (06 GDD sections 3.1-3.2/4,
 * ADR-004). Pure clock-driven derivation: no timers, no time accumulation.
 * One overlay instance replaces three duplicated disaster scenes.
 */
enum class EDisasterOverlay : uint8
{
	None,        // respite windows: neutral, no erosion, no temperature drift
	Stockpile,   // day 0 stockpile
	Heat,        // days 1-10
	Flood,       // days 13-22
	Ice,         // days 25-34
	Apocalypse   // day 35+; disaster cycle ended
};

struct FDisasterOverlayState
{
	EDisasterOverlay Overlay = EDisasterOverlay::None;
	float EnvTemp = 0.0f;
	int32 TemperatureDirection = 0;    // +1 heat / -1 ice / 0 respite or neutral
	float FloodErosionPerDay = 0.0f;   // E_flood, non-zero only during Flood
	float FloodErosionThisSlice = 0.0f; // E_flood * slice duration in game days
};

namespace DTDisasterOverlay
{
	EDisasterOverlay OverlayForType(EDisasterType Type);
	FDisasterOverlayState Evaluate(const FGameTimeSlice& Slice, const FDayTenTuning& Tuning);
}
