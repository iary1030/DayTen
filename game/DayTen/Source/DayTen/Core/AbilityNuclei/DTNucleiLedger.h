#pragma once

#include "CoreMinimal.h"
#include "../../FND/Contracts/FNDContractsTypes.h"
#include "../../FND/DataConfig/FNDDataConfigTypes.h"

/**
 * Pure CORE-AbilityNuclei transaction logic (ADR-002 / ADR-005).
 * No UObject and no World: inventory, unlock/upgrade and the four-boundary
 * R-2 raid are exercised directly by unit tests. GAS is not involved here;
 * it only executes abilities and never owns currency or transactions.
 */

namespace DNucleiDefaults
{
	// Frozen view default: FIF6View::AbilitySlotsMax = 3.
	constexpr int32 MaxAbilitySlots = 3;

	// 02 GDD section 4 suggested U_unlock = 8 x L1 + 1 x L2. Centralised here
	// as the single home in this module; migrate to FND-DataConfig when a
	// knob addition to that file is authorised. Not a D47 upgrade cost.
	constexpr int32 UnlockBodyLevel = 1;
	constexpr int64 UnlockBodyCount = 8;
	constexpr int32 UnlockPrimerLevel = 2;
	constexpr int64 UnlockPrimerCount = 1;
}

/** Transaction outcome; each rejected R-2 boundary has its own code. */
enum class ENucleiTxResult : uint8
{
	Success,
	InvalidInput,
	AbilitySlotFull,
	AlreadyUnlocked,
	AbilityNotFound,
	ProtectedWindow,
	RaidCooldown,
	RaidCapExceeded,
	InsufficientStock
};

/**
 * Source descriptor carried by OnNucleiRaided. CORE-Social maps it into the
 * existing IF-5 attack.alert in Slice C; this batch never writes IF-5 and
 * never creates an IF-7.
 */
struct FNucleiRaidSource
{
	FEntityId NpcId;
	FName SceneType = NAME_None;
	float AzimuthDeg = 0.0f;
	uint64 Timestamp = 0; // FND-Clock GameTick
};

/** One atomic R-2 transfer. */
struct FNucleiTransfer
{
	int32 L = 0;
	int64 Count = 0;
};

/** All raid inputs. Knobs themselves come from FDayTenTuning, never here. */
struct FRaidContext
{
	FEntityId NpcId;
	FName SceneType = NAME_None;
	float AzimuthDeg = 0.0f;
	int32 StockLevel = 0;   // L column to take from locked[]
	int64 Need = 0;         // current upgrade shortfall
	int64 Requested = 0;    // requested transfer count
	uint64 NowTick = 0;
};

/**
 * The single truth source for player-owned IF-6 data. Arrays are keyed by
 * searching on L / EntityId, never indexed by level value (ADR-005 decision 1).
 */
struct FNucleiLedgerState
{
	TArray<FAbilityProgress> Abilities;
	TArray<FNucleusStack> ByLevel;
	TArray<FLockedNucleusStack> Locked;
	TArray<FRaidRecord> RaidLog;
	TArray<FEnemyLevel> EnemyLevels;
	TArray<FEnemyAwakened> EnemyAwakened;
	TArray<FNpcAwakened> NpcAwakened;
	TArray<FUpgradeStage> UpgradeStages;

	uint64 LastRaidTick = 0;
	bool bHasRaided = false;

	/** Bumped only on a real state change; drives view-rebuild debouncing. */
	uint32 Revision = 0;

	static int64 StockAt(const TArray<FNucleusStack>& Columns, int32 L);
	static int64 LockedAt(const TArray<FLockedNucleusStack>& Columns, int32 L);

	/** floor(Need * NpcRaidCapFraction), with a finite/overflow guard. */
	static int64 ComputeRaidCap(int64 Need, const FDayTenTuning& Tuning);

	void AddStock(int32 L, int64 Count, const FDayTenTuning& Tuning);
	void LockStock(int32 L, int64 Count, const FDayTenTuning& Tuning);
	bool DeductStock(int32 L, int64 Count);
	bool DeductLocked(int32 L, int64 Count);

	/** D19 pure-crystal unlock; two independent int64 stacks, no substitution. */
	ENucleiTxResult Unlock(FGameplayTag AbilityId, const FDayTenTuning& Tuning, FNucleiUpgradeCost& OutCost);

	/** D47 upgrade: always 100 x L(N) + 1 x L(N+1), any N including 0 and huge N. */
	ENucleiTxResult Upgrade(FGameplayTag AbilityId, const FDayTenTuning& Tuning, FNucleiUpgradeCost& OutCost);

	/** Single-thread atomic R-2 raid: protect -> cooldown -> cap -> locked stock. */
	ENucleiTxResult RaidNuclei(const FRaidContext& Context, const FDayTenTuning& Tuning,
		FNucleiTransfer& OutTransfer, FRaidRecord& OutRecord, FNucleiRaidSource& OutSource);
};

/** Builds the read-only IF-6 composite view; SpaceLevel is NOT copied in. */
struct FNucleiViewBuilder
{
	static FIF6View Build(const FNucleiLedgerState& Ledger);
};
