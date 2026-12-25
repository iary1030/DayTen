#include "DTSpaceLogic.h"

bool FEntityClaimRegistry::TryClaimForPlayer(FEntityId Id)
{
	// "Try" acquires a NEW claim. Any existing owner (player or hostile) blocks
	// it; an already player-locked entity is not a second successful claim.
	if (!IsFree(Id))
	{
		return false;
	}
	Claims.Add(Id.Value, ESpaceClaimOwner::Player);
	return true;
}

bool FEntityClaimRegistry::IsClaimedByPlayer(FEntityId Id) const
{
	const ESpaceClaimOwner* Owner = Claims.Find(Id.Value);
	return Owner && *Owner == ESpaceClaimOwner::Player;
}

bool FEntityClaimRegistry::IsFree(FEntityId Id) const
{
	const ESpaceClaimOwner* Owner = Claims.Find(Id.Value);
	return !Owner || *Owner == ESpaceClaimOwner::None;
}

bool FEntityClaimRegistry::TryClaimForHostile(FEntityId Id)
{
	// Any existing claim blocks a new one: a player-locked entity stays immune
	// to devour (R-1), and an already hostile-locked entity is not re-claimable.
	if (!IsFree(Id))
	{
		return false;
	}
	Claims.Add(Id.Value, ESpaceClaimOwner::Hostile);
	return true;
}

void FEntityClaimRegistry::Release(FEntityId Id)
{
	Claims.Remove(Id.Value);
}

void FEntityClaimRegistry::Reset()
{
	Claims.Reset();
}

float FSpatialTimeRules::AdvancePhysicalTimer(float RemainingSeconds, double DeltaSeconds, bool bInForbiddenSpace)
{
	if (bInForbiddenSpace)
	{
		// timeScale = 0 local domain: rot, aging, durability all hold still.
		return RemainingSeconds;
	}
	return FMath::Max(0.0f, RemainingSeconds - static_cast<float>(DeltaSeconds));
}

float FSpatialTimeRules::AdvanceTaskTimer(float RemainingSeconds, double DeltaSeconds)
{
	// D48: no forbidden-space check here by design. A quest item stored in the
	// time-stopped space still expires on schedule; the only caller-supplied
	// inputs are the remaining time and elapsed time.
	return FMath::Max(0.0f, RemainingSeconds - static_cast<float>(DeltaSeconds));
}

void FSpringGardenState::Init(int32 InSlots)
{
	Slots = FMath::Max(0, InSlots);
	GrowthProgress.Reset();
	GrowthProgress.Init(0.0f, Slots);
	EntityCount = 0;
}

void FSpringGardenState::AdvanceGrowth(double GameDays, double UnitsPerGameDay)
{
	for (float& Progress : GrowthProgress)
	{
		Progress = FMath::Clamp(Progress + static_cast<float>(GameDays * UnitsPerGameDay), 0.0f, 1.0f);
	}
}

bool FSpringGardenState::TryCollect(FEntityId Id, FEntityClaimRegistry& Claims)
{
	if (!Claims.IsClaimedByPlayer(Id))
	{
		// No touch-lock: collection is refused. No spatial claim, no collect.
		return false;
	}
	++EntityCount;
	return true;
}

bool FSpringGardenState::TryMindExtract(FEntityId Id, FEntityClaimRegistry& Claims)
{
	if (!Claims.IsClaimedByPlayer(Id))
	{
		return false;
	}
	if (EntityCount <= 0)
	{
		return false;
	}
	// Mind extraction needs no touch distance parameter; releasing the claim
	// returns the entity to the neutral pool. Growth is not touched here.
	--EntityCount;
	Claims.Release(Id);
	return true;
}

FIF4SpaceState FSpaceSnapshotBuilder::Build(int32 ForbidCapacity, int32 ForbidUsed, int32 UnlockTier,
	const FSpringGardenState& Garden, int32 SpaceLevel)
{
	FIF4SpaceState Snapshot;
	Snapshot.ForbidCapacity = ForbidCapacity;
	Snapshot.ForbidUsed = FMath::Clamp(ForbidUsed, 0, ForbidCapacity);
	Snapshot.bTimeStopped = true;
	Snapshot.ForbidUnlockTier = UnlockTier;
	Snapshot.SpringSlots = Garden.Slots;
	Snapshot.SpringGrowthProgress = Garden.GrowthProgress;
	Snapshot.SpringEntityCount = Garden.EntityCount;
	Snapshot.SpaceLevel = SpaceLevel;
	return Snapshot;
}
