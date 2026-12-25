#include "FNDClockState.h"

void FDayTenClockState::Reset(int32 InSeed)
{
	GameTick = 0;
	Accumulator = 0.0;
	Seed = InSeed;
	OverflowFrameCount = 0;

	// One master stream derives four independent named streams. Same seed and
	// same draw order reproduce the same values; FMath::Rand is never used.
	FRandomStream Master(InSeed);
	GrowthAwaken.Initialize(static_cast<int32>(Master.GetUnsignedInt()));
	NpcDecision.Initialize(static_cast<int32>(Master.GetUnsignedInt()));
	NpcPool.Initialize(static_cast<int32>(Master.GetUnsignedInt()));
	HordeComposition.Initialize(static_cast<int32>(Master.GetUnsignedInt()));
}

void FDayTenClockState::Advance(double RealDeltaSeconds, double TimeDilation,
	TArray<FGameTimeSlice>& OutSlices, TArray<int32>& OutDayBoundaries)
{
	if (RealDeltaSeconds <= 0.0 || TimeDilation <= 0.0)
	{
		// Pause and reverse time are represented by TimeDilation only; no
		// separate code path may compute a different game day.
		return;
	}

	Accumulator += (RealDeltaSeconds * TimeDilation) / FDayTenClockConstants::SecondsPerTick;

	// Add the tolerance to a temporary and carry the remainder back, so the
	// epsilon is consumed each frame instead of accumulating over long runs.
	const double Adjusted = Accumulator + FDayTenClockConstants::TickEpsilon;
	int32 Steps = FMath::FloorToInt(Adjusted);
	if (Steps <= 0)
	{
		return;
	}

	if (Steps > FDayTenClockConstants::MaxCatchUpTicksPerFrame)
	{
		// ADR-001: drop excess ticks and record telemetry instead of a
		// death spiral. The dropped amount is not carried into next frame.
		++OverflowFrameCount;
		Accumulator = 0.0;
		Steps = FDayTenClockConstants::MaxCatchUpTicksPerFrame;
	}
	else
	{
		Accumulator = Adjusted - static_cast<double>(Steps);
	}

	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const int32 PreviousDay = GetGameDay();
		const uint64 StartTick = GameTick;
		++GameTick;

		const FGameTimeSlice Slice = MakeSlice(StartTick, GameTick);
		OutSlices.Add(Slice);

		// Fire once per crossed day boundary. Consumers must be idempotent
		// so a fast-forward across several days cannot repeat a horde spawn.
		if (Slice.DayIndex != PreviousDay)
		{
			OutDayBoundaries.Add(Slice.DayIndex);
		}
	}
}

FGameTimeSlice FDayTenClockState::MakeSlice(uint64 StartTick, uint64 EndTick) const
{
	FGameTimeSlice Slice;
	Slice.TickStart = StartTick;
	Slice.TickEnd = EndTick;
	Slice.GameSeconds = static_cast<double>(EndTick) /
		static_cast<double>(FDayTenClockConstants::TicksPerRealSecond);

	Slice.DayIndex = static_cast<int32>(EndTick / FDayTenClockConstants::TicksPerGameDay);
	const uint64 TickWithinDay = EndTick % FDayTenClockConstants::TicksPerGameDay;
	Slice.DayPhase = static_cast<float>(static_cast<double>(TickWithinDay) /
		static_cast<double>(FDayTenClockConstants::TicksPerGameDay));
	Slice.bIsNight = Slice.DayPhase >= FDayTenClockConstants::NightPhaseStart;
	return Slice;
}

FRandomStream* FDayTenClockState::FindNamedStream(FName StreamName)
{
	if (StreamName == FNDStreamGrowthAwaken())
	{
		return &GrowthAwaken;
	}
	if (StreamName == FNDStreamNpcDecision())
	{
		return &NpcDecision;
	}
	if (StreamName == FNDStreamNpcPool())
	{
		return &NpcPool;
	}
	if (StreamName == FNDStreamHordeComposition())
	{
		return &HordeComposition;
	}
	return nullptr;
}

FDayTenClockSaveState FDayTenClockState::CaptureSaveState() const
{
	FDayTenClockSaveState SaveState;
	SaveState.GameTick = GameTick;
	SaveState.Accumulator = Accumulator;
	SaveState.InitialSeed = Seed;
	SaveState.Rng.GrowthAwaken = GrowthAwaken.GetCurrentSeed();
	SaveState.Rng.NpcDecision = NpcDecision.GetCurrentSeed();
	SaveState.Rng.NpcPool = NpcPool.GetCurrentSeed();
	SaveState.Rng.HordeComposition = HordeComposition.GetCurrentSeed();
	return SaveState;
}

void FDayTenClockState::RestoreSaveState(const FDayTenClockSaveState& SaveState)
{
	GameTick = SaveState.GameTick;
	Accumulator = SaveState.Accumulator;
	Seed = SaveState.InitialSeed;
	GrowthAwaken.Initialize(SaveState.Rng.GrowthAwaken);
	NpcDecision.Initialize(SaveState.Rng.NpcDecision);
	NpcPool.Initialize(SaveState.Rng.NpcPool);
	HordeComposition.Initialize(SaveState.Rng.HordeComposition);
}
