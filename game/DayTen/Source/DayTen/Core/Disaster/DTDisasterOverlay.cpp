#include "DTDisasterOverlay.h"
#include "../../FND/Clock/FNDClockState.h"

EDisasterOverlay DTDisasterOverlay::OverlayForType(EDisasterType Type)
{
	switch (Type)
	{
	case EDisasterType::Stockpile:        return EDisasterOverlay::Stockpile;
	case EDisasterType::Heat:             return EDisasterOverlay::Heat;
	case EDisasterType::Flood:            return EDisasterOverlay::Flood;
	case EDisasterType::Ice:              return EDisasterOverlay::Ice;
	case EDisasterType::ZombieApocalypse: return EDisasterOverlay::Apocalypse;
	case EDisasterType::Respite:
	default:                              return EDisasterOverlay::None;
	}
}

FDisasterOverlayState DTDisasterOverlay::Evaluate(const FGameTimeSlice& Slice,
	const FDayTenTuning& Tuning)
{
	const EDisasterType Type = FDTDisasterPhaseState::TypeForDay(Slice.DayIndex);
	const float AbsDay = static_cast<float>(FMath::Max(0, Slice.DayIndex)) +
		FMath::Clamp(Slice.DayPhase, 0.0f, 0.999999f);
	const double DeltaDays = Slice.TickEnd >= Slice.TickStart
		? static_cast<double>(Slice.TickEnd - Slice.TickStart) /
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay)
		: 0.0;

	FDisasterOverlayState State;
	State.Overlay = OverlayForType(Type);

	switch (Type)
	{
	case EDisasterType::Heat:
		State.TemperatureDirection = 1;
		State.EnvTemp = static_cast<float>(FMath::Clamp(
			Tuning.DisasterTempBase + Tuning.DisasterTempRatePerDay *
				(AbsDay - static_cast<float>(FDTDisasterPhaseState::StockpileDay + 1)),
			Tuning.DisasterTempFloor, Tuning.DisasterTempCeil));
		break;
	case EDisasterType::Ice:
		State.TemperatureDirection = -1;
		State.EnvTemp = static_cast<float>(FMath::Clamp(
			Tuning.DisasterTempBase - Tuning.DisasterTempRatePerDay *
				(AbsDay - static_cast<float>(FDTDisasterPhaseState::Respite2EndDay + 1)),
			Tuning.DisasterTempFloor, Tuning.DisasterTempCeil));
		break;
	case EDisasterType::Flood:
		State.FloodErosionPerDay = static_cast<float>(Tuning.DisasterFloodErosionPerDay);
		State.FloodErosionThisSlice = static_cast<float>(
			State.FloodErosionPerDay * DeltaDays);
		State.EnvTemp = static_cast<float>(Tuning.DisasterTempBase);
		break;
	case EDisasterType::Stockpile:
	case EDisasterType::Respite:
	case EDisasterType::ZombieApocalypse:
	default:
		State.EnvTemp = static_cast<float>(Tuning.DisasterTempBase);
		break;
	}
	return State;
}
