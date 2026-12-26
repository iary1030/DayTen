#include "DTGrowthLogic.h"
#include "../../FND/Clock/FNDClockState.h"

namespace
{
	// Loop safety guard only (prevents a hang if a caller injects an absurd
	// DevourProgress). D33 has no design level cap; this is not a maxLevel.
	constexpr int32 MaxLevelUpsPerTransaction = 64;

	// Concept section 8.2.2 / 03 GDD section 7.4: no zombies or mutants exist
	// before the day-35 apocalypse, so awakening must stay disabled.
	constexpr uint64 AwakenEnabledTick = 35ULL * FDayTenClockConstants::TicksPerGameDay;

	TArray<FGameplayTag> BuildZombiePool()
	{
		TArray<FGameplayTag> Pool;
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Enemy.Zombie.ClawRend")));
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Enemy.Zombie.BloodHowl")));
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Enemy.Zombie.BoneSpike")));
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Enemy.Zombie.NecroticBite")));
		return Pool;
	}

	TArray<FGameplayTag> BuildMutantPool()
	{
		TArray<FGameplayTag> Pool;
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Enemy.Mutant.VenomSpit")));
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Enemy.Mutant.ThornBurst")));
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Enemy.Mutant.AcidCharge")));
		Pool.Add(FGameplayTag::RequestGameplayTag(TEXT("Ability.Enemy.Mutant.CarapaceShell")));
		return Pool;
	}
}

int32 DTGrowthLogic::AddAgent(FDevourState& State, FEntityId Id, EGrowthEntityKind Kind,
	int32 InitialLevel)
{
	if (const int32* Existing = State.IndexById.Find(Id.Value))
	{
		return *Existing;
	}
	const int32 Index = State.Agents.AddDefaulted();
	FDevourAgent& Agent = State.Agents[Index];
	Agent.Id = Id;
	Agent.Kind = Kind;
	Agent.Level = FMath::Max(0, InitialLevel);
	Agent.DevourProgress = 0.0;
	Agent.bConsumed = false;
	Agent.bAwakened = false;
	State.IndexById.Add(Id.Value, Index);
	return Index;
}

FDevourAgent* DTGrowthLogic::FindAgent(FDevourState& State, FEntityId Id)
{
	if (const int32* Index = State.IndexById.Find(Id.Value))
	{
		return State.Agents.IsValidIndex(*Index) ? &State.Agents[*Index] : nullptr;
	}
	return nullptr;
}

const FDevourAgent* DTGrowthLogic::FindAgent(const FDevourState& State, FEntityId Id)
{
	if (const int32* Index = State.IndexById.Find(Id.Value))
	{
		return State.Agents.IsValidIndex(*Index) ? &State.Agents[*Index] : nullptr;
	}
	return nullptr;
}

int32 DTGrowthLogic::EffectiveTargetLevel(EGrowthEntityKind Kind, int32 ActualLevel)
{
	// D21/D29: only zombies and mutants carry a growth level; humans and
	// non-mutant critters count as level-0 units.
	return GrowthKindCanDevour(Kind) ? FMath::Max(0, ActualLevel) : 0;
}

int32 DTGrowthLogic::DropNucleusLevelForTarget(int32 TargetLevel)
{
	// D30: level 0 drops nothing; level N >= 1 drops L(N).
	return FMath::Max(0, TargetLevel);
}

EDevourResult DTGrowthLogic::TryDevour(FDevourState& State, FEntityId AttackerId,
	FEntityId TargetId, const FDevourContext& Ctx, FDevourOutcome& Out)
{
	Out = FDevourOutcome();
	Out.AttackerId = AttackerId;
	Out.TargetId = TargetId;

	FDevourAgent* Attacker = FindAgent(State, AttackerId);
	FDevourAgent* Target = FindAgent(State, TargetId);
	if (!Attacker || !Target || AttackerId == TargetId ||
		!GrowthKindCanDevour(Attacker->Kind) || Attacker->bConsumed)
	{
		Out.Result = EDevourResult::InvalidEntity;
		Out.NewLevel = Attacker ? Attacker->Level : 0;
		return Out.Result;
	}

	// R-1 (03 GDD section 7.1 / 01 GDD C-1): player touch-lock takes priority
	// over every hostile devour. The target remains untouched and unconsumed.
	if (Ctx.Claims && Ctx.Claims->IsClaimedByPlayer(TargetId))
	{
		Out.Result = EDevourResult::PlayerProtected;
		Out.NewLevel = Attacker->Level;
		return Out.Result;
	}

	// First-come ownership: one target can contribute to exactly one attacker.
	if (Target->bConsumed)
	{
		Out.Result = EDevourResult::AlreadyConsumed;
		Out.NewLevel = Attacker->Level;
		return Out.Result;
	}

	const int32 EffectiveLevel = EffectiveTargetLevel(Target->Kind, Target->Level);
	const double Contribution = FDayTenMath::DevourContribution(
		1.0, Attacker->Level, EffectiveLevel, Ctx.Tuning);

	// Ownership is consumed even when the decay gap reduces progress to zero.
	Target->bConsumed = true;
	Target->ConsumedBy = AttackerId;
	Out.AppliedContribution = Contribution;
	Out.TargetLevelForCurve = EffectiveLevel;
	Out.DroppedNucleusLevel = DropNucleusLevelForTarget(Target->Level);
	Out.NewLevel = Attacker->Level;

	if (Contribution <= 0.0)
	{
		Out.Result = EDevourResult::NoProgress;
		return Out.Result;
	}

	Attacker->DevourProgress += Contribution;
	int32 NextLevel = Attacker->Level + 1;
	int32 LevelUps = 0;
	while (LevelUps < MaxLevelUpsPerTransaction)
	{
		const double Threshold = FDayTenMath::DevourRequiredUnits(NextLevel, Ctx.Tuning);
		if (Threshold <= 0.0 || Attacker->DevourProgress < Threshold)
		{
			break;
		}
		Attacker->DevourProgress -= Threshold;
		Attacker->Level = NextLevel;
		++NextLevel;
		++LevelUps;
	}

	Out.NewLevel = Attacker->Level;
	Out.LevelsGained = LevelUps;
	Out.bLeveledUp = LevelUps > 0;
	Out.Result = EDevourResult::Success;

	if (Out.bLeveledUp)
	{
		Attacker->LastLevelTick = State.CurrentTick;
		// Push-only into IF-6 via CORE-AbilityNuclei (ADR-002 decision 5).
		FEnemyLevel Push;
		Push.EntityId = Attacker->Id;
		Push.Kind = GrowthKindForIf6(Attacker->Kind);
		Push.Level = Attacker->Level;
		if (State.PendingLevelPushes.Num() < 256)
		{
			State.PendingLevelPushes.Add(Push);
		}
	}
	return Out.Result;
}

// ---------------------------------------------------------------------------
// Story 4.1b: fixed-step awakening p(t) (03 GDD section 3.5, ADR-001)
// ---------------------------------------------------------------------------

namespace DTGrowthAwakenPoolsInternal
{
	const TArray<FGameplayTag>& Zombie()
	{
		static const TArray<FGameplayTag> Pool = BuildZombiePool();
		return Pool;
	}

	const TArray<FGameplayTag>& Mutant()
	{
		static const TArray<FGameplayTag> Pool = BuildMutantPool();
		return Pool;
	}

	const TArray<FGameplayTag>& All()
	{
		static const TArray<FGameplayTag> AllTags = []
		{
			TArray<FGameplayTag> Combined = Zombie();
			Combined.Append(Mutant());
			return Combined;
		}();
		return AllTags;
	}
}

const TArray<FGameplayTag>& DTGrowthLogic::DTGrowthAwakenPools::ZombiePool()
{
	return DTGrowthAwakenPoolsInternal::Zombie();
}

const TArray<FGameplayTag>& DTGrowthLogic::DTGrowthAwakenPools::MutantPool()
{
	return DTGrowthAwakenPoolsInternal::Mutant();
}

const TArray<FGameplayTag>& DTGrowthLogic::DTGrowthAwakenPools::PoolFor(EGrowthEntityKind Kind)
{
	return Kind == EGrowthEntityKind::Mutant
		? DTGrowthAwakenPoolsInternal::Mutant()
		: DTGrowthAwakenPoolsInternal::Zombie();
}

const TArray<FGameplayTag>& DTGrowthLogic::DTGrowthAwakenPools::AllPoolTags()
{
	return DTGrowthAwakenPoolsInternal::All();
}

bool DTGrowthLogic::DTGrowthAwakenPools::IsEnemyAwakenAbility(FGameplayTag AbilityId)
{
	return AllPoolTags().Contains(AbilityId);
}

void DTGrowthLogic::EvaluateAwakeningStep(FDevourState& State, uint64 NowTick,
	double GameDays, FRandomStream& AwakenRng, const FDayTenTuning& Tuning,
	TArray<FAwakenOutcome>& Out)
{
	if (GameDays < 0.0)
	{
		return;
	}
	// Per-step game days are derived from StepTick (the single authoritative
	// clock), not from the caller's slice end, so identical seeds produce
	// identical awaken ticks under any frame slicing (03 GDD acceptance 5b).
	(void)GameDays;

	const uint64 StepTicks = FMath::Max<uint64>(1,
		static_cast<uint64>(FMath::RoundToInt64(
			Tuning.AwakenEvalStepDays *
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay))));
	const uint64 CurrentStep = NowTick / StepTicks;
	const uint64 FirstStep = State.bHasAwakenEvaluated
		? (State.LastAwakenEvalTick / StepTicks + 1ULL)
		: CurrentStep;
	if (CurrentStep < FirstStep)
	{
		return;
	}

	for (uint64 Step = FirstStep; Step <= CurrentStep; ++Step)
	{
		const uint64 StepTick = Step * StepTicks;
		State.LastAwakenEvalTick = StepTick;
		State.bHasAwakenEvaluated = true;

		// Disaster period: zero awakenings, but step bookkeeping still advances
		// so any later frame slicing reproduces the same RNG draw sequence.
		if (StepTick < AwakenEnabledTick)
		{
			continue;
		}

		const double StepDays = static_cast<double>(StepTick) /
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay);
		const double Rate = FDayTenMath::AwakeningChance(StepDays, Tuning);

		// Fixed candidate order (State.Agents index order), one Bernoulli draw
		// per surviving eligible enemy, plus one pool pick only on success.
		for (int32 i = 0; i < State.Agents.Num(); ++i)
		{
			FDevourAgent& Agent = State.Agents[i];
			if (Agent.bConsumed || Agent.bAwakened || !GrowthKindCanDevour(Agent.Kind))
			{
				continue;
			}
			Agent.LastAwakenEvalTick = StepTick;
			if (AwakenRng.FRand() >= Rate)
			{
				continue;
			}

			const TArray<FGameplayTag>& Pool = DTGrowthAwakenPools::PoolFor(Agent.Kind);
			if (Pool.Num() == 0)
			{
				continue;
			}
			Agent.bAwakened = true;
			Agent.AbilityId = Pool[AwakenRng.RandRange(0, Pool.Num() - 1)];

			const FName Kind = GrowthKindForIf6(Agent.Kind);
			FAwakenOutcome Outcome;
			Outcome.EntityId = Agent.Id;
			Outcome.Kind = Kind;
			Outcome.Rate = Rate;
			Outcome.AbilityId = Agent.AbilityId;
			// Awakening guarantees a nucleus-drop event for SYS-02. CORE-Growth
			// never writes IF-6 nucleus stock; design-defined "跃升" (level jump)
			// is intentionally not applied here to preserve the F(n) curve.
			Outcome.GuaranteedNucleusLevel = FMath::Max(0, Agent.Level);
			Outcome.Tick = StepTick;
			Out.Add(Outcome);

			if (State.PendingAwakenedPushes.Num() < 256)
			{
				FEnemyAwakened Push;
				Push.EntityId = Agent.Id;
				Push.Kind = Kind;
				Push.Rate = Rate;
				Push.AbilityId = Agent.AbilityId;
				State.PendingAwakenedPushes.Add(Push);
			}
		}
	}
}
