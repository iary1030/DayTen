#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/City/DTCityLogic.h"
#include "../Core/Endgame/DTEndgameLogic.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenCityEndgameTest,
	TEXT("DayTen.Core.City.RebuildTiersAndEndgame"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenCityEndgameTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;

	// ---- 1. Six fictional sites, S0-S3 state transitions (not levels) ----
	FCityState City;
	DTCityLogic::InitCity(City, Tuning);
	TestTrue(TEXT("six fictional sites SITE_00..SITE_05 initialized"),
		City.Sites.Num() == Tuning.CitySiteCount &&
		City.Sites[0].SiteName == FName(TEXT("SITE_00")) &&
		City.Sites[0].SiteId == FEntityId(1) &&
		City.Sites[5].SiteName == FName(TEXT("SITE_05")) &&
		City.Sites[5].SiteId == FEntityId(6));
	TestTrue(TEXT("all sites start at S0 with zero rebuild progress"),
		DTCityLogic::RebuildRate(City) == 0.0f &&
		DTCityLogic::CountRecoveredSites(City) == 0);

	const FIF3CityState Initial = DTCityLogic::BuildSnapshot(City, Tuning);
	TestTrue(TEXT("IF-3 five fields start clean"),
		Initial.RebuildRate == 0.0f &&
		Initial.SiteStates.Num() == Tuning.CitySiteCount &&
		FMath::IsNearlyEqual(Initial.StructureIntegrity,
			static_cast<float>(Tuning.CityMaxIntegrity), 1e-4f) &&
		Initial.RecoveredSites == 0 &&
		Initial.LevelCapRegion == FDayTenMath::RegionLevelCap(0, Tuning));

	// ---- 2. REC_tier[] = 0/30/60/100% thresholds -------------------------
	TestTrue(TEXT("S0/S1/S2/S3 thresholds are 0/30/60/100%"),
		DTCityLogic::TierForProgress(0.29f, Tuning) == ESiteTier::S0 &&
		DTCityLogic::TierForProgress(0.30f, Tuning) == ESiteTier::S1 &&
		DTCityLogic::TierForProgress(0.59f, Tuning) == ESiteTier::S1 &&
		DTCityLogic::TierForProgress(0.60f, Tuning) == ESiteTier::S2 &&
		DTCityLogic::TierForProgress(0.99f, Tuning) == ESiteTier::S2 &&
		DTCityLogic::TierForProgress(1.00f, Tuning) == ESiteTier::S3);
	TestTrue(TEXT("SetSiteRebuildProgress updates tier and progress"),
		DTCityLogic::SetSiteRebuildProgress(City, FName(TEXT("SITE_00")), 0.6f, Tuning) &&
		City.Sites[0].Tier == ESiteTier::S2 &&
		FMath::IsNearlyEqual(City.Sites[0].RebuildProgress, 0.6f, 1e-5f));
	TestTrue(TEXT("unknown site id is rejected"),
		!DTCityLogic::SetSiteRebuildProgress(City, FName(TEXT("SITE_99")), 1.0f, Tuning));

	// ---- 3. RebuildRate = sum(site progress)/6; only all S3 -> 1.0 -------
	DTCityLogic::InitCity(City, Tuning);
	for (int32 i = 0; i < 3; ++i)
	{
		DTCityLogic::SetSiteRebuildProgress(City,
			FName(*FString::Printf(TEXT("SITE_%02d"), i)), 1.0f, Tuning);
	}
	TestTrue(TEXT("3 of 6 sites at S3 gives rebuildRate 0.5"),
		FMath::IsNearlyEqual(DTCityLogic::RebuildRate(City), 0.5f, 1e-5f) &&
		DTCityLogic::CountRecoveredSites(City) == 3);
	TestTrue(TEXT("partial recovery is not victory"),
		!DTEndgameLogic::IsVictory(DTCityLogic::BuildSnapshot(City, Tuning), Tuning));
	for (int32 i = 3; i < 6; ++i)
	{
		DTCityLogic::SetSiteRebuildProgress(City,
			FName(*FString::Printf(TEXT("SITE_%02d"), i)), 1.0f, Tuning);
	}
	const FIF3CityState Full = DTCityLogic::BuildSnapshot(City, Tuning);
	TestTrue(TEXT("all S3 yields rebuildRate 1.0 and 6 recovered sites"),
		FMath::IsNearlyEqual(Full.RebuildRate, 1.0f, 1e-6f) &&
		Full.RecoveredSites == Tuning.CitySiteCount);
	TestTrue(TEXT("region level cap scales with recovered sites (knob 2)"),
		Full.LevelCapRegion == FDayTenMath::RegionLevelCap(
			Tuning.CitySiteCount, Tuning) &&
		Full.LevelCapRegion > Initial.LevelCapRegion);

	// ---- 4. Three separate damage sources + repair + zero destruction ----
	DTCityLogic::InitCity(City, Tuning);
	DTCityLogic::ApplyDamage(City, ECityDamageSource::Flood, 5.0f, Tuning);
	DTCityLogic::ApplyDamage(City, ECityDamageSource::HordeAssault, 10.0f, Tuning);
	DTCityLogic::ApplyDamage(City, ECityDamageSource::NpcBreakIn, 15.0f, Tuning);
	TestTrue(TEXT("structure integrity is reduced per source"),
		FMath::IsNearlyEqual(City.StructureIntegrity,
			static_cast<float>(Tuning.CityMaxIntegrity) - 30.0f, 1e-4f) &&
		FMath::IsNearlyEqual(City.DamageByFlood, 5.0f, 1e-4f) &&
		FMath::IsNearlyEqual(City.DamageByHorde, 10.0f, 1e-4f) &&
		FMath::IsNearlyEqual(City.DamageByNpc, 15.0f, 1e-4f));
	DTCityLogic::Repair(City, 10.0f, Tuning);
	TestTrue(TEXT("repair restores integrity up to max"),
		FMath::IsNearlyEqual(City.StructureIntegrity, 80.0f, 1e-4f));
	DTCityLogic::ApplyDamage(City, ECityDamageSource::NpcBreakIn, 100.0f, Tuning);
	TestTrue(TEXT("integrity reaching zero destroys the structure"),
		City.StructureIntegrity == 0.0f && City.bDestroyed);
	DTCityLogic::Repair(City, 10.0f, Tuning);
	TestTrue(TEXT("destroyed core cannot be healed from zero"),
		City.StructureIntegrity == 0.0f && City.bDestroyed);

	// ---- 5. Victory double condition + site loss rollback ----------------
	TestTrue(TEXT("double victory condition requires rate AND recovered sites"),
		DTEndgameLogic::IsVictory(Full, Tuning) &&
		!DTEndgameLogic::IsVictory(Initial, Tuning));
	{
		FIF3CityState Inconsistent = Full;
		Inconsistent.RecoveredSites = Tuning.CitySiteCount - 1;
		TestTrue(TEXT("rebuildRate 1.0 with one site unrecovered blocks victory"),
			!DTEndgameLogic::IsVictory(Inconsistent, Tuning));
		Inconsistent = Full;
		Inconsistent.RebuildRate = 1.0f - 0.01f;
		TestTrue(TEXT("all sites recovered with rate < 1 blocks victory"),
			!DTEndgameLogic::IsVictory(Inconsistent, Tuning));
	}
	DTCityLogic::SetSiteRebuildProgress(City, FName(TEXT("SITE_00")), 1.0f, Tuning);
	for (int32 i = 1; i < 6; ++i)
	{
		DTCityLogic::SetSiteRebuildProgress(City,
			FName(*FString::Printf(TEXT("SITE_%02d"), i)), 1.0f, Tuning);
	}
	const FIF3CityState VictoryAgain = DTCityLogic::BuildSnapshot(City, Tuning);
	TestTrue(TEXT("restoring all sites reaches victory again"),
		DTEndgameLogic::IsVictory(VictoryAgain, Tuning));
	DTCityLogic::SetSiteRebuildProgress(City, FName(TEXT("SITE_00")), 0.5f, Tuning);
	TestTrue(TEXT("site loss rolls back the victory condition"),
		!DTEndgameLogic::IsVictory(DTCityLogic::BuildSnapshot(City, Tuning), Tuning));

	// ---- 6. IF-1/2/3 unique producers, no IF-7 ---------------------------
	TestTrue(TEXT("IF-3 producer is CORE-City"),
		IFExpectedProducer(EIFKind::IF3_City) == FName(TEXT("CORE-City")) &&
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF3_City,
			IFExpectedProducer(EIFKind::IF3_City)));
	TestTrue(TEXT("producer ids are distinct across IF-1/2/3"),
		IFExpectedProducer(EIFKind::IF1_Horde) != IFExpectedProducer(EIFKind::IF2_Disaster) &&
		IFExpectedProducer(EIFKind::IF2_Disaster) != IFExpectedProducer(EIFKind::IF3_City) &&
		IFExpectedProducer(EIFKind::IF1_Horde) != IFExpectedProducer(EIFKind::IF3_City));
	TestTrue(TEXT("wrong producer id is rejected for IF-3"),
		!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF3_City,
			IFExpectedProducer(EIFKind::IF1_Horde)));
	TestTrue(TEXT("interface table still stops at IF-6"),
		static_cast<uint8>(EIFKind::IF6_AbilityNuclei) == 5);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
