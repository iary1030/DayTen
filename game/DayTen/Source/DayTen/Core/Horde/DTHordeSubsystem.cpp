#include "DTHordeSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../DayTen.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../../FND/DataConfig/FNDDataConfigSubsystem.h"

const FDayTenTuning& UDTHordeSubsystem::Tuning() const
{
	if (const UFNDDataConfigSubsystem* ConfigPtr = Config.Get())
	{
		return ConfigPtr->GetTuning();
	}
	static const FDayTenTuning Fallback;
	return Fallback;
}

void UDTHordeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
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

	if (UFNDClockSubsystem* ClockPtr = Clock.Get())
	{
		TimeSliceHandle = ClockPtr->OnTimeSlice.AddUObject(
			this, &UDTHordeSubsystem::HandleTimeSlice);
		// Seed IF-1 at the current clock slice (also covers save restore).
		EvaluateAndPublish(ClockPtr->GetCurrentSlice());
	}
}

void UDTHordeSubsystem::Deinitialize()
{
	if (TimeSliceHandle.IsValid())
	{
		if (UFNDClockSubsystem* ClockPtr = Clock.Get())
		{
			ClockPtr->OnTimeSlice.Remove(TimeSliceHandle);
		}
		TimeSliceHandle.Reset();
	}
	Contracts.Reset();
	Clock.Reset();
	Config.Reset();
	Super::Deinitialize();
}

void UDTHordeSubsystem::HandleTimeSlice(const FGameTimeSlice& Slice)
{
	EvaluateAndPublish(Slice);
}

bool UDTHordeSubsystem::SameSnapshot(const FIF1HordeState& A, const FIF1HordeState& B)
{
	return A.bActive == B.bActive && A.DayIndex == B.DayIndex &&
		A.NextDay == B.NextDay && A.Phase == B.Phase &&
		A.Intensity == B.Intensity &&
		FMath::IsNearlyEqual(A.AzimuthDeg, B.AzimuthDeg, 1e-4f);
}

void UDTHordeSubsystem::EvaluateAndPublish(const FGameTimeSlice& Slice)
{
	UFNDClockSubsystem* ClockPtr = Clock.Get();
	FRandomStream* CompositionRng = ClockPtr
		? ClockPtr->GetNamedStream(FNDStreamHordeComposition())
		: nullptr;
	if (!CompositionRng)
	{
		return;
	}

	FIF1HordeState Snapshot;
	DTHordeLogic::Advance(State, Slice, MaxEnemyLevel,
		*CompositionRng, Tuning(), Snapshot);

	if (SameSnapshot(Snapshot, LastPublished))
	{
		return; // publish only on phase/field change
	}
	LastPublished = Snapshot;

	UFNDContractsSubsystem* ContractsPtr = Contracts.Get();
	if (!ContractsPtr)
	{
		UE_LOG(LogDayTen, Warning, TEXT("CORE-Horde: IF-1 publish skipped; contracts gate unavailable"));
		return;
	}
	ContractsPtr->PublishIF1(Snapshot, IFExpectedProducer(EIFKind::IF1_Horde));
}
