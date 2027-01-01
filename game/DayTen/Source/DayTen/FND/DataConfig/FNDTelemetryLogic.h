#pragma once

#include "CoreMinimal.h"
#include "FNDDataConfigTypes.h"

/**
 * One sampled point of a four-knob curve.
 * RawValue is the formula value from FDayTenTuning before engine-safety clamping;
 * ClampedValue is the value actually handed to gameplay after saturation/range clamping.
 */
struct FKnobSaturationSample
{
	FName Knob = NAME_None;
	int32 Level = 0;
	double RawValue = 0.0;
	double ClampedValue = 0.0;
	bool bClamped = false;
	bool bFinite = false;
};

/**
 * Deterministic telemetry report for the four frozen knobs (ADR-005).
 * MaxObservedValue is the maximum ClampedValue observed across all samples.
 */
struct FKnobSaturationReport
{
	TArray<FKnobSaturationSample> Samples;
	int32 ClampCount = 0;
	int32 NonFiniteCount = 0;
	int32 MonotonicityViolations = 0;
	double MaxObservedValue = 0.0;
};

/** Pure logic telemetry; no UObject, no World, no side effects, no file I/O. */
namespace FNDTelemetryLogic
{
	FKnobSaturationReport EvaluateFourKnobs(const FDayTenTuning& Tuning);

	/** Compact one-line statistics string for later HUD/log consumption. */
	FString Summarize(const FKnobSaturationReport& Report);
}
