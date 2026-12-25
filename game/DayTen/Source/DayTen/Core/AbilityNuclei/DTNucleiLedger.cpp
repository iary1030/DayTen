#include "DTNucleiLedger.h"
#include "../../FND/Clock/FNDClockState.h"

int64 FNucleiLedgerState::StockAt(const TArray<FNucleusStack>& Columns, int32 L)
{
	for (const FNucleusStack& Column : Columns)
	{
		if (Column.L == L)
		{
			return Column.Count;
		}
	}
	return 0;
}

int64 FNucleiLedgerState::LockedAt(const TArray<FLockedNucleusStack>& Columns, int32 L)
{
	// IF-6 nuclei.locked[] is by definition the player's locked stock; the
	// lockedBy field is carried through but is not duplicated into IF-5.
	int64 Total = 0;
	for (const FLockedNucleusStack& Column : Columns)
	{
		if (Column.L == L)
		{
			Total += Column.Count;
		}
	}
	return Total;
}

int64 FNucleiLedgerState::ComputeRaidCap(int64 Need, const FDayTenTuning& Tuning)
{
	if (Need <= 0 || Tuning.NpcRaidCapFraction <= 0.0)
	{
		return 0;
	}
	const double Raw = static_cast<double>(Need) * Tuning.NpcRaidCapFraction;
	if (!FMath::IsFinite(Raw))
	{
		return TNumericLimits<int64>::Max();
	}
	const double Floored = FMath::Floor(Raw);
	if (Floored >= static_cast<double>(TNumericLimits<int64>::Max()))
	{
		return TNumericLimits<int64>::Max();
	}
	return static_cast<int64>(Floored);
}

void FNucleiLedgerState::AddStock(int32 L, int64 Count, const FDayTenTuning& Tuning)
{
	if (L < 0 || Count <= 0)
	{
		return;
	}
	for (FNucleusStack& Column : ByLevel)
	{
		if (Column.L == L)
		{
			Column.Count = FMath::Min(Column.Count + Count, Tuning.NucleiSoftCapPerStack);
			++Revision;
			return;
		}
	}
	FNucleusStack NewColumn;
	NewColumn.L = L;
	NewColumn.Count = FMath::Min(Count, Tuning.NucleiSoftCapPerStack);
	ByLevel.Add(NewColumn);
	++Revision;
}

void FNucleiLedgerState::LockStock(int32 L, int64 Count, const FDayTenTuning& Tuning)
{
	if (L < 0 || Count <= 0)
	{
		return;
	}
	for (FLockedNucleusStack& Column : Locked)
	{
		if (Column.L == L)
		{
			Column.Count = FMath::Min(Column.Count + Count, Tuning.NucleiSoftCapPerStack);
			++Revision;
			return;
		}
	}
	FLockedNucleusStack NewColumn;
	NewColumn.L = L;
	NewColumn.Count = FMath::Min(Count, Tuning.NucleiSoftCapPerStack);
	NewColumn.LockedBy = FEntityId(1); // local player identity; not an IF-5 copy
	Locked.Add(NewColumn);
	++Revision;
}

bool FNucleiLedgerState::DeductStock(int32 L, int64 Count)
{
	if (Count <= 0 || StockAt(ByLevel, L) < Count)
	{
		return false;
	}
	for (FNucleusStack& Column : ByLevel)
	{
		if (Column.L == L)
		{
			Column.Count -= Count;
			// Revision is bumped once by the enclosing transaction (Unlock /
			// Upgrade), not by this low-level primitive.
			return true;
		}
	}
	return false;
}

bool FNucleiLedgerState::DeductLocked(int32 L, int64 Count)
{
	if (Count <= 0 || LockedAt(Locked, L) < Count)
	{
		return false;
	}
	int64 Remaining = Count;
	for (FLockedNucleusStack& Column : Locked)
	{
		if (Column.L != L || Remaining <= 0)
		{
			continue;
		}
		const int64 Take = FMath::Min(Remaining, Column.Count);
		Column.Count -= Take;
		Remaining -= Take;
	}
	// Revision is bumped once by the enclosing RaidNuclei transaction, not here.
	return Remaining == 0;
}

ENucleiTxResult FNucleiLedgerState::Unlock(FGameplayTag AbilityId, const FDayTenTuning& Tuning, FNucleiUpgradeCost& OutCost)
{
	if (!AbilityId.IsValid())
	{
		return ENucleiTxResult::InvalidInput;
	}
	if (Abilities.Num() >= DNucleiDefaults::MaxAbilitySlots)
	{
		return ENucleiTxResult::AbilitySlotFull;
	}
	for (const FAbilityProgress& Existing : Abilities)
	{
		if (Existing.AbilityId == AbilityId)
		{
			return ENucleiTxResult::AlreadyUnlocked;
		}
	}

	// D19 unlock is a pure crystal payment: 8 x L1 + 1 x L2. Two independent
	// int64 stacks, checked with the same helper as D47.
	FNucleiUpgradeCost Cost;
	Cost.BodyLevel = DNucleiDefaults::UnlockBodyLevel;
	Cost.BodyCount = DNucleiDefaults::UnlockBodyCount;
	Cost.PrimerLevel = DNucleiDefaults::UnlockPrimerLevel;
	Cost.PrimerCount = DNucleiDefaults::UnlockPrimerCount;
	OutCost = Cost;

	const int64 OwnBody = StockAt(ByLevel, Cost.BodyLevel);
	const int64 OwnPrimer = StockAt(ByLevel, Cost.PrimerLevel);
	if (!FDayTenMath::CanAffordUpgrade(Cost, OwnBody, OwnPrimer))
	{
		return ENucleiTxResult::InsufficientStock;
	}

	// Success path: deduct once, atomically on this game thread.
	DeductStock(Cost.BodyLevel, Cost.BodyCount);
	DeductStock(Cost.PrimerLevel, Cost.PrimerCount);

	FAbilityProgress Unlocked;
	Unlocked.AbilityId = AbilityId;
	Unlocked.Level = 1;
	Unlocked.Progress = 0.0;
	Abilities.Add(Unlocked);
	++Revision;
	return ENucleiTxResult::Success;
}

ENucleiTxResult FNucleiLedgerState::Upgrade(FGameplayTag AbilityId, const FDayTenTuning& Tuning, FNucleiUpgradeCost& OutCost)
{
	FAbilityProgress* Target = nullptr;
	for (FAbilityProgress& Existing : Abilities)
	{
		if (Existing.AbilityId == AbilityId)
		{
			Target = &Existing;
			break;
		}
	}
	if (!Target)
	{
		return ENucleiTxResult::AbilityNotFound;
	}

	// D47: fixed 100 x L(N) + 1 x L(N+1) for every N. No x10, no log domain.
	const FNucleiUpgradeCost Cost = FDayTenMath::NucleiUpgradeCost(Target->Level, Tuning);
	OutCost = Cost;

	const int64 OwnBody = StockAt(ByLevel, Cost.BodyLevel);
	const int64 OwnPrimer = StockAt(ByLevel, Cost.PrimerLevel);
	if (!FDayTenMath::CanAffordUpgrade(Cost, OwnBody, OwnPrimer))
	{
		// A full body stack never substitutes for a missing primer, or vice versa.
		return ENucleiTxResult::InsufficientStock;
	}

	DeductStock(Cost.BodyLevel, Cost.BodyCount);
	DeductStock(Cost.PrimerLevel, Cost.PrimerCount);
	++Target->Level;
	Target->Progress = 0.0;
	++Revision;
	return ENucleiTxResult::Success;
}

ENucleiTxResult FNucleiLedgerState::RaidNuclei(const FRaidContext& Context, const FDayTenTuning& Tuning,
	FNucleiTransfer& OutTransfer, FRaidRecord& OutRecord, FNucleiRaidSource& OutSource)
{
	// Single-thread transaction. Every early return leaves stock and raidLog
	// completely untouched.
	if (Context.StockLevel < 0 || Context.Need <= 0 || Context.Requested <= 0)
	{
		return ENucleiTxResult::InvalidInput;
	}

	// Boundary 1: protect_window (before the first ability is unlocked).
	if (Tuning.bProtectBeforeFirstAbility && Abilities.Num() == 0)
	{
		return ENucleiTxResult::ProtectedWindow;
	}

	// Guard against a clock regression before doing unsigned subtraction.
	if (bHasRaided && Context.NowTick < LastRaidTick)
	{
		return ENucleiTxResult::InvalidInput;
	}

	// Boundary 2: NPC_raid_cd, converted from days with the single clock source.
	const uint64 CooldownTicks = static_cast<uint64>(
		Tuning.NpcRaidCooldownDays * static_cast<double>(FDayTenClockConstants::TicksPerGameDay));
	if (bHasRaided && (Context.NowTick - LastRaidTick) < CooldownTicks)
	{
		return ENucleiTxResult::RaidCooldown;
	}

	// Boundary 3: NPC_raid_cap = floor(Need * cap fraction).
	if (Context.Requested > ComputeRaidCap(Context.Need, Tuning))
	{
		return ENucleiTxResult::RaidCapExceeded;
	}

	// Boundary 4: locked[] stock (the R-2 target).
	if (LockedAt(Locked, Context.StockLevel) < Context.Requested)
	{
		return ENucleiTxResult::InsufficientStock;
	}

	DeductLocked(Context.StockLevel, Context.Requested);

	OutRecord.NpcId = Context.NpcId;
	OutRecord.L = Context.StockLevel;
	OutRecord.Count = Context.Requested;
	OutRecord.Timestamp = Context.NowTick;
	RaidLog.Add(OutRecord);

	OutTransfer.L = Context.StockLevel;
	OutTransfer.Count = Context.Requested;

	OutSource.NpcId = Context.NpcId;
	OutSource.SceneType = Context.SceneType;
	OutSource.AzimuthDeg = Context.AzimuthDeg;
	OutSource.Timestamp = Context.NowTick;

	LastRaidTick = Context.NowTick;
	bHasRaided = true;
	++Revision;
	return ENucleiTxResult::Success;
}

FIF6View FNucleiViewBuilder::Build(const FNucleiLedgerState& Ledger)
{
	FIF6View View;
	View.PlayerAbilities = Ledger.Abilities;
	View.AbilitySlotsMax = DNucleiDefaults::MaxAbilitySlots;
	View.NucleiByLevel = Ledger.ByLevel;
	View.NucleiLocked = Ledger.Locked;
	View.RaidLog = Ledger.RaidLog;
	View.EnemyLevels = Ledger.EnemyLevels;
	View.EnemyAwakened = Ledger.EnemyAwakened;
	View.NpcAwakened = Ledger.NpcAwakened;
	View.UpgradeStages = Ledger.UpgradeStages;
	// No SpaceLevel assignment and no IF-5 identity copy. The transient
	// source pointer is rebound by FND-Contracts on publish.
	View.SpaceSourceForReuse = nullptr;
	return View;
}
