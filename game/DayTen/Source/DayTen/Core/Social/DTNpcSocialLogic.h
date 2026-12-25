#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "GameplayTagContainer.h"
#include "DTNpcSocialTypes.h"

/**
 * Pure CORE-Social decision logic (04 GDD sections 3-4, ADR-003 decisions 1-5).
 * All randomness enters through named FRandomStream references owned by
 * FND-Clock (npc.decision / npc.pool); no local RNG, no real-time delta,
 * no IF-6 writes, no new IF.
 */
namespace DTNpcSocialLogic
{
	// ---- Agent pool / sparse relations / lazy memory (Story 3.1) -----------

	uint32 StableBucket(FEntityId Id, int32 BucketCount);
	int32 MemoryCapacity(const FDayTenTuning& Tuning);
	int32 AddAgent(FNpcSocialWorldState& State, FEntityId Id, ENpcTier Tier,
		bool bNarrativeGuard, const FDayTenTuning& Tuning);
	FNPCAgent* FindAgent(FNpcSocialWorldState& State, FEntityId Id);
	const FNPCAgent* FindAgent(const FNpcSocialWorldState& State, FEntityId Id);

	float MemoryEffectiveStrength(const FMemoryEntry& Entry, uint64 NowTick, const FDayTenTuning& Tuning);
	void AddMemory(FNPCAgent& Agent, FName Type, float BaseStrength, bool bNegative,
		uint64 NowTick, const FDayTenTuning& Tuning);
	float MemoryModifier(const FNPCAgent& Agent, uint64 NowTick, const FDayTenTuning& Tuning,
		float& OutNegativeSum, int32& OutStrongestNegativeIndex);

	void UpsertSparseRelation(FNPCAgent& Agent, FEntityId Target,
		float DeltaAffinity, float DeltaTrust, float DeltaHatred,
		bool bNegativeProtected, uint64 NowTick, const FDayTenTuning& Tuning);

	void UpdateNeeds(FNPCAgent& Agent, double DeltaDays, const FDayTenTuning& Tuning);

	// ---- Utility / six behaviours / betrayal causality (Story 3.2) ---------

	bool IsBetrayalCausal(const FNPCAgent& Agent, uint64 NowTick,
		const FDayTenTuning& Tuning, FBetrayalCause& OutCause);

	/**
	 * Scores all six behaviours. If InOutScratch is provided it must have at
	 * least MaxUtilityScratch entries (preallocated by the world state); the
	 * hot path passes it so no container grows during a decision.
	 */
	ENpcBehaviorKind EvaluateAgent(const FNPCAgent& Agent, FRandomStream& DecisionRng,
		uint64 NowTick, const FDayTenTuning& Tuning, float& OutUtility,
		float* InOutScratch = nullptr);

	/** Fixed-step 32-bucket stagger + Tier A/B/C cadence (ADR-003 decision 3). */
	void QueueDecisionsForSlice(FNpcSocialWorldState& State, const FGameTimeSlice& Slice,
		FRandomStream& DecisionRng, const FDayTenTuning& Tuning);

	/** Dual gate: 2 real seconds (tick equivalent) + 8 per frame (ADR-003 decision 4). */
	bool TryImmediateReeval(FNpcSocialWorldState& State, int32 AgentIndex,
		const FGameTimeSlice& Slice, FRandomStream& DecisionRng, const FDayTenTuning& Tuning);

	/** Single apply phase: writes agent state, betrayal log and ability pushes. */
	int32 ApplyPending(FNpcSocialWorldState& State, const FDayTenTuning& Tuning);

	/** Builds all eight IF-5 field groups while preserving the existing attack.alert. */
	FIF5NpcSocialState BuildIf5Snapshot(const FNPCAgent& Agent,
		const FAttackAlert& PreservedAlert, uint64 NowTick, const FDayTenTuning& Tuning);
	FIF5NpcSocialState BuildIf5Snapshot(const FNpcSocialWorldState& State, int32 AgentIndex,
		const FAttackAlert& PreservedAlert, uint64 NowTick, const FDayTenTuning& Tuning);

	// ---- D38 single ability / comedy pool (Story 3.4) ----------------------

	bool CanAwakenAtTick(uint64 NowTick);
	bool AwakenNpc(FNPCAgent& Agent, FRandomStream& PoolRng, uint64 NowTick,
		const FDayTenTuning& Tuning, FNpcAwakenedPush& OutPush);
	bool TryUpgradeNpcAbility(FNPCAgent& Agent, uint64 NowTick,
		const FDayTenTuning& Tuning, FNpcAwakenedPush& OutPush);

	namespace DTNpcComedyPool
	{
		const TArray<FComedyAbilityDef>& Definitions();
		bool IsComedy(FGameplayTag AbilityId);
		bool IsPlayerAllowed(FGameplayTag AbilityId);
		bool IsNpcPoolAbility(FGameplayTag AbilityId);
		const FComedyAbilityDef* Find(FGameplayTag AbilityId);
		/** Clamped to the comedy cap; comedy never scales into a combat god-power. */
		double EffectiveMagnitude(FGameplayTag AbilityId, int32 Level);
		/** Combat utility contribution of comedy is always zero (D34/D38). */
		double CombatContribution(FGameplayTag AbilityId, int32 Level);
	}
}
