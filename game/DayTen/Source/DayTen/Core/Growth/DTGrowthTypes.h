#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "../../FND/Contracts/FNDContractsTypes.h"
#include "../../FND/DataConfig/FNDDataConfigTypes.h"
#include "../Space/DTSpaceLogic.h"

/**
 * Pure C++ data model for CORE-Growth (03 GDD sections 3.1-3.4, 7; ADR-001/005).
 * No UObject, no World, no maxLevel field (D33: levels are unbounded).
 * IF-6 enemy.level[] is push-only via UDTAbilityNucleiSubsystem; this module
 * never writes IF-6 fields or nucleus stock directly.
 */

enum class EGrowthEntityKind : uint8
{
	Zombie = 0,
	Mutant = 1,
	Human = 2,
	NonMutantCritter = 3
};

/** IF-6 FEnemyLevel.Kind uses the two hostile growth-capable families only. */
inline FName GrowthKindForIf6(EGrowthEntityKind Kind)
{
	switch (Kind)
	{
	case EGrowthEntityKind::Zombie: return FName(TEXT("zombie"));
	case EGrowthEntityKind::Mutant: return FName(TEXT("mutant"));
	default:                        return NAME_None;
	}
}

inline bool GrowthKindCanDevour(EGrowthEntityKind Kind)
{
	return Kind == EGrowthEntityKind::Zombie || Kind == EGrowthEntityKind::Mutant;
}

/** One growth-capable or devourable entity. Level is deliberately unbounded. */
struct FDevourAgent
{
	FEntityId Id;
	EGrowthEntityKind Kind = EGrowthEntityKind::Zombie;
	int32 Level = 0;
	double DevourProgress = 0.0;
	bool bConsumed = false;
	FEntityId ConsumedBy;

	// Story 4.1b: one awakening ability per enemy (D25/D31); no level jump is
	// granted here because the "跃升" magnitude is not defined by design yet.
	bool bAwakened = false;
	FGameplayTag AbilityId;
	uint64 LastLevelTick = 0;
	uint64 LastAwakenEvalTick = 0;
};

enum class EDevourResult : uint8
{
	Success,
	PlayerProtected,
	AlreadyConsumed,
	InvalidEntity,
	NoProgress
};

/** Read-only context passed into the pure transaction. */
struct FDevourContext
{
	const FEntityClaimRegistry* Claims = nullptr;
	FDayTenTuning Tuning;
};

/** Complete outcome of one devour transaction; drop goes to SYS-02 only. */
struct FDevourOutcome
{
	EDevourResult Result = EDevourResult::InvalidEntity;
	FEntityId AttackerId;
	FEntityId TargetId;
	bool bLeveledUp = false;
	int32 NewLevel = 0;
	int32 LevelsGained = 0;
	int32 DroppedNucleusLevel = 0;
	double AppliedContribution = 0.0;
	int32 TargetLevelForCurve = 0;
};

/** One awakening event; drop is consumed by SYS-02, never written to IF-6 here. */
struct FAwakenOutcome
{
	FEntityId EntityId;
	FName Kind = NAME_None;            // "zombie" / "mutant" (IF-6 kind)
	double Rate = 0.0;
	FGameplayTag AbilityId;
	int32 GuaranteedNucleusLevel = 0;
	uint64 Tick = 0;
};

/** Preallocated-lookup state owned by UDTGrowthSubsystem. */
struct FDevourState
{
	TArray<FDevourAgent> Agents;
	TMap<uint64, int32> IndexById;
	TArray<FEnemyLevel> PendingLevelPushes;
	TArray<FEnemyAwakened> PendingAwakenedPushes;
	TArray<FAwakenOutcome> AwakenOutcomesScratch;
	uint64 CurrentTick = 0;
	uint64 LastAwakenEvalTick = 0;
	bool bHasAwakenEvaluated = false;

	void Reserve(int32 ExpectedAgents)
	{
		Agents.Reserve(FMath::Max(0, ExpectedAgents));
		PendingLevelPushes.Reserve(64);
		PendingAwakenedPushes.Reserve(64);
		AwakenOutcomesScratch.Reserve(64);
	}
};
