#pragma once

#include "CoreMinimal.h"

/**
 * FND-DataConfig: one home for every tunable number (ADR-005 decision 7).
 * Values are GDD suggested initial values, not final balance decisions.
 * No gameplay system may duplicate these literals.
 */
struct FDayTenTuning
{
	// Devour growth: F(n) = 10 * 2^(n-1) (03 GDD section 3.2).
	double DevourBase = 10.0;
	double DevourMultiplier = 2.0;
	double DevourDecay = 0.5;                 // knob 4: contribution decay

	// Awakening p(t) = P_BASE + (P_CAP - P_BASE) * (1 - e^(-k*t)).
	double AwakenBaseRate = 0.00001;          // 0.001% at t=0 (concept literal)
	double AwakenCapRate = 0.01;              // 1%
	double AwakenGrowthK = 0.05;              // per game day
	double AwakenEvalStepDays = 0.1;          // W-1: fixed-step Bernoulli

	// D47: fixed cost, no x10, no offset, no log domain, no substitution.
	int64 NucleiBodyCost = 100;               // 100 x L(N)
	int64 NucleiPrimerCost = 1;               // 1 x L(N+1)

	// Knob 1: strength curve attr(n) = attr0 * (1 + a*n^b).
	double StrengthAttr0 = 1.0;
	double StrengthA = 0.15;
	double StrengthB = 0.8;

	// Knob 2: region level cap = L_base + k_recovered * tier.
	int32 RegionBaseCap = 6;
	int32 RegionBonusPerTier = 2;

	// Knob 3: horde scale = clamp(1 - c*max(0, maxLevel - L_ref), min, 1).
	int32 HordeBaseSize = 30;
	double HordeScaleC = 0.08;
	int32 HordeRefLevel = 3;
	double HordeMinScale = 0.3;

	// R-2 raid boundaries (02 GDD section 4) - consumed in Slice B/C.
	double NpcRaidRate = 0.30;
	double NpcRaidCooldownDays = 3.0;
	double NpcRaidCapFraction = 0.50;
	bool bProtectBeforeFirstAbility = true;

	int64 NucleiSoftCapPerStack = 99999;      // 02 GDD section 7 suggestion
	double SaturationLimit = 1e9;             // ADR-005, Slice D calibration
	int32 MathGuardMaxExponent = 60;          // double-domain guard, NOT a design level cap
};

/** D47 cost is two independent stacks; the primer can never offset the body. */
struct FNucleiUpgradeCost
{
	int32 BodyLevel = 0;
	int64 BodyCount = 0;
	int32 PrimerLevel = 0;
	int64 PrimerCount = 0;
};

/** Pure numeric helpers. All design numbers come from FDayTenTuning. */
namespace FDayTenMath
{
	double DevourRequiredUnits(int32 Level, const FDayTenTuning& Tuning);
	double AwakeningChance(double GameDays, const FDayTenTuning& Tuning);

	FNucleiUpgradeCost NucleiUpgradeCost(int32 CurrentLevel, const FDayTenTuning& Tuning);
	bool CanAffordUpgrade(const FNucleiUpgradeCost& Cost, int64 OwnBody, int64 OwnPrimer);

	double StrengthMultiplier(int32 Level, const FDayTenTuning& Tuning);
	double SaturateForEngineFloat(double Value, const FDayTenTuning& Tuning);

	int32 RegionLevelCap(int32 RecoveredTier, const FDayTenTuning& Tuning);
	double HordeScaleFactor(int32 MaxLevel, const FDayTenTuning& Tuning);
	double DevourContribution(double Base, int32 AttackerLevel, int32 TargetLevel, const FDayTenTuning& Tuning);

	/** NPC drops L(N); level 0 drops nothing (D30). */
	int32 NucleiDropLevelForNpc(int32 NpcAbilityLevel);
}
