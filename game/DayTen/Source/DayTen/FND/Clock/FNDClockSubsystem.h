#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FNDClockState.h"
#include "FNDClockSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnGameTimeSlice, const FGameTimeSlice&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnGameDayBoundary, int32);

/**
 * FND-Clock: the only authoritative game-time source (ADR-001).
 * UTickableWorldSubsystem is a UWorldSubsystem with a Tick hook, so the clock
 * can advance from one place while remaining world-scoped.
 * Other systems subscribe to OnTimeSlice / OnDayBoundary or read the current
 * slice. They must never call GetDeltaSeconds/FPlatformTime to derive a day.
 */
UCLASS()
class DAYTEN_API UFNDClockSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;

	// Required by the pure-virtual-with-fallback base implementation.
	virtual TStatId GetStatId() const override { return TStatId(); }

	const FGameTimeSlice& GetCurrentSlice() const { return CurrentSlice; }
	uint64 GetGameTick() const { return State.GameTick; }
	int32 GetGameDay() const { return State.GetGameDay(); }
	float GetDayPhase() const { return CurrentSlice.DayPhase; }
	bool IsNight() const { return CurrentSlice.bIsNight; }

	/** Pause (0) and debug fast-forward (>1) only; never fork calculation logic. */
	void SetTimeDilation(double InTimeDilation) { TimeDilation = InTimeDilation; }
	double GetTimeDilation() const { return TimeDilation; }

	/** Named streams: growth.awaken / npc.decision / npc.pool / horde.composition. */
	FRandomStream* GetNamedStream(FName StreamName) { return State.FindNamedStream(StreamName); }

	FDayTenClockSaveState CaptureSaveState() const { return State.CaptureSaveState(); }
	void RestoreSaveState(const FDayTenClockSaveState& SaveState);

	FOnGameTimeSlice OnTimeSlice;
	FOnGameDayBoundary OnDayBoundary;

private:
	UPROPERTY(EditAnywhere, Category = "DayTen|Clock")
	int32 InitialSeed = FDayTenClockConstants::DefaultInitialSeed;

	FDayTenClockState State;
	FGameTimeSlice CurrentSlice;
	double TimeDilation = 1.0;
};
