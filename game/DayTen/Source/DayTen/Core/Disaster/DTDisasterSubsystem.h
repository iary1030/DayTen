#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../FND/Clock/FNDClockSubsystem.h"
#include "DTDisasterPhase.h"
#include "DTDisasterSubsystem.generated.h"

class UFNDContractsSubsystem;

/**
 * Logical module CORE-Disaster: the sole producer of IF-2.
 * Subscribes to FND-Clock time slices and publishes an IF-2 snapshot after
 * every slice. No day/timer is accumulated here; the pure phase helper only
 * maps a clock slice to a disaster type (06 GDD section 3.1 / 5).
 * Phase switch is O(1): one enum lookup plus one 6-field struct copy, which
 * stays well inside the 33 ms single-frame budget for a disaster switch.
 */
UCLASS()
class DAYTEN_API UDTDisasterSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Last published snapshot, for UI/debug read-back. Consumers should use IF-2. */
	const FIF2DisasterState& GetLastSnapshot() const { return LastSnapshot; }

	/**
	 * Environment temperature is supplied by CORE-Survival (the real owner).
	 * CORE-Disaster does not simulate temperature; it only mirrors the value
	 * into IF-2.env.temp so the HUD has a single read point.
	 */
	void SetEnvironmentTemperature(float InTemp) { ExternalEnvTemp = InTemp; }

	/** Pure snapshot builder, exposed so tests need no world. */
	static FIF2DisasterState BuildSnapshot(const FGameTimeSlice& Slice, float EnvTemp);

private:
	void HandleTimeSlice(const FGameTimeSlice& Slice);
	void PublishFromSlice(const FGameTimeSlice& Slice);

	FDelegateHandle TimeSliceHandle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	FIF2DisasterState LastSnapshot;
	float ExternalEnvTemp = 0.0f;
};
