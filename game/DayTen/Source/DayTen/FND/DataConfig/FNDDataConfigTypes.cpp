#include "FNDDataConfigTypes.h"

double FDayTenMath::DevourRequiredUnits(int32 Level, const FDayTenTuning& Tuning)
{
	if (Level <= 0)
	{
		return 0.0;
	}

	// Math guard only: exponential input is clamped so double stays finite.
	// D33 still has no design level cap.
	const int32 SafeLevel = FMath::Min(Level, Tuning.MathGuardMaxExponent);
	return Tuning.DevourBase * FMath::Pow(Tuning.DevourMultiplier, static_cast<double>(SafeLevel - 1));
}

double FDayTenMath::AwakeningChance(double GameDays, const FDayTenTuning& Tuning)
{
	const double T = FMath::Max(0.0, GameDays);
	const double Grown = 1.0 - FMath::Exp(-Tuning.AwakenGrowthK * T);
	const double Chance = Tuning.AwakenBaseRate + (Tuning.AwakenCapRate - Tuning.AwakenBaseRate) * Grown;
	return FMath::Clamp(Chance, Tuning.AwakenBaseRate, Tuning.AwakenCapRate);
}

FNucleiUpgradeCost FDayTenMath::NucleiUpgradeCost(int32 CurrentLevel, const FDayTenTuning& Tuning)
{
	FNucleiUpgradeCost Cost;
	Cost.BodyLevel = CurrentLevel;
	Cost.BodyCount = Tuning.NucleiBodyCost;
	Cost.PrimerLevel = CurrentLevel + 1;
	Cost.PrimerCount = Tuning.NucleiPrimerCost;
	return Cost;
}

bool FDayTenMath::CanAffordUpgrade(const FNucleiUpgradeCost& Cost, int64 OwnBody, int64 OwnPrimer)
{
	// D47: two independent int64 comparisons. No x10, no log10 domain,
	// no substitution of a primer for 100 bodies (or vice versa).
	return OwnBody >= Cost.BodyCount && OwnPrimer >= Cost.PrimerCount;
}

double FDayTenMath::StrengthMultiplier(int32 Level, const FDayTenTuning& Tuning)
{
	const double N = FMath::Max(0.0, static_cast<double>(Level));
	const double Raw = Tuning.StrengthAttr0 * (1.0 + Tuning.StrengthA * FMath::Pow(N, Tuning.StrengthB));
	return SaturateForEngineFloat(Raw, Tuning);
}

double FDayTenMath::SaturateForEngineFloat(double Value, const FDayTenTuning& Tuning)
{
	if (!FMath::IsFinite(Value))
	{
		return Value > 0.0 ? Tuning.SaturationLimit : -Tuning.SaturationLimit;
	}
	return FMath::Clamp(Value, -Tuning.SaturationLimit, Tuning.SaturationLimit);
}

int32 FDayTenMath::RegionLevelCap(int32 RecoveredTier, const FDayTenTuning& Tuning)
{
	const int32 Tier = FMath::Max(0, RecoveredTier);
	return Tuning.RegionBaseCap + Tuning.RegionBonusPerTier * Tier;
}

double FDayTenMath::HordeScaleFactor(int32 MaxLevel, const FDayTenTuning& Tuning)
{
	const int32 Excess = FMath::Max(0, MaxLevel - Tuning.HordeRefLevel);
	const double Scaled = 1.0 - Tuning.HordeScaleC * static_cast<double>(Excess);
	return FMath::Clamp(Scaled, Tuning.HordeMinScale, 1.0);
}

double FDayTenMath::DevourContribution(double Base, int32 AttackerLevel, int32 TargetLevel, const FDayTenTuning& Tuning)
{
	const int32 Delta = FMath::Max(0, AttackerLevel - TargetLevel);
	if (Delta >= Tuning.MathGuardMaxExponent)
	{
		// Extreme gap: contribution tends to zero, early out before Pow.
		return 0.0;
	}
	return Base * FMath::Pow(Tuning.DevourDecay, static_cast<double>(Delta));
}

int32 FDayTenMath::NucleiDropLevelForNpc(int32 NpcAbilityLevel)
{
	return NpcAbilityLevel > 0 ? NpcAbilityLevel : 0;
}
