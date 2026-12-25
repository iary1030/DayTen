#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../FND/DataConfig/FNDDataConfigTypes.h"
#include "../Core/AbilityNuclei/DTNucleiLedger.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenD47LedgerTest,
	TEXT("DayTen.Core.Nuclei.D47FixedCostLedger"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenD47LedgerTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;

	// D47: cost is constant at every level, including N=0 and huge N.
	const int32 Levels[] = { 0, 1, 2, 3, 5, 10, 1000, TNumericLimits<int32>::Max() - 1 };
	for (int32 N : Levels)
	{
		const FNucleiUpgradeCost Cost = FDayTenMath::NucleiUpgradeCost(N, Tuning);
		TestTrue(TEXT("body level is N"), Cost.BodyLevel == N);
		TestTrue(TEXT("body cost is always 100"), Cost.BodyCount == 100);
		TestTrue(TEXT("primer level is N+1"), Cost.PrimerLevel == N + 1);
		TestTrue(TEXT("primer cost is always 1"), Cost.PrimerCount == 1);
	}

	// Two independent int64 stacks: neither can substitute for the other.
	const FNucleiUpgradeCost Cost = FDayTenMath::NucleiUpgradeCost(3, Tuning);
	TestTrue(TEXT("body full + no primer is rejected"),
		!FDayTenMath::CanAffordUpgrade(Cost, 100, 0));
	TestTrue(TEXT("primer present + no body is rejected"),
		!FDayTenMath::CanAffordUpgrade(Cost, 0, 1));
	TestTrue(TEXT("huge primer never offsets a missing body"),
		!FDayTenMath::CanAffordUpgrade(Cost, 99, TNumericLimits<int64>::Max()));
	TestTrue(TEXT("huge body never offsets a missing primer"),
		!FDayTenMath::CanAffordUpgrade(Cost, TNumericLimits<int64>::Max(), 0));
	TestTrue(TEXT("both stacks present is accepted"),
		FDayTenMath::CanAffordUpgrade(Cost, 100, 1));

	// int64 boundary: comparison must not overflow or wrap.
	TestTrue(TEXT("int64 max body passes the comparison"),
		FDayTenMath::CanAffordUpgrade(Cost, TNumericLimits<int64>::Max(), 1));
	TestTrue(TEXT("body one short of 100 is rejected"),
		!FDayTenMath::CanAffordUpgrade(Cost, 99, 1));

	// Ledger upgrade uses exactly the same helper, and only deducts on success.
	const FGameplayTag AbilityId = FGameplayTag::RequestGameplayTag(TEXT("Ability.D47.Probe"));
	FNucleiLedgerState Ledger;
	FAbilityProgress Progress;
	Progress.AbilityId = AbilityId;
	Progress.Level = 3;
	Ledger.Abilities.Add(Progress);

	FNucleiUpgradeCost LedgerCost;
	TestTrue(TEXT("upgrade with no stock is rejected"),
		Ledger.Upgrade(AbilityId, Tuning, LedgerCost) == ENucleiTxResult::InsufficientStock);
	TestTrue(TEXT("failed upgrade keeps the level"), Ledger.Abilities[0].Level == 3);
	TestTrue(TEXT("failed upgrade reports the D47 cost"),
		LedgerCost.BodyCount == 100 && LedgerCost.PrimerCount == 1);

	// Only 100 bodies: still rejected because the primer is missing.
	Ledger.AddStock(3, 100, Tuning);
	TestTrue(TEXT("body full but primer missing is rejected by the ledger"),
		Ledger.Upgrade(AbilityId, Tuning, LedgerCost) == ENucleiTxResult::InsufficientStock);
	TestTrue(TEXT("failed upgrade does not consume bodies"),
		FNucleiLedgerState::StockAt(Ledger.ByLevel, 3) == 100);

	Ledger.AddStock(4, 1, Tuning);
	TestTrue(TEXT("upgrade succeeds once both stacks are present"),
		Ledger.Upgrade(AbilityId, Tuning, LedgerCost) == ENucleiTxResult::Success);
	TestTrue(TEXT("upgrade advances exactly one level"), Ledger.Abilities[0].Level == 4);
	TestTrue(TEXT("upgrade consumes 100 bodies"),
		FNucleiLedgerState::StockAt(Ledger.ByLevel, 3) == 0);
	TestTrue(TEXT("upgrade consumes 1 primer"),
		FNucleiLedgerState::StockAt(Ledger.ByLevel, 4) == 0);

	// Huge N works identically; no level-indexed table is allocated.
	const int32 HugeN = TNumericLimits<int32>::Max() - 1;
	FNucleiLedgerState HugeLedger;
	FAbilityProgress HugeProgress;
	HugeProgress.AbilityId = AbilityId;
	HugeProgress.Level = HugeN;
	HugeLedger.Abilities.Add(HugeProgress);
	HugeLedger.AddStock(HugeN, 100, Tuning);
	HugeLedger.AddStock(HugeN + 1, 1, Tuning);
	TestTrue(TEXT("huge N upgrade succeeds with the same fixed cost"),
		HugeLedger.Upgrade(AbilityId, Tuning, LedgerCost) == ENucleiTxResult::Success);
	TestTrue(TEXT("huge N level increments without overflow"), HugeLedger.Abilities[0].Level == HugeN + 1);
	TestTrue(TEXT("no level-indexed arrays are allocated"),
		HugeLedger.ByLevel.Num() == 2);

	// D19 unlock is a separate pure payment: 8 x L1 + 1 x L2.
	FNucleiLedgerState UnlockLedger;
	FNucleiUpgradeCost UnlockCost;
	const FGameplayTag NewAbility = FGameplayTag::RequestGameplayTag(TEXT("Ability.D47.Unlock"));
	TestTrue(TEXT("unlock with no stock is rejected"),
		UnlockLedger.Unlock(NewAbility, Tuning, UnlockCost) == ENucleiTxResult::InsufficientStock);
	UnlockLedger.AddStock(1, 8, Tuning);
	TestTrue(TEXT("unlock primer L2 is not substituted by L1"),
		UnlockLedger.Unlock(NewAbility, Tuning, UnlockCost) == ENucleiTxResult::InsufficientStock);
	UnlockLedger.AddStock(2, 1, Tuning);
	TestTrue(TEXT("unlock succeeds with 8 L1 + 1 L2"),
		UnlockLedger.Unlock(NewAbility, Tuning, UnlockCost) == ENucleiTxResult::Success);
	TestTrue(TEXT("unlock starts the ability at level 1"), UnlockLedger.Abilities.Num() == 1 && UnlockLedger.Abilities[0].Level == 1);
	TestTrue(TEXT("duplicate unlock is rejected"),
		UnlockLedger.Unlock(NewAbility, Tuning, UnlockCost) == ENucleiTxResult::AlreadyUnlocked);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
