#include "DTGrowthSubsystem.h"
#include "DTGrowthLogic.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../DayTen.h"
#include "../../FND/Clock/FNDClockSubsystem.h"
#include "../../FND/DataConfig/FNDDataConfigSubsystem.h"
#include "../AbilityNuclei/DTAbilityNucleiSubsystem.h"
#include "../Space/DTSpaceSubsystem.h"

const FDayTenTuning& UDTGrowthSubsystem::Tuning() const
{
	if (const UFNDDataConfigSubsystem* ConfigPtr = Config.Get())
	{
		return ConfigPtr->GetTuning();
	}
	static const FDayTenTuning Fallback;
	return Fallback;
}

void UDTGrowthSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Collection.InitializeDependency<UDTAbilityNucleiSubsystem>();
	Collection.InitializeDependency<UFNDClockSubsystem>();
	Collection.InitializeDependency<UFNDDataConfigSubsystem>();
	Collection.InitializeDependency<UDTSpaceSubsystem>();

	UWorld* WorldPtr = GetWorld();
	if (!WorldPtr)
	{
		return;
	}

	Clock = WorldPtr->GetSubsystem<UFNDClockSubsystem>();
	Nuclei = WorldPtr->GetSubsystem<UDTAbilityNucleiSubsystem>();
	Config = WorldPtr->GetSubsystem<UFNDDataConfigSubsystem>();
	Space = WorldPtr->GetSubsystem<UDTSpaceSubsystem>();

	if (UFNDClockSubsystem* ClockPtr = Clock.Get())
	{
		// Story 4.1b will attach the fixed-step awakening p(t) evaluation here.
		TimeSliceHandle = ClockPtr->OnTimeSlice.AddUObject(
			this, &UDTGrowthSubsystem::HandleTimeSlice);
	}
}

void UDTGrowthSubsystem::Deinitialize()
{
	if (TimeSliceHandle.IsValid())
	{
		if (UFNDClockSubsystem* ClockPtr = Clock.Get())
		{
			ClockPtr->OnTimeSlice.Remove(TimeSliceHandle);
		}
		TimeSliceHandle.Reset();
	}

	Clock.Reset();
	Nuclei.Reset();
	Config.Reset();
	Space.Reset();
	ClaimsOverride = nullptr;
	Super::Deinitialize();
}

void UDTGrowthSubsystem::HandleTimeSlice(const FGameTimeSlice& Slice)
{
	State.CurrentTick = Slice.TickEnd;

	UFNDClockSubsystem* ClockPtr = Clock.Get();
	FRandomStream* AwakenRng = ClockPtr
		? ClockPtr->GetNamedStream(FNDStreamGrowthAwaken())
		: nullptr;
	if (!AwakenRng)
	{
		return;
	}

	const double GameDays = static_cast<double>(Slice.TickEnd) /
		static_cast<double>(FDayTenClockConstants::TicksPerGameDay);
	DTGrowthLogic::EvaluateAwakeningStep(State, Slice.TickEnd, GameDays,
		*AwakenRng, Tuning(), State.AwakenOutcomesScratch);
	State.AwakenOutcomesScratch.Reset();
	PublishPendingAwakenedPushes();
}

const FEntityClaimRegistry* UDTGrowthSubsystem::ActiveClaims() const
{
	if (ClaimsOverride)
	{
		return ClaimsOverride;
	}
	const UDTSpaceSubsystem* SpacePtr = Space.Get();
	return SpacePtr ? &SpacePtr->GetClaims() : nullptr;
}

void UDTGrowthSubsystem::RegisterClaims(const FEntityClaimRegistry* Registry)
{
	ClaimsOverride = Registry;
}

int32 UDTGrowthSubsystem::AddEnemy(FEntityId Id, EGrowthEntityKind Kind, int32 InitialLevel)
{
	return DTGrowthLogic::AddAgent(State, Id, Kind, InitialLevel);
}

FDevourAgent* UDTGrowthSubsystem::FindEnemy(FEntityId Id)
{
	return DTGrowthLogic::FindAgent(State, Id);
}

EDevourResult UDTGrowthSubsystem::TryDevour(FEntityId AttackerId, FEntityId TargetId,
	FDevourOutcome& Out)
{
	FDevourContext Ctx;
	Ctx.Claims = ActiveClaims();
	Ctx.Tuning = Tuning();

	const EDevourResult Result = DTGrowthLogic::TryDevour(
		State, AttackerId, TargetId, Ctx, Out);
	if (Out.bLeveledUp)
	{
		UE_LOG(LogDayTen, Verbose,
			TEXT("CORE-Growth: devour attacker=%llu target=%llu level=%d drop=L(%d)"),
			static_cast<unsigned long long>(AttackerId.Value),
			static_cast<unsigned long long>(TargetId.Value),
			Out.NewLevel, Out.DroppedNucleusLevel);
	}
	PublishPendingLevelPushes();
	return Result;
}

void UDTGrowthSubsystem::PublishPendingLevelPushes()
{
	UDTAbilityNucleiSubsystem* NucleiPtr = Nuclei.Get();
	if (!NucleiPtr || State.PendingLevelPushes.Num() == 0)
	{
		return;
	}
	for (const FEnemyLevel& Entry : State.PendingLevelPushes)
	{
		NucleiPtr->RegisterEnemyLevel(Entry); // push-only; auto-publishes IF-6
	}
	State.PendingLevelPushes.Reset();
}

void UDTGrowthSubsystem::PublishPendingAwakenedPushes()
{
	UDTAbilityNucleiSubsystem* NucleiPtr = Nuclei.Get();
	if (!NucleiPtr || State.PendingAwakenedPushes.Num() == 0)
	{
		return;
	}
	for (const FEnemyAwakened& Entry : State.PendingAwakenedPushes)
	{
		NucleiPtr->RegisterEnemyAwakened(Entry); // push-only; auto-publishes IF-6
	}
	State.PendingAwakenedPushes.Reset();
}
