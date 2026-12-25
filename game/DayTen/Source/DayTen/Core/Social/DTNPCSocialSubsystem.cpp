#include "DTNPCSocialSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../DayTen.h"

const FDayTenTuning& UDTNPCSocialSubsystem::Tuning() const
{
	if (const UFNDDataConfigSubsystem* ConfigPtr = Config.Get())
	{
		return ConfigPtr->GetTuning();
	}
	static const FDayTenTuning Fallback;
	return Fallback;
}

void UDTNPCSocialSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// The nucleus subsystem owns OnNucleiRaided; the clock owns slices and RNG.
	Collection.InitializeDependency<UDTAbilityNucleiSubsystem>();
	Collection.InitializeDependency<UFNDContractsSubsystem>();
	Collection.InitializeDependency<UFNDClockSubsystem>();
	Collection.InitializeDependency<UFNDDataConfigSubsystem>();

	UWorld* WorldPtr = GetWorld();
	if (!WorldPtr)
	{
		return;
	}

	Contracts = WorldPtr->GetSubsystem<UFNDContractsSubsystem>();
	Nuclei = WorldPtr->GetSubsystem<UDTAbilityNucleiSubsystem>();
	Clock = WorldPtr->GetSubsystem<UFNDClockSubsystem>();
	Config = WorldPtr->GetSubsystem<UFNDDataConfigSubsystem>();

	if (UDTAbilityNucleiSubsystem* NucleiPtr = Nuclei.Get())
	{
		RaidHandle = NucleiPtr->OnNucleiRaided.AddUObject(
			this, &UDTNPCSocialSubsystem::HandleNucleiRaided);
	}
	if (UFNDClockSubsystem* ClockPtr = Clock.Get())
	{
		TimeSliceHandle = ClockPtr->OnTimeSlice.AddUObject(
			this, &UDTNPCSocialSubsystem::HandleTimeSlice);
		DayBoundaryHandle = ClockPtr->OnDayBoundary.AddUObject(
			this, &UDTNPCSocialSubsystem::HandleDayBoundary);
	}

	WorldState.PendingApply.Reserve(DTNpcSocialConstants::MaxPendingApplyPerSlice);
	WorldState.UtilityScratch.Init(0.0f, DTNpcSocialConstants::MaxUtilityScratch);
}

void UDTNPCSocialSubsystem::Deinitialize()
{
	if (RaidHandle.IsValid())
	{
		if (UDTAbilityNucleiSubsystem* NucleiPtr = Nuclei.Get())
		{
			NucleiPtr->OnNucleiRaided.Remove(RaidHandle);
		}
		RaidHandle.Reset();
	}
	if (TimeSliceHandle.IsValid() || DayBoundaryHandle.IsValid())
	{
		if (UFNDClockSubsystem* ClockPtr = Clock.Get())
		{
			if (TimeSliceHandle.IsValid())
			{
				ClockPtr->OnTimeSlice.Remove(TimeSliceHandle);
			}
			if (DayBoundaryHandle.IsValid())
			{
				ClockPtr->OnDayBoundary.Remove(DayBoundaryHandle);
			}
		}
		TimeSliceHandle.Reset();
		DayBoundaryHandle.Reset();
	}

	Nuclei.Reset();
	Contracts.Reset();
	Clock.Reset();
	Config.Reset();
	Super::Deinitialize();
}

void UDTNPCSocialSubsystem::Tick(float DeltaTime)
{
	// Only the per-frame immediate-reeval budget is reset here. Game days are
	// never derived from DeltaTime (ADR-001).
	(void)DeltaTime;
	WorldState.ImmediateReevalFrameCount = 0;
}

int32 UDTNPCSocialSubsystem::AddNpc(FEntityId Id, ENpcTier Tier, bool bNarrativeGuard)
{
	const int32 Index = DTNpcSocialLogic::AddAgent(WorldState, Id, Tier, bNarrativeGuard, Tuning());
	if (!bHasFocus && WorldState.Agents.IsValidIndex(Index))
	{
		FocusNpcId = Id;
		bHasFocus = true;
	}
	return Index;
}

FNPCAgent* UDTNPCSocialSubsystem::FindNpc(FEntityId Id)
{
	return DTNpcSocialLogic::FindAgent(WorldState, Id);
}

void UDTNPCSocialSubsystem::SetFocusNpc(FEntityId Id)
{
	if (DTNpcSocialLogic::FindAgent(WorldState, Id))
	{
		FocusNpcId = Id;
		bHasFocus = true;
		PublishCurrentIf5();
	}
}

void UDTNPCSocialSubsystem::NotePlayerRelationEvent(FEntityId Id, float AffinityDelta,
	float TrustDelta, float HatredDelta, bool bNegativeProtected, FName MemoryType,
	float MemoryStrength, bool bMemoryNegative)
{
	FNPCAgent* Agent = FindNpc(Id);
	if (!Agent)
	{
		return;
	}
	const uint64 NowTick = Clock.IsValid() ? Clock->GetGameTick() : WorldState.CurrentTick;
	Agent->PlayerRelation.Affinity = static_cast<float>(FMath::Clamp(
		static_cast<double>(Agent->PlayerRelation.Affinity) + AffinityDelta, -1.0, 1.0));
	Agent->PlayerRelation.Trust = static_cast<float>(FMath::Clamp(
		static_cast<double>(Agent->PlayerRelation.Trust) + TrustDelta, -1.0, 1.0));
	Agent->PlayerRelation.Hatred = static_cast<float>(FMath::Clamp(
		static_cast<double>(Agent->PlayerRelation.Hatred) + HatredDelta, -1.0, 1.0));

	// Player uses the reserved identity 0 in the sparse adjacency table.
	DTNpcSocialLogic::UpsertSparseRelation(*Agent, FEntityId(0),
		AffinityDelta, TrustDelta, HatredDelta, bNegativeProtected, NowTick, Tuning());
	if (MemoryType != NAME_None)
	{
		DTNpcSocialLogic::AddMemory(*Agent, MemoryType, MemoryStrength,
			bMemoryNegative, NowTick, Tuning());
	}
	RequestImmediateReeval(Id);
}

bool UDTNPCSocialSubsystem::RequestImmediateReeval(FEntityId Id)
{
	const int32* Index = WorldState.IndexById.Find(Id.Value);
	UFNDClockSubsystem* ClockPtr = Clock.Get();
	if (!Index || !ClockPtr)
	{
		return false;
	}
	FRandomStream* DecisionRng = ClockPtr->GetNamedStream(FNDStreamNpcDecision());
	if (!DecisionRng)
	{
		return false;
	}
	const bool bQueued = DTNpcSocialLogic::TryImmediateReeval(
		WorldState, *Index, ClockPtr->GetCurrentSlice(), *DecisionRng, Tuning());
	if (bQueued)
	{
		PublishIf5FromFocus(ClockPtr->GetGameTick());
	}
	return bQueued;
}

bool UDTNPCSocialSubsystem::PromoteNpcAbilityUpgrade(FEntityId Id)
{
	FNPCAgent* Agent = FindNpc(Id);
	UFNDClockSubsystem* ClockPtr = Clock.Get();
	if (!Agent || !ClockPtr)
	{
		return false;
	}
	FNpcAwakenedPush Push;
	if (!DTNpcSocialLogic::TryUpgradeNpcAbility(*Agent, ClockPtr->GetGameTick(), Tuning(), Push))
	{
		return false;
	}
	WorldState.PendingAbilityPushes.Add(Push);
	DrainAbilityPushes();
	return true;
}

void UDTNPCSocialSubsystem::PublishCurrentIf5()
{
	const uint64 NowTick = Clock.IsValid() ? Clock->GetGameTick() : WorldState.CurrentTick;
	PublishIf5FromFocus(NowTick);
}

void UDTNPCSocialSubsystem::PublishIf5FromFocus(uint64 NowTick)
{
	if (bHasFocus)
	{
		const int32* Index = WorldState.IndexById.Find(FocusNpcId.Value);
		if (Index && WorldState.Agents.IsValidIndex(*Index))
		{
			// Preserve the four attack.alert fields produced by R-2 raid mapping.
			If5State = DTNpcSocialLogic::BuildIf5Snapshot(
				WorldState, *Index, If5State.AttackAlert, NowTick, Tuning());
		}
	}

	UFNDContractsSubsystem* GatePtr = Contracts.Get();
	if (!GatePtr)
	{
		UE_LOG(LogDayTen, Warning, TEXT("CORE-Social: IF-5 publish skipped; contracts gate unavailable"));
		return;
	}
	GatePtr->PublishIF5(If5State, IFExpectedProducer(EIFKind::IF5_NpcSocial));
}

void UDTNPCSocialSubsystem::DrainAbilityPushes()
{
	UDTAbilityNucleiSubsystem* NucleiPtr = Nuclei.Get();
	if (!NucleiPtr)
	{
		return;
	}
	for (const FNpcAwakenedPush& Push : WorldState.PendingAbilityPushes)
	{
		FNpcAwakened Entry;
		Entry.NpcId = Push.NpcId;
		Entry.AbilityId = Push.AbilityId;
		Entry.Level = Push.Level;
		NucleiPtr->RegisterNpcAwakened(Entry); // push only (ADR-002 decision 5)
	}
	WorldState.PendingAbilityPushes.Reset();
}

void UDTNPCSocialSubsystem::HandleTimeSlice(const FGameTimeSlice& Slice)
{
	UFNDClockSubsystem* ClockPtr = Clock.Get();
	if (!ClockPtr)
	{
		return;
	}
	FRandomStream* DecisionRng = ClockPtr->GetNamedStream(FNDStreamNpcDecision());
	if (!DecisionRng)
	{
		return;
	}

	DTNpcSocialLogic::QueueDecisionsForSlice(WorldState, Slice, *DecisionRng, Tuning());
	const int32 Applied = DTNpcSocialLogic::ApplyPending(WorldState, Tuning());
	if (Applied > 0)
	{
		PublishIf5FromFocus(Slice.TickEnd);
	}
}

void UDTNPCSocialSubsystem::HandleDayBoundary(int32 NewDay)
{
	if (bAwakeningDone || NewDay < 35)
	{
		return;
	}
	UFNDClockSubsystem* ClockPtr = Clock.Get();
	if (!ClockPtr)
	{
		return;
	}
	FRandomStream* PoolRng = ClockPtr->GetNamedStream(FNDStreamNpcPool());
	if (!PoolRng)
	{
		return;
	}
	const uint64 NowTick = ClockPtr->GetGameTick();
	for (FNPCAgent& Agent : WorldState.Agents)
	{
		FNpcAwakenedPush Push;
		if (DTNpcSocialLogic::AwakenNpc(Agent, *PoolRng, NowTick, Tuning(), Push))
		{
			WorldState.PendingAbilityPushes.Add(Push);
		}
	}
	bAwakeningDone = DTNpcSocialLogic::CanAwakenAtTick(NowTick);
	DrainAbilityPushes();
	PublishIf5FromFocus(NowTick);
}

void UDTNPCSocialSubsystem::HandleNucleiRaided(const FRaidRecord& Record, const FNucleiRaidSource& Source)
{
	// Preserved R-2 mapping: writes ONLY the four AttackAlert fields first.
	UE_LOG(LogDayTen, Verbose,
		TEXT("CORE-Social: mapping raid npc=%llu L=%d count=%lld into IF-5 attack.alert"),
		static_cast<unsigned long long>(Record.NpcId.Value), Record.L,
		static_cast<long long>(Record.Count));
	DTNpcSocialRaidLogic::ApplyRaidSourceToIf5(If5State, Source);

	// The raiding NPC is now the focus of the social snapshot; negative memory
	// and hatred make the raid traceable through the causal chain.
	const uint64 NowTick = Clock.IsValid() ? Clock->GetGameTick() : Record.Timestamp;
	if (FNPCAgent* Agent = FindNpc(Record.NpcId))
	{
		const FDayTenTuning& SocialTuning = Tuning();
		SetFocusNpc(Record.NpcId);
		NotePlayerRelationEvent(Record.NpcId,
			static_cast<float>(SocialTuning.NpcRaidAffinityDelta),
			static_cast<float>(SocialTuning.NpcRaidTrustDelta),
			static_cast<float>(SocialTuning.NpcRaidHatredDelta), true,
			DTNpcSocialConstants::MemoryLoot(),
			static_cast<float>(SocialTuning.NpcRaidMemoryStrength), true);
	}
	PublishIf5FromFocus(NowTick);
}
