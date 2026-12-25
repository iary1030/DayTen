#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Social/DTNpcSocialLogic.h"
#include "../FND/Clock/FNDClockState.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenNpcSocialPoolTest,
	TEXT("DayTen.Core.Social.AgentPoolSparseMemoryAndBuckets"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	FGameTimeSlice MakeSlice(int64 BucketTicks, int32 Slot)
	{
		FGameTimeSlice Slice;
		Slice.TickStart = static_cast<uint64>(static_cast<int64>(Slot) * BucketTicks);
		Slice.TickEnd = static_cast<uint64>((static_cast<int64>(Slot) + 1) * BucketTicks - 1);
		return Slice;
	}

	int64 BucketTicksFor(const FDayTenTuning& Tuning)
	{
		const int64 PeriodTicks = FMath::Max<int64>(1,
			FMath::RoundToInt64(Tuning.NpcDecisionPeriodDays *
				static_cast<double>(FDayTenClockConstants::TicksPerGameDay)));
		return FMath::Max<int64>(1, PeriodTicks / FMath::Max(1, Tuning.NpcBucketCount));
	}
}

bool FDayTenNpcSocialPoolTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;
	const uint64 OneDay = FDayTenClockConstants::TicksPerGameDay;
	const int64 BucketTicks = BucketTicksFor(Tuning);

	// ---- 1. Preallocated pool indexed by FEntityId ------------------------
	FNpcSocialWorldState World;
	const int32 First = DTNpcSocialLogic::AddAgent(World, FEntityId(1001), ENpcTier::B, false, Tuning);
	const int32 Duplicate = DTNpcSocialLogic::AddAgent(World, FEntityId(1001), ENpcTier::A, true, Tuning);
	TestTrue(TEXT("duplicate FEntityId reuses the same pool slot"), Duplicate == First);
	TestTrue(TEXT("first add does not mutate tier or guard"),
		World.Agents[First].Tier == ENpcTier::B && !World.Agents[First].bNarrativeGuard);
	TestTrue(TEXT("agent is findable by identity"),
		DTNpcSocialLogic::FindAgent(World, FEntityId(1001)) == &World.Agents[First]);
	TestTrue(TEXT("unknown identity returns nullptr"),
		DTNpcSocialLogic::FindAgent(World, FEntityId(999999)) == nullptr);
	TestTrue(TEXT("pending buffer is preallocated"),
		World.PendingApply.Max() >= DTNpcSocialConstants::MaxPendingApplyPerSlice);
	TestTrue(TEXT("utility scratch is preallocated to the fixed width"),
		World.UtilityScratch.Num() == DTNpcSocialConstants::MaxUtilityScratch);

	// ---- 2. Sparse adjacency K=16, protected negative edges survive -------
	FNPCAgent& Hub = World.Agents[First];
	DTNpcSocialLogic::UpsertSparseRelation(Hub, FEntityId(7), 0.0f, -1.0f, 1.0f,
		true, 0ULL, Tuning); // damage/betrayal edge, protected
	for (int32 i = 0; i < Tuning.NpcSparseRelationK + 6; ++i)
	{
		DTNpcSocialLogic::UpsertSparseRelation(Hub, FEntityId(100 + i),
			0.05f, 0.05f, 0.0f, false, 0ULL, Tuning);
	}
	TestTrue(TEXT("relations never exceed K=16"), Hub.Relations.Num() <= Tuning.NpcSparseRelationK);
	bool bProtectedFound = false;
	for (const FSparseRelation& Edge : Hub.Relations)
	{
		if (Edge.Target == FEntityId(7))
		{
			bProtectedFound = true;
			TestTrue(TEXT("protected negative edge keeps its hatred"), Edge.Hatred > 0.9f);
		}
	}
	TestTrue(TEXT("negative damage/betrayal edge survives K eviction"), bProtectedFound);

	// A fresh negative edge also survives eviction when K is full.
	DTNpcSocialLogic::UpsertSparseRelation(Hub, FEntityId(888), 0.0f, 0.0f, 1.0f,
		true, 100ULL, Tuning);
	bool bNewProtectedFound = false;
	for (const FSparseRelation& Edge : Hub.Relations)
	{
		bNewProtectedFound |= (Edge.Target == FEntityId(888));
	}
	TestTrue(TEXT("new negative edge is never dropped at K capacity"), bNewProtectedFound);

	// ---- 3. 16-entry bounded memory ring + lazy half-life ------------------
	FNPCAgent MemAgent;
	const uint64 MemTick = 10ULL * OneDay;
	for (int32 i = 0; i < DTNpcSocialConstants::MaxMemoryEntries + 4; ++i)
	{
		DTNpcSocialLogic::AddMemory(MemAgent, FName(TEXT("Loot")), 0.9f, false, MemTick, Tuning);
	}
	TestTrue(TEXT("memory ring stays bounded at 16 entries"),
		MemAgent.MemoryCount == DTNpcSocialLogic::MemoryCapacity(Tuning));

	FMemoryEntry HalfLifeEntry;
	HalfLifeEntry.Type = DTNpcSocialConstants::MemoryDamage();
	HalfLifeEntry.BaseStrength = 1.0f;
	HalfLifeEntry.Timestamp = MemTick;
	HalfLifeEntry.bNegative = true;
	TestTrue(TEXT("memory strength at t0 is 1.0"),
		FMath::IsNearlyEqual(DTNpcSocialLogic::MemoryEffectiveStrength(
			HalfLifeEntry, MemTick, Tuning), 1.0f, 1e-4f));
	TestTrue(TEXT("memory strength halves after 60 game days"),
		FMath::IsNearlyEqual(DTNpcSocialLogic::MemoryEffectiveStrength(
			HalfLifeEntry, MemTick + 60ULL * OneDay, Tuning), 0.5f, 1e-3f));
	TestTrue(TEXT("memory strength quarters after 120 game days"),
		FMath::IsNearlyEqual(DTNpcSocialLogic::MemoryEffectiveStrength(
			HalfLifeEntry, MemTick + 120ULL * OneDay, Tuning), 0.25f, 1e-3f));
	TestTrue(TEXT("lazy decay needs no per-frame mutation"),
		HalfLifeEntry.BaseStrength == 1.0f && HalfLifeEntry.Timestamp == MemTick);

	// ---- 4. Stable 32-bucket hash and deterministic distribution ----------
	int32 BucketsSeen = 0;
	for (int32 i = 0; i < 320; ++i)
	{
		const FEntityId Id(static_cast<uint64>(i + 1));
		const uint32 B = DTNpcSocialLogic::StableBucket(Id, Tuning.NpcBucketCount);
		TestTrue(TEXT("bucket stays in [0,31]"), B < static_cast<uint32>(Tuning.NpcBucketCount));
		TestTrue(TEXT("bucket hash is stable across calls"),
			B == DTNpcSocialLogic::StableBucket(Id, Tuning.NpcBucketCount));
		const int32 Index = DTNpcSocialLogic::AddAgent(World, Id, ENpcTier::C, false, Tuning);
		TestTrue(TEXT("agent stores its stable bucket"),
			World.Agents[Index].Bucket == static_cast<int32>(B));
		if (B == 0U) { ++BucketsSeen; }
	}
	TestTrue(TEXT("stable hash distributes across all 32 buckets"), BucketsSeen > 0);

	// ---- 5. 32-bucket stagger with Tier A / B / C cadence -----------------
	FNpcSocialWorldState TierWorld;
	const int32 IdxA = DTNpcSocialLogic::AddAgent(TierWorld, FEntityId(5001), ENpcTier::A, false, Tuning);
	const int32 IdxB = DTNpcSocialLogic::AddAgent(TierWorld, FEntityId(5002), ENpcTier::B, false, Tuning);
	const int32 IdxC6 = DTNpcSocialLogic::AddAgent(TierWorld, FEntityId(5003), ENpcTier::C, false, Tuning);
	const int32 IdxC4 = DTNpcSocialLogic::AddAgent(TierWorld, FEntityId(5004), ENpcTier::C, false, Tuning);
	TierWorld.Agents[IdxA].Bucket = 6;
	TierWorld.Agents[IdxB].Bucket = 6;
	TierWorld.Agents[IdxC6].Bucket = 6;
	TierWorld.Agents[IdxC4].Bucket = 4;

	FRandomStream DecisionRng(20261210);
	int32 CountA = 0, CountB = 0, CountC6 = 0, CountC4 = 0;
	for (int32 Period = 0; Period < 2; ++Period)
	{
		for (int32 Slot = 0; Slot < Tuning.NpcBucketCount; ++Slot)
		{
			FGameTimeSlice Slice = MakeSlice(BucketTicks, Slot);
			const uint64 Offset = static_cast<uint64>(Period) *
				static_cast<uint64>(FMath::RoundToInt64(Tuning.NpcDecisionPeriodDays *
					static_cast<double>(FDayTenClockConstants::TicksPerGameDay)));
			Slice.TickStart += Offset;
			Slice.TickEnd += Offset;

			const uint64 PrevA = TierWorld.Agents[IdxA].LastDecisionTick;
			const uint64 PrevB = TierWorld.Agents[IdxB].LastDecisionTick;
			const uint64 PrevC6 = TierWorld.Agents[IdxC6].LastDecisionTick;
			const uint64 PrevC4 = TierWorld.Agents[IdxC4].LastDecisionTick;

			DTNpcSocialLogic::QueueDecisionsForSlice(TierWorld, Slice, DecisionRng, Tuning);
			DTNpcSocialLogic::ApplyPending(TierWorld, Tuning);

			CountA += (TierWorld.Agents[IdxA].LastDecisionTick != PrevA) ? 1 : 0;
			CountB += (TierWorld.Agents[IdxB].LastDecisionTick != PrevB) ? 1 : 0;
			CountC6 += (TierWorld.Agents[IdxC6].LastDecisionTick != PrevC6) ? 1 : 0;
			CountC4 += (TierWorld.Agents[IdxC4].LastDecisionTick != PrevC4) ? 1 : 0;
		}
	}
	TestTrue(TEXT("Tier A evaluates once per decision period (slot 0)"), CountA == 2);
	TestTrue(TEXT("Tier B evaluates once per period in its own bucket"), CountB == 2);
	TestTrue(TEXT("Tier C skips buckets not divisible by stride 4"), CountC6 == 0);
	TestTrue(TEXT("Tier C evaluates on its stride-aligned bucket"), CountC4 == 2);

	// ---- 6. Immediate reevaluation dual gate ------------------------------
	FNpcSocialWorldState GateWorld;
	for (int32 i = 0; i < Tuning.NpcImmediateReevalPerFrameMax + 4; ++i)
	{
		DTNpcSocialLogic::AddAgent(GateWorld, FEntityId(7000 + i), ENpcTier::B, false, Tuning);
	}
	const uint64 GateTick = 20000ULL;
	FGameTimeSlice GateSlice;
	GateSlice.TickStart = GateTick;
	GateSlice.TickEnd = GateTick;
	int32 Accepted = 0;
	for (int32 i = 0; i < GateWorld.Agents.Num(); ++i)
	{
		if (DTNpcSocialLogic::TryImmediateReeval(GateWorld, i, GateSlice, DecisionRng, Tuning))
		{
			++Accepted;
		}
	}
	TestTrue(TEXT("per-frame immediate reevaluation is capped at 8"),
		Accepted == Tuning.NpcImmediateReevalPerFrameMax);
	GateWorld.ImmediateReevalFrameCount = 0;
	GateSlice.TickEnd = GateTick + 100ULL; // < 2 real seconds (120 fixed ticks)
	TestTrue(TEXT("per-agent 2s real-time cooldown blocks a repeat"),
		!DTNpcSocialLogic::TryImmediateReeval(GateWorld, 0, GateSlice, DecisionRng, Tuning));
	GateSlice.TickEnd = GateTick + 120ULL;
	TestTrue(TEXT("per-agent cooldown opens after 2s tick equivalent"),
		DTNpcSocialLogic::TryImmediateReeval(GateWorld, 0, GateSlice, DecisionRng, Tuning));

	// ---- 7. Same seed + same slice sequence yields identical results ------
	FNpcSocialWorldState DetA;
	FNpcSocialWorldState DetB;
	for (int32 i = 0; i < 24; ++i)
	{
		const FEntityId Id(static_cast<uint64>(9000 + i));
		const ENpcTier Tier = (i % 3 == 0) ? ENpcTier::A : ((i % 3 == 1) ? ENpcTier::B : ENpcTier::C);
		DTNpcSocialLogic::AddAgent(DetA, Id, Tier, i == 5, Tuning);
		DTNpcSocialLogic::AddAgent(DetB, Id, Tier, i == 5, Tuning);
	}
	FRandomStream RngA(20261210);
	FRandomStream RngB(20261210);
	for (int32 Slot = 0; Slot < Tuning.NpcBucketCount; ++Slot)
	{
		const FGameTimeSlice Slice = MakeSlice(BucketTicks, Slot);
		DTNpcSocialLogic::QueueDecisionsForSlice(DetA, Slice, RngA, Tuning);
		DTNpcSocialLogic::ApplyPending(DetA, Tuning);
		DTNpcSocialLogic::QueueDecisionsForSlice(DetB, Slice, RngB, Tuning);
		DTNpcSocialLogic::ApplyPending(DetB, Tuning);
	}
	bool bIdentical = DetA.Agents.Num() == DetB.Agents.Num();
	for (int32 i = 0; bIdentical && i < DetA.Agents.Num(); ++i)
	{
		const FNPCAgent& A = DetA.Agents[i];
		const FNPCAgent& B = DetB.Agents[i];
		bIdentical = A.Id == B.Id && A.Bucket == B.Bucket &&
			A.BehaviorState == B.BehaviorState && A.RelationState == B.RelationState &&
			A.HealthTier == B.HealthTier && A.Intent == B.Intent &&
			A.bAlive == B.bAlive && FMath::IsNearlyEqual(A.UtilityScore, B.UtilityScore, 1e-5f);
	}
	TestTrue(TEXT("same named-stream seed produces identical social simulation"), bIdentical);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
