#include "DTCitySubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../DayTen.h"
#include "../../FND/Clock/FNDClockState.h"
#include "../../FND/DataConfig/FNDDataConfigSubsystem.h"
#include "../Disaster/DTDisasterSubsystem.h"

const FDayTenTuning& UDTCitySubsystem::Tuning() const
{
	if (const UFNDDataConfigSubsystem* ConfigPtr = Config.Get())
	{
		return ConfigPtr->GetTuning();
	}
	static const FDayTenTuning Fallback;
	return Fallback;
}

void UDTCitySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Collection.InitializeDependency<UFNDClockSubsystem>();
	Collection.InitializeDependency<UFNDContractsSubsystem>();
	Collection.InitializeDependency<UFNDDataConfigSubsystem>();
	Collection.InitializeDependency<UDTDisasterSubsystem>();

	UWorld* WorldPtr = GetWorld();
	if (!WorldPtr)
	{
		return;
	}
	Contracts = WorldPtr->GetSubsystem<UFNDContractsSubsystem>();
	Config = WorldPtr->GetSubsystem<UFNDDataConfigSubsystem>();
	Disaster = WorldPtr->GetSubsystem<UDTDisasterSubsystem>();

	DTCityLogic::InitCity(City, Tuning());
	if (UFNDContractsSubsystem* ContractsPtr = Contracts.Get())
	{
		LastIF1 = ContractsPtr->GetIF1();
		IF1Handle = ContractsPtr->OnIF1Changed.AddUObject(
			this, &UDTCitySubsystem::HandleIF1Changed);
	}
	if (UDTDisasterSubsystem* DisasterPtr = Disaster.Get())
	{
		LastOverlay = DisasterPtr->GetOverlay();
		OverlayHandle = DisasterPtr->OnDisasterOverlayChanged.AddUObject(
			this, &UDTCitySubsystem::HandleOverlayChanged);
	}
	if (UFNDClockSubsystem* ClockPtr = WorldPtr->GetSubsystem<UFNDClockSubsystem>())
	{
		TimeSliceHandle = ClockPtr->OnTimeSlice.AddUObject(
			this, &UDTCitySubsystem::HandleTimeSlice);
	}
	// Seed IF-3 once from initial state (also supports save restore).
	PublishIfChanged();
}

void UDTCitySubsystem::Deinitialize()
{
	if (IF1Handle.IsValid())
	{
		if (UFNDContractsSubsystem* ContractsPtr = Contracts.Get())
		{
			ContractsPtr->OnIF1Changed.Remove(IF1Handle);
		}
		IF1Handle.Reset();
	}
	if (OverlayHandle.IsValid())
	{
		if (UDTDisasterSubsystem* DisasterPtr = Disaster.Get())
		{
			DisasterPtr->OnDisasterOverlayChanged.Remove(OverlayHandle);
		}
		OverlayHandle.Reset();
	}
	if (TimeSliceHandle.IsValid())
	{
		if (UWorld* WorldPtr = GetWorld())
		{
			if (UFNDClockSubsystem* ClockPtr = WorldPtr->GetSubsystem<UFNDClockSubsystem>())
			{
				ClockPtr->OnTimeSlice.Remove(TimeSliceHandle);
			}
		}
		TimeSliceHandle.Reset();
	}
	Contracts.Reset();
	Config.Reset();
	Disaster.Reset();
	Super::Deinitialize();
}

void UDTCitySubsystem::HandleTimeSlice(const FGameTimeSlice& Slice)
{
	const double DeltaDays = Slice.TickEnd >= Slice.TickStart
		? static_cast<double>(Slice.TickEnd - Slice.TickStart) /
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay)
		: 0.0;
	if (DeltaDays <= 0.0)
	{
		return;
	}

	// Source 1: flood erosion from the disaster Data Layer overlay.
	if (LastOverlay.FloodErosionPerDay > 0.0f)
	{
		DTCityLogic::ApplyDamage(City, ECityDamageSource::Flood,
			static_cast<float>(LastOverlay.FloodErosionPerDay * DeltaDays), Tuning());
	}
	// Source 2: horde assault from IF-1 (group threat only, never IF-5).
	if (LastIF1.Phase == EHordePhase::Assault && LastIF1.bActive)
	{
		DTCityLogic::ApplyDamage(City, ECityDamageSource::HordeAssault,
			static_cast<float>(Tuning().CityHordeAssaultDamagePerDay * DeltaDays), Tuning());
	}
	PublishIfChanged();
}

void UDTCitySubsystem::HandleOverlayChanged(const FDisasterOverlayState& Overlay)
{
	LastOverlay = Overlay;
}

void UDTCitySubsystem::HandleIF1Changed(const FIF1HordeState& Horde)
{
	LastIF1 = Horde;
}

void UDTCitySubsystem::ApplyDamage(ECityDamageSource Source, float Amount)
{
	DTCityLogic::ApplyDamage(City, Source, Amount, Tuning());
	PublishIfChanged();
}

void UDTCitySubsystem::Repair(float Amount)
{
	DTCityLogic::Repair(City, Amount, Tuning());
	PublishIfChanged();
}

bool UDTCitySubsystem::SetSiteRebuildProgress(FName SiteId, float Progress)
{
	const bool bChanged = DTCityLogic::SetSiteRebuildProgress(
		City, SiteId, Progress, Tuning());
	if (bChanged)
	{
		PublishIfChanged();
	}
	return bChanged;
}

void UDTCitySubsystem::PublishIfChanged()
{
	const FIF3CityState Snapshot = DTCityLogic::BuildSnapshot(City, Tuning());
	// Always publish the seed (LastPublished starts with 0 sites); afterwards
	// only real state changes trigger IF-3 delegates.
	if (LastPublished.SiteStates.Num() > 0 &&
		DTCityLogic::SameSnapshot(Snapshot, LastPublished))
	{
		return;
	}
	LastPublished = Snapshot;

	UFNDContractsSubsystem* ContractsPtr = Contracts.Get();
	if (!ContractsPtr)
	{
		UE_LOG(LogDayTen, Warning, TEXT("CORE-City: IF-3 publish skipped; contracts gate unavailable"));
		return;
	}
	ContractsPtr->PublishIF3(Snapshot, IFExpectedProducer(EIFKind::IF3_City));
}
