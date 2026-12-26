#pragma once

#include "CoreMinimal.h"
#include "../../FND/Contracts/FNDContractsTypes.h"
#include "../../FND/DataConfig/FNDDataConfigTypes.h"

/**
 * Pure CORE-City logic (07 GDD sections 3.2-3.3/4/5; 08 GDD section 3.1).
 * S0-S3 are state transitions, NOT level upgrades: no nucleus cost, no level
 * digits/borders. Site IDs are fictional (SITE_00..SITE_05, ADR-004).
 */
enum class ECityDamageSource : uint8
{
	Flood,        // from the disaster Data Layer overlay
	HordeAssault, // from IF-1 Assault
	NpcBreakIn    // explicit ApplyDamage call from CORE-Social
};

struct FSiteRecord
{
	FEntityId SiteId = FEntityId(); // same type as frozen IF-3 FSiteState::SiteId
	FName SiteName = NAME_None;     // readable fictional label SITE_00..SITE_05
	ESiteTier Tier = ESiteTier::S0;
	float RebuildProgress = 0.0f; // [0,1]
};

struct FCityState
{
	TArray<FSiteRecord> Sites;
	float StructureIntegrity = 0.0f; // initialized by InitCity
	bool bDestroyed = false;
	float DamageByFlood = 0.0f;
	float DamageByHorde = 0.0f;
	float DamageByNpc = 0.0f;
};

namespace DTCityLogic
{
	void InitCity(FCityState& State, const FDayTenTuning& Tuning);

	/** REC_tier[] = 0/30/60/100%; state transition, never a level upgrade. */
	ESiteTier TierForProgress(float Progress, const FDayTenTuning& Tuning);
	bool SetSiteRebuildProgress(FCityState& State, FName SiteId, float Progress,
		const FDayTenTuning& Tuning);

	/** Per-source integrity reduction; zero clamps to destroyed. */
	void ApplyDamage(FCityState& State, ECityDamageSource Source, float Amount,
		const FDayTenTuning& Tuning);
	void Repair(FCityState& State, float Amount, const FDayTenTuning& Tuning);

	int32 CountRecoveredSites(const FCityState& State);
	float RebuildRate(const FCityState& State);
	int32 LevelCapRegion(const FCityState& State, const FDayTenTuning& Tuning);

	FIF3CityState BuildSnapshot(const FCityState& State, const FDayTenTuning& Tuning);
	bool SameSnapshot(const FIF3CityState& A, const FIF3CityState& B);
}
