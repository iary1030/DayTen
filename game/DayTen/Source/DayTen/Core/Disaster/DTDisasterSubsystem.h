#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../FND/Clock/FNDClockSubsystem.h"
#include "DTDisasterPhase.h"
#include "DTDisasterOverlay.h"
#include "DTDisasterSubsystem.generated.h"

class UFNDContractsSubsystem;
class UFNDDataConfigSubsystem;

/** Broadcast on overlay change for CORE-City and PRES-VFX (06 GDD section 4). */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDisasterOverlayChanged, const FDisasterOverlayState&);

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
	const FDisasterOverlayState& GetOverlay() const { return CurrentOverlay; }

	/**
	 * Test/debug hook: override the overlay-derived IF-2.env.temp with a value
	 * supplied by CORE-Survival. Without this override, EnvTemp comes from the
	 * Data Layer overlay (06 GDD section 4).
	 */
	void SetEnvironmentTemperature(float InTemp)
	{
		ExternalEnvTemp = InTemp;
		bUseExternalEnvTemp = true;
	}
	void ClearEnvironmentTemperatureOverride() { bUseExternalEnvTemp = false; }

	FOnDisasterOverlayChanged OnDisasterOverlayChanged;

	/** Pure snapshot builder, exposed so tests need no world. */
	static FIF2DisasterState BuildSnapshot(const FGameTimeSlice& Slice, float EnvTemp);

private:
	void HandleTimeSlice(const FGameTimeSlice& Slice);
	void PublishFromSlice(const FGameTimeSlice& Slice);
	const FDayTenTuning& Tuning() const;
	static bool SameOverlay(const FDisasterOverlayState& A, const FDisasterOverlayState& B);

	FDelegateHandle TimeSliceHandle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	TWeakObjectPtr<UFNDDataConfigSubsystem> Config;
	FIF2DisasterState LastSnapshot;
	FDisasterOverlayState CurrentOverlay;
	float ExternalEnvTemp = 0.0f;
	bool bUseExternalEnvTemp = false;
};
