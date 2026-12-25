#include "FNDClockSubsystem.h"
#include "../../DayTen.h"

void UFNDClockSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	State.Reset(InitialSeed);
	CurrentSlice = State.GetCurrentSlice();
}

void UFNDClockSubsystem::Deinitialize()
{
	Super::Deinitialize();
}

void UFNDClockSubsystem::Tick(float DeltaTime)
{
	TArray<FGameTimeSlice> Slices;
	TArray<int32> DayBoundaries;
	State.Advance(DeltaTime, TimeDilation, Slices, DayBoundaries);

	for (const FGameTimeSlice& Slice : Slices)
	{
		CurrentSlice = Slice;
		OnTimeSlice.Broadcast(Slice);
	}
	for (int32 NewDay : DayBoundaries)
	{
		OnDayBoundary.Broadcast(NewDay);
	}
}

void UFNDClockSubsystem::RestoreSaveState(const FDayTenClockSaveState& SaveState)
{
	State.RestoreSaveState(SaveState);
	CurrentSlice = State.GetCurrentSlice();
}
