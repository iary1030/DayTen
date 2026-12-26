#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include <type_traits>

#include "../Core/Growth/DTGrowthLogic.h"
#include "../Core/Growth/DTGrowthTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenGrowthCurveTest,
	TEXT("DayTen.Core.Growth.DevourCurveAndDecay"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	template <typename T, typename = void>
	struct HasMaxLevelField : std::false_type {};
	template <typename T>
	struct HasMaxLevelField<T, decltype(void(T::MaxLevel))> : std::true_type {};

	// D33: no design level cap may exist as a hard field on the agent.
	static_assert(!HasMaxLevelField<FDevourAgent>::value, "D33 forbids maxLevel");

	FDevourOutcome FeedOne(FDevourState& State, FEntityId AttackerId, FEntityId TargetId,
		const FDayTenTuning& Tuning)
	{
		FDevourContext Ctx;
		Ctx.Tuning = Tuning;
		FDevourOutcome Out;
		DTGrowthLogic::TryDevour(State, AttackerId, TargetId, Ctx, Out);
		return Out;
	}
}

bool FDayTenGrowthCurveTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;

	// ---- 1. F(n) = 10 x 2^(n-1): 0->1=10 .. 5->6=320 ---------------------
	const double Expected[] = {10.0, 20.0, 40.0, 80.0, 160.0, 320.0};
	for (int32 i = 0; i < 6; ++i)
	{
		const int32 TargetLevel = i + 1;
		TestTrue(TEXT("devour curve matches 10 x 2^(n-1)"),
			FMath::IsNearlyEqual(
				FDayTenMath::DevourRequiredUnits(TargetLevel, Tuning), Expected[i], 1e-6));
	}
	TestTrue(TEXT("level 0 needs 0 units"),
		FDayTenMath::DevourRequiredUnits(0, Tuning) == 0.0);
	TestTrue(TEXT("curve continues past 6 without design cap"),
		FMath::IsNearlyEqual(FDayTenMath::DevourRequiredUnits(10, Tuning), 5120.0, 1e-3) &&
		FMath::IsNearlyEqual(FDayTenMath::DevourRequiredUnits(20, Tuning), 5242880.0, 1.0));
	TestTrue(TEXT("MathGuardMaxExponent=60 keeps the double finite only"),
		FMath::IsFinite(FDayTenMath::DevourRequiredUnits(60, Tuning)) &&
		FMath::IsNearlyEqual(FDayTenMath::DevourRequiredUnits(61, Tuning),
			FDayTenMath::DevourRequiredUnits(60, Tuning), 1e-3));

	// ---- 2. Decay^(max(0, attackerLevel - effectiveTargetLevel)) ---------
	TestTrue(TEXT("same-level devour contributes 1.0"),
		FMath::IsNearlyEqual(
			FDayTenMath::DevourContribution(1.0, 4, 4, Tuning), 1.0, 1e-9));
	TestTrue(TEXT("delta 2 contributes 0.5^2 = 0.25"),
		FMath::IsNearlyEqual(
			FDayTenMath::DevourContribution(1.0, 3, 1, Tuning), 0.25, 1e-9));
	TestTrue(TEXT("delta 5 contributes 0.5^5 = 0.03125"),
		FMath::IsNearlyEqual(
			FDayTenMath::DevourContribution(1.0, 5, 0, Tuning), 0.03125, 1e-9));
	TestTrue(TEXT("lower-level target never boosts contribution"),
		FMath::IsNearlyEqual(
			FDayTenMath::DevourContribution(1.0, 2, 5, Tuning), 1.0, 1e-9));
	TestTrue(TEXT("extreme level gap decays to zero without Pow overflow"),
		FDayTenMath::DevourContribution(1.0, Tuning.MathGuardMaxExponent, 0, Tuning) == 0.0 &&
		FDayTenMath::DevourContribution(1.0, 200, 0, Tuning) == 0.0);

	// ---- 3. Strength multiplier: sublinear growth + saturation guard ----
	const double S1 = FDayTenMath::StrengthMultiplier(1, Tuning);
	const double S5 = FDayTenMath::StrengthMultiplier(5, Tuning);
	const double S10 = FDayTenMath::StrengthMultiplier(10, Tuning);
	const double S100 = FDayTenMath::StrengthMultiplier(100, Tuning);
	TestTrue(TEXT("strength curve is monotonically increasing"),
		S1 < S5 && S5 < S10 && S10 < S100);
	TestTrue(TEXT("strength curve is sublinear at level 10"),
		S10 < 1.0 + Tuning.StrengthA * 10.0);
	TestTrue(TEXT("strength curve saturates within the engine-float guard"),
		FDayTenMath::StrengthMultiplier(1000000, Tuning) <= Tuning.SaturationLimit &&
		FMath::IsFinite(FDayTenMath::StrengthMultiplier(1000000, Tuning)));

	// ---- 4. While-loop threshold deduction can cross >1 level -----------
	{
		FDevourState State;
		const int32 AttackerIdx = DTGrowthLogic::AddAgent(
			State, FEntityId(1), EGrowthEntityKind::Zombie, 0);
		DTGrowthLogic::AddAgent(State, FEntityId(2), EGrowthEntityKind::Zombie, 0);
		State.Agents[AttackerIdx].DevourProgress = 29.0; // 10 + 20 - 1
		const FDevourOutcome Out = FeedOne(State, FEntityId(1), FEntityId(2), Tuning);
		TestTrue(TEXT("single devour crosses two thresholds via while loop"),
			Out.Result == EDevourResult::Success && Out.bLeveledUp &&
			Out.LevelsGained == 2 && Out.NewLevel == 2);
		TestTrue(TEXT("progress keeps the exact remainder"),
			FMath::IsNearlyEqual(State.Agents[AttackerIdx].DevourProgress, 0.0, 1e-6));
		TestTrue(TEXT("one FEnemyLevel push for the final level"),
			State.PendingLevelPushes.Num() == 1 &&
			State.PendingLevelPushes[0].Level == 2);
	}

	// ---- 5. High-level agents keep leveling (D33, no soft cap field) -----
	{
		FDevourState State;
		const int32 HighLevel = 25;
		const int32 AttackerIdx = DTGrowthLogic::AddAgent(
			State, FEntityId(10), EGrowthEntityKind::Mutant, HighLevel);
		DTGrowthLogic::AddAgent(State, FEntityId(11), EGrowthEntityKind::Mutant, HighLevel);
		State.Agents[AttackerIdx].DevourProgress =
			FDayTenMath::DevourRequiredUnits(HighLevel + 1, Tuning) - 1.0;
		const FDevourOutcome Out = FeedOne(State, FEntityId(10), FEntityId(11), Tuning);
		TestTrue(TEXT("level-25 mutant can still reach level 26"),
			Out.Result == EDevourResult::Success && Out.bLeveledUp &&
			Out.NewLevel == HighLevel + 1 && Out.AppliedContribution == 1.0);
		TestTrue(TEXT("push carries the mutant family and new level"),
			State.PendingLevelPushes.Num() == 1 &&
			State.PendingLevelPushes[0].Kind == FName(TEXT("mutant")) &&
			State.PendingLevelPushes[0].Level == HighLevel + 1);
	}

	return true;
}

#endif // WITH_AUTOMATION_WORKER
