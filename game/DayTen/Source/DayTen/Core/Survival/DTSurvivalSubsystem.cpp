#include "DTSurvivalSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../DayTen.h"
#include "../../FND/Clock/FNDClockState.h"
#include "../../FND/Clock/FNDClockSubsystem.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../../FND/DataConfig/FNDDataConfigSubsystem.h"
#include "../Endgame/DTEndgameSubsystem.h"

const FDayTenTuning& UDTSurvivalSubsystem::Tuning() const
{
	if (const UFNDDataConfigSubsystem* ConfigPtr = Config.Get())
	{
		return ConfigPtr->GetTuning();
	}
	static const FDayTenTuning Fallback;
	return Fallback;
}

void UDTSurvivalSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Collection.InitializeDependency<UFNDClockSubsystem>();
	Collection.InitializeDependency<UFNDContractsSubsystem>();
	Collection.InitializeDependency<UFNDDataConfigSubsystem>();
	Collection.InitializeDependency<UDTEndgameSubsystem>();

	UWorld* WorldPtr = GetWorld();
	if (!WorldPtr)
	{
		return;
	}
	Clock = WorldPtr->GetSubsystem<UFNDClockSubsystem>();
	Contracts = WorldPtr->GetSubsystem<UFNDContractsSubsystem>();
	Config = WorldPtr->GetSubsystem<UFNDDataConfigSubsystem>();
	Endgame = WorldPtr->GetSubsystem<UDTEndgameSubsystem>();

	BindForTest(Clock.Get(), Contracts.Get(), Endgame.Get());
}

void UDTSurvivalSubsystem::Deinitialize()
{
	UnbindDelegates();
	Clock.Reset();
	Contracts.Reset();
	Config.Reset();
	Endgame.Reset();
	Super::Deinitialize();
}

void UDTSurvivalSubsystem::BindForTest(UFNDClockSubsystem* InClock,
	UFNDContractsSubsystem* InContracts, UDTEndgameSubsystem* InEndgame)
{
	UnbindDelegates();
	Clock = InClock;
	Contracts = InContracts;
	Endgame = InEndgame;

	if (UFNDContractsSubsystem* Gate = Contracts.Get())
	{
		LastIF2 = Gate->GetIF2();
		LastIF3 = Gate->GetIF3();
		LastIF4 = Gate->GetIF4();
		IF2Handle = Gate->OnIF2Changed.AddUObject(this, &UDTSurvivalSubsystem::HandleIF2Changed);
		IF3Handle = Gate->OnIF3Changed.AddUObject(this, &UDTSurvivalSubsystem::HandleIF3Changed);
		IF4Handle = Gate->OnIF4Changed.AddUObject(this, &UDTSurvivalSubsystem::HandleIF4Changed);
	}
	if (UFNDClockSubsystem* ClockPtr = Clock.Get())
	{
		LastSlice = ClockPtr->GetCurrentSlice();
		TimeSliceHandle = ClockPtr->OnTimeSlice.AddUObject(this, &UDTSurvivalSubsystem::HandleTimeSlice);
	}
	ResetToInitial();
}

void UDTSurvivalSubsystem::UnbindDelegates()
{
	if (TimeSliceHandle.IsValid())
	{
		if (UFNDClockSubsystem* ClockPtr = Clock.Get())
		{
			ClockPtr->OnTimeSlice.Remove(TimeSliceHandle);
		}
		TimeSliceHandle.Reset();
	}
	if (UFNDContractsSubsystem* Gate = Contracts.Get())
	{
		if (IF2Handle.IsValid()) { Gate->OnIF2Changed.Remove(IF2Handle); }
		if (IF3Handle.IsValid()) { Gate->OnIF3Changed.Remove(IF3Handle); }
		if (IF4Handle.IsValid()) { Gate->OnIF4Changed.Remove(IF4Handle); }
	}
	IF2Handle.Reset();
	IF3Handle.Reset();
	IF4Handle.Reset();
}

void UDTSurvivalSubsystem::ResetToInitial()
{
	State = DTSurvivalLogic::MakeInitialState(Tuning(), Survival);
	UE_LOG(LogDayTen, Display,
		TEXT("CORE-Survival initialized: HP=%.0f/%.0f TEMP=%.1f FOOD=%.2f WATER=%.2f"),
		State.HP, Survival.MaxHP, State.BodyTemperatureIndex, State.Satiation, State.Thirst);
	OnStateChanged.Broadcast(State);
}

void UDTSurvivalSubsystem::HandleIF2Changed(const FIF2DisasterState& Snapshot)
{
	LastIF2 = Snapshot;
}

void UDTSurvivalSubsystem::HandleIF3Changed(const FIF3CityState& Snapshot)
{
	LastIF3 = Snapshot;
}

void UDTSurvivalSubsystem::HandleIF4Changed(const FIF4SpaceState& Snapshot)
{
	LastIF4 = Snapshot;
}

void UDTSurvivalSubsystem::HandleTimeSlice(const FGameTimeSlice& Slice)
{
	if (State.bDead || Slice.TickEnd <= Slice.TickStart)
	{
		return;
	}
	LastSlice = Slice;
	const double GameDays = static_cast<double>(Slice.TickEnd - Slice.TickStart) /
		static_cast<double>(FDayTenClockConstants::TicksPerGameDay);
	if (GameDays <= 0.0)
	{
		return;
	}

	// Architecture section 3.2: day 0 is the stockpile day; decay starts on day 1.
	if (Slice.DayIndex >= 1)
	{
		State.Thirst = DTSurvivalLogic::AdvanceDecay(
			State.Thirst, Survival.ThirstDecayPerGameDay, GameDays);
		State.Satiation = DTSurvivalLogic::AdvanceDecay(
			State.Satiation, Survival.HungerDecayPerGameDay, GameDays);
	}
	const float EnvTemp = LastIF2.EnvTemp > 0.0f
		? LastIF2.EnvTemp : static_cast<float>(Tuning().DisasterTempBase);
	State.BodyTemperatureIndex = DTSurvivalLogic::AdvanceBodyTemperature(
		State.BodyTemperatureIndex, EnvTemp, GameDays, Tuning());

	const EDTSurvivalLethalCause Cause = DTSurvivalLogic::CheckLethal(State, Survival);
	if (Cause != EDTSurvivalLethalCause::None)
	{
		const double RelevantValue = Cause == EDTSurvivalLethalCause::Thirst ? State.Thirst
			: Cause == EDTSurvivalLethalCause::Hunger ? State.Satiation
			: Cause == EDTSurvivalLethalCause::HP ? State.HP
			: State.BodyTemperatureIndex;
		ResolveLethal(DTSurvivalLogic::CauseTagFor(Cause), FEntityId(), RelevantValue);
		return;
	}
	OnStateChanged.Broadcast(State);
}

bool UDTSurvivalSubsystem::ResolveLethal(FName CauseTag, FEntityId SourceId,
	double RelevantValue, int32 InEnemyLevelHint)
{
	if (State.bDead)
	{
		return false;
	}
	State.bDead = true;
	State.HP = 0.0;

	const FGameTimeSlice Slice = LastSlice;
	const EHordePhase HordePhase = Contracts.IsValid() ? Contracts->GetIF1().Phase : EHordePhase::Calm;
	FDeathContext& Death = State.Death;
	Death.CauseTag = CauseTag.IsNone() ? FName(TEXT("Unknown")) : CauseTag;
	Death.Day = Slice.DayIndex;
	Death.Phase = DTSurvivalLogic::PhaseName(LastIF2.Type, Slice.DayIndex, HordePhase);
	Death.PhaseDay = FMath::Max(0, Slice.DayIndex -
		DTSurvivalLogic::PhaseStartDay(LastIF2.Type, Slice.DayIndex));
	Death.RelevantValue = RelevantValue;
	Death.SourceId = SourceId;
	Death.Tick = Slice.TickEnd;
	Death.SourceEnemyLevel = InEnemyLevelHint;

	UE_LOG(LogDayTen, Display,
		TEXT("CORE-Survival: lethal cause=%s day=%d phase=%s phaseDay=%d value=%.3f src=%llu level=%d"),
		*Death.CauseTag.ToString(), Death.Day, *Death.Phase.ToString(), Death.PhaseDay,
		Death.RelevantValue, static_cast<unsigned long long>(SourceId.Value),
		Death.SourceEnemyLevel);

	OnStateChanged.Broadcast(State);
	if (UDTEndgameSubsystem* EndgamePtr = Endgame.Get())
	{
		EndgamePtr->NotifyPlayerDeath();
	}
	return true;
}

bool UDTSurvivalSubsystem::ApplyDamage(double Amount, FName CauseTag, FEntityId SourceId)
{
	if (State.bDead || Amount <= 0.0)
	{
		return false;
	}
	State.HP = FMath::Max(0.0, State.HP - Amount);
	if (State.HP <= 0.0)
	{
		return ResolveLethal(CauseTag.IsNone() ? FName(TEXT("Combat.Zombie")) : CauseTag,
			SourceId, State.HP);
	}
	OnStateChanged.Broadcast(State);
	return true;
}

bool UDTSurvivalSubsystem::RestoreSatiation(double Amount)
{
	if (State.bDead || Amount <= 0.0)
	{
		return false;
	}
	State.Satiation = FMath::Clamp(State.Satiation + Amount, 0.0, 1.0);
	OnStateChanged.Broadcast(State);
	return true;
}

bool UDTSurvivalSubsystem::RestoreThirst(double Amount)
{
	if (State.bDead || Amount <= 0.0)
	{
		return false;
	}
	State.Thirst = FMath::Clamp(State.Thirst + Amount, 0.0, 1.0);
	OnStateChanged.Broadcast(State);
	return true;
}
