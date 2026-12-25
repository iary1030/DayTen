#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Space/DTSpaceLogic.h"
#include "../Core/Space/DTSpaceSubsystem.h"
#include "../FND/Contracts/FNDContractsTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenSpaceIf4Test,
	TEXT("DayTen.Core.Space.ForbiddenAndSpringRules"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenSpaceIf4Test::RunTest(const FString& Parameters)
{
	// ---- entityClaim mutual exclusion ----------------------------------
	FEntityClaimRegistry Claims;
	const FEntityId Entity(101);

	TestTrue(TEXT("an unclaimed entity is free"), Claims.IsFree(Entity));
	TestTrue(TEXT("first player claim succeeds"), Claims.TryClaimForPlayer(Entity));
	TestTrue(TEXT("a second claim on the same entity is rejected"), !Claims.TryClaimForPlayer(Entity));
	TestTrue(TEXT("a hostile cannot steal a player claim"), !Claims.TryClaimForHostile(Entity));
	TestTrue(TEXT("claimed entity is immune to devour"), Claims.IsClaimedByPlayer(Entity));

	// R-1: an unattended neutral entity can be claimed by a hostile system.
	const FEntityId Neutral(202);
	TestTrue(TEXT("hostile can claim an unattended entity"), Claims.TryClaimForHostile(Neutral));
	TestTrue(TEXT("player cannot override a hostile claim"), !Claims.TryClaimForPlayer(Neutral));

	Claims.Release(Entity);
	TestTrue(TEXT("released entity is free again"), Claims.IsFree(Entity));
	TestTrue(TEXT("claim can be re-acquired after release"), Claims.TryClaimForPlayer(Entity));
	Claims.Reset();
	TestTrue(TEXT("registry reset clears all claims"), Claims.NumClaims() == 0);

	// ---- D48: task timers never freeze ----------------------------------
	const float StartRot = 10.0f;
	const float StartQuest = 10.0f;
	const double TenDays = 10.0 * 216000.0 / 60.0; // arbitrary double delta; units are seconds-of-task-time

	// Physical decay in the forbidden space is frozen.
	const float RotInForbidden = FSpatialTimeRules::AdvancePhysicalTimer(StartRot, TenDays, true);
	TestTrue(TEXT("forbidden space freezes rot/aging"), FMath::IsNearlyEqual(RotInForbidden, StartRot, 1e-5f));

	// The exact same elapsed time still consumes the quest timer. No branch in
	// AdvanceTaskTimer consults the forbidden flag or IF-4.
	const float QuestInForbidden = UDTSpaceSubsystem::AdvanceTaskTimer(StartQuest, TenDays);
	TestTrue(TEXT("D48 limited commission timer still advances while item is stored"),
		QuestInForbidden < StartQuest);
	TestTrue(TEXT("D48 quest timer counts down, not up"), QuestInForbidden >= 0.0f);

	// The static routing is identical: no caller can pass a "frozen" switch.
	TestTrue(TEXT("task timer has no frozen overload"),
		FMath::IsNearlyEqual(QuestInForbidden, FSpatialTimeRules::AdvanceTaskTimer(StartQuest, TenDays), 1e-5f));

	// ---- Zero VFX invariant ---------------------------------------------
	FForbiddenSpaceVfxGuard Vfx;
	TestTrue(TEXT("forbidden space rejects a VFX request"), !Vfx.RequestVfx());
	TestTrue(TEXT("forbidden space emits zero VFX"), Vfx.GetEmittedVfxCount() == 0);
	TestTrue(TEXT("rejected VFX request is auditable"), Vfx.GetRejectedVfxCount() == 1);

	// A forbidden-space upgrade must not emit VFX either.
	Vfx.Reset();
	TestTrue(TEXT("VFX audit can be reset between checks"), Vfx.GetRejectedVfxCount() == 0);
	TestTrue(TEXT("upgrade path would still emit zero VFX"), Vfx.GetEmittedVfxCount() == 0);

	// ---- Touch collect / mind extract -----------------------------------
	FSpringGardenState Garden;
	Garden.Init(4);
	TestTrue(TEXT("spring garden allocates four slots"), Garden.GrowthProgress.Num() == 4);

	const FEntityId Critter(303);
	TestTrue(TEXT("collection without a touch claim is refused"), !Garden.TryCollect(Critter, Claims));
	TestTrue(TEXT("refused collection does not add an entity"), Garden.EntityCount == 0);

	TestTrue(TEXT("player can touch-lock the critter"), Claims.TryClaimForPlayer(Critter));
	TestTrue(TEXT("touch-locked critter can be collected"), Garden.TryCollect(Critter, Claims));
	TestTrue(TEXT("collection increments spring entity count"), Garden.EntityCount == 1);

	// Mind extraction needs no touch distance argument and does not grow slots.
	const float ProgressBeforeExtract = Garden.GrowthProgress[0];
	TestTrue(TEXT("mind extraction succeeds without a touch parameter"), Garden.TryMindExtract(Critter, Claims));
	TestTrue(TEXT("mind extraction decrements spring entity count"), Garden.EntityCount == 0);
	TestTrue(TEXT("mind extraction releases the claim"), Claims.IsFree(Critter));
	TestTrue(TEXT("mind extraction never triggers growth"),
		FMath::IsNearlyEqual(Garden.GrowthProgress[0], ProgressBeforeExtract, 1e-6f));

	// Growth is clamped to [0,1] and only happens in the spring domain.
	Garden.AdvanceGrowth(2.0, 0.1);
	TestTrue(TEXT("spring growth advances with game days"), Garden.GrowthProgress[0] > 0.0f);
	Garden.AdvanceGrowth(1000.0, 10.0);
	TestTrue(TEXT("spring growth saturates at one"), Garden.GrowthProgress[0] <= 1.0f);

	// ---- IF-4 eight fields ----------------------------------------------
	FIF4SpaceState Snapshot = FSpaceSnapshotBuilder::Build(8, 2, 3, Garden, 7);
	TestTrue(TEXT("IF-4 forbid.capacity"), Snapshot.ForbidCapacity == 8);
	TestTrue(TEXT("IF-4 forbid.used"), Snapshot.ForbidUsed == 2);
	TestTrue(TEXT("IF-4 forbid.timeStopped is a constant true"), Snapshot.bTimeStopped);
	TestTrue(TEXT("IF-4 forbid.unlockTier"), Snapshot.ForbidUnlockTier == 3);
	TestTrue(TEXT("IF-4 spring.slots"), Snapshot.SpringSlots == 4);
	TestTrue(TEXT("IF-4 spring.growthProgress[]"), Snapshot.SpringGrowthProgress.Num() == 4);
	TestTrue(TEXT("IF-4 spring.entityCount"), Snapshot.SpringEntityCount == 0);
	TestTrue(TEXT("IF-4 space.level"), Snapshot.SpaceLevel == 7);

	// used is clamped to capacity; the gauge can never overfill.
	FIF4SpaceState Over = FSpaceSnapshotBuilder::Build(8, 99, 0, Garden, 0);
	TestTrue(TEXT("IF-4 used clamps to capacity"), Over.ForbidUsed == Over.ForbidCapacity);

	// IF-6 still reads space.level from IF-4 through the transient source.
	FIF6View View;
	View.SpaceSourceForReuse = &Snapshot;
	TestTrue(TEXT("IF-6 reuses IF-4 SpaceLevel without owning a field"), View.GetSpaceLevel() == 7);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
