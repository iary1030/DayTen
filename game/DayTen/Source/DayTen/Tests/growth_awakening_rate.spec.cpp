#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Math/RandomStream.h"

#include "../Core/Growth/DTGrowthLogic.h"
#include "../Core/Growth/DTGrowthTypes.h"
#include "../FND/Clock/FNDClockState.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenGrowthAwakeningRateTest,
	TEXT("DayTen.Core.Growth.AwakeningRateAndFixedStep"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	constexpr uint64 GrowthAwakenStepTicks = 21600ULL; // 0.1 game day at 216000 ticks/day

	FDevourState MakeAwakenState()
	{
		FDevourState State;
		DTGrowthLogic::AddAgent(State, FEntityId(101), EGrowthEntityKind::Zombie, 0);
		DTGrowthLogic::AddAgent(State, FEntityId(102), EGrowthEntityKind::Zombie, 1);
		DTGrowthLogic::AddAgent(State, FEntityId(103), EGrowthEntityKind::Mutant, 2);
		DTGrowthLogic::AddAgent(State, FEntityId(104), EGrowthEntityKind::Human, 3);
		DTGrowthLogic::AddAgent(State, FEntityId(105), EGrowthEntityKind::NonMutantCritter, 0);
		State.Reserve(5);
		return State;
	}

	bool SameOutcomes(const TArray<FAwakenOutcome>& A, const TArray<FAwakenOutcome>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 i = 0; i < A.Num(); ++i)
		{
			if (A[i].EntityId != B[i].EntityId || A[i].Tick != B[i].Tick ||
				A[i].AbilityId != B[i].AbilityId ||
				!FMath::IsNearlyEqual(A[i].Rate, B[i].Rate, 1e-12))
			{
				return false;
			}
		}
		return true;
	}
}

bool FDayTenGrowthAwakeningRateTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;
	const uint64 TicksPerDay = FDayTenClockConstants::TicksPerGameDay;
	const uint64 Day35Tick = 35ULL * TicksPerDay;

	// ---- 1. p(t) = 0.001% + (1% - 0.001%) * (1 - e^(-0.05t)) ------------
	TestTrue(TEXT("p(0) is the 0.001% concept literal"),
		FMath::IsNearlyEqual(FDayTenMath::AwakeningChance(0.0, Tuning), 0.00001, 1e-12));
	TestTrue(TEXT("p(t) is monotonically increasing and capped at 1%"),
		FDayTenMath::AwakeningChance(0.0, Tuning) < FDayTenMath::AwakeningChance(10.0, Tuning) &&
		FDayTenMath::AwakeningChance(10.0, Tuning) < FDayTenMath::AwakeningChance(50.0, Tuning) &&
		FDayTenMath::AwakeningChance(100.0, Tuning) < FDayTenMath::AwakeningChance(500.0, Tuning) &&
		FMath::IsNearlyEqual(FDayTenMath::AwakeningChance(10000.0, Tuning), Tuning.AwakenCapRate, 1e-9));
	TestTrue(TEXT("p(35) matches the analytic curve"),
		FMath::IsNearlyEqual(FDayTenMath::AwakeningChance(35.0, Tuning),
			Tuning.AwakenBaseRate + (Tuning.AwakenCapRate - Tuning.AwakenBaseRate) *
			(1.0 - FMath::Exp(-Tuning.AwakenGrowthK * 35.0)), 1e-9));

	// ---- 2. Fixed step is 0.1 game day (21600 ticks) --------------------
	TestTrue(TEXT("AwakenEvalStepDays maps to 21600 fixed ticks"),
		FMath::RoundToInt64(Tuning.AwakenEvalStepDays * static_cast<double>(TicksPerDay)) == 21600);

	// ---- 3. Disaster period (before day 35): zero awakenings ------------
	{
		FDevourState State = MakeAwakenState();
		FRandomStream Rng(20261225);
		TArray<FAwakenOutcome> Out;
		for (uint64 Step = 0; Step < 350; ++Step)
		{
			DTGrowthLogic::EvaluateAwakeningStep(
				State, Step * GrowthAwakenStepTicks, 0.0, Rng, Tuning, Out);
		}
		TestTrue(TEXT("no enemy awakens during the 34-day disaster period"),
			Out.Num() == 0 && State.PendingAwakenedPushes.Num() == 0);
		TestTrue(TEXT("step bookkeeping still advances before day 35"),
			State.bHasAwakenEvaluated && State.LastAwakenEvalTick == 349ULL * GrowthAwakenStepTicks);
	}

	// ---- 4. Frame slicing invariance: 50-step vs 1-step calls -----------
	{
		FDevourState Coarse = MakeAwakenState();
		FDevourState Fine = MakeAwakenState();
		FRandomStream RngCoarse(4242);
		FRandomStream RngFine(4242);
		TArray<FAwakenOutcome> OutCoarse;
		TArray<FAwakenOutcome> OutFine;
		const uint64 MaxStep = 600ULL; // 60 game days, 25 days post-apocalypse

		for (uint64 Step = 50; Step <= MaxStep; Step += 50)
		{
			DTGrowthLogic::EvaluateAwakeningStep(
				Coarse, Step * GrowthAwakenStepTicks, 0.0, RngCoarse, Tuning, OutCoarse);
		}
		for (uint64 Step = 1; Step <= MaxStep; ++Step)
		{
			DTGrowthLogic::EvaluateAwakeningStep(
				Fine, Step * GrowthAwakenStepTicks, 0.0, RngFine, Tuning, OutFine);
		}
		TestTrue(TEXT("coarse and fine frame slicing produce identical awaken events"),
			SameOutcomes(OutCoarse, OutFine) &&
			Coarse.PendingAwakenedPushes.Num() == Fine.PendingAwakenedPushes.Num());
		TestTrue(TEXT("same RNG stream is not consumed before day 35"),
			RngCoarse.GetCurrentSeed() == RngFine.GetCurrentSeed());
	}

	// ---- 5. Eligibility: only surviving zombies and mutants -------------
	{
		FDevourState State = MakeAwakenState();
		FRandomStream Rng(777);
		TArray<FAwakenOutcome> Out;
		FDayTenTuning Always;
		Always.AwakenBaseRate = 1.0;
		Always.AwakenCapRate = 1.0;
		State.Agents[2].bConsumed = true; // mutant 103 consumed
		DTGrowthLogic::EvaluateAwakeningStep(
			State, Day35Tick, 0.0, Rng, Always, Out);
		TestTrue(TEXT("only the two surviving Zombie/Mutant entities awaken"),
			Out.Num() == 2 &&
			Out[0].EntityId == FEntityId(101) && Out[1].EntityId == FEntityId(102));
		for (const FAwakenOutcome& Event : Out)
		{
			TestTrue(TEXT("awakening tick lands on the fixed step boundary"),
				Event.Tick % GrowthAwakenStepTicks == 0 && Event.Tick >= Day35Tick);
		}
		TestTrue(TEXT("humans and non-mutant critters never awaken"),
			!State.Agents[3].bAwakened && !State.Agents[4].bAwakened);
		TestTrue(TEXT("consumed enemies never awaken"), !State.Agents[2].bAwakened);
	}

	// ---- 6. One awakening per enemy (no double awakening) ---------------
	{
		FDevourState State = MakeAwakenState();
		FRandomStream Rng(999);
		TArray<FAwakenOutcome> Out;
		FDayTenTuning Always;
		Always.AwakenBaseRate = 1.0;
		Always.AwakenCapRate = 1.0;
		const uint64 Step350 = 350ULL * GrowthAwakenStepTicks;
		const uint64 Step351 = 351ULL * GrowthAwakenStepTicks;
		DTGrowthLogic::EvaluateAwakeningStep(State, Step350, 0.0, Rng, Always, Out);
		const int32 FirstCount = Out.Num();
		DTGrowthLogic::EvaluateAwakeningStep(State, Step351, 0.0, Rng, Always, Out);
		TestTrue(TEXT("every surviving zombie and mutant awakens with rate=1"),
			FirstCount == 3 && State.Agents[0].bAwakened &&
			State.Agents[1].bAwakened && State.Agents[2].bAwakened);
		TestTrue(TEXT("already-awakened enemies never re-awaken"),
			Out.Num() == FirstCount && State.PendingAwakenedPushes.Num() == FirstCount);
	}

	return true;
}

#endif // WITH_AUTOMATION_WORKER
