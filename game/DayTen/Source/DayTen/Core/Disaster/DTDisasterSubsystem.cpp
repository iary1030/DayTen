#include "DTDisasterSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../../DayTen.h"

void UDTDisasterSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Ordering: the clock and the contract gate must exist before we subscribe.
	Collection.InitializeDependency<UFNDClockSubsystem>();
	Collection.InitializeDependency<UFNDContractsSubsystem>();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	Contracts = World->GetSubsystem<UFNDContractsSubsystem>();
	if (UFNDClockSubsystem* Clock = World->GetSubsystem<UFNDClockSubsystem>())
	{
		TimeSliceHandle = Clock->OnTimeSlice.AddUObject(this, &UDTDisasterSubsystem::HandleTimeSlice);

		// Seed IF-2 at the current tick so consumers never read an empty snapshot
		// before the first tick arrives.
		PublishFromSlice(Clock->GetCurrentSlice());
	}
	else
	{
		UE_LOG(LogDayTen, Error, TEXT("CORE-Disaster: FND-Clock unavailable; IF-2 will not publish"));
	}
}

void UDTDisasterSubsystem::Deinitialize()
{
	if (TimeSliceHandle.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			if (UFNDClockSubsystem* Clock = World->GetSubsystem<UFNDClockSubsystem>())
			{
				Clock->OnTimeSlice.Remove(TimeSliceHandle);
			}
		}
		TimeSliceHandle.Reset();
	}

	Contracts.Reset();
	Super::Deinitialize();
}

FIF2DisasterState UDTDisasterSubsystem::BuildSnapshot(const FGameTimeSlice& Slice, float EnvTemp)
{
	FIF2DisasterState Snapshot = FDTDisasterPhaseState::MakeSnapshot(Slice);
	Snapshot.EnvTemp = EnvTemp;
	return Snapshot;
}

void UDTDisasterSubsystem::HandleTimeSlice(const FGameTimeSlice& Slice)
{
	// One enum lookup + one small struct copy: no per-frame allocation and no
	// local time accumulation. Disaster switches stay inside the 33 ms budget.
	PublishFromSlice(Slice);
}

void UDTDisasterSubsystem::PublishFromSlice(const FGameTimeSlice& Slice)
{
	LastSnapshot = BuildSnapshot(Slice, ExternalEnvTemp);

	UFNDContractsSubsystem* ContractsPtr = Contracts.Get();
	if (!ContractsPtr)
	{
		UE_LOG(LogDayTen, Warning, TEXT("CORE-Disaster: IF-2 publish skipped; contracts gate unavailable"));
		return;
	}

	// Producer id comes from the single source of truth in FNDContractsTypes,
	// never a duplicated string literal. The gate rejects any other publisher.
	ContractsPtr->PublishIF2(LastSnapshot, IFExpectedProducer(EIFKind::IF2_Disaster));
}
