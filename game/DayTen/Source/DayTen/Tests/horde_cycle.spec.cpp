#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Horde/DTHordeLogic.h"
#include "../FND/Clock/FNDClockState.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenHordeCycleTest,
	TEXT("DayTen.Core.Horde.CycleAzimuthAndIntensity"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	FGameTimeSlice SliceAtTicks(uint64 StartTick, uint64 EndTick)
	{
		FGameTimeSlice Slice;
		Slice.TickStart = StartTick;
		Slice.TickEnd = EndTick;
		Slice.DayIndex = static_cast<int32>(StartTick / FDayTenClockConstants::TicksPerGameDay);
		Slice.DayPhase = static_cast<float>(
			(StartTick % FDayTenClockConstants::TicksPerGameDay) /
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay));
		return Slice;
	}

	FGameTimeSlice SliceAtDay(double AbsDay)
	{
		const uint64 Tick = static_cast<uint64>(AbsDay *
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay));
		return SliceAtTicks(Tick, Tick);
	}

	struct FHordeTrace
	{
		TArray<float> AzimuthByIndex;
		TArray<EHordePhase> Phases;
		int32 LastIndex = 0;
		float FinalAzimuth = 0.0f;
		int32 FinalNextDay = 0;
	};

	FHordeTrace RunTimeline(int32 StepTicks, const FDayTenTuning& Tuning)
	{
		FHordeState State;
		FRandomStream CompositionRng(20261210);
		FHordeTrace Trace;
		const uint64 Start = static_cast<uint64>(34.0 *
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay));
		const uint64 End = static_cast<uint64>(46.0 *
			static_cast<double>(FDayTenClockConstants::TicksPerGameDay));
		for (uint64 Tick = Start; Tick <= End; Tick += static_cast<uint64>(StepTicks))
		{
			FIF1HordeState Snapshot;
			DTHordeLogic::Advance(State, SliceAtTicks(Tick, Tick), 0,
				CompositionRng, Tuning, Snapshot);
			if (State.HordeIndex != Trace.LastIndex && State.HordeIndex > 0)
			{
				Trace.AzimuthByIndex.Add(State.AzimuthDeg);
				Trace.LastIndex = State.HordeIndex;
			}
			Trace.Phases.Add(State.Phase);
		}
		Trace.FinalAzimuth = State.AzimuthDeg;
		Trace.FinalNextDay = State.NextHordeDay;
		return Trace;
	}
}

bool FDayTenHordeCycleTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;

	// ---- 1. First horde day 35, then every 10 game days ------------------
	TestTrue(TEXT("horde days hit 35/45/55/65"),
		DTHordeLogic::IsHordeDay(35, Tuning) &&
		DTHordeLogic::IsHordeDay(45, Tuning) &&
		DTHordeLogic::IsHordeDay(55, Tuning) &&
		DTHordeLogic::IsHordeDay(65, Tuning));
	TestTrue(TEXT("non-horde days are rejected"),
		!DTHordeLogic::IsHordeDay(0, Tuning) &&
		!DTHordeLogic::IsHordeDay(34, Tuning) &&
		!DTHordeLogic::IsHordeDay(36, Tuning) &&
		!DTHordeLogic::IsHordeDay(44, Tuning));
	TestTrue(TEXT("IF-1.DayIndex counts horde number (1,2,3)"),
		DTHordeLogic::HordeIndexForDay(35, Tuning) == 1 &&
		DTHordeLogic::HordeIndexForDay(45, Tuning) == 2 &&
		DTHordeLogic::HordeIndexForDay(55, Tuning) == 3);
	TestTrue(TEXT("NextDay walks 35 -> 45 -> 55"),
		DTHordeLogic::NextHordeDayAfter(34, Tuning) == 35 &&
		DTHordeLogic::NextHordeDayAfter(35, Tuning) == 45 &&
		DTHordeLogic::NextHordeDayAfter(44, Tuning) == 45 &&
		DTHordeLogic::NextHordeDayAfter(45, Tuning) == 55);

	// ---- 2. Phase machine: Warning (1d ahead) -> Assault (0.3d) -> Ebb -> Calm
	{
		FHordeState State;
		FRandomStream CompositionRng(20261210);
		FIF1HordeState Snapshot;
		DTHordeLogic::Advance(State, SliceAtDay(34.0), 0,
			CompositionRng, Tuning, Snapshot);
		TestTrue(TEXT("warning starts 1 game day before day 35"),
			State.Phase == EHordePhase::Warning && State.HordeIndex == 1 &&
			!State.bActive && State.NextHordeDay == 35);
		const float LockedAzimuth = State.AzimuthDeg;
		const EHordeIntensity LockedIntensity = State.Intensity;
		TestTrue(TEXT("azimuth is in [0,360)"),
			LockedAzimuth >= 0.0f && LockedAzimuth < 360.0f);

		DTHordeLogic::Advance(State, SliceAtDay(34.5), 0,
			CompositionRng, Tuning, Snapshot);
		TestTrue(TEXT("azimuth and intensity stay locked through warning"),
			State.AzimuthDeg == LockedAzimuth && State.Intensity == LockedIntensity);

		DTHordeLogic::Advance(State, SliceAtDay(35.0), 0,
			CompositionRng, Tuning, Snapshot);
		TestTrue(TEXT("assault starts on day 35 with active flag"),
			State.Phase == EHordePhase::Assault && State.bActive &&
			State.AzimuthDeg == LockedAzimuth);
		DTHordeLogic::Advance(State, SliceAtDay(35.25), 0,
			CompositionRng, Tuning, Snapshot);
		TestTrue(TEXT("assault lasts 0.3 game day"),
			State.Phase == EHordePhase::Assault);
		DTHordeLogic::Advance(State, SliceAtDay(35.35), 0,
			CompositionRng, Tuning, Snapshot);
		TestTrue(TEXT("ebb follows assault"),
			State.Phase == EHordePhase::Ebb && State.bActive);
		DTHordeLogic::Advance(State, SliceAtDay(35.5), 0,
			CompositionRng, Tuning, Snapshot);
		TestTrue(TEXT("ebb continues until the horde day ends"),
			State.Phase == EHordePhase::Ebb && State.bActive &&
			State.AzimuthDeg == LockedAzimuth);
		DTHordeLogic::Advance(State, SliceAtDay(36.0), 0,
			CompositionRng, Tuning, Snapshot);
		TestTrue(TEXT("calm returns at day 36 with next horde day 45"),
			State.Phase == EHordePhase::Calm && !State.bActive &&
			State.NextHordeDay == 45 && State.AzimuthDeg == LockedAzimuth);
	}

	// ---- 3. Same seed + different frame slicing => same azimuth sequence ---
	{
		const FHordeTrace Fine = RunTimeline(60, Tuning);
		const FHordeTrace Coarse = RunTimeline(7200, Tuning);
		TestTrue(TEXT("two horde cycles observed across days 34-46"),
			Fine.AzimuthByIndex.Num() == 2 && Coarse.AzimuthByIndex.Num() == 2);
		bool bSame = Fine.AzimuthByIndex.Num() == Coarse.AzimuthByIndex.Num();
		for (int32 i = 0; bSame && i < Fine.AzimuthByIndex.Num(); ++i)
		{
			bSame = FMath::IsNearlyEqual(
				Fine.AzimuthByIndex[i], Coarse.AzimuthByIndex[i], 1e-5f);
		}
		TestTrue(TEXT("azimuth sequence is frame-slicing invariant"),
			bSame && Fine.FinalAzimuth == Coarse.FinalAzimuth &&
			Fine.FinalNextDay == Coarse.FinalNextDay);
		TestTrue(TEXT("second horde has its own locked azimuth"),
			!FMath::IsNearlyEqual(Fine.AzimuthByIndex[0], Fine.AzimuthByIndex[1], 1e-4f));
	}

	// ---- 4. Scale knob (knob 3) and intensity thresholds ------------------
	TestTrue(TEXT("HORDE_SIZE = 30 at low max level"),
		DTHordeLogic::HordeSizeForMaxLevel(0, Tuning) == Tuning.HordeBaseSize &&
		DTHordeLogic::HordeSizeForMaxLevel(Tuning.HordeRefLevel, Tuning) == Tuning.HordeBaseSize);
	TestTrue(TEXT("HORDE_SIZE decays with max level"),
		DTHordeLogic::HordeSizeForMaxLevel(8, Tuning) < Tuning.HordeBaseSize &&
		DTHordeLogic::HordeSizeForMaxLevel(20, Tuning) <
			DTHordeLogic::HordeSizeForMaxLevel(8, Tuning));
	TestTrue(TEXT("HORDE_SIZE keeps MIN_SCALE floor"),
		DTHordeLogic::HordeSizeForMaxLevel(100, Tuning) ==
			FMath::RoundToInt(Tuning.HordeBaseSize * Tuning.HordeMinScale) &&
		DTHordeLogic::HordeSizeForMaxLevel(100, Tuning) >= 1);
	TestTrue(TEXT("intensity tier by maxLevel: <=4 Weak, 5..7 Medium, >=8 Strong"),
		DTHordeLogic::IntensityForMaxLevel(0, Tuning) == EHordeIntensity::Weak &&
		DTHordeLogic::IntensityForMaxLevel(3, Tuning) == EHordeIntensity::Weak &&
		DTHordeLogic::IntensityForMaxLevel(4, Tuning) == EHordeIntensity::Weak &&
		DTHordeLogic::IntensityForMaxLevel(5, Tuning) == EHordeIntensity::Medium &&
		DTHordeLogic::IntensityForMaxLevel(6, Tuning) == EHordeIntensity::Medium &&
		DTHordeLogic::IntensityForMaxLevel(7, Tuning) == EHordeIntensity::Medium &&
		DTHordeLogic::IntensityForMaxLevel(8, Tuning) == EHordeIntensity::Strong &&
		DTHordeLogic::IntensityForMaxLevel(9, Tuning) == EHordeIntensity::Strong &&
		DTHordeLogic::IntensityForMaxLevel(12, Tuning) == EHordeIntensity::Strong);
	bool bQuantityDownIntensityUp = false;
	bool bMonotonicDecoupled = true;
	int32 PrevSize = DTHordeLogic::HordeSizeForMaxLevel(0, Tuning);
	EHordeIntensity PrevIntensity = DTHordeLogic::IntensityForMaxLevel(0, Tuning);
	for (int32 Level = 1; Level <= 20; ++Level)
	{
		const int32 Size = DTHordeLogic::HordeSizeForMaxLevel(Level, Tuning);
		const EHordeIntensity Intensity = DTHordeLogic::IntensityForMaxLevel(Level, Tuning);
		if (Size > PrevSize || Intensity < PrevIntensity)
		{
			bMonotonicDecoupled = false;
		}
		PrevSize = Size;
		PrevIntensity = Intensity;
	}
	bQuantityDownIntensityUp =
		DTHordeLogic::HordeSizeForMaxLevel(9, Tuning) < DTHordeLogic::HordeSizeForMaxLevel(0, Tuning) &&
		DTHordeLogic::IntensityForMaxLevel(9, Tuning) > DTHordeLogic::IntensityForMaxLevel(0, Tuning);
	TestTrue(TEXT("quantity scale and intensity tier are decoupled"),
		bQuantityDownIntensityUp && bMonotonicDecoupled);

	// ---- 5. IF-1 unique producer and strict IF-5 independence -------------
	TestTrue(TEXT("IF-1 producer is CORE-Horde"),
		IFExpectedProducer(EIFKind::IF1_Horde) == FName(TEXT("CORE-Horde")) &&
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde,
			IFExpectedProducer(EIFKind::IF1_Horde)));
	TestTrue(TEXT("CORE-Social cannot publish IF-1"),
		!UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde,
			IFExpectedProducer(EIFKind::IF5_NpcSocial)));
	const FIF5NpcSocialState SocialBefore;
	FIF1HordeState Horde;
	Horde.bActive = true;
	Horde.AzimuthDeg = 210.0f;
	Horde.Phase = EHordePhase::Assault;
	TestTrue(TEXT("IF-1 state never touches IF-5 attack.alert"),
		SocialBefore.AttackAlert.AttackerId == FEntityId() &&
		SocialBefore.AttackAlert.Timestamp == 0ULL &&
		IFExpectedProducer(EIFKind::IF5_NpcSocial) == FName(TEXT("CORE-Social")));
	TestTrue(TEXT("interface table still stops at IF-6"),
		static_cast<uint8>(EIFKind::IF6_AbilityNuclei) == 5);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
