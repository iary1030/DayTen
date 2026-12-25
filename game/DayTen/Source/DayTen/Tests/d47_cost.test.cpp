#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../FND/DataConfig/FNDDataConfigTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenD47CostTest,
	TEXT("DayTen.FND.DataConfig.D47FixedCostAndKnobs"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenD47CostTest::RunTest(const FString& Parameters)
{
	FDayTenTuning Tuning;

	// D47: every level costs exactly 100 x L(N) + 1 x L(N+1).
	const int32 Levels[] = { 0, 1, 2, 5, 35, 1000 };
	for (int32 Level : Levels)
	{
		const FNucleiUpgradeCost Cost = FDayTenMath::NucleiUpgradeCost(Level, Tuning);
		TestTrue(TEXT("D47 body cost is 100 of L(N)"), Cost.BodyCount == 100);
		TestTrue(TEXT("D47 primer cost is 1 of L(N+1)"), Cost.PrimerCount == 1);
		TestTrue(TEXT("D47 body level is N"), Cost.BodyLevel == Level);
		TestTrue(TEXT("D47 primer level is N+1"), Cost.PrimerLevel == Level + 1);
	}

	// No x10, no escalation: cost at a high level equals cost at level 0.
	const FNucleiUpgradeCost Low = FDayTenMath::NucleiUpgradeCost(0, Tuning);
	const FNucleiUpgradeCost High = FDayTenMath::NucleiUpgradeCost(1000, Tuning);
	TestTrue(TEXT("D47 cost does not escalate with level"),
		Low.BodyCount == High.BodyCount && Low.PrimerCount == High.PrimerCount);

	// Direct int64 comparison; body and primer are independent and cannot
	// substitute for each other.
	const FNucleiUpgradeCost Cost = FDayTenMath::NucleiUpgradeCost(3, Tuning);
	TestTrue(TEXT("exact cost is affordable"), FDayTenMath::CanAffordUpgrade(Cost, 100, 1));
	TestTrue(TEXT("surplus body and primer are affordable"), FDayTenMath::CanAffordUpgrade(Cost, 199, 2));
	TestTrue(TEXT("99 bodies cannot buy the upgrade"), !FDayTenMath::CanAffordUpgrade(Cost, 99, 1));
	TestTrue(TEXT("zero primer cannot buy the upgrade"), !FDayTenMath::CanAffordUpgrade(Cost, 100, 0));
	TestTrue(TEXT("extra bodies cannot replace the primer"), !FDayTenMath::CanAffordUpgrade(Cost, 100000, 0));
	TestTrue(TEXT("extra primers cannot replace the bodies"), !FDayTenMath::CanAffordUpgrade(Cost, 0, 100000));
	TestTrue(TEXT("no log-domain transformation is applied"), Cost.BodyCount == 100 && Cost.PrimerCount == 1);

	// Devour curve F(n) = 10 * 2^(n-1).
	TestTrue(TEXT("F(0) is zero"), FMath::IsNearlyEqual(FDayTenMath::DevourRequiredUnits(0, Tuning), 0.0));
	TestTrue(TEXT("F(1) is 10"), FMath::IsNearlyEqual(FDayTenMath::DevourRequiredUnits(1, Tuning), 10.0));
	TestTrue(TEXT("F(2) is 20"), FMath::IsNearlyEqual(FDayTenMath::DevourRequiredUnits(2, Tuning), 20.0));
	TestTrue(TEXT("F(5) is 160"), FMath::IsNearlyEqual(FDayTenMath::DevourRequiredUnits(5, Tuning), 160.0));
	TestTrue(TEXT("devour math guard does not overflow"),
		FMath::IsFinite(FDayTenMath::DevourRequiredUnits(1000000, Tuning)));

	// Awakening p(t): starts at 0.001%, increases, and stays under the cap.
	const double P0 = FDayTenMath::AwakeningChance(0.0, Tuning);
	const double P10 = FDayTenMath::AwakeningChance(10.0, Tuning);
	const double P1000 = FDayTenMath::AwakeningChance(1000.0, Tuning);
	TestTrue(TEXT("p(0) is the 0.001 percent baseline"), FMath::IsNearlyEqual(P0, 0.00001, 1e-9));
	TestTrue(TEXT("p(t) increases with game days"), P10 > P0);
	TestTrue(TEXT("p(t) stays at or below the cap"), P1000 <= Tuning.AwakenCapRate + 1e-9);
	TestTrue(TEXT("awaken_eval_step is 0.1 game day"),
		FMath::IsNearlyEqual(Tuning.AwakenEvalStepDays, 0.1, 1e-9));

	// Four knobs remain centrally defined and finite.
	TestTrue(TEXT("strength curve is finite at high level"),
		FMath::IsFinite(FDayTenMath::StrengthMultiplier(1000000, Tuning)));
	TestTrue(TEXT("region cap grows with recovered tier"),
		FDayTenMath::RegionLevelCap(1, Tuning) > FDayTenMath::RegionLevelCap(0, Tuning));
	TestTrue(TEXT("horde scale shrinks above reference level"),
		FDayTenMath::HordeScaleFactor(10, Tuning) < FDayTenMath::HordeScaleFactor(3, Tuning));
	TestTrue(TEXT("horde scale never drops below the floor"),
		FDayTenMath::HordeScaleFactor(1000, Tuning) >= Tuning.HordeMinScale - 1e-9);
	TestTrue(TEXT("devour contribution decays with level gap"),
		FDayTenMath::DevourContribution(1.0, 5, 1, Tuning) < FDayTenMath::DevourContribution(1.0, 1, 1, Tuning));
	TestTrue(TEXT("extreme level gap early-outs to zero"),
		FDayTenMath::DevourContribution(1.0, 1000000, 1, Tuning) == 0.0);

	// Saturation clamps engine floats without changing the design level.
	TestTrue(TEXT("finite input saturates to the limit"),
		FDayTenMath::SaturateForEngineFloat(1e30, Tuning) == Tuning.SaturationLimit);
	TestTrue(TEXT("negative input saturates symmetrically"),
		FDayTenMath::SaturateForEngineFloat(-1e30, Tuning) == -Tuning.SaturationLimit);
	TestTrue(TEXT("normal input is unchanged"),
		FMath::IsNearlyEqual(FDayTenMath::SaturateForEngineFloat(42.0, Tuning), 42.0));

	// NPC nuclei drop follows ability level; level 0 drops nothing (D30).
	TestTrue(TEXT("NPC level 3 drops L(3)"), FDayTenMath::NucleiDropLevelForNpc(3) == 3);
	TestTrue(TEXT("NPC level 0 drops nothing"), FDayTenMath::NucleiDropLevelForNpc(0) == 0);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
