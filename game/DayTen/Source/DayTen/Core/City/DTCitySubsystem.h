#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../FND/Clock/FNDClockSubsystem.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../Disaster/DTDisasterOverlay.h"
#include "DTCityLogic.h"
#include "DTCitySubsystem.generated.h"

class UFNDDataConfigSubsystem;
class UDTDisasterSubsystem;

/**
 * Logical module CORE-City: sole producer of IF-3 (07 GDD section 5).
 * Consumes the disaster overlay, IF-1 Assault and explicit NPC break-in damage
 * into a per-source structure integrity model; never writes IF-3 fields directly.
 */
UCLASS()
class DAYTEN_API UDTCitySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FCityState& GetCityState() const { return City; }
	const FIF3CityState& GetLastSnapshot() const { return LastPublished; }

	/** Explicit damage hook (CORE-Social NPC break-in); publishes on change. */
	void ApplyDamage(ECityDamageSource Source, float Amount);
	void Repair(float Amount);
	bool SetSiteRebuildProgress(FName SiteId, float Progress);

private:
	void HandleTimeSlice(const FGameTimeSlice& Slice);
	void HandleOverlayChanged(const FDisasterOverlayState& Overlay);
	void HandleIF1Changed(const FIF1HordeState& Horde);
	void PublishIfChanged();
	const FDayTenTuning& Tuning() const;

	FDelegateHandle TimeSliceHandle;
	FDelegateHandle OverlayHandle;
	FDelegateHandle IF1Handle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	TWeakObjectPtr<UFNDDataConfigSubsystem> Config;
	TWeakObjectPtr<UDTDisasterSubsystem> Disaster;

	FCityState City;
	FIF3CityState LastPublished;
	FIF1HordeState LastIF1;
	FDisasterOverlayState LastOverlay;
};
