#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include <type_traits>
#include <utility>

#include "../FND/Contracts/FNDContractsTypes.h"
#include "../FND/DataConfig/FNDDataConfigTypes.h"
#include "../Core/AbilityNuclei/DTNucleiLedger.h"

#if WITH_AUTOMATION_WORKER

namespace
{
	// Compile-time proof that IF-6 does not declare a SpaceLevel data member.
	template <typename T, typename = void>
	struct HasSpaceLevelField : std::false_type {};

	template <typename T>
	struct HasSpaceLevelField<T, decltype(void(std::declval<T&>().SpaceLevel))> : std::true_type {};

	// Compile-time proof that IF-6 does not duplicate IF-5 role state.
	template <typename T, typename = void>
	struct HasIf5IdentityField : std::false_type {};

	template <typename T>
	struct HasIf5IdentityField<T, decltype(void(std::declval<T&>().AttackAlert))> : std::true_type {};
}

static_assert(!HasSpaceLevelField<FIF6View>::value,
	"IF-6 must not declare SpaceLevel; read it live from IF-4 (ADR-002 decision 3).");
static_assert(!HasIf5IdentityField<FIF6View>::value,
	"IF-6 must not duplicate IF-5 identity or attack.alert state.");
static_assert(std::is_same<decltype(FNpcAwakened::NpcId), decltype(FAttackAlert::AttackerId)>::value,
	"npc.awakened[].npcId must be the same FEntityId key used by IF-5.");

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenIf6ViewReuseTest,
	TEXT("DayTen.Core.Nuclei.If6ViewReuse"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenIf6ViewReuseTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;

	// The builder copies the ten IF-6 field groups and never copies SpaceLevel.
	FNucleiLedgerState Ledger;
	const FGameplayTag AbilityId = FGameplayTag::RequestGameplayTag(TEXT("Ability.Reuse.Probe"));

	FAbilityProgress Ability;
	Ability.AbilityId = AbilityId;
	Ability.Level = 2;
	Ledger.Abilities.Add(Ability);
	Ledger.AddStock(3, 40, Tuning);
	Ledger.LockStock(3, 12, Tuning);

	FRaidRecord Raid;
	Raid.NpcId = FEntityId(88);
	Raid.L = 3;
	Raid.Count = 7;
	Raid.Timestamp = 216000ULL;
	Ledger.RaidLog.Add(Raid);

	FEnemyLevel EnemyLevel;
	EnemyLevel.EntityId = FEntityId(9);
	EnemyLevel.Kind = FName(TEXT("Zombie"));
	EnemyLevel.Level = 6;
	Ledger.EnemyLevels.Add(EnemyLevel);

	FEnemyAwakened EnemyAwakened;
	EnemyAwakened.EntityId = FEntityId(10);
	EnemyAwakened.Kind = FName(TEXT("MutantPlant"));
	EnemyAwakened.Rate = 0.5;
	Ledger.EnemyAwakened.Add(EnemyAwakened);

	FNpcAwakened NpcAwakened;
	NpcAwakened.NpcId = FEntityId(77);
	NpcAwakened.AbilityId = AbilityId;
	NpcAwakened.Level = 3;
	Ledger.NpcAwakened.Add(NpcAwakened);

	FUpgradeStage Stage;
	Stage.Kind = FName(TEXT("Nuclei"));
	Stage.StageValue = 4;
	Ledger.UpgradeStages.Add(Stage);

	FIF6View View = FNucleiViewBuilder::Build(Ledger);
	TestTrue(TEXT("view carries player.abilities[]"), View.PlayerAbilities.Num() == 1);
	TestTrue(TEXT("view keeps three ability slots"), View.AbilitySlotsMax == 3);
	TestTrue(TEXT("view carries nuclei.byLevel[]"), View.NucleiByLevel.Num() == 1 && View.NucleiByLevel[0].Count == 40);
	TestTrue(TEXT("view carries nuclei.locked[] with owner"), View.NucleiLocked.Num() == 1 && View.NucleiLocked[0].LockedBy == FEntityId(1));
	TestTrue(TEXT("view carries nuclei.raidLog[]"), View.RaidLog.Num() == 1 && View.RaidLog[0].NpcId == FEntityId(88));
	TestTrue(TEXT("view carries enemy.level[]"), View.EnemyLevels.Num() == 1 && View.EnemyLevels[0].Level == 6);
	TestTrue(TEXT("view carries enemy.awakened[]"), View.EnemyAwakened.Num() == 1);
	TestTrue(TEXT("view carries npc.awakened[]"), View.NpcAwakened.Num() == 1);
	TestTrue(TEXT("npc.awakened uses the IF-5 identity key"), View.NpcAwakened[0].NpcId == FEntityId(77));
	TestTrue(TEXT("view carries upgrade.stage[]"), View.UpgradeStages.Num() == 1 && View.UpgradeStages[0].StageValue == 4);
	TestTrue(TEXT("builder leaves the transient IF-4 source unbound"), View.SpaceSourceForReuse == nullptr);

	// Space level is resolved live: changing IF-4 changes IF-6 with no write.
	TestTrue(TEXT("unbound view reports zero space level"), View.GetSpaceLevel() == 0);
	FIF4SpaceState If4;
	If4.SpaceLevel = 7;
	View.SpaceSourceForReuse = &If4;
	TestTrue(TEXT("IF-6 resolves space level from IF-4"), View.GetSpaceLevel() == 7);
	If4.SpaceLevel = 9;
	TestTrue(TEXT("IF-6 follows IF-4 without a stored copy"), View.GetSpaceLevel() == 9);

	// One IF-5 identity key only; no relation / behaviour / need duplication.
	FIF5NpcSocialState If5;
	If5.AttackAlert.AttackerId = NpcAwakened.NpcId;
	TestTrue(TEXT("npc.awakened npcId matches IF-5 attacker identity"),
		If5.AttackAlert.AttackerId == View.NpcAwakened[0].NpcId);

	// Debounce signal: only successful mutations bump the ledger revision.
	const uint32 RevisionBefore = Ledger.Revision;
	FNucleiTransfer Transfer;
	FRaidRecord OutRecord;
	FNucleiRaidSource OutSource;
	FRaidContext Blocked;
	Blocked.NpcId = FEntityId(88);
	Blocked.StockLevel = 3;
	Blocked.Need = 100;
	Blocked.Requested = 50;
	Blocked.NowTick = 1000ULL;
	const ENucleiTxResult BlockedResult = Ledger.RaidNuclei(Blocked, Tuning, Transfer, OutRecord, OutSource);
	TestTrue(TEXT("raid with only 12 locked against a request of 50 is blocked"),
		BlockedResult == ENucleiTxResult::InsufficientStock);
	TestTrue(TEXT("failed transaction does not change the revision used for debounce"),
		Ledger.Revision == RevisionBefore);
	Ledger.AddStock(3, 1, Tuning);
	TestTrue(TEXT("successful mutation bumps the revision"), Ledger.Revision == RevisionBefore + 1);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
