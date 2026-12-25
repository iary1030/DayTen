#pragma once

#include "CoreMinimal.h"
#include "../../FND/Contracts/FNDContractsTypes.h"

/**
 * Pure CORE-Space logic (01 GDD sections 3.1/3.2/5/7). Kept free of UObject
 * and World so claim exclusion, D48 timing and the zero-VFX invariant can be
 * asserted in unit tests without a level.
 */

/** Owner of the shared entityClaim marker (01 GDD section 7 C-1, R-1). */
enum class ESpaceClaimOwner : uint8
{
	None,
	Player,
	Hostile
};

/**
 * entityClaim registry. A player touch-lock is mutually exclusive: only a
 * free entity can be claimed. A claimed entity is immune to hostile devour,
 * which is the R-1 "player intent first" ruling.
 */
struct FEntityClaimRegistry
{
	TMap<uint64, ESpaceClaimOwner> Claims;

	bool TryClaimForPlayer(FEntityId Id);
	bool IsClaimedByPlayer(FEntityId Id) const;
	bool IsFree(FEntityId Id) const;

	/** Hostile systems claim unattended entities; a player claim is never stolen. */
	bool TryClaimForHostile(FEntityId Id);
	void Release(FEntityId Id);
	void Reset();

	int32 NumClaims() const { return Claims.Num(); }
};

/**
 * Two independent time domains. The forbidden space freezes physical decay;
 * D48 explicitly keeps task timers running so nobody can stall a limited
 * commission by storing its quest item in the time-stopped space.
 */
struct FSpatialTimeRules
{
	/** Rot / aging / durability in the forbidden space: frozen (timeScale=0). */
	static float AdvancePhysicalTimer(float RemainingSeconds, double DeltaSeconds, bool bInForbiddenSpace);

	/**
	 * Limited commissions / quest-item expiry: ALWAYS advance.
	 * Deliberately does not take a "frozen" flag and does not read IF-4.
	 * No caller may wrap this in a forbidden-space branch.
	 */
	static float AdvanceTaskTimer(float RemainingSeconds, double DeltaSeconds);
};

/**
 * Forbidden space is zero-VFX by hard constraint, including after an upgrade.
 * Requests are refused and counted so an audit can prove no VFX was emitted.
 */
struct FForbiddenSpaceVfxGuard
{
	int32 EmittedVfx = 0;
	int32 RejectedVfx = 0;

	bool RequestVfx()
	{
		++RejectedVfx;
		return false;
	}

	int32 GetEmittedVfxCount() const { return EmittedVfx; }
	int32 GetRejectedVfxCount() const { return RejectedVfx; }
	void Reset() { EmittedVfx = 0; RejectedVfx = 0; }
};

/** Spring garden: time flows, growth advances, collection needs a touch claim. */
struct FSpringGardenState
{
	int32 Slots = 4;
	TArray<float> GrowthProgress;
	int32 EntityCount = 0;

	void Init(int32 InSlots);
	void AdvanceGrowth(double GameDays, double UnitsPerGameDay);

	/** D22: collecting from the world requires a player touch-lock first. */
	bool TryCollect(FEntityId Id, FEntityClaimRegistry& Claims);

	/** D22: mind extraction needs no touch distance and never triggers growth. */
	bool TryMindExtract(FEntityId Id, FEntityClaimRegistry& Claims);
};

/** Pure IF-4 snapshot builder. bTimeStopped is a constant true. */
struct FSpaceSnapshotBuilder
{
	static FIF4SpaceState Build(int32 ForbidCapacity, int32 ForbidUsed, int32 UnlockTier,
		const FSpringGardenState& Garden, int32 SpaceLevel);
};
