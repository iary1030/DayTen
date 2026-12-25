#include "FNDDataConfigSubsystem.h"
#include "../../DayTen.h"

void UFNDDataConfigSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UFNDDataConfigSubsystem::Deinitialize()
{
	Super::Deinitialize();
}

double UFNDDataConfigSubsystem::DevourRequiredUnits(int32 Level) const
{
	return FDayTenMath::DevourRequiredUnits(Level, Tuning);
}

double UFNDDataConfigSubsystem::AwakeningChance(double GameDays) const
{
	return FDayTenMath::AwakeningChance(GameDays, Tuning);
}

FNucleiUpgradeCost UFNDDataConfigSubsystem::GetNucleiUpgradeCost(int32 CurrentLevel) const
{
	return FDayTenMath::NucleiUpgradeCost(CurrentLevel, Tuning);
}

bool UFNDDataConfigSubsystem::CanAffordUpgrade(int32 CurrentLevel, int64 OwnBody, int64 OwnPrimer) const
{
	return FDayTenMath::CanAffordUpgrade(GetNucleiUpgradeCost(CurrentLevel), OwnBody, OwnPrimer);
}

double UFNDDataConfigSubsystem::StrengthMultiplier(int32 Level) const
{
	return FDayTenMath::StrengthMultiplier(Level, Tuning);
}

double UFNDDataConfigSubsystem::SaturateForEngineFloat(double Value) const
{
	return FDayTenMath::SaturateForEngineFloat(Value, Tuning);
}

int32 UFNDDataConfigSubsystem::RegionLevelCap(int32 RecoveredTier) const
{
	return FDayTenMath::RegionLevelCap(RecoveredTier, Tuning);
}

double UFNDDataConfigSubsystem::HordeScaleFactor(int32 MaxLevel) const
{
	return FDayTenMath::HordeScaleFactor(MaxLevel, Tuning);
}

double UFNDDataConfigSubsystem::DevourContribution(double Base, int32 AttackerLevel, int32 TargetLevel) const
{
	return FDayTenMath::DevourContribution(Base, AttackerLevel, TargetLevel, Tuning);
}

int32 UFNDDataConfigSubsystem::NucleiDropLevelForNpc(int32 NpcAbilityLevel) const
{
	return FDayTenMath::NucleiDropLevelForNpc(NpcAbilityLevel);
}
