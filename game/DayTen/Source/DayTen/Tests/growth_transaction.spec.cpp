#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Growth/DTGrowthLogic.h"
#include "../Core/Growth/DTGrowthTypes.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenGrowthTransactionTest,
	TEXT("DayTen.Core.Growth.DevourTransactionAndIf6Push"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	FDevourOutcome RunDevour(FDevourState& State, FEntityId AttackerId, FEntityId TargetId,
		const FEntityClaimRegistry* Claims = nullptr)
	{
		FDevourContext Ctx;
		Ctx.Claims = Claims;
		FDevourOutcome Out;
		DTGrowthLogic::TryDevour(State, AttackerId, TargetId, Ctx, Out);
		return Out;
	}

	int32 AddPair(FDevourState& State, FEntityId AttackerId, FEntityId TargetId,
		EGrowthEntityKind AttackerKind, EGrowthEntityKind TargetKind,
		int32 AttackerLevel, int32 TargetLevel)
	{
		const int32 AttackerIdx = DTGrowthLogic::AddAgent(State, AttackerId, AttackerKind, AttackerLevel);
		DTGrowthLogic::AddAgent(State, TargetId, TargetKind, TargetLevel);
		return AttackerIdx;
	}
}

bool FDayTenGrowthTransactionTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;

	// ---- 1. R-1: player touch-lock makes the target immune ---------------
	{
		FDevourState State;
		FEntityClaimRegistry Claims;
		const int32 AttackerIdx = AddPair(State, FEntityId(1), FEntityId(2),
			EGrowthEntityKind::Zombie, EGrowthEntityKind::NonMutantCritter, 3, 0);
		TestTrue(TEXT("player claim acquired"), Claims.TryClaimForPlayer(FEntityId(2)));
		const FDevourOutcome Out = RunDevour(State, FEntityId(1), FEntityId(2), &Claims);
		TestTrue(TEXT("R-1 rejects devour of a player-claimed target"),
			Out.Result == EDevourResult::PlayerProtected);
		TestTrue(TEXT("protected target is not consumed"),
			!State.Agents[1].bConsumed && State.Agents[1].ConsumedBy == FEntityId());
		TestTrue(TEXT("protected devour grants no progress, level or drop"),
			State.Agents[AttackerIdx].DevourProgress == 0.0 &&
			Out.AppliedContribution == 0.0 && Out.DroppedNucleusLevel == 0 &&
			State.PendingLevelPushes.Num() == 0);
	}

	// ---- 2. Unclaimed human / non-mutant critter counts as level 0 -------
	{
		FDevourState State;
		FEntityClaimRegistry Claims; // no player claim
		const int32 ZombieIdx = AddPair(State, FEntityId(10), FEntityId(11),
			EGrowthEntityKind::Zombie, EGrowthEntityKind::NonMutantCritter, 3, 0);
		const FDevourOutcome CritterOut = RunDevour(State, FEntityId(10), FEntityId(11), &Claims);
		TestTrue(TEXT("unclaimed critter is devoured at effective level 0"),
			CritterOut.Result == EDevourResult::Success &&
			CritterOut.TargetLevelForCurve == 0 &&
			FMath::IsNearlyEqual(CritterOut.AppliedContribution, 0.125, 1e-9) &&
			State.Agents[ZombieIdx].bConsumed == false && State.Agents[1].bConsumed);

		const int32 MutantIdx = AddPair(State, FEntityId(20), FEntityId(21),
			EGrowthEntityKind::Mutant, EGrowthEntityKind::Human, 2, 7);
		const FDevourOutcome HumanOut = RunDevour(State, FEntityId(20), FEntityId(21), &Claims);
		TestTrue(TEXT("human target counts as level 0 regardless of any level field"),
			HumanOut.Result == EDevourResult::Success &&
			HumanOut.TargetLevelForCurve == 0 &&
			FMath::IsNearlyEqual(HumanOut.AppliedContribution, 0.25, 1e-9));
		TestTrue(TEXT("ownership records the consuming attacker"),
			State.Agents[3].ConsumedBy == FEntityId(20));
	}

	// ---- 3. Same-kind cannibalism and cross-family symmetry (D29) --------
	{
		FDevourState State;
		AddPair(State, FEntityId(31), FEntityId(32),
			EGrowthEntityKind::Zombie, EGrowthEntityKind::Zombie, 2, 2);
		AddPair(State, FEntityId(33), FEntityId(34),
			EGrowthEntityKind::Mutant, EGrowthEntityKind::Mutant, 2, 2);
		AddPair(State, FEntityId(35), FEntityId(36),
			EGrowthEntityKind::Zombie, EGrowthEntityKind::Mutant, 2, 2);
		AddPair(State, FEntityId(37), FEntityId(38),
			EGrowthEntityKind::Mutant, EGrowthEntityKind::Zombie, 2, 2);
		const FDevourOutcome Zz = RunDevour(State, FEntityId(31), FEntityId(32));
		const FDevourOutcome Mm = RunDevour(State, FEntityId(33), FEntityId(34));
		const FDevourOutcome Zm = RunDevour(State, FEntityId(35), FEntityId(36));
		const FDevourOutcome Mz = RunDevour(State, FEntityId(37), FEntityId(38));
		TestTrue(TEXT("zombie cannibalism contributes 1.0"), Zz.AppliedContribution == 1.0);
		TestTrue(TEXT("mutant cannibalism contributes 1.0"), Mm.AppliedContribution == 1.0);
		TestTrue(TEXT("zombie devouring mutant contributes 1.0"), Zm.AppliedContribution == 1.0);
		TestTrue(TEXT("mutant devouring zombie contributes 1.0"), Mz.AppliedContribution == 1.0);
		TestTrue(TEXT("two families are symmetric in the devour relation"),
			Zz.TargetLevelForCurve == Zm.TargetLevelForCurve &&
			Mm.TargetLevelForCurve == Mz.TargetLevelForCurve);
	}

	// ---- 4. First-come ownership dedup prevents double counting ----------
	{
		FDevourState State;
		const int32 FirstIdx = AddPair(State, FEntityId(41), FEntityId(43),
			EGrowthEntityKind::Zombie, EGrowthEntityKind::Zombie, 0, 3);
		DTGrowthLogic::AddAgent(State, FEntityId(42), EGrowthEntityKind::Mutant, 0);
		const FDevourOutcome First = RunDevour(State, FEntityId(41), FEntityId(43));
		const double ProgressAfterFirst = State.Agents[FirstIdx].DevourProgress;
		const FDevourOutcome Second = RunDevour(State, FEntityId(42), FEntityId(43));
		TestTrue(TEXT("first attacker consumes the target"),
			First.Result == EDevourResult::Success && State.Agents[1].bConsumed &&
			State.Agents[1].ConsumedBy == FEntityId(41));
		TestTrue(TEXT("second attacker is rejected as AlreadyConsumed"),
			Second.Result == EDevourResult::AlreadyConsumed &&
			Second.AppliedContribution == 0.0 && Second.DroppedNucleusLevel == 0);
		TestTrue(TEXT("second attempt adds no progress or level push"),
			FMath::IsNearlyEqual(State.Agents[FirstIdx].DevourProgress,
				ProgressAfterFirst, 1e-9) &&
			State.PendingLevelPushes.Num() == 0);
	}

	// ---- 5. D30: level 0 drops nothing; level N >= 1 drops L(N) ----------
	{
		FDevourState State;
		AddPair(State, FEntityId(51), FEntityId(52),
			EGrowthEntityKind::Zombie, EGrowthEntityKind::Zombie, 5, 0);
		AddPair(State, FEntityId(53), FEntityId(54),
			EGrowthEntityKind::Mutant, EGrowthEntityKind::Mutant, 5, 3);
		const FDevourOutcome Zero = RunDevour(State, FEntityId(51), FEntityId(52));
		const FDevourOutcome LevelThree = RunDevour(State, FEntityId(53), FEntityId(54));
		TestTrue(TEXT("level-0 target drops no nucleus"), Zero.DroppedNucleusLevel == 0);
		TestTrue(TEXT("level-3 target drops L(3) for SYS-02"),
			LevelThree.DroppedNucleusLevel == 3);
		TestTrue(TEXT("drop level comes from the consumed target, not the attacker"),
			Zero.NewLevel == 5 && LevelThree.NewLevel == 5);
	}

	// ---- 6. Invalid entities and extreme-gap NoProgress ------------------
	{
		FDevourState State;
		const int32 HumanIdx = DTGrowthLogic::AddAgent(
			State, FEntityId(61), EGrowthEntityKind::Human, 5);
		DTGrowthLogic::AddAgent(State, FEntityId(62), EGrowthEntityKind::Zombie, 0);
		DTGrowthLogic::AddAgent(State, FEntityId(63), EGrowthEntityKind::Zombie, 0);
		TestTrue(TEXT("human cannot be a devour attacker"),
			RunDevour(State, FEntityId(61), FEntityId(62)).Result == EDevourResult::InvalidEntity);
		TestTrue(TEXT("missing target is InvalidEntity"),
			RunDevour(State, FEntityId(62), FEntityId(9999)).Result == EDevourResult::InvalidEntity);
		TestTrue(TEXT("self-devour is InvalidEntity"),
			RunDevour(State, FEntityId(62), FEntityId(62)).Result == EDevourResult::InvalidEntity);

		State.Agents[HumanIdx].bConsumed = true; // consumed entity is dead
		TestTrue(TEXT("already-consumed entity cannot devour"),
			RunDevour(State, FEntityId(61), FEntityId(62)).Result == EDevourResult::InvalidEntity);

		const int32 HighIdx = DTGrowthLogic::AddAgent(
			State, FEntityId(70), EGrowthEntityKind::Zombie,
			Tuning.MathGuardMaxExponent);
		const FDevourOutcome NoProg = RunDevour(State, FEntityId(70), FEntityId(63));
		TestTrue(TEXT("extreme level gap yields NoProgress and zero contribution"),
			NoProg.Result == EDevourResult::NoProgress &&
			NoProg.AppliedContribution == 0.0 && !NoProg.bLeveledUp);
		TestTrue(TEXT("zero-progress devour still claims ownership"),
			State.Agents[2].bConsumed && State.Agents[2].ConsumedBy == FEntityId(70) &&
			State.Agents[HighIdx].DevourProgress == 0.0);
	}

	// ---- 7. IF-6 push-only field alignment (FEnemyLevel) -----------------
	{
		FDevourState State;
		AddPair(State, FEntityId(81), FEntityId(82),
			EGrowthEntityKind::Zombie, EGrowthEntityKind::Zombie, 0, 10);
		// 10 same-level units -> level 1; push carries IF-6 enemy.level[] shape.
		FDevourOutcome Last;
		for (int32 i = 0; i < 10; ++i)
		{
			const FEntityId TargetId(static_cast<uint64>(1000 + i));
			DTGrowthLogic::AddAgent(State, TargetId, EGrowthEntityKind::Zombie, 0);
			Last = RunDevour(State, FEntityId(81), TargetId);
		}
		TestTrue(TEXT("10 level-0 units reach level 1"),
			Last.bLeveledUp && Last.NewLevel == 1 && Last.LevelsGained == 1);
		TestTrue(TEXT("IF-6 push payload aligns with FEnemyLevel{entityId,kind,level}"),
			State.PendingLevelPushes.Num() == 1 &&
			State.PendingLevelPushes[0].EntityId == FEntityId(81) &&
			State.PendingLevelPushes[0].Kind == FName(TEXT("zombie")) &&
			State.PendingLevelPushes[0].Level == 1);
		TestTrue(TEXT("IF-6 still has a single producer (no IF-7)"),
			IFExpectedProducer(EIFKind::IF6_AbilityNuclei) == FName(TEXT("CORE-AbilityNuclei")) &&
			static_cast<uint8>(EIFKind::IF6_AbilityNuclei) == 5);
	}

	return true;
}

#endif // WITH_AUTOMATION_WORKER
