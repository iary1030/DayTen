#include "DTDisasterPhase.h"

EDisasterType FDTDisasterPhaseState::TypeForDay(int32 DayIndex)
{
	if (DayIndex <= StockpileDay)
	{
		return EDisasterType::Stockpile;
	}
	if (DayIndex <= HeatEndDay)
	{
		return EDisasterType::Heat;
	}
	if (DayIndex <= Respite1EndDay)
	{
		return EDisasterType::Respite;
	}
	if (DayIndex <= FloodEndDay)
	{
		return EDisasterType::Flood;
	}
	if (DayIndex <= Respite2EndDay)
	{
		return EDisasterType::Respite;
	}
	if (DayIndex <= IceEndDay)
	{
		return EDisasterType::Ice;
	}
	return EDisasterType::ZombieApocalypse;
}

float FDTDisasterPhaseState::RemainingDays(int32 DayIndex, float DayPhase)
{
	const float ElapsedInDay = FMath::Clamp(DayPhase, 0.0f, 0.999999f);
	const float AbsoluteDay = static_cast<float>(FMath::Max(0, DayIndex)) + ElapsedInDay;

	switch (TypeForDay(DayIndex))
	{
	case EDisasterType::Stockpile:
		return FMath::Max(0.0f, 1.0f - ElapsedInDay);
	case EDisasterType::Heat:
		return FMath::Max(0.0f, static_cast<float>(HeatEndDay + 1) - AbsoluteDay);
	case EDisasterType::Respite:
		// Two respite windows: 11-12 and 23-24.
		return DayIndex <= Respite1EndDay
			? FMath::Max(0.0f, static_cast<float>(Respite1EndDay + 1) - AbsoluteDay)
			: FMath::Max(0.0f, static_cast<float>(Respite2EndDay + 1) - AbsoluteDay);
	case EDisasterType::Flood:
		return FMath::Max(0.0f, static_cast<float>(FloodEndDay + 1) - AbsoluteDay);
	case EDisasterType::Ice:
		return FMath::Max(0.0f, static_cast<float>(IceEndDay + 1) - AbsoluteDay);
	case EDisasterType::ZombieApocalypse:
	default:
		// Disaster rotation is over; clock.t keeps advancing in IF-2.
		return 0.0f;
	}
}

bool FDTDisasterPhaseState::IsRespite(EDisasterType Type)
{
	return Type == EDisasterType::Respite;
}

FIF2DisasterState FDTDisasterPhaseState::MakeSnapshot(const FGameTimeSlice& Slice)
{
	FIF2DisasterState Snapshot;
	Snapshot.Type = TypeForDay(Slice.DayIndex);
	Snapshot.RemainingDays = RemainingDays(Slice.DayIndex, Slice.DayPhase);
	Snapshot.ClockT = Slice.DayIndex;
	Snapshot.DayPhase = Slice.DayPhase;
	Snapshot.bIsNight = Slice.bIsNight;

	// Environment pressure is carried here as a channel only. The temperature
	// simulation belongs to CORE-Survival and is intentionally not duplicated.
	Snapshot.EnvTemp = 0.0f;
	return Snapshot;
}
