#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Social/DTNpcSocialRaidLogic.h"
#include "../Core/AbilityNuclei/DTNucleiLedger.h"
#include "../FND/DataConfig/FNDDataConfigTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenIf5RaidAlertTest,
	TEXT("DayTen.Core.Social.If5RaidAlertMapping"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenIf5RaidAlertTest::RunTest(const FString& Parameters)
{
	FNucleiRaidSource Source;
	Source.NpcId = FEntityId(4242);
	Source.SceneType = FName(TEXT("NPC_Raid"));
	Source.AzimuthDeg = 137.5f;
	Source.Timestamp = 216000ULL;

	// Field-for-field mapping: no new IF, no dropped field.
	const FAttackAlert Alert = DTNpcSocialRaidLogic::MapRaidSourceToAlert(Source);
	TestTrue(TEXT("AttackerId maps from NpcId"), Alert.AttackerId == Source.NpcId);
	TestTrue(TEXT("SceneType maps verbatim"), Alert.SceneType == FName(TEXT("NPC_Raid")));
	TestTrue(TEXT("AzimuthDeg maps verbatim"), FMath::IsNearlyEqual(Alert.AzimuthDeg, 137.5f, 1e-5f));
	TestTrue(TEXT("Timestamp maps from the clock tick"), Alert.Timestamp == 216000ULL);

	// Applying to IF-5 writes only AttackAlert; every other field stays default.
	FIF5NpcSocialState Snapshot;
	DTNpcSocialRaidLogic::ApplyRaidSourceToIf5(Snapshot, Source);
	TestTrue(TEXT("IF-5 attack.alert receives the mapped attacker"),
		Snapshot.AttackAlert.AttackerId == FEntityId(4242));
	TestTrue(TEXT("relation state stays default"), Snapshot.RelationState == ERelationState::Neutral);
	TestTrue(TEXT("relation vector stays default"),
		FMath::IsNearlyEqual(Snapshot.RelationVec.Affinity, 0.0f) &&
		FMath::IsNearlyEqual(Snapshot.RelationVec.Trust, 0.0f) &&
		FMath::IsNearlyEqual(Snapshot.RelationVec.Hatred, 0.0f));
	TestTrue(TEXT("behaviour state stays default"), Snapshot.BehaviorState == EBehaviorState::Fighting);
	TestTrue(TEXT("health tier stays default"), Snapshot.HealthTier == EHealthTier::Healthy);
	TestTrue(TEXT("needs stay default"),
		FMath::IsNearlyEqual(Snapshot.Needs.Hunger, 0.0f) &&
		FMath::IsNearlyEqual(Snapshot.Needs.Safety, 0.0f) &&
		FMath::IsNearlyEqual(Snapshot.Needs.Supply, 0.0f) &&
		FMath::IsNearlyEqual(Snapshot.Needs.Social, 0.0f));
	TestTrue(TEXT("memory marks stay empty"), Snapshot.MemoryMarks.Num() == 0);
	TestTrue(TEXT("intent stays empty"), Snapshot.Intent == NAME_None);

	// Idempotent: the same source applied twice cannot accumulate or drift.
	DTNpcSocialRaidLogic::ApplyRaidSourceToIf5(Snapshot, Source);
	TestTrue(TEXT("repeated apply keeps the same attacker"), Snapshot.AttackAlert.AttackerId == Source.NpcId);
	TestTrue(TEXT("repeated apply keeps the same scene"), Snapshot.AttackAlert.SceneType == Source.SceneType);
	TestTrue(TEXT("repeated apply keeps the same azimuth"),
		FMath::IsNearlyEqual(Snapshot.AttackAlert.AzimuthDeg, 137.5f, 1e-5f));
	TestTrue(TEXT("repeated apply keeps the same timestamp"), Snapshot.AttackAlert.Timestamp == Source.Timestamp);

	// A second raid source overwrites the single alert slot, as IF-5 defines.
	FNucleiRaidSource Second;
	Second.NpcId = FEntityId(999);
	Second.SceneType = FName(TEXT("NPC_Raid_2"));
	Second.AzimuthDeg = 12.0f;
	Second.Timestamp = 432000ULL;
	DTNpcSocialRaidLogic::ApplyRaidSourceToIf5(Snapshot, Second);
	TestTrue(TEXT("new raid replaces attacker id"), Snapshot.AttackAlert.AttackerId == FEntityId(999));
	TestTrue(TEXT("new raid replaces timestamp"), Snapshot.AttackAlert.Timestamp == 432000ULL);

	// Default / invalid identity is safe: no dereference, no crash, zero id.
	FNucleiRaidSource EmptySource;
	FIF5NpcSocialState EmptySnapshot;
	DTNpcSocialRaidLogic::ApplyRaidSourceToIf5(EmptySnapshot, EmptySource);
	TestTrue(TEXT("default source maps to zero attacker id"), EmptySnapshot.AttackAlert.AttackerId == FEntityId());
	TestTrue(TEXT("default source maps to no scene"), EmptySnapshot.AttackAlert.SceneType == NAME_None);
	TestTrue(TEXT("default source maps to zero azimuth"),
		FMath::IsNearlyEqual(EmptySnapshot.AttackAlert.AzimuthDeg, 0.0f));
	TestTrue(TEXT("default source maps to zero timestamp"), EmptySnapshot.AttackAlert.Timestamp == 0ULL);

	// Failed raid transactions leave the outgoing source untouched, so the
	// subscriber has nothing meaningful to map. No GameplayTag is created here.
	FNucleiLedgerState Ledger; // no ability unlocked -> protect_window rejects
	FNucleiTransfer Transfer;
	FRaidRecord OutRecord;
	FNucleiRaidSource OutSource;
	FRaidContext Context;
	Context.NpcId = FEntityId(77);
	Context.StockLevel = 3;
	Context.Need = 100;
	Context.Requested = 50;
	Context.NowTick = 1000ULL;
	const FDayTenTuning Tuning;
	TestTrue(TEXT("protected raid is rejected by the pure ledger"),
		Ledger.RaidNuclei(Context, Tuning, Transfer, OutRecord, OutSource) == ENucleiTxResult::ProtectedWindow);
	TestTrue(TEXT("failed raid emits no source identity"), OutSource.NpcId == FEntityId());
	TestTrue(TEXT("failed raid emits no source timestamp"), OutSource.Timestamp == 0ULL);

	const FAttackAlert NoAlert = DTNpcSocialRaidLogic::MapRaidSourceToAlert(OutSource);
	TestTrue(TEXT("mapping a failed-raid source stays harmless"),
		NoAlert.AttackerId == FEntityId() && NoAlert.Timestamp == 0ULL);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
