#include "DTHordeLogic.h"
#include "../../FND/Clock/FNDClockState.h"

namespace
{
	float NormalizeAzimuth(float Degrees)
	{
		const float Wrapped = FMath::Fmod(Degrees, 360.0f);
		return Wrapped < 0.0f ? Wrapped + 360.0f : Wrapped;
	}
}

bool DTHordeLogic::IsHordeDay(int32 DayIndex, const FDayTenTuning& Tuning)
{
	const int32 Interval = FMath::Max(1, Tuning.HordeIntervalDays);
	return DayIndex >= Tuning.HordeFirstDay &&
		((DayIndex - Tuning.HordeFirstDay) % Interval) == 0;
}

int32 DTHordeLogic::HordeIndexForDay(int32 DayIndex, const FDayTenTuning& Tuning)
{
	if (!IsHordeDay(DayIndex, Tuning))
	{
		return 0;
	}
	const int32 Interval = FMath::Max(1, Tuning.HordeIntervalDays);
	return (DayIndex - Tuning.HordeFirstDay) / Interval + 1;
}

int32 DTHordeLogic::NextHordeDayAfter(int32 DayIndex, const FDayTenTuning& Tuning)
{
	const int32 Interval = FMath::Max(1, Tuning.HordeIntervalDays);
	if (DayIndex < Tuning.HordeFirstDay)
	{
		return Tuning.HordeFirstDay;
	}
	const int32 Elapsed = DayIndex - Tuning.HordeFirstDay;
	return Tuning.HordeFirstDay + ((Elapsed / Interval) + 1) * Interval;
}

int32 DTHordeLogic::HordeSizeForMaxLevel(int32 MaxEnemyLevel, const FDayTenTuning& Tuning)
{
	const double Scale = FDayTenMath::HordeScaleFactor(MaxEnemyLevel, Tuning);
	return FMath::Max(1, FMath::RoundToInt(Tuning.HordeBaseSize * Scale));
}

EHordeIntensity DTHordeLogic::IntensityForMaxLevel(int32 MaxEnemyLevel,
	const FDayTenTuning& Tuning)
{
	// Decision #2: intensity is a maxLevel threshold, decoupled from the
	// HORDE_SIZE quantity scale so higher-level tides never read as weaker.
	const double Level = static_cast<double>(FMath::Max(0, MaxEnemyLevel));
	if (Level <= Tuning.HordeIntensityWeakMax)
	{
		return EHordeIntensity::Weak;
	}
	if (Level <= Tuning.HordeIntensityMediumMax)
	{
		return EHordeIntensity::Medium;
	}
	return EHordeIntensity::Strong;
}

FIF1HordeState DTHordeLogic::BuildSnapshot(const FHordeState& State)
{
	FIF1HordeState Snapshot;
	Snapshot.bActive = State.bActive;
	Snapshot.DayIndex = State.HordeIndex;
	Snapshot.AzimuthDeg = State.AzimuthDeg;
	Snapshot.Intensity = State.Intensity;
	Snapshot.NextDay = State.NextHordeDay;
	Snapshot.Phase = State.Phase;
	return Snapshot;
}

void DTHordeLogic::Advance(FHordeState& State, const FGameTimeSlice& Slice,
	int32 MaxEnemyLevel, FRandomStream& CompositionRng,
	const FDayTenTuning& Tuning, FIF1HordeState& OutSnapshot)
{
	const int32 Interval = FMath::Max(1, Tuning.HordeIntervalDays);
	const float WarnAhead = FMath::Max(0.0f, static_cast<float>(Tuning.HordeWarnAheadDays));
	const float AssaultDays = FMath::Max(0.0f, static_cast<float>(Tuning.HordeAssaultDays));
	const float AbsDay = static_cast<float>(FMath::Max(0, Slice.DayIndex)) +
		FMath::Clamp(Slice.DayPhase, 0.0f, 0.999999f);

	if (AbsDay < static_cast<float>(Tuning.HordeFirstDay) - WarnAhead)
	{
		State.Phase = EHordePhase::Calm;
		State.bActive = false;
		State.HordeIndex = 0;
		State.NextHordeDay = Tuning.HordeFirstDay;
		OutSnapshot = BuildSnapshot(State);
		return;
	}

	// Cycle k covers [First + k*Interval - WarnAhead, First + (k+1)*Interval - WarnAhead).
	const int32 Cycle = FMath::Max(0, FMath::FloorToInt(
		(AbsDay - (static_cast<float>(Tuning.HordeFirstDay) - WarnAhead)) /
		static_cast<float>(Interval)));
	const int32 HordeDay = Tuning.HordeFirstDay + Cycle * Interval;
	const int32 Index = Cycle + 1; // IF-1.DayIndex: 1,2,3..., first horde at day 35

	if (AbsDay < static_cast<float>(HordeDay))
	{
		State.Phase = EHordePhase::Warning;
		State.bActive = false;
	}
	else if (AbsDay < static_cast<float>(HordeDay) + AssaultDays)
	{
		State.Phase = EHordePhase::Assault;
		State.bActive = true;
	}
	else if (AbsDay < static_cast<float>(HordeDay) + 1.0f)
	{
		State.Phase = EHordePhase::Ebb;
		State.bActive = true;
	}
	else
	{
		State.Phase = EHordePhase::Calm;
		State.bActive = false;
	}

	State.HordeIndex = Index;
	State.NextHordeDay = State.Phase == EHordePhase::Calm
		? HordeDay + Interval
		: HordeDay;

	// Lock azimuth & intensity exactly once per horde index; repeated slices
	// never redraw from horde.composition.
	if (!State.bHasLock || State.LockedHordeIndex != Index)
	{
		State.AzimuthDeg = NormalizeAzimuth(CompositionRng.FRandRange(0.0f, 360.0f));
		State.Intensity = IntensityForMaxLevel(MaxEnemyLevel, Tuning);
		State.LockedHordeIndex = Index;
		State.bHasLock = true;
	}

	OutSnapshot = BuildSnapshot(State);
}
