#include "DTNpcSocialLogic.h"
#include "../../FND/Clock/FNDClockState.h"

namespace
{
	const FGameplayTag TagBarricade()    { return FGameplayTag::RequestGameplayTag(TEXT("Ability.Npc.Barricade")); }
	const FGameplayTag TagScout()        { return FGameplayTag::RequestGameplayTag(TEXT("Ability.Npc.Scout")); }

	uint64 DaysToTicks(double Days)
	{
		return static_cast<uint64>(FMath::Max(0.0, Days) *
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay));
	}

	float ClampUnit(double Value)
	{
		return static_cast<float>(FMath::Clamp(Value, -1.0, 1.0));
	}

	/** Queue one evaluated decision into the preallocated apply buffer. */
	void QueueOneDecision(FNpcSocialWorldState& State, int32 AgentIndex,
		const FGameTimeSlice& Slice, FRandomStream& DecisionRng, const FDayTenTuning& Tuning)
	{
		if (!State.Agents.IsValidIndex(AgentIndex) || !State.Agents[AgentIndex].bAlive)
		{
			return;
		}
		if (State.PendingApply.Num() >= DTNpcSocialConstants::MaxPendingApplyPerSlice)
		{
			return; // bounded buffer; never grows on the hot path
		}
		if (State.UtilityScratch.Num() != DTNpcSocialConstants::MaxUtilityScratch)
		{
			State.UtilityScratch.Init(0.0f, DTNpcSocialConstants::MaxUtilityScratch);
		}

		const FNPCAgent& Agent = State.Agents[AgentIndex];
		float ChosenUtility = 0.0f;
		const ENpcBehaviorKind Behavior = DTNpcSocialLogic::EvaluateAgent(
			Agent, DecisionRng, Slice.TickEnd, Tuning, ChosenUtility,
			State.UtilityScratch.GetData());

		FNpcDecisionResult Result;
		Result.AgentIndex = AgentIndex;
		Result.NpcId = Agent.Id;
		Result.Behavior = Behavior;
		Result.UtilityScore = ChosenUtility;
		Result.Tick = Slice.TickEnd;
		Result.NewBehaviorState = Agent.BehaviorState;
		Result.NewRelationState = Agent.RelationState;
		Result.NewHealthTier = Agent.HealthTier;
		Result.NewIntent = NAME_None;

		switch (Behavior)
		{
		case ENpcBehaviorKind::Melee:
			Result.NewBehaviorState = EBehaviorState::Fighting;
			Result.NewIntent = DTNpcSocialConstants::IntentMelee();
			if (DecisionRng.FRand() < Tuning.NpcMeleeInjuryChance)
			{
				Result.NewHealthTier = EHealthTier::Injured;
			}
			break;
		case ENpcBehaviorKind::BreakInto:
			Result.NewBehaviorState = EBehaviorState::Breaking;
			Result.NewIntent = DTNpcSocialConstants::IntentBreak();
			break;
		case ENpcBehaviorKind::Scavenge:
			Result.NewBehaviorState = EBehaviorState::Looting;
			Result.NewIntent = DTNpcSocialConstants::IntentScavenge();
			if (DecisionRng.FRand() < Tuning.NpcScavengeDeathChance)
			{
				// Narrative guard: key NPCs are never killed by random events.
				Result.NewHealthTier = Agent.bNarrativeGuard ? EHealthTier::Injured : EHealthTier::Critical;
				if (!Agent.bNarrativeGuard)
				{
					Result.NewBehaviorState = EBehaviorState::Dead;
					Result.NewIntent = NAME_None;
				}
			}
			else if (DecisionRng.FRand() < Tuning.NpcScavengeInjuryChance)
			{
				Result.NewHealthTier = EHealthTier::Injured;
			}
			else
			{
				Result.NewHealthTier = EHealthTier::Healthy;
			}
			break;
		case ENpcBehaviorKind::Ally:
			Result.NewRelationState = ERelationState::Allied;
			Result.NewIntent = DTNpcSocialConstants::IntentAlly();
			break;
		case ENpcBehaviorKind::Betray:
			Result.NewRelationState = ERelationState::Betrayer;
			Result.NewIntent = DTNpcSocialConstants::IntentBetray();
			Result.bHasBetrayal = DTNpcSocialLogic::IsBetrayalCausal(
				Agent, Slice.TickEnd, Tuning, Result.BetrayalCause);
			break;
		case ENpcBehaviorKind::AttackPlayer:
			Result.NewBehaviorState = EBehaviorState::Fighting;
			Result.NewRelationState = ERelationState::Hostile;
			Result.NewIntent = DTNpcSocialConstants::IntentAttackPlayer();
			break;
		default:
			break;
		}

		State.PendingApply.Add(Result);
	}
}

// ---------------------------------------------------------------------------
// Story 3.1: pool, sparse relations, lazy memory, buckets, tiers
// ---------------------------------------------------------------------------

uint32 DTNpcSocialLogic::StableBucket(FEntityId Id, int32 BucketCount)
{
	const int32 Count = FMath::Max(1, BucketCount);
	const uint64 V = Id.Value;
	const uint32 Mixed = static_cast<uint32>(V ^ (V >> 13) ^ (V >> 29) ^ (V >> 47));
	return Mixed % static_cast<uint32>(Count);
}

int32 DTNpcSocialLogic::MemoryCapacity(const FDayTenTuning& Tuning)
{
	return FMath::Clamp(Tuning.NpcMemoryCapacity, 1, DTNpcSocialConstants::MaxMemoryEntries);
}

int32 DTNpcSocialLogic::AddAgent(FNpcSocialWorldState& State, FEntityId Id, ENpcTier Tier,
	bool bNarrativeGuard, const FDayTenTuning& Tuning)
{
	if (const int32* Existing = State.IndexById.Find(Id.Value))
	{
		return *Existing;
	}

	const int32 Index = State.Agents.AddDefaulted();
	FNPCAgent& Agent = State.Agents[Index];
	Agent.Id = Id;
	Agent.Tier = Tier;
	Agent.bNarrativeGuard = bNarrativeGuard;
	Agent.Bucket = static_cast<int32>(StableBucket(Id, Tuning.NpcBucketCount));
	Agent.Needs.Hunger = 0.0f;
	Agent.Needs.Safety = 0.0f;
	Agent.Needs.Supply = 0.0f;
	Agent.Needs.Social = 0.0f;
	Agent.Relations.Reserve(FMath::Max(1, Tuning.NpcSparseRelationK));

	State.IndexById.Add(Id.Value, Index);
	if (State.PendingApply.Max() < DTNpcSocialConstants::MaxPendingApplyPerSlice)
	{
		State.PendingApply.Reserve(DTNpcSocialConstants::MaxPendingApplyPerSlice);
	}
	if (State.UtilityScratch.Num() != DTNpcSocialConstants::MaxUtilityScratch)
	{
		State.UtilityScratch.Init(0.0f, DTNpcSocialConstants::MaxUtilityScratch);
	}
	if (State.BetrayalLog.Max() < DTNpcSocialConstants::MaxBetrayalLogEntries)
	{
		State.BetrayalLog.Reserve(DTNpcSocialConstants::MaxBetrayalLogEntries);
	}
	return Index;
}

FNPCAgent* DTNpcSocialLogic::FindAgent(FNpcSocialWorldState& State, FEntityId Id)
{
	if (const int32* Index = State.IndexById.Find(Id.Value))
	{
		return State.Agents.IsValidIndex(*Index) ? &State.Agents[*Index] : nullptr;
	}
	return nullptr;
}

const FNPCAgent* DTNpcSocialLogic::FindAgent(const FNpcSocialWorldState& State, FEntityId Id)
{
	if (const int32* Index = State.IndexById.Find(Id.Value))
	{
		return State.Agents.IsValidIndex(*Index) ? &State.Agents[*Index] : nullptr;
	}
	return nullptr;
}

float DTNpcSocialLogic::MemoryEffectiveStrength(const FMemoryEntry& Entry, uint64 NowTick,
	const FDayTenTuning& Tuning)
{
	if (Entry.BaseStrength <= 0.0f)
	{
		return 0.0f;
	}
	const double HalfLifeDays = FMath::Max(0.0001, Tuning.NpcMemoryHalfLifeDays);
	const double ElapsedDays = NowTick >= Entry.Timestamp
		? static_cast<double>(NowTick - Entry.Timestamp) / static_cast<double>(FDayTenClockConstants::TicksPerGameDay)
		: 0.0;
	const double Decayed = static_cast<double>(Entry.BaseStrength) *
		FMath::Pow(2.0, -ElapsedDays / HalfLifeDays);
	return static_cast<float>(FMath::Clamp(Decayed, 0.0, 1.0));
}

void DTNpcSocialLogic::AddMemory(FNPCAgent& Agent, FName Type, float BaseStrength, bool bNegative,
	uint64 NowTick, const FDayTenTuning& Tuning)
{
	const int32 Capacity = MemoryCapacity(Tuning);
	FMemoryEntry Entry;
	Entry.Type = Type;
	Entry.BaseStrength = static_cast<float>(FMath::Clamp(BaseStrength, 0.0f, 1.0f));
	Entry.Timestamp = NowTick;
	Entry.bNegative = bNegative;

	if (Agent.MemoryCount < Capacity)
	{
		const int32 Slot = (Agent.MemoryHead + Agent.MemoryCount) % Capacity;
		Agent.Memory[Slot] = Entry;
		++Agent.MemoryCount;
	}
	else
	{
		Agent.Memory[Agent.MemoryHead] = Entry;
		Agent.MemoryHead = (Agent.MemoryHead + 1) % Capacity;
	}
}

float DTNpcSocialLogic::MemoryModifier(const FNPCAgent& Agent, uint64 NowTick,
	const FDayTenTuning& Tuning, float& OutNegativeSum, int32& OutStrongestNegativeIndex)
{
	const int32 Capacity = MemoryCapacity(Tuning);
	float Signed = 0.0f;
	float NegativeSum = 0.0f;
	float StrongestNegative = 0.0f;
	int32 StrongestIndex = -1;
	OutNegativeSum = 0.0f;
	OutStrongestNegativeIndex = -1;

	const int32 Count = FMath::Min(Agent.MemoryCount, Capacity);
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 Slot = (Agent.MemoryHead + i) % Capacity;
		const FMemoryEntry& Entry = Agent.Memory[Slot];
		const float Effective = MemoryEffectiveStrength(Entry, NowTick, Tuning);
		if (Effective <= 0.0f)
		{
			continue;
		}
		if (Entry.bNegative)
		{
			Signed -= Effective;
			NegativeSum += Effective;
			if (Effective > StrongestNegative)
			{
				StrongestNegative = Effective;
				StrongestIndex = i;
			}
		}
		else
		{
			Signed += Effective;
		}
	}
	OutNegativeSum = NegativeSum;
	OutStrongestNegativeIndex = StrongestIndex;
	return ClampUnit(Signed);
}

void DTNpcSocialLogic::UpsertSparseRelation(FNPCAgent& Agent, FEntityId Target,
	float DeltaAffinity, float DeltaTrust, float DeltaHatred,
	bool bNegativeProtected, uint64 NowTick, const FDayTenTuning& Tuning)
{
	for (FSparseRelation& Edge : Agent.Relations)
	{
		if (Edge.Target == Target)
		{
			Edge.Affinity = ClampUnit(Edge.Affinity + DeltaAffinity);
			Edge.Trust = ClampUnit(Edge.Trust + DeltaTrust);
			Edge.Hatred = ClampUnit(Edge.Hatred + DeltaHatred);
			Edge.bNegativeProtected |= bNegativeProtected;
			Edge.LastTouchTick = NowTick;
			return;
		}
	}

	const int32 K = FMath::Max(1, Tuning.NpcSparseRelationK);
	if (!Agent.Relations.IsValidIndex(0))
	{
		Agent.Relations.Reserve(K);
	}
	if (Agent.Relations.Num() >= K)
	{
		// Evict the weakest positive/neutral edge; damage/betrayal edges survive.
		int32 WeakestIndex = INDEX_NONE;
		float WeakestScore = TNumericLimits<float>::Max();
		for (int32 i = 0; i < Agent.Relations.Num(); ++i)
		{
			const FSparseRelation& Edge = Agent.Relations[i];
			if (Edge.bNegativeProtected)
			{
				continue;
			}
			const float Score = Edge.Affinity + Edge.Trust - FMath::Abs(Edge.Hatred);
			if (Score < WeakestScore)
			{
				WeakestScore = Score;
				WeakestIndex = i;
			}
		}
		if (WeakestIndex == INDEX_NONE)
		{
			return; // all K edges are protected negative memory; never evict them
		}
		FSparseRelation& Replace = Agent.Relations[WeakestIndex];
		Replace.Target = Target;
		Replace.Affinity = ClampUnit(DeltaAffinity);
		Replace.Trust = ClampUnit(DeltaTrust);
		Replace.Hatred = ClampUnit(DeltaHatred);
		Replace.bNegativeProtected = bNegativeProtected;
		Replace.LastTouchTick = NowTick;
		return;
	}

	FSparseRelation Edge;
	Edge.Target = Target;
	Edge.Affinity = ClampUnit(DeltaAffinity);
	Edge.Trust = ClampUnit(DeltaTrust);
	Edge.Hatred = ClampUnit(DeltaHatred);
	Edge.bNegativeProtected = bNegativeProtected;
	Edge.LastTouchTick = NowTick;
	Agent.Relations.Add(Edge);
}

void DTNpcSocialLogic::UpdateNeeds(FNPCAgent& Agent, double DeltaDays, const FDayTenTuning& Tuning)
{
	const double D = FMath::Max(0.0, DeltaDays);
	if (D <= 0.0)
	{
		return;
	}
	Agent.Needs.Hunger = static_cast<float>(FMath::Clamp(
		static_cast<double>(Agent.Needs.Hunger) + Tuning.NpcHungerDecayPerDay * D, 0.0, 1.0));
	Agent.Needs.Safety = static_cast<float>(FMath::Clamp(
		static_cast<double>(Agent.Needs.Safety) + Tuning.NpcSafetyDecayPerDay * D, 0.0, 1.0));
	Agent.Needs.Supply = static_cast<float>(FMath::Clamp(
		static_cast<double>(Agent.Needs.Supply) + Tuning.NpcSupplyDecayPerDay * D, 0.0, 1.0));
	Agent.Needs.Social = static_cast<float>(FMath::Clamp(
		static_cast<double>(Agent.Needs.Social) + Tuning.NpcSocialDecayPerDay * D, 0.0, 1.0));
}

// ---------------------------------------------------------------------------
// Story 3.2: utility, six behaviours, betrayal causality
// ---------------------------------------------------------------------------

bool DTNpcSocialLogic::IsBetrayalCausal(const FNPCAgent& Agent, uint64 NowTick,
	const FDayTenTuning& Tuning, FBetrayalCause& OutCause)
{
	float NegativeSum = 0.0f;
	int32 StrongestIndex = -1;
	const float MemoryMod = MemoryModifier(Agent, NowTick, Tuning, NegativeSum, StrongestIndex);
	if (StrongestIndex < 0 || MemoryMod > -Tuning.NpcNoCausalBetrayalMargin)
	{
		return false; // no significant negative memory => no betrayal, ever
	}
	const float RequiredHatred = static_cast<float>(Tuning.NpcBetrayHatredBase + NegativeSum * 0.5);
	if (Agent.PlayerRelation.Hatred < RequiredHatred)
	{
		return false;
	}

	const int32 Capacity = MemoryCapacity(Tuning);
	const int32 Slot = (Agent.MemoryHead + StrongestIndex) % Capacity;
	const FMemoryEntry& Source = Agent.Memory[Slot];

	OutCause = FBetrayalCause();
	OutCause.NpcId = Agent.Id;
	OutCause.MemoryType = Source.Type;
	OutCause.MemoryStrength = MemoryEffectiveStrength(Source, NowTick, Tuning);
	OutCause.Hatred = Agent.PlayerRelation.Hatred;
	OutCause.Tick = NowTick;
	OutCause.MemoryIndex = StrongestIndex;
	return true;
}

ENpcBehaviorKind DTNpcSocialLogic::EvaluateAgent(const FNPCAgent& Agent, FRandomStream& DecisionRng,
	uint64 NowTick, const FDayTenTuning& Tuning, float& OutUtility, float* InOutScratch)
{
	const float NeedUrgency = (Agent.Needs.Hunger + Agent.Needs.Safety +
		Agent.Needs.Supply + Agent.Needs.Social) * 0.25f;
	const float RelationTendency = ClampUnit(
		Agent.PlayerRelation.Trust - Agent.PlayerRelation.Hatred + Agent.PlayerRelation.Affinity * 0.5);
	float NegativeSum = 0.0f;
	int32 StrongestNegativeIndex = -1;
	const float MemoryMod = MemoryModifier(Agent, NowTick, Tuning, NegativeSum, StrongestNegativeIndex);
	const float EnvPressure = ClampUnit(Agent.Needs.Safety * 0.5 + Agent.Needs.Supply * 0.5);
	const float Eps = static_cast<float>((DecisionRng.FRand() * 2.0 - 1.0) * Tuning.NpcUtilityEpsilon);

	const float W1 = static_cast<float>(Tuning.NpcUtilityWeightNeed);
	const float W2 = static_cast<float>(Tuning.NpcUtilityWeightRelation);
	const float W3 = static_cast<float>(Tuning.NpcUtilityWeightMemory);
	const float W4 = static_cast<float>(Tuning.NpcUtilityWeightEnv);

	// Scratch is preallocated by the world state on the hot path; standalone
	// callers (tests) may pass nullptr to use a local fixed-size buffer.
	float LocalScores[DTNpcSocialConstants::MaxUtilityScratch];
	float* Scores = InOutScratch ? InOutScratch : LocalScores;
	for (int32 i = 0; i < DTNpcSocialConstants::MaxUtilityScratch; ++i)
	{
		Scores[i] = static_cast<float>(DTNpcSocialConstants::InactiveUtility);
	}

	// Combat contribution of an awakened comedy ability is always zero (D34/D38).
	const double CombatAbilityBonus = DTNpcComedyPool::CombatContribution(
		Agent.AwakenedAbility, Agent.AwakenedLevel);

	const float NeedBaseline = W1 * NeedUrgency * 0.25f;

	Scores[static_cast<int32>(ENpcBehaviorKind::Melee)] =
		NeedBaseline + W1 * Agent.Needs.Supply + W2 * Agent.PlayerRelation.Hatred +
		W3 * MemoryMod * 0.5f + W4 * EnvPressure * 0.3f +
		static_cast<float>(CombatAbilityBonus) + Eps;
	Scores[static_cast<int32>(ENpcBehaviorKind::BreakInto)] =
		NeedBaseline + W1 * Agent.Needs.Supply * 0.9f + W2 * (-Agent.PlayerRelation.Trust) +
		W3 * MemoryMod * 0.2f + W4 * EnvPressure * 0.2f + Eps;
	Scores[static_cast<int32>(ENpcBehaviorKind::Scavenge)] =
		NeedBaseline + W1 * Agent.Needs.Supply + W4 * EnvPressure * 0.6f + Eps;

	// Alliance gate: trust >= T_ally and no betrayal memory.
	bool bHasBetrayalMemory = false;
	const int32 Capacity = MemoryCapacity(Tuning);
	for (int32 i = 0; i < FMath::Min(Agent.MemoryCount, Capacity); ++i)
	{
		const FMemoryEntry& Entry = Agent.Memory[(Agent.MemoryHead + i) % Capacity];
		if (Entry.Type == DTNpcSocialConstants::MemoryBetrayal() &&
			MemoryEffectiveStrength(Entry, NowTick, Tuning) > 0.01f)
		{
			bHasBetrayalMemory = true;
			break;
		}
	}
	if (Agent.PlayerRelation.Trust >= static_cast<float>(Tuning.NpcAllyTrustThreshold) &&
		!bHasBetrayalMemory)
	{
		Scores[static_cast<int32>(ENpcBehaviorKind::Ally)] =
			W1 * Agent.Needs.Social * 0.8f + W2 * RelationTendency +
			W3 * FMath::Max(0.0f, -MemoryMod) * 0.8f + Eps;
	}

	// Betrayal hard constraint: significant negative memory + hatred over
	// threshold. Epsilon is never enough by itself.
	FBetrayalCause Cause;
	if (IsBetrayalCausal(Agent, NowTick, Tuning, Cause))
	{
		Scores[static_cast<int32>(ENpcBehaviorKind::Betray)] =
			W2 * Agent.PlayerRelation.Hatred + W3 * (-MemoryMod) + Eps;
	}

	if (Agent.PlayerRelation.Hatred >= static_cast<float>(Tuning.NpcBetrayHatredBase) &&
		(Agent.RelationState == ERelationState::Hostile || Agent.RelationState == ERelationState::Betrayer))
	{
		Scores[static_cast<int32>(ENpcBehaviorKind::AttackPlayer)] =
			W2 * Agent.PlayerRelation.Hatred + W3 * (-MemoryMod) * 0.5f + Eps;
	}

	// Deterministic tie-break: lower enum index wins.
	ENpcBehaviorKind Best = ENpcBehaviorKind::Scavenge;
	float BestScore = Scores[static_cast<int32>(Best)];
	for (int32 i = 0; i < DTNpcSocialConstants::MaxUtilityScratch; ++i)
	{
		if (Scores[i] > BestScore)
		{
			BestScore = Scores[i];
			Best = static_cast<ENpcBehaviorKind>(i);
		}
	}
	OutUtility = BestScore;
	return Best;
}

void DTNpcSocialLogic::QueueDecisionsForSlice(FNpcSocialWorldState& State,
	const FGameTimeSlice& Slice, FRandomStream& DecisionRng, const FDayTenTuning& Tuning)
{
	const int64 PeriodTicks = FMath::Max<int64>(1,
		FMath::RoundToInt64(Tuning.NpcDecisionPeriodDays *
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay)));
	const int32 BucketCount = FMath::Clamp(Tuning.NpcBucketCount, 1, 64);
	const int32 Stride = FMath::Max(1, Tuning.NpcTierCDecisionBucketStride);
	const int64 BucketTicks = FMath::Max<int64>(1, PeriodTicks / BucketCount);

	const uint64 Now = Slice.TickEnd;
	State.CurrentTick = Now;
	const uint64 Epoch = Now / static_cast<uint64>(PeriodTicks);
	const int32 Slot = static_cast<int32>((Now % static_cast<uint64>(PeriodTicks)) /
		static_cast<uint64>(BucketTicks));
	State.LastProcessedEpoch = Epoch;
	State.LastProcessedSlot = Slot;
	State.bHasStartedScheduling = true;

	const double DeltaDays = Slice.TickEnd >= Slice.TickStart
		? static_cast<double>(Slice.TickEnd - Slice.TickStart) /
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay)
		: 0.0;

	for (int32 i = 0; i < State.Agents.Num(); ++i)
	{
		FNPCAgent& Agent = State.Agents[i];
		if (!Agent.bAlive)
		{
			continue;
		}
		UpdateNeeds(Agent, DeltaDays, Tuning);

		bool bDue = false;
		const bool bCooldownDone = !Agent.bHasDecided ||
			(Now >= Agent.LastDecisionTick && Now - Agent.LastDecisionTick >= static_cast<uint64>(PeriodTicks));

		if (Agent.Tier == ENpcTier::A)
		{
			// Tier A is guaranteed once per decision period; slot 0 is the anchor.
			bDue = Slot == 0 && bCooldownDone;
		}
		else if (Agent.Bucket == Slot && bCooldownDone)
		{
			bDue = (Agent.Tier == ENpcTier::B) || (Slot % Stride == 0);
		}

		if (bDue)
		{
			Agent.LastDecisionTick = Now;
			Agent.bHasDecided = true;
			QueueOneDecision(State, i, Slice, DecisionRng, Tuning);
		}
	}
}

bool DTNpcSocialLogic::TryImmediateReeval(FNpcSocialWorldState& State, int32 AgentIndex,
	const FGameTimeSlice& Slice, FRandomStream& DecisionRng, const FDayTenTuning& Tuning)
{
	const int32 FrameMax = FMath::Max(1, Tuning.NpcImmediateReevalPerFrameMax);
	if (State.ImmediateReevalFrameCount >= FrameMax ||
		!State.Agents.IsValidIndex(AgentIndex) || !State.Agents[AgentIndex].bAlive)
	{
		return false;
	}

	FNPCAgent& Agent = State.Agents[AgentIndex];
	const uint64 CooldownTicks = FMath::Max<uint64>(1,
		FMath::RoundToInt64(Tuning.NpcImmediateReevalCooldownRealSeconds *
			static_cast<double>(FDayTenClockConstants::TicksPerRealSecond)));
	if (Agent.bHasImmediateReeval && Slice.TickEnd >= Agent.LastImmediateReevalTick &&
		Slice.TickEnd - Agent.LastImmediateReevalTick < CooldownTicks)
	{
		return false;
	}

	Agent.bHasImmediateReeval = true;
	Agent.LastImmediateReevalTick = Slice.TickEnd;
	Agent.LastDecisionTick = Slice.TickEnd;
	Agent.bHasDecided = true;
	++State.ImmediateReevalFrameCount;
	QueueOneDecision(State, AgentIndex, Slice, DecisionRng, Tuning);
	return true;
}

int32 DTNpcSocialLogic::ApplyPending(FNpcSocialWorldState& State, const FDayTenTuning& Tuning)
{
	(void)Tuning;
	const int32 Applied = State.PendingApply.Num();
	for (const FNpcDecisionResult& Result : State.PendingApply)
	{
		if (!State.Agents.IsValidIndex(Result.AgentIndex))
		{
			continue;
		}
		FNPCAgent& Agent = State.Agents[Result.AgentIndex];
		if (Agent.Id != Result.NpcId)
		{
			continue;
		}
		Agent.BehaviorState = Result.NewBehaviorState;
		Agent.RelationState = Result.NewRelationState;
		Agent.HealthTier = Result.NewHealthTier;
		Agent.Intent = Result.NewIntent;
		Agent.UtilityScore = Result.UtilityScore;
		if (Result.NewHealthTier == EHealthTier::Critical && Result.NewBehaviorState == EBehaviorState::Dead)
		{
			Agent.bAlive = false;
		}
		if (Result.bHasBetrayal && State.BetrayalLog.Num() < DTNpcSocialConstants::MaxBetrayalLogEntries)
		{
			State.BetrayalLog.Add(Result.BetrayalCause);
		}
	}
	State.PendingApply.Reset(); // retains capacity; single apply phase
	return Applied;
}

FIF5NpcSocialState DTNpcSocialLogic::BuildIf5Snapshot(const FNPCAgent& Agent,
	const FAttackAlert& PreservedAlert, uint64 NowTick, const FDayTenTuning& Tuning)
{
	FIF5NpcSocialState Snapshot;
	Snapshot.RelationState = Agent.RelationState;
	Snapshot.RelationVec = Agent.PlayerRelation;
	Snapshot.BehaviorState = Agent.BehaviorState;
	Snapshot.AttackAlert = PreservedAlert; // R-2 raid mapping coexists
	Snapshot.HealthTier = Agent.HealthTier;
	Snapshot.Needs = Agent.Needs;
	Snapshot.Intent = Agent.Intent;

	Snapshot.MemoryMarks.Reset(); // retains capacity; no hot-path allocation
	const int32 Capacity = MemoryCapacity(Tuning);
	for (int32 i = 0; i < FMath::Min(Agent.MemoryCount, Capacity); ++i)
	{
		const FMemoryEntry& Entry = Agent.Memory[(Agent.MemoryHead + i) % Capacity];
		const float Effective = MemoryEffectiveStrength(Entry, NowTick, Tuning);
		if (Effective > 0.001f)
		{
			FMemoryMark Mark;
			Mark.Type = Entry.Type;
			Mark.Strength = Effective;
			Snapshot.MemoryMarks.Add(Mark);
		}
	}
	return Snapshot;
}

FIF5NpcSocialState DTNpcSocialLogic::BuildIf5Snapshot(const FNpcSocialWorldState& State,
	int32 AgentIndex, const FAttackAlert& PreservedAlert, uint64 NowTick, const FDayTenTuning& Tuning)
{
	if (!State.Agents.IsValidIndex(AgentIndex))
	{
		FIF5NpcSocialState Empty;
		Empty.AttackAlert = PreservedAlert;
		return Empty;
	}
	return BuildIf5Snapshot(State.Agents[AgentIndex], PreservedAlert, NowTick, Tuning);
}

// ---------------------------------------------------------------------------
// Story 3.4: D38 single ability + comedy pool
// ---------------------------------------------------------------------------

namespace DTNpcComedyPoolInternal
{
	TArray<FComedyAbilityDef> BuildDefinitions()
	{
		TArray<FComedyAbilityDef> Defs;
		FComedyAbilityDef Sticky;
		Sticky.Id = FGameplayTag::RequestGameplayTag(TEXT("Ability.Comedy.StickyNote"));
		Sticky.Name = FName(TEXT("StickyNote"));
		Sticky.BaseMagnitude = 3.0;   // seconds of disabled interaction
		Sticky.PerLevelMagnitude = 0.5;
		Sticky.MaxMagnitude = 6.0;
		Defs.Add(Sticky);

		FComedyAbilityDef Sneeze;
		Sneeze.Id = FGameplayTag::RequestGameplayTag(TEXT("Ability.Comedy.Sneeze"));
		Sneeze.Name = FName(TEXT("Sneeze"));
		Sneeze.BaseMagnitude = 1.0;   // metres knockback at level 1
		Sneeze.PerLevelMagnitude = 3.0;
		Sneeze.MaxMagnitude = 15.0;
		Defs.Add(Sneeze);

		FComedyAbilityDef Sock;
		Sock.Id = FGameplayTag::RequestGameplayTag(TEXT("Ability.Comedy.SockGremlin"));
		Sock.Name = FName(TEXT("SockGremlin"));
		Sock.BaseMagnitude = 1.0;     // one sock per level
		Sock.PerLevelMagnitude = 1.0;
		Sock.MaxMagnitude = 3.0;
		Defs.Add(Sock);

		FComedyAbilityDef Voice;
		Voice.Id = FGameplayTag::RequestGameplayTag(TEXT("Ability.Comedy.VoiceLoop"));
		Voice.Name = FName(TEXT("VoiceLoop"));
		Voice.BaseMagnitude = 2.0;    // repeats at level 1
		Voice.PerLevelMagnitude = 1.0;
		Voice.MaxMagnitude = 4.0;
		Defs.Add(Voice);
		return Defs;
	}

	TArray<FGameplayTag> BuildNpcPool()
	{
		TArray<FGameplayTag> Pool;
		for (const FComedyAbilityDef& Def : DTNpcSocialLogic::DTNpcComedyPool::Definitions())
		{
			Pool.Add(Def.Id);
		}
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Npc.Barricade")));
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Npc.Scout")));
		return Pool;
	}
}

const TArray<FComedyAbilityDef>& DTNpcSocialLogic::DTNpcComedyPool::Definitions()
{
	static const TArray<FComedyAbilityDef> Defs = DTNpcComedyPoolInternal::BuildDefinitions();
	return Defs;
}

bool DTNpcSocialLogic::DTNpcComedyPool::IsComedy(FGameplayTag AbilityId)
{
	return Find(AbilityId) != nullptr;
}

bool DTNpcSocialLogic::DTNpcComedyPool::IsPlayerAllowed(FGameplayTag AbilityId)
{
	// D24: comedy abilities live only in the NPC pool.
	return !IsComedy(AbilityId);
}

bool DTNpcSocialLogic::DTNpcComedyPool::IsNpcPoolAbility(FGameplayTag AbilityId)
{
	if (IsComedy(AbilityId))
	{
		return true;
	}
	return AbilityId == TagBarricade() || AbilityId == TagScout();
}

const FComedyAbilityDef* DTNpcSocialLogic::DTNpcComedyPool::Find(FGameplayTag AbilityId)
{
	for (const FComedyAbilityDef& Def : Definitions())
	{
		if (Def.Id == AbilityId)
		{
			return &Def;
		}
	}
	return nullptr;
}

double DTNpcSocialLogic::DTNpcComedyPool::EffectiveMagnitude(FGameplayTag AbilityId, int32 Level)
{
	const FComedyAbilityDef* Def = Find(AbilityId);
	if (!Def || Level <= 0)
	{
		return 0.0;
	}
	const double Raw = Def->BaseMagnitude + Def->PerLevelMagnitude * static_cast<double>(Level - 1);
	return FMath::Min(Raw, Def->MaxMagnitude);
}

double DTNpcSocialLogic::DTNpcComedyPool::CombatContribution(FGameplayTag, int32)
{
	return 0.0; // comedy stays comedy even after upgrading (D34/D38)
}

bool DTNpcSocialLogic::CanAwakenAtTick(uint64 NowTick)
{
	return NowTick >= DaysToTicks(35.0); // concept section 8.2.2: day 35 collective awakening
}

bool DTNpcSocialLogic::AwakenNpc(FNPCAgent& Agent, FRandomStream& PoolRng, uint64 NowTick,
	const FDayTenTuning& Tuning, FNpcAwakenedPush& OutPush)
{
	(void)Tuning;
	if (Agent.AwakenedAbility.IsValid())
	{
		return false; // D38: one ability per NPC,定型 at awakening
	}
	static const TArray<FGameplayTag> NpcPool = DTNpcComedyPoolInternal::BuildNpcPool();
	if (NpcPool.Num() == 0)
	{
		return false;
	}
	const int32 Pick = PoolRng.RandRange(0, NpcPool.Num() - 1);
	Agent.AwakenedAbility = NpcPool[Pick];
	Agent.AwakenedLevel = 1;
	Agent.LastAbilityUpgradeTick = NowTick;

	OutPush = FNpcAwakenedPush();
	OutPush.NpcId = Agent.Id;
	OutPush.AbilityId = Agent.AwakenedAbility;
	OutPush.Level = 1;
	return true;
}

bool DTNpcSocialLogic::TryUpgradeNpcAbility(FNPCAgent& Agent, uint64 NowTick,
	const FDayTenTuning& Tuning, FNpcAwakenedPush& OutPush)
{
	if (!Agent.AwakenedAbility.IsValid() || NowTick < Agent.LastAbilityUpgradeTick)
	{
		return false;
	}
	const uint64 CooldownTicks = DaysToTicks(Tuning.NpcUpgradeCooldownDays);
	if (NowTick - Agent.LastAbilityUpgradeTick < CooldownTicks)
	{
		return false;
	}

	++Agent.AwakenedLevel;
	Agent.LastAbilityUpgradeTick = NowTick;

	OutPush = FNpcAwakenedPush();
	OutPush.NpcId = Agent.Id;
	OutPush.AbilityId = Agent.AwakenedAbility; // unchanged (D38)
	OutPush.Level = Agent.AwakenedLevel;
	return true;
}
