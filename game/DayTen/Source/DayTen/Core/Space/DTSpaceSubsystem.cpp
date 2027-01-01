#include "DTSpaceSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../../DayTen.h"

void UDTSpaceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Collection.InitializeDependency<UFNDClockSubsystem>();
	Collection.InitializeDependency<UFNDContractsSubsystem>();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	Contracts = World->GetSubsystem<UFNDContractsSubsystem>();

	// Spring growth is driven by the clock day boundary; CORE-Space never
	// derives a day from real delta time itself.
	if (UFNDClockSubsystem* Clock = World->GetSubsystem<UFNDClockSubsystem>())
	{
		DayBoundaryHandle = Clock->OnDayBoundary.AddUObject(this, &UDTSpaceSubsystem::HandleDayBoundary);
	}

	Garden.Init(Current.SpringSlots);
	Current = FSpaceSnapshotBuilder::Build(8, 0, 0, Garden, 1);
	PublishIF4();
}

void UDTSpaceSubsystem::Deinitialize()
{
	if (DayBoundaryHandle.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			if (UFNDClockSubsystem* Clock = World->GetSubsystem<UFNDClockSubsystem>())
			{
				Clock->OnDayBoundary.Remove(DayBoundaryHandle);
			}
		}
		DayBoundaryHandle.Reset();
	}

	Contracts.Reset();
	Super::Deinitialize();
}

bool UDTSpaceSubsystem::TryEnterForbidden(FEntityId EntityId, bool bIsAlive)
{
	if (bIsAlive)
	{
		// D4 hard constraint: no living being, including the player's body.
		UE_LOG(LogDayTen, Verbose, TEXT("CORE-Space: living entity %llu refused entry to forbidden space"),
			static_cast<unsigned long long>(EntityId.Value));
		return false;
	}
	// Consciousness projection only. No VFX is requested on entry.
	return true;
}

bool UDTSpaceSubsystem::TryDepositItem(FEntityId ItemId)
{
	if (Current.ForbidUsed >= Current.ForbidCapacity)
	{
		return false;
	}
	if (!Claims.IsFree(ItemId) && !Claims.IsClaimedByPlayer(ItemId))
	{
		return false;
	}
	++Current.ForbidUsed;
	PublishIF4();
	return true;
}

bool UDTSpaceSubsystem::TryWithdrawItem(FEntityId ItemId)
{
	if (Current.ForbidUsed <= 0)
	{
		return false;
	}
	--Current.ForbidUsed;
	PublishIF4();
	return true;
}

void UDTSpaceSubsystem::UpgradeForbiddenSpace(int32 NewUnlockTier, int32 NewCapacity)
{
	Current.ForbidUnlockTier = FMath::Max(0, NewUnlockTier);
	Current.ForbidCapacity = FMath::Max(0, NewCapacity);
	Current.ForbidUsed = FMath::Min(Current.ForbidUsed, Current.ForbidCapacity);
	// Deliberately no VfxGuard.RequestVfx() call: forbidden-space upgrades stay
	// completely static after the upgrade (art hard constraint, zero new hue).
	PublishIF4();
}

bool UDTSpaceSubsystem::TryAcquireTouchClaim(FEntityId EntityId)
{
	return Claims.TryClaimForPlayer(EntityId);
}

bool UDTSpaceSubsystem::TryTouchCollect(FEntityId EntityId)
{
	if (!Garden.TryCollect(EntityId, Claims))
	{
		return false;
	}
	Current.SpringEntityCount = Garden.EntityCount;
	PublishIF4();
	return true;
}

bool UDTSpaceSubsystem::TryMindExtract(FEntityId EntityId)
{
	if (!Garden.TryMindExtract(EntityId, Claims))
	{
		return false;
	}
	Current.SpringEntityCount = Garden.EntityCount;
	PublishIF4();
	return true;
}

void UDTSpaceSubsystem::AdvanceSpringGrowth(double GameDays, double UnitsPerGameDay)
{
	Garden.AdvanceGrowth(GameDays, UnitsPerGameDay);
	Current.SpringGrowthProgress = Garden.GrowthProgress;
	Current.SpringSlots = Garden.Slots;
	PublishIF4();
}

void UDTSpaceSubsystem::HandleDayBoundary(int32 NewDay)
{
	// Time flows in the spring space; one clock day boundary = one game day.
	// The forbidden space stays frozen and emits nothing (VfxGuard untouched).
	AdvanceSpringGrowth(1.0, SpringGrowthPerGameDay);
}

void UDTSpaceSubsystem::SetSpaceLevel(int32 InLevel)
{
	Current.SpaceLevel = FMath::Max(0, InLevel);
	PublishIF4();
}

void UDTSpaceSubsystem::SetSpringSlots(int32 InSlots)
{
	Garden.Init(InSlots);
	Current.SpringSlots = Garden.Slots;
	Current.SpringGrowthProgress = Garden.GrowthProgress;
	Current.SpringEntityCount = Garden.EntityCount;
	PublishIF4();
}

void UDTSpaceSubsystem::PublishIF4()
{
	// Rebuild from the pure builder so bTimeStopped is always true and the
	// eight IF-4 fields stay in one place.
	Current = FSpaceSnapshotBuilder::Build(
		Current.ForbidCapacity, Current.ForbidUsed, Current.ForbidUnlockTier,
		Garden, Current.SpaceLevel);

	UFNDContractsSubsystem* ContractsPtr = Contracts.Get();
	if (!ContractsPtr)
	{
		UE_LOG(LogDayTen, Warning, TEXT("CORE-Space: IF-4 publish skipped; contracts gate unavailable"));
		return;
	}
	ContractsPtr->PublishIF4(Current, IFExpectedProducer(EIFKind::IF4_Space));
}
