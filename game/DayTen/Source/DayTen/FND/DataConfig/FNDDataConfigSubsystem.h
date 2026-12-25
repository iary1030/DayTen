#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FNDDataConfigTypes.h"
#include "FNDDataConfigSubsystem.generated.h"

/**
 * FND-DataConfig: briefly exposes the single tuning set to all systems.
 * The long-term carrier is a UPrimaryDataAsset (architecture section 3.1);
 * this subsystem keeps consumers on one access point in the meantime.
 */
UCLASS()
class DAYTEN_API UFNDDataConfigSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FDayTenTuning& GetTuning() const { return Tuning; }

	double DevourRequiredUnits(int32 Level) const;
	double AwakeningChance(double GameDays) const;
	double AwakenEvalStepDays() const { return Tuning.AwakenEvalStepDays; }

	/** D47: always 100 x L(N) + 1 x L(N+1), independent of level. */
	FNucleiUpgradeCost GetNucleiUpgradeCost(int32 CurrentLevel) const;
	bool CanAffordUpgrade(int32 CurrentLevel, int64 OwnBody, int64 OwnPrimer) const;

	double StrengthMultiplier(int32 Level) const;
	double SaturateForEngineFloat(double Value) const;
	int32 RegionLevelCap(int32 RecoveredTier) const;
	double HordeScaleFactor(int32 MaxLevel) const;
	double DevourContribution(double Base, int32 AttackerLevel, int32 TargetLevel) const;
	int32 NucleiDropLevelForNpc(int32 NpcAbilityLevel) const;

private:
	FDayTenTuning Tuning;
};
