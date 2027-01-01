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

	// ---- NPC social simulation (04 GDD section 4 + ADR-003 decisions 1-4) ----
	// One home for every social tunable; no system may duplicate these literals.
	double NpcHungerDecayPerDay = 0.15;       // 04 GDD section 4: d_hunger
	double NpcSafetyDecayPerDay = 0.04;       // 04 GDD section 3.1: needs decay
	double NpcSupplyDecayPerDay = 0.08;
	double NpcSocialDecayPerDay = 0.02;
	double NpcAllyTrustThreshold = 0.6;       // T_ally
	double NpcBetrayHatredBase = 0.7;         // T_betray base; negative memory adds bonus
	double NpcMemoryHalfLifeDays = 60.0;      // HL_mem, lazily evaluated on read
	double NpcDecisionPeriodDays = 0.5;       // T_dec (108000 fixed ticks at 216000/day)
	double NpcUpgradeCooldownDays = 1.0;      // CD_up (D38 single-ability upgrade)
	double NpcUtilityWeightNeed = 1.0;        // w1
	double NpcUtilityWeightRelation = 1.0;    // w2
	double NpcUtilityWeightMemory = 1.2;      // w3
	double NpcUtilityWeightEnv = 0.8;         // w4
	double NpcUtilityEpsilon = 0.05;          // small random from npc.decision stream
	double NpcNoCausalBetrayalMargin = 0.25;  // betrayal requires memory_mod <= -margin

	int32 NpcSparseRelationK = 16;            // ADR-003 decision 1: sparse adjacency
	int32 NpcMemoryCapacity = 16;             // bounded ring buffer per agent
	int32 NpcBucketCount = 32;                // ADR-003 decision 3: stagger buckets
	int32 NpcTierAMax = 12;                   // ADR-003 decision 2: near/critical agents
	int32 NpcTierBMax = 40;                   // mid-field agents
	int32 NpcTierCDecisionBucketStride = 4;   // Tier C evaluates every 4th bucket

	// ADR-003 decision 4: immediate reevaluation dual gate.
	// 2.0 real seconds = 120 fixed ticks at 60 ticks/s (ADR-001), never GetDeltaSeconds.
	double NpcImmediateReevalCooldownRealSeconds = 2.0;
	int32 NpcImmediateReevalPerFrameMax = 8;

	// 04 GDD section 3.2: scavenge / melee outcomes (calibrated in Slice C).
	double NpcScavengeDeathChance = 0.05;
	double NpcScavengeInjuryChance = 0.15;
	double NpcMeleeInjuryChance = 0.20;

	// R-2 raid -> IF-5 causal trace: negative memory and relation shift.
	double NpcRaidAffinityDelta = -0.10;
	double NpcRaidTrustDelta = -0.20;
	double NpcRaidHatredDelta = 0.25;
	double NpcRaidMemoryStrength = 0.60;

	// ---- CORE-Horde (05 GDD sections 3.1-3.4, 5) --------------------------
	int32 HordeFirstDay = 35;                 // first horde at day 35
	int32 HordeIntervalDays = 10;             // P_horde: 35, 45, 55...
	double HordeWarnAheadDays = 1.0;          // WARN_AHEAD; azimuth locks here
	double HordeAssaultDays = 0.3;            // D_night night assault window
	// Intensity thresholds on enemy maxLevel (decision #2 / 05 GDD section 3.1):
	// maxLevel <= 4 -> Weak, 5..7 -> Medium, >= 8 -> Strong.
	// Decoupled from HORDE_SIZE quantity scale HordeScaleFactor.
	double HordeIntensityWeakMax = 4.0;       // maxLevel <= 4 -> Weak
	double HordeIntensityMediumMax = 7.0;     // maxLevel <= 7 -> Medium, else Strong

	// ---- CORE-Disaster overlay (06 GDD sections 3.1-3.2, 4) ---------------
	double DisasterTempBase = 38.0;           // illustrative body-temp index midpoint
	double DisasterTempRatePerDay = 2.0;      // r_temp: +/-2 units per game day
	double DisasterTempFloor = 34.0;          // T_floor clamp
	double DisasterTempCeil = 42.0;           // T_ceil clamp
	double DisasterFloodErosionPerDay = 5.0;  // E_flood: 5 integrity/game day

	// ---- CORE-City / CORE-Endgame (07 GDD sections 3.2-4, 5; 08 GDD) -----
	int32 CitySiteCount = 6;                  // SITE_00..SITE_05 (fictional)
	double CityRecoverThresholdS1 = 0.30;     // REC_tier[] = 0/30/60/100%
	double CityRecoverThresholdS2 = 0.60;
	double CityRecoverThresholdS3 = 1.00;
	double CityMaxIntegrity = 100.0;          // INT_max
	double CityHordeAssaultDamagePerDay = 10.0; // IF-1 Assault integrity drain
	double CityVictoryEpsilon = 1e-6;         // rebuildRate >= 1 - eps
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
