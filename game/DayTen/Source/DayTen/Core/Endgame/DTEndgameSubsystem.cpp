#include "DTEndgameSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../DayTen.h"
#include "../../FND/Clock/FNDClockSubsystem.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../../FND/DataConfig/FNDDataConfigSubsystem.h"

const FDayTenTuning& UDTEndgameSubsystem::Tuning() const
{
	if (const UFNDDataConfigSubsystem* ConfigPtr = Config.Get())
	{
		return ConfigPtr->GetTuning();
	}
	static const FDayTenTuning Fallback;
	return Fallback;
}

void UDTEndgameSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Collection.InitializeDependency<UFNDContractsSubsystem>();
	Collection.InitializeDependency<UFNDClockSubsystem>();
	Collection.InitializeDependency<UFNDDataConfigSubsystem>();

	UWorld* WorldPtr = GetWorld();
	if (!WorldPtr)
	{
		return;
	}
	Contracts = WorldPtr->GetSubsystem<UFNDContractsSubsystem>();
	Clock = WorldPtr->GetSubsystem<UFNDClockSubsystem>();
	Config = WorldPtr->GetSubsystem<UFNDDataConfigSubsystem>();

	if (UFNDContractsSubsystem* ContractsPtr = Contracts.Get())
	{
		IF3Handle = ContractsPtr->OnIF3Changed.AddUObject(
			this, &UDTEndgameSubsystem::HandleIF3Changed);
		// Evaluate current IF-3 for save restore / late subsystem creation.
		Evaluate(ContractsPtr->GetIF3());
	}
}

void UDTEndgameSubsystem::BindForTest(UFNDClockSubsystem* InClock,
	UFNDContractsSubsystem* InContracts)
{
	if (IF3Handle.IsValid())
	{
		if (UFNDContractsSubsystem* Prev = Contracts.Get())
		{
			Prev->OnIF3Changed.Remove(IF3Handle);
		}
		IF3Handle.Reset();
	}
	Clock = InClock;
	Contracts = InContracts;
	if (UFNDContractsSubsystem* Gate = Contracts.Get())
	{
		IF3Handle = Gate->OnIF3Changed.AddUObject(this, &UDTEndgameSubsystem::HandleIF3Changed);
		Evaluate(Gate->GetIF3());
	}
}

void UDTEndgameSubsystem::Deinitialize()
{
	if (IF3Handle.IsValid())
	{
		if (UFNDContractsSubsystem* ContractsPtr = Contracts.Get())
		{
			ContractsPtr->OnIF3Changed.Remove(IF3Handle);
		}
		IF3Handle.Reset();
	}
	Contracts.Reset();
	Clock.Reset();
	Config.Reset();
	Super::Deinitialize();
}

void UDTEndgameSubsystem::HandleIF3Changed(const FIF3CityState& City)
{
	Evaluate(City);
}

void UDTEndgameSubsystem::Evaluate(const FIF3CityState& City)
{
	if (IsRunEnded())
	{
		return; // victory/failure latches; no free play after D7
	}
	if (DTEndgameLogic::IsVictory(City, Tuning()))
	{
		bVictory = true;
		UE_LOG(LogDayTen, Verbose, TEXT("CORE-Endgame: full map recovered; victory latched"));
		OnVictory.Broadcast();
		RequestEndRun();
	}
}

void UDTEndgameSubsystem::NotifyPlayerDeath()
{
	if (IsRunEnded())
	{
		return;
	}
	bRunFailed = true;
	UE_LOG(LogDayTen, Verbose, TEXT("CORE-Endgame: player death; run failed (R-3)"));
	OnRunFailed.Broadcast();
	RequestEndRun();
}

void UDTEndgameSubsystem::RequestEndRun()
{
	// D7: victory immediately ends the run; no free-play continuation.
	// Pausing the single authoritative clock blocks all time-slice driven
	// gameplay without forking any rule logic (ADR-001 decision 3).
	if (UFNDClockSubsystem* ClockPtr = Clock.Get())
	{
		ClockPtr->SetTimeDilation(0.0);
	}
}
