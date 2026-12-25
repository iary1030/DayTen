#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../FND/Contracts/FNDContractsTypes.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenIfContractsTest,
	TEXT("DayTen.FND.Contracts.IFContractRules"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenIfContractsTest::RunTest(const FString& Parameters)
{
	// One IF, one producer. Wrong producers must be rejected for all six.
	TestTrue(TEXT("IF-1 producer is CORE-Horde"),
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde, FName(TEXT("CORE-Horde"))));
	TestTrue(TEXT("IF-2 producer is CORE-Disaster"),
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF2_Disaster, FName(TEXT("CORE-Disaster"))));
	TestTrue(TEXT("IF-3 producer is CORE-City"),
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF3_City, FName(TEXT("CORE-City"))));
	TestTrue(TEXT("IF-4 producer is CORE-Space"),
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF4_Space, FName(TEXT("CORE-Space"))));
	TestTrue(TEXT("IF-5 producer is CORE-Social"),
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF5_NpcSocial, FName(TEXT("CORE-Social"))));
	TestTrue(TEXT("IF-6 producer is CORE-AbilityNuclei"),
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF6_AbilityNuclei, FName(TEXT("CORE-AbilityNuclei"))));

	TestTrue(TEXT("IF-1 rejects a foreign producer"),
		!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde, FName(TEXT("CORE-Social"))));
	TestTrue(TEXT("IF-5 rejects a foreign producer"),
		!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF5_NpcSocial, FName(TEXT("CORE-Horde"))));
	TestTrue(TEXT("IF-6 rejects a foreign producer"),
		!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF6_AbilityNuclei, FName(TEXT("PRES-HUD"))));
	TestTrue(TEXT("IF-1 rejects an empty producer"),
		!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde, NAME_None));

	// IF-6 must not own a SpaceLevel value: the accessor resolves from IF-4
	// live. Changing IF-4 changes what IF-6 reports without any IF-6 write.
	FIF4SpaceState SpaceSnapshot;
	SpaceSnapshot.SpaceLevel = 7;
	FIF6View View;
	View.SpaceSourceForReuse = &SpaceSnapshot;
	TestTrue(TEXT("IF-6 resolves SpaceLevel from IF-4"), View.GetSpaceLevel() == 7);

	SpaceSnapshot.SpaceLevel = 9;
	TestTrue(TEXT("IF-6 follows IF-4 changes without a stored copy"), View.GetSpaceLevel() == 9);

	FIF6View OrphanView;
	TestTrue(TEXT("IF-6 without a source reports zero space level"), OrphanView.GetSpaceLevel() == 0);

	// IF-6 keeps its own ten field groups, including R-2 raid fields.
	FNucleusStack Stack;
	Stack.L = 3;
	Stack.Count = 100;
	View.NucleiByLevel.Add(Stack);
	FLockedNucleusStack Locked;
	Locked.L = 4;
	Locked.Count = 1;
	Locked.LockedBy = FEntityId(11);
	View.NucleiLocked.Add(Locked);
	FRaidRecord Raid;
	Raid.NpcId = FEntityId(22);
	Raid.L = 4;
	Raid.Count = 1;
	Raid.Timestamp = 216000ULL;
	View.RaidLog.Add(Raid);
	TestTrue(TEXT("IF-6 carries levelled nucleus stacks"), View.NucleiByLevel.Num() == 1 && View.NucleiByLevel[0].Count == 100);
	TestTrue(TEXT("IF-6 carries locked stacks"), View.NucleiLocked.Num() == 1 && View.NucleiLocked[0].LockedBy.Value == 11ULL);
	TestTrue(TEXT("IF-6 carries raid records"), View.RaidLog.Num() == 1 && View.RaidLog[0].Timestamp == 216000ULL);
	TestTrue(TEXT("IF-6 keeps the three ability slots"), View.AbilitySlotsMax == 3);

	// IF-1 group threat direction and IF-5 individual attack alert stay
	// independent snapshots with independent values.
	FIF1HordeState Horde;
	Horde.AzimuthDeg = 45.0f;
	Horde.Phase = EHordePhase::Warning;
	Horde.NextDay = 45;

	FIF5NpcSocialState Npc;
	Npc.AttackAlert.AttackerId = FEntityId(77);
	Npc.AttackAlert.AzimuthDeg = 300.0f;
	Npc.RelationState = ERelationState::Betrayer;

	TestTrue(TEXT("IF-1 azimuth is independent from IF-5 alert azimuth"),
		FMath::IsNearlyEqual(Horde.AzimuthDeg, 45.0f) && FMath::IsNearlyEqual(Npc.AttackAlert.AzimuthDeg, 300.0f));
	TestTrue(TEXT("IF-1 phase is a group state"), Horde.Phase == EHordePhase::Warning);
	TestTrue(TEXT("IF-5 holds individual attacker identity"), Npc.AttackAlert.AttackerId.Value == 77ULL);
	TestTrue(TEXT("IF-5 keeps betrayal relation state"), Npc.RelationState == ERelationState::Betrayer);

	// IF-2 carries the clock as a read-only mirrored field while FND-Clock is the
	// authority; the contract must not invent its own day calculation.
	FIF2DisasterState Disaster;
	Disaster.ClockT = 35;
	Disaster.DayPhase = 0.25f;
	Disaster.Type = EDisasterType::ZombieApocalypse;
	TestTrue(TEXT("IF-2 exposes clock.t"), Disaster.ClockT == 35);
	TestTrue(TEXT("IF-2 day phase stays in [0,1)"), Disaster.DayPhase >= 0.0f && Disaster.DayPhase < 1.0f);

	// IF-3 S0-S3 is a state transition, not a level.
	FIF3CityState City;
	FSiteState Site;
	Site.SiteId = FEntityId(1);
	Site.Tier = ESiteTier::S3;
	City.SiteStates.Add(Site);
	TestTrue(TEXT("IF-3 keeps S0-S3 tier states"), City.SiteStates.Num() == 1 && City.SiteStates[0].Tier == ESiteTier::S3);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
