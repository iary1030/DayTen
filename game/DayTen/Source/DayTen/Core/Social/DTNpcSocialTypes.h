#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "../../FND/Contracts/FNDContractsTypes.h"
#include "../../FND/DataConfig/FNDDataConfigTypes.h"

/**
 * Pure C++ data model for CORE-Social (ADR-003 decisions 1-5).
 * No UObject, no World, no per-frame allocation in decision paths.
 * IF-5 remains the sole social interface; these are internal agent records.
 */

namespace DTNpcSocialConstants
{
	static constexpr int32 MaxMemoryEntries = 16;
	static constexpr int32 MaxBetrayalLogEntries = 256;
	static constexpr int32 MaxUtilityScratch = 6;
	static constexpr int32 MaxPendingApplyPerSlice = 64;
	static constexpr double InactiveUtility = -1000.0;

	inline const FName& MemoryDamage()
	{
		static const FName Name(TEXT("Damage"));
		return Name;
	}
	inline const FName& MemoryHelp()
	{
		static const FName Name(TEXT("Help"));
		return Name;
	}
	inline const FName& MemoryLoot()
	{
		static const FName Name(TEXT("Loot"));
		return Name;
	}
	inline const FName& MemoryBetrayal()
	{
		static const FName Name(TEXT("Betrayal"));
		return Name;
	}
	inline const FName& IntentMelee()
	{
		static const FName Name(TEXT("厮杀"));
		return Name;
	}
	inline const FName& IntentBreak()
	{
		static const FName Name(TEXT("破房"));
		return Name;
	}
	inline const FName& IntentScavenge()
	{
		static const FName Name(TEXT("外出找物资"));
		return Name;
	}
	inline const FName& IntentAlly()
	{
		static const FName Name(TEXT("结盟"));
		return Name;
	}
	inline const FName& IntentBetray()
	{
		static const FName Name(TEXT("背叛"));
		return Name;
	}
	inline const FName& IntentAttackPlayer()
	{
		static const FName Name(TEXT("攻击玩家"));
		return Name;
	}
}

enum class ENpcTier : uint8 { A, B, C };

/** Six 04 GDD section 3.2 behaviours; mapped onto IF-5 existing fields. */
enum class ENpcBehaviorKind : uint8
{
	Melee = 0,
	BreakInto = 1,
	Scavenge = 2,
	Ally = 3,
	Betray = 4,
	AttackPlayer = 5
};

/** One bounded memory record; strength decays lazily on read (ADR-003 decision 1). */
struct FMemoryEntry
{
	FName Type = NAME_None;
	float BaseStrength = 0.0f;
	uint64 Timestamp = 0;
	bool bNegative = false;
};

/** Sparse adjacency entry; unlisted pairs are neutral (O(N*K), not O(N^2)). */
struct FSparseRelation
{
	FEntityId Target;
	float Affinity = 0.0f;
	float Trust = 0.0f;
	float Hatred = 0.0f;
	bool bNegativeProtected = false; // damage/betrayal edges survive K eviction
	uint64 LastTouchTick = 0;
};

/** Structured, auditable cause for one betrayal (04 GDD section 7.2). */
struct FBetrayalCause
{
	FEntityId NpcId;
	FName MemoryType = NAME_None;
	float MemoryStrength = 0.0f;
	float Hatred = 0.0f;
	uint64 Tick = 0;
	int32 MemoryIndex = -1;
};

/** One preallocated agent record (no UObject per NPC). */
struct FNPCAgent
{
	FEntityId Id;
	FNpcNeed Needs;
	FRelationVec PlayerRelation;
	ERelationState RelationState = ERelationState::Neutral;
	EBehaviorState BehaviorState = EBehaviorState::Fighting;
	EHealthTier HealthTier = EHealthTier::Healthy;

	FMemoryEntry Memory[DTNpcSocialConstants::MaxMemoryEntries];
	int32 MemoryHead = 0;
	int32 MemoryCount = 0;

	TArray<FSparseRelation> Relations;

	uint64 LastDecisionTick = 0;
	bool bHasDecided = false;
	int32 Bucket = 0;
	ENpcTier Tier = ENpcTier::B;
	bool bNarrativeGuard = false;
	bool bAlive = true;
	FName Intent = NAME_None;
	float UtilityScore = 0.0f;

	// ADR-003 decision 4: dual-gate immediate reevaluation state.
	uint64 LastImmediateReevalTick = 0;
	bool bHasImmediateReeval = false;

	// D38: one awakened ability per NPC, upgrade-only, never a second kind.
	FGameplayTag AwakenedAbility;
	int32 AwakenedLevel = 0;
	uint64 LastAbilityUpgradeTick = 0;
};

/** Decision result queued for the single apply phase (ADR-003 decision 5). */
struct FNpcDecisionResult
{
	int32 AgentIndex = INDEX_NONE;
	FEntityId NpcId;
	ENpcBehaviorKind Behavior = ENpcBehaviorKind::Scavenge;
	EBehaviorState NewBehaviorState = EBehaviorState::Looting;
	ERelationState NewRelationState = ERelationState::Neutral;
	EHealthTier NewHealthTier = EHealthTier::Healthy;
	FName NewIntent = NAME_None;
	float UtilityScore = 0.0f;
	uint64 Tick = 0;
	bool bHasBetrayal = false;
	FBetrayalCause BetrayalCause;
};

/** Awakening / upgrade push payload for IF-6 (ADR-002 decision 5, push-only). */
struct FNpcAwakenedPush
{
	FEntityId NpcId;
	FGameplayTag AbilityId;
	int32 Level = 0;
};

/** Preallocated hub owned by UDTNPCSocialSubsystem. */
struct FNpcSocialWorldState
{
	TArray<FNPCAgent> Agents;
	TMap<uint64, int32> IndexById;
	TArray<FNpcDecisionResult> PendingApply;
	TArray<float> UtilityScratch;
	TArray<FBetrayalCause> BetrayalLog;
	TArray<FNpcAwakenedPush> PendingAbilityPushes;
	uint64 CurrentTick = 0;
	int32 ImmediateReevalFrameCount = 0;
	int32 LastProcessedSlot = -1;
	uint64 LastProcessedEpoch = 0;
	bool bHasStartedScheduling = false;
};

/** One comedy ability definition (D24 / D38 / slice-plan comedy authority). */
struct FComedyAbilityDef
{
	FGameplayTag Id;
	FName Name = NAME_None;
	double BaseMagnitude = 0.0;
	double PerLevelMagnitude = 0.0;
	double MaxMagnitude = 0.0;
};
