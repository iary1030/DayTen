#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Math/RandomStream.h"

#include "../Core/Growth/DTGrowthLogic.h"
#include "../Core/Growth/DTGrowthTypes.h"
#include "../FND/Clock/FNDClockState.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenGrowthAwakeningPushTest,
	TEXT("DayTen.Core.Growth.AwakeningPushAndPools"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	bool IsComedyTag(FGameplayTag Tag)
	{
		return Tag.ToString().StartsWith(TEXT("Ability.Comedy."));
	}
}

bool FDayTenGrowthAwakeningPushTest::RunTest(const FString& Parameters)
{
	using namespace DTGrowthLogic;

	// ---- 1. Zombie / Mutant pools are separate, valid, no comedy --------
	const TArray<FGameplayTag>& ZombiePool = DTGrowthAwakenPools::ZombiePool();
	const TArray<FGameplayTag>& MutantPool = DTGrowthAwakenPools::MutantPool();
	const TArray<FGameplayTag>& AllTags = DTGrowthAwakenPools::AllPoolTags();
	TestTrue(TEXT("both enemy awakening pools are non-empty"),
		ZombiePool.Num() > 0 && MutantPool.Num() > 0);
	TestTrue(TEXT("AllPoolTags is the exact disjoint union"),
		AllTags.Num() == ZombiePool.Num() + MutantPool.Num() &&
		!ZombiePool.Contains(MutantPool[0]) &&
		!MutantPool.Contains(ZombiePool[0]));
	for (const FGameplayTag& Tag : AllTags)
	{
		TestTrue(TEXT("awakening ability tag is registered and valid"), Tag.IsValid());
		TestTrue(TEXT("no comedy ability may enter enemy awakening pools"), !IsComedyTag(Tag));
		TestTrue(TEXT("IsEnemyAwakenAbility recognizes only pool tags"),
			DTGrowthAwakenPools::IsEnemyAwakenAbility(Tag));
	}
	TestTrue(TEXT("PoolFor maps by family with no cross-pool leakage"),
		DTGrowthAwakenPools::PoolFor(EGrowthEntityKind::Zombie) == ZombiePool &&
		DTGrowthAwakenPools::PoolFor(EGrowthEntityKind::Mutant) == MutantPool);
	TestTrue(TEXT("comedy and NPC tags are rejected"),
		!DTGrowthAwakenPools::IsEnemyAwakenAbility(
			FGameplayTag::RequestGameplayTag(TEXT("Ability.Comedy.StickyNote"))) &&
		!DTGrowthAwakenPools::IsEnemyAwakenAbility(
			FGameplayTag::RequestGameplayTag(TEXT("Ability.Npc.Barricade"))));

	// ---- 2. Forced awakening: 4-field IF-6 push + guaranteed drop -----
	FDevourState State;
	const int32 ZIdx = AddAgent(State, FEntityId(201), EGrowthEntityKind::Zombie, 3);
	const int32 MIdx = AddAgent(State, FEntityId(202), EGrowthEntityKind::Mutant, 5);
	State.Agents[ZIdx].DevourProgress = 0.25;
	State.Agents[MIdx].DevourProgress = 0.75;
	State.Reserve(2);

	FRandomStream Rng(123456);
	TArray<FAwakenOutcome> Out;
	FDayTenTuning Always;
	Always.AwakenBaseRate = 1.0;
	Always.AwakenCapRate = 1.0;
	const uint64 Day35Tick = 35ULL * FDayTenClockConstants::TicksPerGameDay;
	EvaluateAwakeningStep(State, Day35Tick, 0.0, Rng, Always, Out);

	TestTrue(TEXT("one awakening outcome per enemy"), Out.Num() == 2);
	TestTrue(TEXT("IF-6 enemy.awakened[] push count matches"),
		State.PendingAwakenedPushes.Num() == 2);
	for (int32 i = 0; i < Out.Num(); ++i)
	{
		const FAwakenOutcome& Event = Out[i];
		const FEnemyAwakened& Push = State.PendingAwakenedPushes[i];
		const bool bIsZombie = Event.EntityId == FEntityId(201);
		const FName ExpectedKind = bIsZombie ? FName(TEXT("zombie")) : FName(TEXT("mutant"));
		const int32 ExpectedLevel = bIsZombie ? 3 : 5;

		TestTrue(TEXT("outcome kind is the IF-6 family name"), Event.Kind == ExpectedKind);
		TestTrue(TEXT("push carries the 4 IF-6 fields entityId/kind/rate/abilityId"),
			Push.EntityId == Event.EntityId && Push.Kind == ExpectedKind &&
			FMath::IsNearlyEqual(Push.Rate, Event.Rate, 1e-12) &&
			Push.AbilityId == Event.AbilityId);
		TestTrue(TEXT("ability comes from the matching family pool only"),
			(bIsZombie ? ZombiePool : MutantPool).Contains(Event.AbilityId));
		TestTrue(TEXT("guaranteed nucleus drop level equals current enemy level"),
			Event.GuaranteedNucleusLevel == ExpectedLevel);
		TestTrue(TEXT("awakening does not jump level and preserves the F(n) curve"),
			State.Agents[bIsZombie ? ZIdx : MIdx].Level == ExpectedLevel);
		TestTrue(TEXT("awakening does not alter devour progress"),
			FMath::IsNearlyEqual(State.Agents[bIsZombie ? ZIdx : MIdx].DevourProgress,
				bIsZombie ? 0.25 : 0.75, 1e-9));
		TestTrue(TEXT("awakening does not push enemy.level[]"),
			State.PendingLevelPushes.Num() == 0);
	}

	// ---- 3. Rate is the p(t) value at the awakening step ---------------
	TestTrue(TEXT("outcome rate is the analytic p(t) at day 35"),
		FMath::IsNearlyEqual(Out[0].Rate,
			FDayTenMath::AwakeningChance(35.0, Always), 1e-12));

	return true;
}

#endif // WITH_AUTOMATION_WORKER
