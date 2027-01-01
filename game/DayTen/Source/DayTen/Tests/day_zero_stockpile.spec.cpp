#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Space/DTSpaceLogic.h"
#include "../Core/Space/DTSpaceSubsystem.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"
#include "../FND/Contracts/FNDContractsTypes.h"
#include "../Gameplay/DayTenLootItem.h"
#include "../Gameplay/DayTenLootTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenDayZeroStockpileTest,
	TEXT("DayTen.Playable.DayZeroStockpileTouch"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenDayZeroStockpileTest::RunTest(const FString& Parameters)
{
	// ---- Touch radius gate ----------------------------------------------
	const FVector PlayerLoc(0.0f, 0.0f, 88.0f);
	const FVector NearLoc(120.0f, 0.0f, 50.0f);
	const FVector FarLoc(360.0f, 0.0f, 50.0f);
	TestTrue(TEXT("loot within touch radius is reachable"),
		DayTenLootLogic::IsWithinTouchRadius(PlayerLoc, NearLoc, 180.0f));
	TestTrue(TEXT("loot beyond touch radius is rejected"),
		!DayTenLootLogic::IsWithinTouchRadius(PlayerLoc, FarLoc, 180.0f));
	TestTrue(TEXT("non-positive touch radius rejects everything"),
		!DayTenLootLogic::IsWithinTouchRadius(PlayerLoc, NearLoc, 0.0f));

	const ADayTenLootItem* LootCdo = GetDefault<ADayTenLootItem>();
	TestNotNull(TEXT("ADayTenLootItem CDO exists"), LootCdo);
	TestTrue(TEXT("default touch radius matches interaction spec"),
		LootCdo && FMath::IsNearlyEqual(LootCdo->TouchRadius, 180.0f, 1e-3f));
	TestTrue(TEXT("loot actor carries DayTenLootItem tag for idempotent spawn"),
		LootCdo && LootCdo->ActorHasTag(FName(TEXT("DayTenLootItem"))));

	// ---- Dual-space routing by kind -------------------------------------
	TestTrue(TEXT("precious metal routes to forbidden space"),
		DayTenLootLogic::SpaceTargetForKind(ELootKind::PreciousMetal) == ELootSpaceTarget::Forbidden);
	TestTrue(TEXT("antique routes to forbidden space"),
		DayTenLootLogic::SpaceTargetForKind(ELootKind::Antique) == ELootSpaceTarget::Forbidden);
	TestTrue(TEXT("jade routes to forbidden space"),
		DayTenLootLogic::SpaceTargetForKind(ELootKind::Jade) == ELootSpaceTarget::Forbidden);
	TestTrue(TEXT("non-mutant plant routes to spring space"),
		DayTenLootLogic::SpaceTargetForKind(ELootKind::NonMutantPlant) == ELootSpaceTarget::Spring);
	TestTrue(TEXT("non-mutant animal routes to spring space"),
		DayTenLootLogic::SpaceTargetForKind(ELootKind::NonMutantAnimal) == ELootSpaceTarget::Spring);
	TestTrue(TEXT("prompt distinguishes store from touch-collect"),
		FCString::Strcmp(DayTenLootLogic::PromptVerbForKind(ELootKind::Jade), TEXT("[E] STORE")) == 0 &&
		FCString::Strcmp(DayTenLootLogic::PromptVerbForKind(ELootKind::NonMutantAnimal), TEXT("[E] TOUCH-COLLECT")) == 0);

	// ---- Living entity refusal + player touch claim ---------------------
	UDTSpaceSubsystem* Space = NewObject<UDTSpaceSubsystem>();
	TestNotNull(TEXT("CORE-Space subsystem instantiates"), Space);
	const FEntityId PlayerBody(1);
	const FEntityId Critter(2001);
	TestTrue(TEXT("living player body is refused forbidden-space entry"),
		!Space->TryEnterForbidden(PlayerBody, true));
	TestTrue(TEXT("non-living consciousness projection is allowed"),
		Space->TryEnterForbidden(PlayerBody, false));
	TestTrue(TEXT("player acquires exclusive touch claim"),
		Space->TryAcquireTouchClaim(Critter));
	TestTrue(TEXT("second touch claim on same entity is refused"),
		!Space->TryAcquireTouchClaim(Critter));
	TestTrue(TEXT("claim registry records player ownership"),
		Space->GetClaims().IsClaimedByPlayer(Critter));

	// Hostile claim blocks spring collection until released.
	FEntityClaimRegistry Claims;
	FSpringGardenState Garden;
	Garden.Init(4);
	const FEntityId HostileCritter(2002);
	TestTrue(TEXT("hostile takes an unattended claim"), Claims.TryClaimForHostile(HostileCritter));
	TestTrue(TEXT("hostile-claimed critter cannot be touch-collected"), !Garden.TryCollect(HostileCritter, Claims));
	Claims.Release(HostileCritter);
	TestTrue(TEXT("player claims after hostile release"), Claims.TryClaimForPlayer(HostileCritter));
	TestTrue(TEXT("player-claimed critter touch-collects into spring"), Garden.TryCollect(HostileCritter, Claims));
	TestTrue(TEXT("spring entity count reflects touch collection"), Garden.EntityCount == 1);
	TestTrue(TEXT("mind extraction works without a touch distance argument"), Garden.TryMindExtract(HostileCritter, Claims));
	TestTrue(TEXT("mind extraction returns entity count to zero"), Garden.EntityCount == 0);

	// ---- D48 task timer never freezes -----------------------------------
	const float TaskRemaining = UDTSpaceSubsystem::AdvanceTaskTimer(30.0f, 3600.0);
	TestTrue(TEXT("D48 task timer advances in the time-stopped domain"), TaskRemaining < 30.0f);
	TestTrue(TEXT("D48 static route matches pure rule"),
		FMath::IsNearlyEqual(TaskRemaining, FSpatialTimeRules::AdvanceTaskTimer(30.0f, 3600.0), 1e-5f));
	TestTrue(TEXT("stored physical decay freezes while task timer advances"),
		FMath::IsNearlyEqual(FSpatialTimeRules::AdvancePhysicalTimer(30.0f, 3600.0, true), 30.0f, 1e-5f));

	// ---- IF-4 sole producer and snapshot consistency --------------------
	TestTrue(TEXT("IF-4 producer is CORE-Space"),
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF4_Space, IFExpectedProducer(EIFKind::IF4_Space)));
	TestTrue(TEXT("IF-4 rejects a foreign producer"),
		!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF4_Space, FName(TEXT("PRES-HUD"))));
	const FIF4SpaceState Snapshot = FSpaceSnapshotBuilder::Build(8, 3, 0, Garden, 1);
	TestTrue(TEXT("IF-4 snapshot matches forbidden used/capacity and level 1"),
		Snapshot.ForbidCapacity == 8 && Snapshot.ForbidUsed == 3 && Snapshot.SpaceLevel == 1);
	TestTrue(TEXT("IF-4 bTimeStopped remains true"), Snapshot.bTimeStopped);
	TestTrue(TEXT("IF-4 spring slots survive collection"), Snapshot.SpringSlots == 4);
	TestTrue(TEXT("IF-4 spring entity count matches garden"), Snapshot.SpringEntityCount == Garden.EntityCount);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
