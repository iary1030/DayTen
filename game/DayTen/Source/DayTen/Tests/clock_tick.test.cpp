#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../FND/Clock/FNDClockState.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenClockTickTest,
	TEXT("DayTen.FND.Clock.FixedStepDeterminism"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	void AdvanceFrames(FDayTenClockState& State, int32 FrameCount, double DeltaSeconds,
		TArray<FGameTimeSlice>& OutSlices, TArray<int32>& OutBoundaries)
	{
		for (int32 Frame = 0; Frame < FrameCount; ++Frame)
		{
			State.Advance(DeltaSeconds, 1.0, OutSlices, OutBoundaries);
		}
	}
}

bool FDayTenClockTickTest::RunTest(const FString& Parameters)
{
	// ADR-001 constants: one game day is 216000 fixed ticks = 60 real minutes.
	TestTrue(TEXT("one game day is 216000 ticks"),
		FDayTenClockConstants::TicksPerGameDay == 216000ULL);
	TestTrue(TEXT("tick rate is 60 ticks per real second"),
		FDayTenClockConstants::TicksPerRealSecond == 60);
	TestTrue(TEXT("216000 ticks equal 3600 real seconds"),
		FDayTenClockConstants::TicksPerGameDay / static_cast<uint64>(FDayTenClockConstants::TicksPerRealSecond) == 3600ULL);

	// 60fps and 144fps must reach the same tick after the same real time.
	FDayTenClockState At60;
	At60.Reset(1234);
	FDayTenClockState At144;
	At144.Reset(1234);
	TArray<FGameTimeSlice> Slices60;
	TArray<FGameTimeSlice> Slices144;
	TArray<int32> Boundaries60;
	TArray<int32> Boundaries144;

	AdvanceFrames(At60, 600, 1.0 / 60.0, Slices60, Boundaries60);      // 10 real seconds
	AdvanceFrames(At144, 1440, 1.0 / 144.0, Slices144, Boundaries144);  // 10 real seconds

	TestTrue(TEXT("10s at 60fps produces 600 ticks"), At60.GameTick == 600ULL);
	TestTrue(TEXT("60fps and 144fps agree on GameTick"), At60.GameTick == At144.GameTick);
	TestTrue(TEXT("60fps and 144fps agree on game day"), At60.GetGameDay() == At144.GetGameDay());
	TestTrue(TEXT("60fps and 144fps agree on day phase"),
		FMath::IsNearlyEqual(At60.GetDayPhase(), At144.GetDayPhase(), 1e-5f));

	// Crossing day 0 -> 1 fires exactly one boundary.
	FDayTenClockState DayCross;
	DayCross.Reset(7);
	TArray<FGameTimeSlice> DaySlices;
	TArray<int32> DayBoundaries;
	AdvanceFrames(DayCross, 216000, 1.0 / 60.0, DaySlices, DayBoundaries); // 1 tick/frame = 216000 ticks

	TestTrue(TEXT("day boundary reached at tick 216000"), DayCross.GameTick == 216000ULL);
	TestTrue(TEXT("game day advanced to 1"), DayCross.GetGameDay() == 1);
	TestTrue(TEXT("exactly one day boundary fired"), DayBoundaries.Num() == 1);
	TestTrue(TEXT("boundary carries day index 1"), DayBoundaries.Num() == 1 && DayBoundaries[0] == 1);

	// Pause is expressed by TimeDilation only, never by a forked code path.
	FDayTenClockState Paused;
	Paused.Reset(1);
	TArray<FGameTimeSlice> PausedSlices;
	TArray<int32> PausedBoundaries;
	for (int32 Frame = 0; Frame < 100; ++Frame)
	{
		Paused.Advance(1.0 / 60.0, 0.0, PausedSlices, PausedBoundaries);
	}
	TestTrue(TEXT("TimeDilation 0 freezes the tick"), Paused.GameTick == 0ULL);

	// Named RNG streams are deterministic and independent of each other.
	FDayTenClockState StreamsA;
	StreamsA.Reset(42);
	FDayTenClockState StreamsB;
	StreamsB.Reset(42);
	FRandomStream* GrowthA = StreamsA.FindNamedStream(FNDStreamGrowthAwaken());
	FRandomStream* GrowthB = StreamsB.FindNamedStream(FNDStreamGrowthAwaken());
	FRandomStream* NpcA = StreamsA.FindNamedStream(FNDStreamNpcDecision());
	TestTrue(TEXT("growth.awaken stream exists"), GrowthA != nullptr && GrowthB != nullptr);
	TestTrue(TEXT("npc.decision stream exists"), NpcA != nullptr);
	TestTrue(TEXT("unknown stream name is rejected"),
		StreamsA.FindNamedStream(FName(TEXT("not.registered"))) == nullptr);

	if (GrowthA && GrowthB)
	{
		const uint32 A1 = GrowthA->GetUnsignedInt();
		const uint32 B1 = GrowthB->GetUnsignedInt();
		if (NpcA)
		{
			NpcA->GetUnsignedInt(); // must not perturb growth.awaken
		}
		const uint32 A2 = GrowthA->GetUnsignedInt();
		const uint32 B2 = GrowthB->GetUnsignedInt();
		TestTrue(TEXT("same seed gives same first RNG draw"), A1 == B1);
		TestTrue(TEXT("draws from another named stream do not perturb this one"), A2 == B2);
	}

	// Death-spiral guard: at most 5 catch-up ticks per frame, excess dropped.
	FDayTenClockState CatchUp;
	CatchUp.Reset(1);
	TArray<FGameTimeSlice> CatchUpSlices;
	TArray<int32> CatchUpBoundaries;
	CatchUp.Advance(10.0, 1.0, CatchUpSlices, CatchUpBoundaries);
	TestTrue(TEXT("single frame emits at most 5 slices"),
		CatchUpSlices.Num() == FDayTenClockConstants::MaxCatchUpTicksPerFrame);
	TestTrue(TEXT("catch-up overflow is recorded"), CatchUp.OverflowFrameCount == 1);

	// Save/restore must preserve tick, RNG position and accumulator.
	FDayTenClockState Saved;
	Saved.Reset(99);
	AdvanceFrames(Saved, 37, 1.0 / 60.0, Slices60, Boundaries60);
	const FDayTenClockSaveState Snapshot = Saved.CaptureSaveState();
	FRandomStream* SavedGrowth = Saved.FindNamedStream(FNDStreamGrowthAwaken());
	const uint32 ExpectedDraw = SavedGrowth ? SavedGrowth->GetUnsignedInt() : 0U;

	FDayTenClockState Restored;
	Restored.Reset(1);
	Restored.RestoreSaveState(Snapshot);
	FRandomStream* RestoredGrowth = Restored.FindNamedStream(FNDStreamGrowthAwaken());
	const uint32 ActualDraw = RestoredGrowth ? RestoredGrowth->GetUnsignedInt() : 0U;
	TestTrue(TEXT("restore preserves GameTick"), Restored.GameTick == Snapshot.GameTick);
	TestTrue(TEXT("restore preserves accumulator"),
		FMath::IsNearlyEqual(static_cast<float>(Restored.Accumulator), static_cast<float>(Snapshot.Accumulator), 1e-6f));
	TestTrue(TEXT("restore preserves named RNG position"), ActualDraw == ExpectedDraw);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
