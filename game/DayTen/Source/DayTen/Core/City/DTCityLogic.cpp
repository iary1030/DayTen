#include "DTCityLogic.h"

void DTCityLogic::InitCity(FCityState& State, const FDayTenTuning& Tuning)
{
	State.Sites.Reset();
	const int32 SiteCount = FMath::Max(1, Tuning.CitySiteCount);
	State.Sites.Reserve(SiteCount);
	for (int32 i = 0; i < SiteCount; ++i)
	{
		FSiteRecord Site;
		Site.SiteId = FEntityId(static_cast<uint64>(i + 1));
		Site.SiteName = FName(*FString::Printf(TEXT("SITE_%02d"), i));
		Site.Tier = ESiteTier::S0;
		Site.RebuildProgress = 0.0f;
		State.Sites.Add(Site);
	}
	State.StructureIntegrity = static_cast<float>(Tuning.CityMaxIntegrity);
	State.bDestroyed = false;
	State.DamageByFlood = 0.0f;
	State.DamageByHorde = 0.0f;
	State.DamageByNpc = 0.0f;
}

ESiteTier DTCityLogic::TierForProgress(float Progress, const FDayTenTuning& Tuning)
{
	const float P = FMath::Clamp(Progress, 0.0f, 1.0f);
	if (P >= static_cast<float>(Tuning.CityRecoverThresholdS3))
	{
		return ESiteTier::S3;
	}
	if (P >= static_cast<float>(Tuning.CityRecoverThresholdS2))
	{
		return ESiteTier::S2;
	}
	if (P >= static_cast<float>(Tuning.CityRecoverThresholdS1))
	{
		return ESiteTier::S1;
	}
	return ESiteTier::S0;
}

bool DTCityLogic::SetSiteRebuildProgress(FCityState& State, FName SiteId,
	float Progress, const FDayTenTuning& Tuning)
{
	for (FSiteRecord& Site : State.Sites)
	{
		if (Site.SiteName == SiteId)
		{
			Site.RebuildProgress = FMath::Clamp(Progress, 0.0f, 1.0f);
			Site.Tier = TierForProgress(Site.RebuildProgress, Tuning);
			return true;
		}
	}
	return false;
}

void DTCityLogic::ApplyDamage(FCityState& State, ECityDamageSource Source,
	float Amount, const FDayTenTuning& Tuning)
{
	const float Delta = FMath::Max(0.0f, Amount);
	if (Delta <= 0.0f)
	{
		return;
	}
	const float MaxIntegrity = static_cast<float>(Tuning.CityMaxIntegrity);
	const float Applied = FMath::Min(Delta, State.StructureIntegrity);
	State.StructureIntegrity = FMath::Clamp(State.StructureIntegrity - Delta, 0.0f, MaxIntegrity);
	switch (Source)
	{
	case ECityDamageSource::Flood:        State.DamageByFlood += Applied; break;
	case ECityDamageSource::HordeAssault: State.DamageByHorde += Applied; break;
	case ECityDamageSource::NpcBreakIn:   State.DamageByNpc += Applied; break;
	default: break;
	}
	State.bDestroyed = State.StructureIntegrity <= 0.0f;
}

void DTCityLogic::Repair(FCityState& State, float Amount, const FDayTenTuning& Tuning)
{
	// A destroyed core must be rebuilt rather than healed back from zero.
	if (State.bDestroyed)
	{
		return;
	}
	const float MaxIntegrity = static_cast<float>(Tuning.CityMaxIntegrity);
	State.StructureIntegrity = FMath::Clamp(
		State.StructureIntegrity + FMath::Max(0.0f, Amount), 0.0f, MaxIntegrity);
}

int32 DTCityLogic::CountRecoveredSites(const FCityState& State)
{
	int32 Count = 0;
	for (const FSiteRecord& Site : State.Sites)
	{
		if (Site.Tier == ESiteTier::S3)
		{
			++Count;
		}
	}
	return Count;
}

float DTCityLogic::RebuildRate(const FCityState& State)
{
	if (State.Sites.Num() == 0)
	{
		return 0.0f;
	}
	double Sum = 0.0;
	for (const FSiteRecord& Site : State.Sites)
	{
		Sum += FMath::Clamp(static_cast<double>(Site.RebuildProgress), 0.0, 1.0);
	}
	return static_cast<float>(FMath::Clamp(Sum / static_cast<double>(State.Sites.Num()), 0.0, 1.0));
}

int32 DTCityLogic::LevelCapRegion(const FCityState& State, const FDayTenTuning& Tuning)
{
	// RecoveredTier is the count of fully rebuilt S3 sites (0..SiteCount);
	// cap only limits spawning, never blocks tracking enemies (07 GDD section 3.3).
	return FDayTenMath::RegionLevelCap(CountRecoveredSites(State), Tuning);
}

FIF3CityState DTCityLogic::BuildSnapshot(const FCityState& State, const FDayTenTuning& Tuning)
{
	FIF3CityState Snapshot;
	Snapshot.RebuildRate = RebuildRate(State);
	Snapshot.SiteStates.Reserve(State.Sites.Num());
	for (const FSiteRecord& Site : State.Sites)
	{
		FSiteState Entry;
		Entry.SiteId = Site.SiteId;
		Entry.Tier = Site.Tier;
		Snapshot.SiteStates.Add(Entry);
	}
	Snapshot.StructureIntegrity = State.StructureIntegrity;
	Snapshot.RecoveredSites = CountRecoveredSites(State);
	Snapshot.LevelCapRegion = LevelCapRegion(State, Tuning);
	return Snapshot;
}

bool DTCityLogic::SameSnapshot(const FIF3CityState& A, const FIF3CityState& B)
{
	if (A.SiteStates.Num() != B.SiteStates.Num() ||
		A.RecoveredSites != B.RecoveredSites ||
		A.LevelCapRegion != B.LevelCapRegion ||
		!FMath::IsNearlyEqual(A.RebuildRate, B.RebuildRate, 1e-5f) ||
		!FMath::IsNearlyEqual(A.StructureIntegrity, B.StructureIntegrity, 1e-4f))
	{
		return false;
	}
	for (int32 i = 0; i < A.SiteStates.Num(); ++i)
	{
		if (A.SiteStates[i].SiteId != B.SiteStates[i].SiteId ||
			A.SiteStates[i].Tier != B.SiteStates[i].Tier)
		{
			return false;
		}
	}
	return true;
}
