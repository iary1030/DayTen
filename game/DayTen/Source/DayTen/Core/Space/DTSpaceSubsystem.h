#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../FND/Clock/FNDClockSubsystem.h"
#include "DTSpaceLogic.h"
#include "DTSpaceSubsystem.generated.h"

class UFNDContractsSubsystem;

/**
 * Logical module CORE-Space: the sole producer of IF-4.
 * Forbidden space: bTimeStopped=true, physical decay frozen, living entities
 * refused, zero VFX (including after upgrades). Task timers are never frozen
 * (D48). Spring space: growth advances on day boundaries, collection requires
 * an exclusive player entityClaim from touch, mind extraction needs no touch.
 */
UCLASS()
class DAYTEN_API UDTSpaceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FIF4SpaceState& GetCurrentSpaceState() const { return Current; }
	const FEntityClaimRegistry& GetClaims() const { return Claims; }
	const FSpringGardenState& GetGarden() const { return Garden; }

	// ---- Forbidden space -------------------------------------------------
	/** Living entities (including the player body) are refused; consciousness only. */
	bool TryEnterForbidden(FEntityId EntityId, bool bIsAlive);
	bool TryDepositItem(FEntityId ItemId);
	bool TryWithdrawItem(FEntityId ItemId);

	/**
	 * D48 mission timer. Routed through the pure rule so a forbidden-space
	 * branch can never freeze it. Callers must use this, not IF-4.bTimeStopped.
	 */
	static float AdvanceTaskTimer(float RemainingSeconds, double DeltaSeconds)
	{
		return FSpatialTimeRules::AdvanceTaskTimer(RemainingSeconds, DeltaSeconds);
	}

	/** Forbidden-space upgrade is state-only; no VFX request is issued. */
	void UpgradeForbiddenSpace(int32 NewUnlockTier, int32 NewCapacity);

	/** Audit hook: number of VFX actually emitted by the forbidden space (always 0). */
	int32 GetForbiddenVfxRequestCount() const { return VfxGuard.GetEmittedVfxCount(); }

	// ---- Spring space ----------------------------------------------------
	/** D22: player touch-lock, mutually exclusive with hostile claims. */
	bool TryAcquireTouchClaim(FEntityId EntityId);
	bool TryTouchCollect(FEntityId EntityId);
	bool TryMindExtract(FEntityId EntityId);
	void AdvanceSpringGrowth(double GameDays, double UnitsPerGameDay);

	// ---- Configuration (upgrade flow / IF-6 space level) -----------------
	void SetSpaceLevel(int32 InLevel);
	void SetSpringSlots(int32 InSlots);

private:
	void HandleDayBoundary(int32 NewDay);
	void PublishIF4();

	FDelegateHandle DayBoundaryHandle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;

	FIF4SpaceState Current;
	FEntityClaimRegistry Claims;
	FSpringGardenState Garden;
	FForbiddenSpaceVfxGuard VfxGuard;

	UPROPERTY(EditAnywhere, Category = "DayTen|Space")
	double SpringGrowthPerGameDay = 0.1; // engineering default; pending playtest calibration
};
