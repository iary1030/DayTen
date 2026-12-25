#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Social/DTNpcSocialLogic.h"
#include "../Core/Social/DTNpcSocialRaidLogic.h"
#include "../FND/Clock/FNDClockState.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenNpcSocialIfAndAbilityTest,
	TEXT("DayTen.Core.Social.IfIndependenceAndSingleAbility"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	bool SameHorde(const FIF1HordeState& A, const FIF1HordeState& B)
	{
		return A.bActive == B.bActive && A.DayIndex == B.DayIndex &&
			FMath::IsNearlyEqual(A.AzimuthDeg, B.AzimuthDeg, 1e-5f) &&
			A.Intensity == B.Intensity && A.NextDay == B.NextDay &&
			A.Phase == B.Phase;
	}

	bool SameSocial(const FIF5NpcSocialState& A, const FIF5NpcSocialState& B)
	{
		return A.RelationState == B.RelationState &&
			FMath::IsNearlyEqual(A.RelationVec.Affinity, B.RelationVec.Affinity, 1e-5f) &&
			FMath::IsNearlyEqual(A.RelationVec.Trust, B.RelationVec.Trust, 1e-5f) &&
			FMath::IsNearlyEqual(A.RelationVec.Hatred, B.RelationVec.Hatred, 1e-5f) &&
			A.BehaviorState == B.BehaviorState &&
			A.AttackAlert.AttackerId == B.AttackAlert.AttackerId &&
			A.AttackAlert.SceneType == B.AttackAlert.SceneType &&
			FMath::IsNearlyEqual(A.AttackAlert.AzimuthDeg, B.AttackAlert.AzimuthDeg, 1e-5f) &&
			A.AttackAlert.Timestamp == B.AttackAlert.Timestamp &&
			A.HealthTier == B.HealthTier &&
			FMath::IsNearlyEqual(A.Needs.Hunger, B.Needs.Hunger, 1e-5f) &&
			FMath::IsNearlyEqual(A.Needs.Safety, B.Needs.Safety, 1e-5f) &&
			FMath::IsNearlyEqual(A.Needs.Supply, B.Needs.Supply, 1e-5f) &&
			FMath::IsNearlyEqual(A.Needs.Social, B.Needs.Social, 1e-5f) &&
			A.MemoryMarks.Num() == B.MemoryMarks.Num() &&
			A.Intent == B.Intent;
	}

	FGameplayTag Tag(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(FName(Name));
	}
}

bool FDayTenNpcSocialIfAndAbilityTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;
	const uint64 OneDay = FDayTenClockConstants::TicksPerGameDay;
	const uint64 AwakenTick = 35ULL * OneDay;

	// ---- 1. IF-1 and IF-5 snapshots are completely independent -----------
	{
		FIF1HordeState Horde;
		Horde.bActive = true;
		Horde.DayIndex = 35;
		Horde.AzimuthDeg = 210.0f;
		Horde.Intensity = EHordeIntensity::Strong;
		Horde.NextDay = 45;
		Horde.Phase = EHordePhase::Assault;

		FIF5NpcSocialState Social;
		Social.RelationState = ERelationState::Hostile;
		Social.RelationVec.Hatred = 0.8f;
		Social.BehaviorState = EBehaviorState::Breaking;
		Social.AttackAlert.AttackerId = FEntityId(4242);
		Social.HealthTier = EHealthTier::Injured;
		Social.Needs.Hunger = 0.5f;
		Social.Intent = DTNpcSocialConstants::IntentMelee();

		const FIF5NpcSocialState SocialBefore = Social;
		Horde.bActive = false;
		Horde.DayIndex = 99;
		Horde.AzimuthDeg = 12.0f;
		Horde.Intensity = EHordeIntensity::Weak;
		Horde.NextDay = 100;
		Horde.Phase = EHordePhase::Calm;
		TestTrue(TEXT("mutating IF-1 never changes IF-5"), SameSocial(Social, SocialBefore));

		const FIF1HordeState HordeBefore = Horde;
		Social.RelationState = ERelationState::Betrayer;
		Social.RelationVec.Trust = -0.9f;
		Social.BehaviorState = EBehaviorState::Dead;
		Social.AttackAlert.AttackerId = FEntityId(999);
		Social.HealthTier = EHealthTier::Critical;
		Social.Needs.Supply = 1.0f;
		Social.Intent = DTNpcSocialConstants::IntentBetray();
		TestTrue(TEXT("mutating IF-5 never changes IF-1"), SameHorde(Horde, HordeBefore));

		TestTrue(TEXT("IF-1 unique producer is CORE-Horde"),
			IFExpectedProducer(EIFKind::IF1_Horde) == FName(TEXT("CORE-Horde")));
		TestTrue(TEXT("IF-5 unique producer is CORE-Social"),
			IFExpectedProducer(EIFKind::IF5_NpcSocial) == FName(TEXT("CORE-Social")));
		TestTrue(TEXT("producer gate accepts IF-1 from CORE-Horde"),
			UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde,
				IFExpectedProducer(EIFKind::IF1_Horde)));
		TestTrue(TEXT("producer gate accepts IF-5 from CORE-Social"),
			UFNDContractsSubsystem::IsProducerValid(EIFKind::IF5_NpcSocial,
				IFExpectedProducer(EIFKind::IF5_NpcSocial)));
		TestTrue(TEXT("producer gate rejects CORE-Social on IF-1"),
			!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde,
				IFExpectedProducer(EIFKind::IF5_NpcSocial)));
		TestTrue(TEXT("producer gate rejects CORE-Horde on IF-5"),
			!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF5_NpcSocial,
				IFExpectedProducer(EIFKind::IF1_Horde)));
		TestTrue(TEXT("interface table still stops at IF-6 (no IF-7)"),
			static_cast<uint8>(EIFKind::IF6_AbilityNuclei) == 5);
	}

	// ---- 2. IF-5 eight field groups + R-2 attack.alert coexist -----------
	{
		FNPCAgent Agent;
		Agent.Id = FEntityId(4242);
		Agent.RelationState = ERelationState::Betrayer;
		Agent.PlayerRelation.Affinity = -0.4f;
		Agent.PlayerRelation.Trust = -0.8f;
		Agent.PlayerRelation.Hatred = 1.0f;
		Agent.BehaviorState = EBehaviorState::Fighting;
		Agent.HealthTier = EHealthTier::Injured;
		Agent.Needs.Hunger = 0.2f;
		Agent.Needs.Safety = 0.3f;
		Agent.Needs.Supply = 0.4f;
		Agent.Needs.Social = 0.1f;
		Agent.Intent = DTNpcSocialConstants::IntentAttackPlayer();
		DTNpcSocialLogic::AddMemory(Agent, DTNpcSocialConstants::MemoryDamage(),
			0.8f, true, AwakenTick, Tuning);

		FNucleiRaidSource RaidSource;
		RaidSource.NpcId = FEntityId(4242);
		RaidSource.SceneType = FName(TEXT("NPC_Raid"));
		RaidSource.AzimuthDeg = 137.5f;
		RaidSource.Timestamp = AwakenTick;
		const FAttackAlert Alert = DTNpcSocialRaidLogic::MapRaidSourceToAlert(RaidSource);
		const FIF5NpcSocialState Snap = DTNpcSocialLogic::BuildIf5Snapshot(
			Agent, Alert, AwakenTick, Tuning);

		TestTrue(TEXT("IF-5 group 1 relation state"), Snap.RelationState == ERelationState::Betrayer);
		TestTrue(TEXT("IF-5 group 2 relation vec"),
			FMath::IsNearlyEqual(Snap.RelationVec.Affinity, -0.4f, 1e-5f) &&
			FMath::IsNearlyEqual(Snap.RelationVec.Trust, -0.8f, 1e-5f) &&
			FMath::IsNearlyEqual(Snap.RelationVec.Hatred, 1.0f, 1e-5f));
		TestTrue(TEXT("IF-5 group 3 behaviour state"), Snap.BehaviorState == EBehaviorState::Fighting);
		TestTrue(TEXT("IF-5 group 4 attack.alert retains raid mapping"),
			Snap.AttackAlert.AttackerId == FEntityId(4242) &&
			Snap.AttackAlert.SceneType == FName(TEXT("NPC_Raid")) &&
			FMath::IsNearlyEqual(Snap.AttackAlert.AzimuthDeg, 137.5f, 1e-5f) &&
			Snap.AttackAlert.Timestamp == AwakenTick);
		TestTrue(TEXT("IF-5 group 5 health tier"), Snap.HealthTier == EHealthTier::Injured);
		TestTrue(TEXT("IF-5 group 6 needs"),
			FMath::IsNearlyEqual(Snap.Needs.Hunger, 0.2f, 1e-5f) &&
			FMath::IsNearlyEqual(Snap.Needs.Safety, 0.3f, 1e-5f) &&
			FMath::IsNearlyEqual(Snap.Needs.Supply, 0.4f, 1e-5f) &&
			FMath::IsNearlyEqual(Snap.Needs.Social, 0.1f, 1e-5f));
		TestTrue(TEXT("IF-5 group 7 memory marks"),
			Snap.MemoryMarks.Num() == 1 &&
			Snap.MemoryMarks[0].Type == DTNpcSocialConstants::MemoryDamage() &&
			FMath::IsNearlyEqual(Snap.MemoryMarks[0].Strength, 0.8f, 1e-3f));
		TestTrue(TEXT("IF-5 group 8 intent"), Snap.Intent == DTNpcSocialConstants::IntentAttackPlayer());
	}

	// ---- 3. Comedy pool authority: four items, hard caps, zero combat -----
	{
		const TArray<FComedyAbilityDef>& Defs =
			DTNpcSocialLogic::DTNpcComedyPool::Definitions();
		TestTrue(TEXT("authoritative comedy pool has exactly four abilities"), Defs.Num() == 4);

		const FGameplayTag Sticky = Tag(TEXT("Ability.Comedy.StickyNote"));
		const FGameplayTag Sneeze = Tag(TEXT("Ability.Comedy.Sneeze"));
		const FGameplayTag Sock = Tag(TEXT("Ability.Comedy.SockGremlin"));
		const FGameplayTag Voice = Tag(TEXT("Ability.Comedy.VoiceLoop"));
		const FGameplayTag Barricade = Tag(TEXT("Ability.Npc.Barricade"));
		const FGameplayTag Scout = Tag(TEXT("Ability.Npc.Scout"));

		TestTrue(TEXT("StickyNote 3s base, +0.5s/level, 6s cap"),
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Sticky, 1), 3.0, 1e-6) &&
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Sticky, 2), 3.5, 1e-6) &&
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Sticky, 99), 6.0, 1e-6));
		TestTrue(TEXT("Sneeze 1m base, +3m/level, 15m cap"),
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Sneeze, 1), 1.0, 1e-6) &&
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Sneeze, 2), 4.0, 1e-6) &&
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Sneeze, 99), 15.0, 1e-6));
		TestTrue(TEXT("SockGremlin 1 sock/level, 3 sock cap"),
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Sock, 1), 1.0, 1e-6) &&
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Sock, 3), 3.0, 1e-6) &&
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Sock, 99), 3.0, 1e-6));
		TestTrue(TEXT("VoiceLoop 2 repeats base, +1/level, 4 cap"),
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Voice, 1), 2.0, 1e-6) &&
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Voice, 2), 3.0, 1e-6) &&
			FMath::IsNearlyEqual(DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(Voice, 99), 4.0, 1e-6));

		for (const FComedyAbilityDef& Def : Defs)
		{
			TestTrue(TEXT("comedy item is recognised as comedy"),
				DTNpcSocialLogic::DTNpcComedyPool::IsComedy(Def.Id));
			TestTrue(TEXT("comedy item is excluded from the player pool"),
				!DTNpcSocialLogic::DTNpcComedyPool::IsPlayerAllowed(Def.Id));
			TestTrue(TEXT("comedy item is in the NPC pool"),
				DTNpcSocialLogic::DTNpcComedyPool::IsNpcPoolAbility(Def.Id));
			TestTrue(TEXT("comedy combat contribution is always zero"),
				DTNpcSocialLogic::DTNpcComedyPool::CombatContribution(Def.Id, 1) == 0.0 &&
				DTNpcSocialLogic::DTNpcComedyPool::CombatContribution(Def.Id, 50) == 0.0);
		}
		TestTrue(TEXT("non-comedy NPC abilities remain player-legal"),
			DTNpcSocialLogic::DTNpcComedyPool::IsPlayerAllowed(Barricade) &&
			!DTNpcSocialLogic::DTNpcComedyPool::IsComedy(Barricade) &&
			DTNpcSocialLogic::DTNpcComedyPool::IsPlayerAllowed(Scout) &&
			!DTNpcSocialLogic::DTNpcComedyPool::IsComedy(Scout));
		TestTrue(TEXT("non-comedy NPC abilities belong to the NPC pool"),
			DTNpcSocialLogic::DTNpcComedyPool::IsNpcPoolAbility(Barricade) &&
			DTNpcSocialLogic::DTNpcComedyPool::IsNpcPoolAbility(Scout));
	}

	// ---- 4. Day 35 awakening: one ability per NPC, push-only for IF-6 ----
	{
		TestTrue(TEXT("awakening gate opens at day 35"),
			!DTNpcSocialLogic::CanAwakenAtTick(AwakenTick - 1ULL) &&
			DTNpcSocialLogic::CanAwakenAtTick(AwakenTick));

		FRandomStream PoolRngA(20261210);
		FRandomStream PoolRngB(20261210);
		FNPCAgent FirstA;
		FNPCAgent FirstB;
		FirstA.Id = FEntityId(6000);
		FirstB.Id = FEntityId(6000);
		FNpcAwakenedPush PushA;
		FNpcAwakenedPush PushB;
		TestTrue(TEXT("first awakening succeeds"),
			DTNpcSocialLogic::AwakenNpc(FirstA, PoolRngA, AwakenTick, Tuning, PushA));
		TestTrue(TEXT("second awakening succeeds on an identical NPC"),
			DTNpcSocialLogic::AwakenNpc(FirstB, PoolRngB, AwakenTick, Tuning, PushB));
		TestTrue(TEXT("awakening from the same named pool seed is deterministic"),
			FirstA.AwakenedAbility == FirstB.AwakenedAbility && PushA.Level == PushB.Level);
		TestTrue(TEXT("awakening push carries the same NPC identity, ability and level 1"),
			PushA.NpcId == FirstA.Id && PushA.AbilityId == FirstA.AwakenedAbility &&
			PushA.Level == 1 && FirstA.AwakenedLevel == 1);
		TestTrue(TEXT("awakened ability belongs to the NPC pool"),
			DTNpcSocialLogic::DTNpcComedyPool::IsNpcPoolAbility(FirstA.AwakenedAbility));

		const FGameplayTag InitialAbility = FirstA.AwakenedAbility;
		FNpcAwakenedPush DuplicatePush;
		TestTrue(TEXT("D38 forbids awakening a second ability kind"),
			!DTNpcSocialLogic::AwakenNpc(FirstA, PoolRngA, AwakenTick + 10ULL,
				Tuning, DuplicatePush));
		TestTrue(TEXT("failed re-awakening leaves the original ability and level intact"),
			FirstA.AwakenedAbility == InitialAbility && FirstA.AwakenedLevel == 1);

		FRandomStream PoolRngC(12345);
		int32 ValidCount = 0;
		for (int32 i = 0; i < 200; ++i)
		{
			FNPCAgent A;
			A.Id = FEntityId(static_cast<uint64>(7000 + i));
			FNpcAwakenedPush Push;
			if (DTNpcSocialLogic::AwakenNpc(A, PoolRngC, AwakenTick, Tuning, Push) &&
				A.AwakenedAbility.IsValid() &&
				DTNpcSocialLogic::DTNpcComedyPool::IsNpcPoolAbility(A.AwakenedAbility) &&
				Push.AbilityId == A.AwakenedAbility && Push.Level == 1)
			{
				++ValidCount;
			}
		}
		TestTrue(TEXT("200 NPCs each awaken exactly one NPC-pool ability"), ValidCount == 200);
	}

	// ---- 5. Upgrade cooldown, ability identity lock, comedy cap -----------
	{
		FRandomStream PoolRng(98765);
		FNPCAgent A;
		A.Id = FEntityId(8001);
		FNpcAwakenedPush AwakenPush;
		TestTrue(TEXT("upgrade test NPC awakens"),
			DTNpcSocialLogic::AwakenNpc(A, PoolRng, AwakenTick, Tuning, AwakenPush));
		const FGameplayTag LockedAbility = A.AwakenedAbility;

		FNpcAwakenedPush Push;
		TestTrue(TEXT("upgrade is blocked immediately after awakening"),
			!DTNpcSocialLogic::TryUpgradeNpcAbility(A, AwakenTick + 1ULL, Tuning, Push));
		TestTrue(TEXT("upgrade is blocked 1 tick before CD_up"),
			!DTNpcSocialLogic::TryUpgradeNpcAbility(A, AwakenTick + OneDay - 1ULL, Tuning, Push));
		TestTrue(TEXT("upgrade succeeds at CD_up = 1 game day"),
			DTNpcSocialLogic::TryUpgradeNpcAbility(A, AwakenTick + OneDay, Tuning, Push));
		TestTrue(TEXT("upgrade keeps the same ability id and increments level"),
			A.AwakenedAbility == LockedAbility && A.AwakenedLevel == 2 &&
			Push.NpcId == A.Id && Push.AbilityId == LockedAbility && Push.Level == 2);

		uint64 Tick = AwakenTick + OneDay;
		for (int32 Step = 0; Step < 10; ++Step)
		{
			Tick += OneDay;
			TestTrue(TEXT("repeated daily upgrades succeed"),
				DTNpcSocialLogic::TryUpgradeNpcAbility(A, Tick, Tuning, Push));
			TestTrue(TEXT("D38: ability kind never changes across upgrades"),
				A.AwakenedAbility == LockedAbility && Push.AbilityId == LockedAbility);
		}
		TestTrue(TEXT("level advanced to 12 without changing ability kind"), A.AwakenedLevel == 12);
		if (DTNpcSocialLogic::DTNpcComedyPool::IsComedy(LockedAbility))
		{
			TestTrue(TEXT("upgraded comedy remains capped and non-combat"),
				DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(LockedAbility, 12) <= 15.0 &&
				DTNpcSocialLogic::DTNpcComedyPool::CombatContribution(LockedAbility, 12) == 0.0);
		}
	}

	return true;
}

#endif // WITH_AUTOMATION_WORKER
