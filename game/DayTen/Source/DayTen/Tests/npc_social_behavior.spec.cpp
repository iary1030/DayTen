#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Social/DTNpcSocialLogic.h"
#include "../FND/Clock/FNDClockState.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenNpcSocialBehaviorTest,
	TEXT("DayTen.Core.Social.UtilitySixBehaviorsAndBetrayalCausality"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	FNPCAgent MakeAgent(FEntityId Id, ENpcTier Tier = ENpcTier::B, bool bGuard = false)
	{
		FNPCAgent Agent;
		Agent.Id = Id;
		Agent.Tier = Tier;
		Agent.bNarrativeGuard = bGuard;
		return Agent;
	}

	ENpcBehaviorKind Score(const FNPCAgent& Agent, const FDayTenTuning& Tuning,
		uint64 NowTick, float& OutUtility)
	{
		FRandomStream NamedDecisionStream(20261210); // mirrors npc.decision named stream
		return DTNpcSocialLogic::EvaluateAgent(Agent, NamedDecisionStream,
			NowTick, Tuning, OutUtility);
	}

	int64 BucketTicksFor(const FDayTenTuning& Tuning)
	{
		const int64 PeriodTicks = FMath::Max<int64>(1,
			FMath::RoundToInt64(Tuning.NpcDecisionPeriodDays *
				static_cast<double>(FDayTenClockConstants::TicksPerGameDay)));
		return FMath::Max<int64>(1, PeriodTicks / FMath::Max(1, Tuning.NpcBucketCount));
	}

	FGameTimeSlice SlotSlice(const FDayTenTuning& Tuning, int32 Slot)
	{
		const int64 BucketTicks = BucketTicksFor(Tuning);
		FGameTimeSlice Slice;
		Slice.TickStart = static_cast<uint64>(static_cast<int64>(Slot) * BucketTicks);
		Slice.TickEnd = static_cast<uint64>((static_cast<int64>(Slot) + 1) * BucketTicks - 1);
		return Slice;
	}
}

bool FDayTenNpcSocialBehaviorTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;
	const uint64 OneDay = FDayTenClockConstants::TicksPerGameDay;
	const uint64 NowTick = 12ULL * OneDay;
	float Utility = 0.0f;

	// ---- 1. All six 04 GDD section 3.2 behaviours are reachable -----------
	{
		FNPCAgent A = MakeAgent(FEntityId(1));
		A.Needs.Supply = 0.9f;
		A.PlayerRelation.Hatred = 0.9f;
		TestTrue(TEXT("Melee wins under high supply need and hatred"),
			Score(A, Tuning, NowTick, Utility) == ENpcBehaviorKind::Melee);
	}
	{
		FNPCAgent A = MakeAgent(FEntityId(2));
		A.PlayerRelation.Trust = -0.9f;
		A.PlayerRelation.Hatred = 0.0f;
		DTNpcSocialLogic::AddMemory(A, DTNpcSocialConstants::MemoryHelp(), 0.5f, false, NowTick, Tuning);
		TestTrue(TEXT("BreakInto wins under distrust without hatred"),
			Score(A, Tuning, NowTick, Utility) == ENpcBehaviorKind::BreakInto);
	}
	{
		FNPCAgent A = MakeAgent(FEntityId(3));
		A.Needs.Supply = 0.3f;
		A.Needs.Safety = 0.5f;
		TestTrue(TEXT("Scavenge wins under environmental supply pressure"),
			Score(A, Tuning, NowTick, Utility) == ENpcBehaviorKind::Scavenge);
	}
	{
		FNPCAgent A = MakeAgent(FEntityId(4));
		A.PlayerRelation.Trust = 0.8f;
		A.Needs.Social = 0.8f;
		DTNpcSocialLogic::AddMemory(A, DTNpcSocialConstants::MemoryHelp(), 0.3f, false, NowTick, Tuning);
		TestTrue(TEXT("Ally wins when trust >= T_ally and no betrayal memory"),
			Score(A, Tuning, NowTick, Utility) == ENpcBehaviorKind::Ally);
	}
	{
		FNPCAgent A = MakeAgent(FEntityId(5));
		A.PlayerRelation.Hatred = 1.0f;
		DTNpcSocialLogic::AddMemory(A, DTNpcSocialConstants::MemoryDamage(), 0.5f, true, NowTick, Tuning);
		TestTrue(TEXT("Betray wins with significant negative memory and hatred over threshold"),
			Score(A, Tuning, NowTick, Utility) == ENpcBehaviorKind::Betray);
	}
	{
		FNPCAgent A = MakeAgent(FEntityId(6));
		A.RelationState = ERelationState::Hostile;
		A.PlayerRelation.Hatred = 0.8f;
		DTNpcSocialLogic::AddMemory(A, DTNpcSocialConstants::MemoryDamage(), 0.3f, true, NowTick, Tuning);
		TestTrue(TEXT("AttackPlayer wins when hatred is high but below the betrayal cause gate"),
			Score(A, Tuning, NowTick, Utility) == ENpcBehaviorKind::AttackPlayer);
	}

	// ---- 2. Alliance hard gates -------------------------------------------
	{
		FNPCAgent A = MakeAgent(FEntityId(7));
		A.PlayerRelation.Trust = 0.8f;
		A.Needs.Social = 0.8f;
		DTNpcSocialLogic::AddMemory(A, DTNpcSocialConstants::MemoryBetrayal(), 0.6f, true, NowTick, Tuning);
		TestTrue(TEXT("active betrayal memory blocks alliance even with high trust"),
			Score(A, Tuning, NowTick, Utility) != ENpcBehaviorKind::Ally);
	}
	{
		FNPCAgent A = MakeAgent(FEntityId(8));
		A.PlayerRelation.Trust = static_cast<float>(Tuning.NpcAllyTrustThreshold) - 0.01f;
		A.Needs.Social = 0.8f;
		TestTrue(TEXT("trust below T_ally blocks alliance"),
			Score(A, Tuning, NowTick, Utility) != ENpcBehaviorKind::Ally);
	}

	// ---- 3. 20 sampled betrayals all carry a traceable causal record ------
	{
		FNpcSocialWorldState World;
		const int32 Slot = 4;
		FRandomStream DecisionRng(314159);
		TSet<uint64> BetrayerIds;
		for (int32 i = 0; i < 20; ++i)
		{
			const FEntityId Id(static_cast<uint64>(2000 + i));
			const int32 Index = DTNpcSocialLogic::AddAgent(World, Id, ENpcTier::B, false, Tuning);
			FNPCAgent& A = World.Agents[Index];
			A.Bucket = Slot;
			const float Strength = 0.30f + 0.01f * static_cast<float>(i);
			A.PlayerRelation.Hatred = static_cast<float>(Tuning.NpcBetrayHatredBase) +
				Strength * 0.5f + 0.05f;
			DTNpcSocialLogic::AddMemory(A, DTNpcSocialConstants::MemoryDamage(),
				Strength, true, NowTick, Tuning);
			BetrayerIds.Add(Id.Value);
		}
		const FGameTimeSlice Slice = SlotSlice(Tuning, Slot);
		DTNpcSocialLogic::QueueDecisionsForSlice(World, Slice, DecisionRng, Tuning);
		DTNpcSocialLogic::ApplyPending(World, Tuning);

		TestTrue(TEXT("20 betrayals produced 20 causal records"),
			World.BetrayalLog.Num() == 20);
		bool bAllTraceable = World.BetrayalLog.Num() == 20;
		for (const FBetrayalCause& Cause : World.BetrayalLog)
		{
			bAllTraceable = bAllTraceable &&
				BetrayerIds.Contains(Cause.NpcId.Value) &&
				Cause.MemoryType == DTNpcSocialConstants::MemoryDamage() &&
				Cause.MemoryStrength > 0.0f &&
				Cause.Hatred >= static_cast<float>(Tuning.NpcBetrayHatredBase + Cause.MemoryStrength * 0.5) &&
				Cause.Tick == Slice.TickEnd &&
				Cause.MemoryIndex >= 0 &&
				DTNpcSocialLogic::FindAgent(World, Cause.NpcId) != nullptr &&
				DTNpcSocialLogic::FindAgent(World, Cause.NpcId)->Intent ==
					DTNpcSocialConstants::IntentBetray();
		}
		TestTrue(TEXT("every betrayal records memory type, strength, hatred and tick"), bAllTraceable);
	}

	// ---- 4. Epsilon alone never triggers betrayal (20 trials) -------------
	{
		FNpcSocialWorldState World;
		const int32 Slot = 4;
		FRandomStream DecisionRng(271828);
		for (int32 i = 0; i < 20; ++i)
		{
			const int32 Index = DTNpcSocialLogic::AddAgent(
				World, FEntityId(static_cast<uint64>(3000 + i)), ENpcTier::B, false, Tuning);
			FNPCAgent& A = World.Agents[Index];
			A.Bucket = Slot;
			A.PlayerRelation.Hatred = 0.0f;
			if (i % 2 == 0)
			{
				// Positive memory only: no negative cause.
				DTNpcSocialLogic::AddMemory(A, DTNpcSocialConstants::MemoryHelp(),
					0.8f, false, NowTick, Tuning);
			}
			else
			{
				// Negative memory but hatred below T_betray.
				DTNpcSocialLogic::AddMemory(A, DTNpcSocialConstants::MemoryDamage(),
					0.5f, true, NowTick, Tuning);
				A.PlayerRelation.Hatred = 0.4f;
			}
		}
		const FGameTimeSlice Slice = SlotSlice(Tuning, Slot);
		DTNpcSocialLogic::QueueDecisionsForSlice(World, Slice, DecisionRng, Tuning);
		DTNpcSocialLogic::ApplyPending(World, Tuning);
		TestTrue(TEXT("no-causal betrayal never triggers across 20 trials"),
			World.BetrayalLog.Num() == 0);
		bool bNoBetrayer = true;
		for (const FNPCAgent& A : World.Agents)
		{
			bNoBetrayer &= (A.RelationState != ERelationState::Betrayer);
		}
		TestTrue(TEXT("no agent enters Betrayer relation without cause"), bNoBetrayer);
	}

	// ---- 5. Narrative guard prevents random scavenge death ----------------
	{
		FDayTenTuning GuardTuning = Tuning;
		GuardTuning.NpcScavengeDeathChance = 1.0;
		GuardTuning.NpcScavengeInjuryChance = 0.0;
		FNpcSocialWorldState World;
		const int32 Slot = 4;
		const int32 GuardIdx = DTNpcSocialLogic::AddAgent(
			World, FEntityId(4001), ENpcTier::B, true, GuardTuning);
		const int32 NormalIdx = DTNpcSocialLogic::AddAgent(
			World, FEntityId(4002), ENpcTier::B, false, GuardTuning);
		World.Agents[GuardIdx].Bucket = Slot;
		World.Agents[NormalIdx].Bucket = Slot;
		for (FNPCAgent& A : World.Agents)
		{
			A.Needs.Supply = 0.3f;
			A.Needs.Safety = 0.5f;
		}
		FRandomStream DecisionRng(161803);
		DTNpcSocialLogic::QueueDecisionsForSlice(World, SlotSlice(GuardTuning, Slot),
			DecisionRng, GuardTuning);
		DTNpcSocialLogic::ApplyPending(World, GuardTuning);

		const FNPCAgent& Guard = World.Agents[GuardIdx];
		const FNPCAgent& Normal = World.Agents[NormalIdx];
		TestTrue(TEXT("scavenge was the chosen behaviour"),
			Guard.Intent == DTNpcSocialConstants::IntentScavenge());
		TestTrue(TEXT("key NPC survives guaranteed scavenge death roll"),
			Guard.bAlive && Guard.HealthTier == EHealthTier::Injured &&
			Guard.BehaviorState != EBehaviorState::Dead);
		TestTrue(TEXT("non-key NPC can die from the same scavenge roll"),
			!Normal.bAlive && Normal.BehaviorState == EBehaviorState::Dead &&
			Normal.HealthTier == EHealthTier::Critical);
	}

	// ---- 6. Six behaviours map onto IF-5 existing field groups only -------
	{
		FNpcSocialWorldState World;
		const int32 Slot = 4;
		const int32 Index = DTNpcSocialLogic::AddAgent(World, FEntityId(5001), ENpcTier::B, false, Tuning);
		FNPCAgent& A = World.Agents[Index];
		A.Bucket = Slot;
		A.Needs.Supply = 0.3f;
		A.Needs.Safety = 0.5f;
		DTNpcSocialLogic::AddMemory(A, DTNpcSocialConstants::MemoryLoot(), 0.4f, false, NowTick, Tuning);
		FRandomStream DecisionRng(424242);
		DTNpcSocialLogic::QueueDecisionsForSlice(World, SlotSlice(Tuning, Slot), DecisionRng, Tuning);
		DTNpcSocialLogic::ApplyPending(World, Tuning);

		FAttackAlert PreservedAlert;
		PreservedAlert.AttackerId = FEntityId(7777);
		PreservedAlert.SceneType = FName(TEXT("NPC_Raid"));
		PreservedAlert.AzimuthDeg = 91.5f;
		PreservedAlert.Timestamp = NowTick;
		const FGameTimeSlice Slice = SlotSlice(Tuning, Slot);
		const FIF5NpcSocialState Snap = DTNpcSocialLogic::BuildIf5Snapshot(
			World, Index, PreservedAlert, Slice.TickEnd, Tuning);
		TestTrue(TEXT("IF-5 intent reflects the decided behaviour"), Snap.Intent == A.Intent);
		TestTrue(TEXT("IF-5 behaviour state reflects the decided behaviour"),
			Snap.BehaviorState == A.BehaviorState);
		TestTrue(TEXT("IF-5 needs reflect decayed agent needs"),
			FMath::IsNearlyEqual(Snap.Needs.Supply, A.Needs.Supply, 1e-5f));
		TestTrue(TEXT("IF-5 memory marks carry decayed memory strength"),
			Snap.MemoryMarks.Num() == 1 && Snap.MemoryMarks[0].Type == DTNpcSocialConstants::MemoryLoot());
		TestTrue(TEXT("IF-5 attack.alert from R-2 raid coexists with social fields"),
			Snap.AttackAlert.AttackerId == FEntityId(7777) &&
			Snap.AttackAlert.SceneType == FName(TEXT("NPC_Raid")) &&
			FMath::IsNearlyEqual(Snap.AttackAlert.AzimuthDeg, 91.5f, 1e-5f) &&
			Snap.AttackAlert.Timestamp == NowTick);
	}

	return true;
}

#endif // WITH_AUTOMATION_WORKER
