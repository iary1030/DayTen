#include "DTAbilityNucleiSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../DayTen.h"

void UDTAbilityNucleiSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Collection.InitializeDependency<UFNDDataConfigSubsystem>();
	Collection.InitializeDependency<UFNDContractsSubsystem>();

	if (UWorld* World = GetWorld())
	{
		Config = World->GetSubsystem<UFNDDataConfigSubsystem>();
		Contracts = World->GetSubsystem<UFNDContractsSubsystem>();
	}

	PublishIF6();
}

void UDTAbilityNucleiSubsystem::Deinitialize()
{
	Contracts.Reset();
	Config.Reset();
	Super::Deinitialize();
}

const FDayTenTuning& UDTAbilityNucleiSubsystem::Tuning() const
{
	if (UFNDDataConfigSubsystem* ConfigPtr = Config.Get())
	{
		return ConfigPtr->GetTuning();
	}
	// Deterministic fallback for tests / editor without the config subsystem.
	static const FDayTenTuning Fallback;
	return Fallback;
}

void UDTAbilityNucleiSubsystem::RebuildViewIfStale()
{
	// Version-debounce: rebuild only when a real ledger mutation changed the
	// revision. Reading the view every frame never copies the ten field groups.
	if (BuiltRevision == Ledger.Revision)
	{
		return;
	}
	CachedView = FNucleiViewBuilder::Build(Ledger);
	BuiltRevision = Ledger.Revision;
}

const FIF6View& UDTAbilityNucleiSubsystem::GetView()
{
	RebuildViewIfStale();
	return CachedView;
}

void UDTAbilityNucleiSubsystem::PublishIF6()
{
	RebuildViewIfStale();

	UFNDContractsSubsystem* ContractsPtr = Contracts.Get();
	if (!ContractsPtr)
	{
		UE_LOG(LogDayTen, Warning, TEXT("CORE-AbilityNuclei: IF-6 publish skipped; contracts gate unavailable"));
		return;
	}
	ContractsPtr->PublishIF6(CachedView, IFExpectedProducer(EIFKind::IF6_AbilityNuclei));
}

ENucleiTxResult UDTAbilityNucleiSubsystem::TryUnlock(FGameplayTag AbilityId, FNucleiUpgradeCost& OutCost)
{
	const ENucleiTxResult Result = Ledger.Unlock(AbilityId, Tuning(), OutCost);
	if (Result == ENucleiTxResult::Success)
	{
		PublishIF6();
	}
	return Result;
}

ENucleiTxResult UDTAbilityNucleiSubsystem::TryUpgrade(FGameplayTag AbilityId, FNucleiUpgradeCost& OutCost)
{
	const ENucleiTxResult Result = Ledger.Upgrade(AbilityId, Tuning(), OutCost);
	if (Result == ENucleiTxResult::Success)
	{
		PublishIF6();
	}
	return Result;
}

ENucleiTxResult UDTAbilityNucleiSubsystem::TryRaidNuclei(const FRaidContext& Context,
	FNucleiTransfer& OutTransfer, FRaidRecord& OutRecord, FNucleiRaidSource& OutSource)
{
	const ENucleiTxResult Result = Ledger.RaidNuclei(Context, Tuning(), OutTransfer, OutRecord, OutSource);
	if (Result != ENucleiTxResult::Success)
	{
		// Failed transaction: stock, raidLog and revision are all unchanged.
		return Result;
	}

	PublishIF6();
	// The event carries source info for CORE-Social to annotate the existing
	// IF-5 attack.alert in Slice C. This batch does not write IF-5 or create IF-7.
	OnNucleiRaided.Broadcast(OutRecord, OutSource);
	return Result;
}

void UDTAbilityNucleiSubsystem::AddStock(int32 L, int64 Count)
{
	Ledger.AddStock(L, Count, Tuning());
	PublishIF6();
}

void UDTAbilityNucleiSubsystem::LockStock(int32 L, int64 Count)
{
	Ledger.LockStock(L, Count, Tuning());
	PublishIF6();
}

void UDTAbilityNucleiSubsystem::RegisterEnemyLevel(const FEnemyLevel& Entry)
{
	Ledger.EnemyLevels.Add(Entry);
	++Ledger.Revision;
	// Event-driven push, not a per-frame tick: one publish per update.
	PublishIF6();
}

void UDTAbilityNucleiSubsystem::RegisterEnemyAwakened(const FEnemyAwakened& Entry)
{
	Ledger.EnemyAwakened.Add(Entry);
	++Ledger.Revision;
	PublishIF6();
}

void UDTAbilityNucleiSubsystem::RegisterNpcAwakened(const FNpcAwakened& Entry)
{
	// npcId is the IF-5 identity key. No relation/behaviour/need field is
	// duplicated here (ADR-002 decision 3).
	Ledger.NpcAwakened.Add(Entry);
	++Ledger.Revision;
	PublishIF6();
}

void UDTAbilityNucleiSubsystem::RegisterUpgradeStage(const FUpgradeStage& Entry)
{
	Ledger.UpgradeStages.Add(Entry);
	++Ledger.Revision;
	PublishIF6();
}
