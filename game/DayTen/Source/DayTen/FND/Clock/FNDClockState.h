#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "../Contracts/FNDContractsTypes.h"

/**
 * Pure fixed-step clock logic (ADR-001). Kept free of UObject/World so the
 * determinism tests can exercise it directly. No gameplay code uses real
 * delta to compute game days; only this state converts delta into ticks.
 */
struct FDayTenClockConstants
{
	static constexpr uint64 TicksPerGameDay = 216000ULL;      // 60 min * 60 tick/s
	static constexpr int32 TicksPerRealSecond = 60;           // ADR-001 fixed tick rate
	static constexpr double SecondsPerTick = 1.0 / 60.0;      // 3600 s / 216000 tick
	static constexpr int32 MaxCatchUpTicksPerFrame = 5;       // ADR-001 death-spiral guard
	static constexpr double TickEpsilon = 1e-9;               // floating sum tolerance
	static constexpr double NightPhaseStart = 0.5;            // engineering default, pending design review
	static constexpr int32 DefaultInitialSeed = 20261210;
};

/** Named RNG state for save/restore (ADR-001 decision 5). */
struct FDayTenRngState
{
	int32 GrowthAwaken = 0;
	int32 NpcDecision = 0;
	int32 NpcPool = 0;
	int32 HordeComposition = 0;
};

struct FDayTenClockSaveState
{
	uint64 GameTick = 0;
	double Accumulator = 0.0;
	int32 InitialSeed = 0;
	FDayTenRngState Rng;
};

inline const FName& FNDStreamGrowthAwaken()
{
	static const FName Name(TEXT("growth.awaken"));
	return Name;
}

inline const FName& FNDStreamNpcDecision()
{
	static const FName Name(TEXT("npc.decision"));
	return Name;
}

inline const FName& FNDStreamNpcPool()
{
	static const FName Name(TEXT("npc.pool"));
	return Name;
}

inline const FName& FNDStreamHordeComposition()
{
	static const FName Name(TEXT("horde.composition"));
	return Name;
}

struct FDayTenClockState
{
	uint64 GameTick = 0;
	double Accumulator = 0.0;
	int32 Seed = 0;
	int32 OverflowFrameCount = 0;

	FRandomStream GrowthAwaken;
	FRandomStream NpcDecision;
	FRandomStream NpcPool;
	FRandomStream HordeComposition;

	void Reset(int32 InSeed);

	void Advance(double RealDeltaSeconds, double TimeDilation,
		TArray<FGameTimeSlice>& OutSlices, TArray<int32>& OutDayBoundaries);

	FGameTimeSlice MakeSlice(uint64 StartTick, uint64 EndTick) const;
	FGameTimeSlice GetCurrentSlice() const { return MakeSlice(GameTick, GameTick); }

	int32 GetGameDay() const
	{
		return static_cast<int32>(GameTick / FDayTenClockConstants::TicksPerGameDay);
	}

	float GetDayPhase() const { return GetCurrentSlice().DayPhase; }
	bool IsNight() const { return GetCurrentSlice().bIsNight; }

	/** Returns nullptr for unregistered names; callers must not use game-wide Rand(). */
	FRandomStream* FindNamedStream(FName StreamName);

	FDayTenClockSaveState CaptureSaveState() const;
	void RestoreSaveState(const FDayTenClockSaveState& SaveState);
};
