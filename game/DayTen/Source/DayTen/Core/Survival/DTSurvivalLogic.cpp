#include "DTSurvivalLogic.h"
#include "../Disaster/DTDisasterPhase.h"

FDTSurvivalState DTSurvivalLogic::MakeInitialState(const FDayTenTuning& Tuning,
	const FDTSurvivalTuning& SurvivalTuning)
{
	FDTSurvivalState State;
	State.HP = FMath::Max(0.0, SurvivalTuning.MaxHP);
	State.BodyTemperatureIndex = Tuning.DisasterTempBase;
	State.Satiation = 1.0;
	State.Thirst = 1.0;
	return State;
}

double DTSurvivalLogic::AdvanceDecay(double Value, double RatePerGameDay, double GameDays)
{
	if (GameDays <= 0.0 || RatePerGameDay <= 0.0)
	{
		return FMath::Clamp(Value, 0.0, 1.0);
	}
	return FMath::Clamp(Value - RatePerGameDay * GameDays, 0.0, 1.0);
}

double DTSurvivalLogic::AdvanceBodyTemperature(double Current, float EnvTemp,
	double GameDays, const FDayTenTuning& Tuning)
{
	const double Floor = Tuning.DisasterTempFloor;
	const double Ceil = Tuning.DisasterTempCeil;
	const double Target = FMath::Clamp(static_cast<double>(EnvTemp), Floor, Ceil);
	const double ClampedCurrent = FMath::Clamp(Current, Floor, Ceil);
	if (GameDays <= 0.0)
	{
		return ClampedCurrent;
	}
	const double MaxStep = Tuning.DisasterTempRatePerDay * GameDays;
	return FMath::Clamp(ClampedCurrent + FMath::Clamp(Target - ClampedCurrent, -MaxStep, MaxStep),
		Floor, Ceil);
}

EDTSurvivalLethalCause DTSurvivalLogic::CheckLethal(const FDTSurvivalState& State,
	const FDTSurvivalTuning& SurvivalTuning)
{
	if (State.Thirst <= 0.0)
	{
		return EDTSurvivalLethalCause::Thirst;
	}
	if (State.Satiation <= 0.0)
	{
		return EDTSurvivalLethalCause::Hunger;
	}
	if (State.BodyTemperatureIndex <= SurvivalTuning.LethalTempLow)
	{
		return EDTSurvivalLethalCause::BodyTempLow;
	}
	if (State.BodyTemperatureIndex >= SurvivalTuning.LethalTempHigh)
	{
		return EDTSurvivalLethalCause::BodyTempHigh;
	}
	if (State.HP <= 0.0)
	{
		return EDTSurvivalLethalCause::HP;
	}
	return EDTSurvivalLethalCause::None;
}

FName DTSurvivalLogic::CauseTagFor(EDTSurvivalLethalCause Cause)
{
	switch (Cause)
	{
	case EDTSurvivalLethalCause::Thirst:       return FName(TEXT("Survival.Thirst"));
	case EDTSurvivalLethalCause::Hunger:       return FName(TEXT("Survival.Hunger"));
	case EDTSurvivalLethalCause::BodyTempLow:  return FName(TEXT("Disaster.Cold"));
	case EDTSurvivalLethalCause::BodyTempHigh: return FName(TEXT("Disaster.Heat"));
	case EDTSurvivalLethalCause::HP:           return FName(TEXT("Combat.Zombie"));
	default:                                   return FName(TEXT("Unknown"));
	}
}

FName DTSurvivalLogic::PhaseName(EDisasterType Type, int32 DayIndex, EHordePhase HordePhase)
{
	if (HordePhase == EHordePhase::Assault)
	{
		return FName(TEXT("HordeNight"));
	}
	switch (Type)
	{
	case EDisasterType::Stockpile:        return FName(TEXT("Day0"));
	case EDisasterType::Heat:             return FName(TEXT("Heat"));
	case EDisasterType::Respite:          return DayIndex < FDTDisasterPhaseState::FloodEndDay
		? FName(TEXT("Respite1")) : FName(TEXT("Respite2"));
	case EDisasterType::Flood:            return FName(TEXT("Flood"));
	case EDisasterType::Ice:              return FName(TEXT("Ice"));
	case EDisasterType::ZombieApocalypse: return FName(TEXT("PostDay35"));
	default:                              return FName(TEXT("Unknown"));
	}
}

int32 DTSurvivalLogic::PhaseStartDay(EDisasterType Type, int32 DayIndex)
{
	switch (Type)
	{
	case EDisasterType::Stockpile:        return FDTDisasterPhaseState::StockpileDay;
	case EDisasterType::Heat:             return FDTDisasterPhaseState::StockpileDay + 1;
	case EDisasterType::Respite:          return DayIndex < FDTDisasterPhaseState::FloodEndDay
		? FDTDisasterPhaseState::HeatEndDay + 1 : FDTDisasterPhaseState::Respite1EndDay + 1;
	case EDisasterType::Flood:            return FDTDisasterPhaseState::Respite1EndDay + 1;
	case EDisasterType::Ice:              return FDTDisasterPhaseState::Respite2EndDay + 1;
	case EDisasterType::ZombieApocalypse: return FDTDisasterPhaseState::ZombieApocalypseStartDay;
	default:                              return 0;
	}
}
