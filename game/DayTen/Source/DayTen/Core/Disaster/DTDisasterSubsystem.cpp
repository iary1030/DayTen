#include "DTDisasterSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../../FND/DataConfig/FNDDataConfigSubsystem.h"
#include "../../DayTen.h"

const FDayTenTuning& UDTDisasterSubsystem::Tuning() const
{
	if (const UFNDDataConfigSubsystem* ConfigPtr = Config.Get())
	{
		return ConfigPtr->GetTuning();
	}
	static const FDayTenTuning Fallback;
	return Fallback;
}

bool UDTDisasterSubsystem::SameOverlay(const FDisasterOverlayState& A,
	const FDisasterOverlayState& B)
{
	return A.Overlay == B.Overlay &&
		A.TemperatureDirection == B.TemperatureDirection &&
		FMath::IsNearlyEqual(A.FloodErosionPerDay, B.FloodErosionPerDay, 1e-5f) &&
		FMath::IsNearlyEqual(A.EnvTemp, B.EnvTemp, 1e-3f);
}

void UDTDisasterSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Ordering: the clock and the contract gate must exist before we subscribe.
	Collection.InitializeDependency<UFNDClockSubsystem>();
	Collection.InitializeDependency<UFNDContractsSubsystem>();
	Collection.InitializeDependency<UFNDDataConfigSubsystem>();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	Contracts = World->GetSubsystem<UFNDContractsSubsystem>();
	Config = World->GetSubsystem<UFNDDataConfigSubsystem>();
	if (UFNDClockSubsystem* Clock = World->GetSubsystem<UFNDClockSubsystem>())
	{
		TimeSliceHandle = Clock->OnTimeSlice.AddUObject(this, &UDTDisasterSubsystem::HandleTimeSlice);

		// Seed IF-2 and the overlay at the current tick so consumers never read
		// an empty snapshot before the first tick arrives.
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
	Config.Reset();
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
	const FDisasterOverlayState PreviousOverlay = CurrentOverlay;
	CurrentOverlay = DTDisasterOverlay::Evaluate(Slice, Tuning());
	const float EnvTemp = bUseExternalEnvTemp ? ExternalEnvTemp : CurrentOverlay.EnvTemp;
	LastSnapshot = BuildSnapshot(Slice, EnvTemp);

	UFNDContractsSubsystem* ContractsPtr = Contracts.Get();
	if (!ContractsPtr)
	{
		UE_LOG(LogDayTen, Warning, TEXT("CORE-Disaster: IF-2 publish skipped; contracts gate unavailable"));
		return;
	}

	// Producer id comes from the single source of truth in FNDContractsTypes,
	// never a duplicated string literal. The gate rejects any other publisher.
	ContractsPtr->PublishIF2(LastSnapshot, IFExpectedProducer(EIFKind::IF2_Disaster));

	if (!SameOverlay(PreviousOverlay, CurrentOverlay))
	{
		OnDisasterOverlayChanged.Broadcast(CurrentOverlay);
	}
}
