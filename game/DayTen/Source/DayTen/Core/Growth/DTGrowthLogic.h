#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "DTGrowthTypes.h"

/**
 * Pure CORE-Growth logic (03 GDD sections 3.1-3.5, 7).
 * Reuses FDayTenMath for the 10x2^(n-1) curve, decay^(delta) contribution,
 * strength multiplier and p(t) awakening rate. No World, no IF writes;
 * randomness enters only via the FND-Clock named stream (growth.awaken).
 */
namespace DTGrowthLogic
{
	int32 AddAgent(FDevourState& State, FEntityId Id, EGrowthEntityKind Kind,
		int32 InitialLevel = 0);
	FDevourAgent* FindAgent(FDevourState& State, FEntityId Id);
	const FDevourAgent* FindAgent(const FDevourState& State, FEntityId Id);

	/** D21/D29: Zombie and Mutant use actual level; Human and critter use 0. */
	int32 EffectiveTargetLevel(EGrowthEntityKind Kind, int32 ActualLevel);

	/**
	 * Single ordering-safe devour transaction:
	 *   1) existence / devourer eligibility
	 *   2) R-1 player claim protection (highest priority)
	 *   3) first-come ownership dedup
	 *   4) effective target level -> FDayTenMath::DevourContribution
	 *   5) while-loop level-up with threshold deduction
	 *   6) push FEnemyLevel when level changed (drained by the subsystem)
	 */
	EDevourResult TryDevour(FDevourState& State, FEntityId AttackerId, FEntityId TargetId,
		const FDevourContext& Ctx, FDevourOutcome& Out);

	/** D30: level 0 drops nothing; level N >= 1 drops L(N). */
	int32 DropNucleusLevelForTarget(int32 TargetLevel);

	/**
	 * Story 4.1b: fixed-step awakening p(t) (03 GDD section 3.5, ADR-001).
	 * Steps of Tuning.AwakenEvalStepDays are evaluated in strict ascending order
	 * so any frame slicing yields the same RNG draw sequence. Returns newly
	 * awakened events in Out; pushes FEnemyAwakened into PendingAwakenedPushes.
	 */
	void EvaluateAwakeningStep(FDevourState& State, uint64 NowTick, double GameDays,
		FRandomStream& AwakenRng, const FDayTenTuning& Tuning,
		TArray<FAwakenOutcome>& Out);

	/** Separate attack-oriented pools; no comedy ability may enter either. */
	namespace DTGrowthAwakenPools
	{
		const TArray<FGameplayTag>& ZombiePool();
		const TArray<FGameplayTag>& MutantPool();
		const TArray<FGameplayTag>& PoolFor(EGrowthEntityKind Kind);
		const TArray<FGameplayTag>& AllPoolTags();
		bool IsEnemyAwakenAbility(FGameplayTag AbilityId);
	}
}
