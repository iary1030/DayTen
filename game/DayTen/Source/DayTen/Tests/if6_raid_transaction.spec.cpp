#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../FND/Clock/FNDClockState.h"
#include "../FND/DataConfig/FNDDataConfigTypes.h"
#include "../Core/AbilityNuclei/DTNucleiLedger.h"

#if WITH_AUTOMATION_WORKER

namespace
{
	FNucleiLedgerState MakeRaidableLedger(const FDayTenTuning& Tuning, int32 StockLevel, int64 LockedCount)
	{
		FNucleiLedgerState Ledger;
		FAbilityProgress Unlocked;
		Unlocked.AbilityId = FGameplayTag::RequestGameplayTag(TEXT("Ability.Raid.Probe"));
		Unlocked.Level = 3;
		Ledger.Abilities.Add(Unlocked); // clears the protect_window boundary
		Ledger.LockStock(StockLevel, LockedCount, Tuning);
		Ledger.Revision = 0;
		return Ledger;
	}

	FRaidContext MakeContext(const FDayTenTuning& Tuning, int64 Need, int64 Requested, uint64 NowTick)
	{
		FRaidContext Context;
		Context.NpcId = FEntityId(77);
		Context.SceneType = FName(TEXT("NPC_Raid"));
		Context.AzimuthDeg = 215.0f;
		Context.StockLevel = 3;
		Context.Need = Need;
		Context.Requested = Requested;
		Context.NowTick = NowTick;
		return Context;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenIf6RaidTransactionTest,
	TEXT("DayTen.Core.Nuclei.If6RaidTransaction"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenIf6RaidTransactionTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;
	const uint64 CooldownTicks = static_cast<uint64>(
		Tuning.NpcRaidCooldownDays * static_cast<double>(FDayTenClockConstants::TicksPerGameDay));

	FNucleiTransfer Transfer;
	FRaidRecord Record;
	FNucleiRaidSource Source;

	// Four knobs are read from FND-DataConfig, not duplicated in the ledger.
	TestTrue(TEXT("raid cap is 50% of the shortfall"),
		FNucleiLedgerState::ComputeRaidCap(100, Tuning) == 50);
	TestTrue(TEXT("cooldown is three game days"),
		CooldownTicks == 3ULL * FDayTenClockConstants::TicksPerGameDay);

	// Boundary 1: protect_window. No ability unlocked -> immune.
	{
		FNucleiLedgerState Ledger;
		Ledger.LockStock(3, 100, Tuning);
		Ledger.Revision = 0; // baseline before the rejected raid; other blocks use MakeRaidableLedger which resets it
		const FRaidContext Context = MakeContext(Tuning, 100, 50, CooldownTicks);
		const ENucleiTxResult Result = Ledger.RaidNuclei(Context, Tuning, Transfer, Record, Source);
		TestTrue(TEXT("protect_window rejects the raid"), Result == ENucleiTxResult::ProtectedWindow);
		TestTrue(TEXT("protect failure leaves stock untouched"), FNucleiLedgerState::LockedAt(Ledger.Locked, 3) == 100);
		TestTrue(TEXT("protect failure appends no raidLog entry"), Ledger.RaidLog.Num() == 0);
		TestTrue(TEXT("protect failure does not dirty the view"), Ledger.Revision == 0);
	}

	// Boundary 2: NPC_raid_cd. One tick short of three days still rejects.
	{
		FNucleiLedgerState Ledger = MakeRaidableLedger(Tuning, 3, 100);
		Ledger.bHasRaided = true;
		Ledger.LastRaidTick = 1000ULL;
		const FRaidContext Context = MakeContext(Tuning, 100, 50, 1000ULL + CooldownTicks - 1ULL);
		const ENucleiTxResult Result = Ledger.RaidNuclei(Context, Tuning, Transfer, Record, Source);
		TestTrue(TEXT("raid cooldown rejects the raid"), Result == ENucleiTxResult::RaidCooldown);
		TestTrue(TEXT("cooldown failure leaves stock untouched"), FNucleiLedgerState::LockedAt(Ledger.Locked, 3) == 100);
		TestTrue(TEXT("cooldown failure appends no raidLog entry"), Ledger.RaidLog.Num() == 0);
	}

	// Boundary 3: NPC_raid_cap. 51 > floor(100 * 0.5).
	{
		FNucleiLedgerState Ledger = MakeRaidableLedger(Tuning, 3, 100);
		const FRaidContext Context = MakeContext(Tuning, 100, 51, CooldownTicks);
		const ENucleiTxResult Result = Ledger.RaidNuclei(Context, Tuning, Transfer, Record, Source);
		TestTrue(TEXT("raid cap rejects the raid"), Result == ENucleiTxResult::RaidCapExceeded);
		TestTrue(TEXT("cap failure leaves stock untouched"), FNucleiLedgerState::LockedAt(Ledger.Locked, 3) == 100);
		TestTrue(TEXT("cap failure appends no raidLog entry"), Ledger.RaidLog.Num() == 0);
	}

	// Boundary 4: locked[] stock. Only 10 available, 50 requested (within cap).
	{
		FNucleiLedgerState Ledger = MakeRaidableLedger(Tuning, 3, 10);
		const FRaidContext Context = MakeContext(Tuning, 100, 50, CooldownTicks);
		const ENucleiTxResult Result = Ledger.RaidNuclei(Context, Tuning, Transfer, Record, Source);
		TestTrue(TEXT("insufficient locked stock rejects the raid"), Result == ENucleiTxResult::InsufficientStock);
		TestTrue(TEXT("stock failure leaves stock untouched"), FNucleiLedgerState::LockedAt(Ledger.Locked, 3) == 10);
		TestTrue(TEXT("stock failure appends no raidLog entry"), Ledger.RaidLog.Num() == 0);
		TestTrue(TEXT("stock failure does not dirty the view"), Ledger.Revision == 0);
	}

	// Success path: exactly one atomic transfer, one log row, one source event.
	{
		FNucleiLedgerState Ledger = MakeRaidableLedger(Tuning, 3, 100);
		const FRaidContext Context = MakeContext(Tuning, 100, 50, CooldownTicks);
		const ENucleiTxResult Result = Ledger.RaidNuclei(Context, Tuning, Transfer, Record, Source);
		TestTrue(TEXT("raid succeeds when all four boundaries pass"), Result == ENucleiTxResult::Success);
		TestTrue(TEXT("transfer carries the raided level"), Transfer.L == 3);
		TestTrue(TEXT("transfer carries the raided count"), Transfer.Count == 50);
		TestTrue(TEXT("locked stock is reduced exactly once"), FNucleiLedgerState::LockedAt(Ledger.Locked, 3) == 50);
		TestTrue(TEXT("raidLog gains exactly one row"), Ledger.RaidLog.Num() == 1);
		TestTrue(TEXT("raidLog carries npcId"), Ledger.RaidLog[0].NpcId == FEntityId(77));
		TestTrue(TEXT("raidLog carries level"), Ledger.RaidLog[0].L == 3);
		TestTrue(TEXT("raidLog carries count"), Ledger.RaidLog[0].Count == 50);
		TestTrue(TEXT("raidLog timestamp comes from the clock"), Ledger.RaidLog[0].Timestamp == CooldownTicks);
		TestTrue(TEXT("event source carries npcId for IF-5 mapping"), Source.NpcId == FEntityId(77));
		TestTrue(TEXT("event source carries scene type"), Source.SceneType == FName(TEXT("NPC_Raid")));
		TestTrue(TEXT("event source carries azimuth"), FMath::IsNearlyEqual(Source.AzimuthDeg, 215.0f));
		TestTrue(TEXT("event source timestamp matches raidLog"), Source.Timestamp == Ledger.RaidLog[0].Timestamp);
		TestTrue(TEXT("success increments the ledger revision once"), Ledger.Revision == 1);

		// Cooldown is armed by the successful raid; an immediate second raid
		// must not append another row or move stock.
		const ENucleiTxResult Second = Ledger.RaidNuclei(Context, Tuning, Transfer, Record, Source);
		TestTrue(TEXT("second raid inside cooldown is rejected"), Second == ENucleiTxResult::RaidCooldown);
		TestTrue(TEXT("rejected second raid keeps stock"), FNucleiLedgerState::LockedAt(Ledger.Locked, 3) == 50);
		TestTrue(TEXT("rejected second raid keeps raidLog length"), Ledger.RaidLog.Num() == 1);
	}

	// Invalid input is rejected before any boundary and changes nothing.
	{
		FNucleiLedgerState Ledger = MakeRaidableLedger(Tuning, 3, 100);
		FRaidContext Bad = MakeContext(Tuning, 100, 0, CooldownTicks);
		TestTrue(TEXT("zero requested count is invalid"),
			Ledger.RaidNuclei(Bad, Tuning, Transfer, Record, Source) == ENucleiTxResult::InvalidInput);
		TestTrue(TEXT("invalid input does not append raidLog"), Ledger.RaidLog.Num() == 0);
	}

	return true;
}

#endif // WITH_AUTOMATION_WORKER
