#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../../FND/DataConfig/FNDDataConfigSubsystem.h"
#include "DTNucleiLedger.h"
#include "DTAbilityNucleiSubsystem.generated.h"

/** Carries the raid source to CORE-Social for the existing IF-5 attack.alert. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnNucleiRaided, const FRaidRecord&, const FNucleiRaidSource&);

/**
 * Logical module CORE-AbilityNuclei: sole owner and producer of IF-6 (ADR-002).
 * All currency state lives in one ledger; GAS only executes abilities and
 * never carries inventory or payment. The composite view is rebuilt only when
 * the ledger revision changes, so reading it every frame is cheap.
 */
UCLASS()
class DAYTEN_API UDTAbilityNucleiSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Debounced read; no rebuild when the ledger revision is unchanged. */
	const FIF6View& GetView();
	uint32 GetBuiltRevision() const { return BuiltRevision; }
	uint32 GetLedgerRevision() const { return Ledger.Revision; }

	// ---- Transactions ----------------------------------------------------
	ENucleiTxResult TryUnlock(FGameplayTag AbilityId, FNucleiUpgradeCost& OutCost);
	ENucleiTxResult TryUpgrade(FGameplayTag AbilityId, FNucleiUpgradeCost& OutCost);
	ENucleiTxResult TryRaidNuclei(const FRaidContext& Context,
		FNucleiTransfer& OutTransfer, FRaidRecord& OutRecord, FNucleiRaidSource& OutSource);

	// ---- Supply / push interfaces (ADR-002 decision 1) -------------------
	void AddStock(int32 L, int64 Count);
	void LockStock(int32 L, int64 Count);

	/** SYS-03 pushes enemy state; SYS-04 pushes NPC state. No direct IF writes. */
	void RegisterEnemyLevel(const FEnemyLevel& Entry);
	void RegisterEnemyAwakened(const FEnemyAwakened& Entry);
	void RegisterNpcAwakened(const FNpcAwakened& Entry);
	void RegisterUpgradeStage(const FUpgradeStage& Entry);

	FOnNucleiRaided OnNucleiRaided;

private:
	void RebuildViewIfStale();
	void PublishIF6();
	const FDayTenTuning& Tuning() const;

	FNucleiLedgerState Ledger;
	FIF6View CachedView;
	uint32 BuiltRevision = TNumericLimits<uint32>::Max();

	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	TWeakObjectPtr<UFNDDataConfigSubsystem> Config;
};
