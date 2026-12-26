#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Disaster/DTDisasterOverlay.h"
#include "../FND/Clock/FNDClockState.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenDisasterOverlayTest,
	TEXT("DayTen.Core.Disaster.OverlayBoundaries"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	FGameTimeSlice SliceAtDay(double AbsDay, double SpanDays = 0.0)
	{
		const uint64 DayTicks = FDayTenClockConstants::TicksPerGameDay;
		const uint64 StartTick = static_cast<uint64>(AbsDay * static_cast<double>(DayTicks));
		const uint64 EndTick = StartTick + static_cast<uint64>(SpanDays * static_cast<double>(DayTicks));
		FGameTimeSlice Slice;
		Slice.TickStart = StartTick;
		Slice.TickEnd = EndTick;
		Slice.DayIndex = static_cast<int32>(StartTick / DayTicks);
		Slice.DayPhase = static_cast<float>((StartTick % DayTicks) / static_cast<double>(DayTicks));
		return Slice;
	}
}

bool FDayTenDisasterOverlayTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;

	// ---- 1. Exact 34-day disaster boundaries, no final respite ------------
	TestTrue(TEXT("day 0 is stockpile"),
		FDTDisasterPhaseState::TypeForDay(0) == EDisasterType::Stockpile);
	for (int32 Day = 1; Day <= 10; ++Day)
	{
		TestTrue(TEXT("days 1-10 are heat"),
			FDTDisasterPhaseState::TypeForDay(Day) == EDisasterType::Heat);
	}
	for (int32 Day = 11; Day <= 12; ++Day)
	{
		TestTrue(TEXT("days 11-12 are respite"),
			FDTDisasterPhaseState::TypeForDay(Day) == EDisasterType::Respite);
	}
	for (int32 Day = 13; Day <= 22; ++Day)
	{
		TestTrue(TEXT("days 13-22 are flood"),
			FDTDisasterPhaseState::TypeForDay(Day) == EDisasterType::Flood);
	}
	for (int32 Day = 23; Day <= 24; ++Day)
	{
		TestTrue(TEXT("days 23-24 are respite"),
			FDTDisasterPhaseState::TypeForDay(Day) == EDisasterType::Respite);
	}
	for (int32 Day = 25; Day <= 34; ++Day)
	{
		TestTrue(TEXT("days 25-34 are ice"),
			FDTDisasterPhaseState::TypeForDay(Day) == EDisasterType::Ice);
	}
	TestTrue(TEXT("day 35 goes straight to apocalypse with no final respite"),
		FDTDisasterPhaseState::TypeForDay(34) == EDisasterType::Ice &&
		FDTDisasterPhaseState::TypeForDay(35) == EDisasterType::ZombieApocalypse &&
		FDTDisasterPhaseState::TypeForDay(36) == EDisasterType::ZombieApocalypse &&
		FDTDisasterPhaseState::RemainingDays(35, 0.0f) == 0.0f);

	// ---- 2. Overlay mapping and temperature direction --------------------
	TestTrue(TEXT("overlay maps phase types to Data Layers"),
		DTDisasterOverlay::OverlayForType(EDisasterType::Stockpile) == EDisasterOverlay::Stockpile &&
		DTDisasterOverlay::OverlayForType(EDisasterType::Heat) == EDisasterOverlay::Heat &&
		DTDisasterOverlay::OverlayForType(EDisasterType::Respite) == EDisasterOverlay::None &&
		DTDisasterOverlay::OverlayForType(EDisasterType::Flood) == EDisasterOverlay::Flood &&
		DTDisasterOverlay::OverlayForType(EDisasterType::Ice) == EDisasterOverlay::Ice &&
		DTDisasterOverlay::OverlayForType(EDisasterType::ZombieApocalypse) == EDisasterOverlay::Apocalypse);

	const FDisasterOverlayState Heat = DTDisasterOverlay::Evaluate(SliceAtDay(1.0), Tuning);
	const FDisasterOverlayState Respite = DTDisasterOverlay::Evaluate(SliceAtDay(11.0), Tuning);
	const FDisasterOverlayState Flood = DTDisasterOverlay::Evaluate(SliceAtDay(13.0), Tuning);
	const FDisasterOverlayState Ice = DTDisasterOverlay::Evaluate(SliceAtDay(25.0), Tuning);
	const FDisasterOverlayState Apocalypse = DTDisasterOverlay::Evaluate(SliceAtDay(35.0), Tuning);
	TestTrue(TEXT("temperature direction is +1 heat / -1 ice / 0 otherwise"),
		Heat.TemperatureDirection == 1 && Ice.TemperatureDirection == -1 &&
		Respite.TemperatureDirection == 0 && Flood.TemperatureDirection == 0 &&
		Apocalypse.TemperatureDirection == 0);

	// ---- 3. Flood erosion E_flood = 5/day only in Flood ------------------
	TestTrue(TEXT("Flood overlay carries E_flood = 5 points/game day"),
		FMath::IsNearlyEqual(Flood.FloodErosionPerDay,
			static_cast<float>(Tuning.DisasterFloodErosionPerDay), 1e-5f));
	TestTrue(TEXT("non-Flood overlays have zero erosion"),
		Heat.FloodErosionPerDay == 0.0f && Respite.FloodErosionPerDay == 0.0f &&
		Ice.FloodErosionPerDay == 0.0f && Apocalypse.FloodErosionPerDay == 0.0f);
	TestTrue(TEXT("slice erosion scales with slice game days"),
		FMath::IsNearlyEqual(
			DTDisasterOverlay::Evaluate(SliceAtDay(13.0, 1.0), Tuning).FloodErosionThisSlice,
			static_cast<float>(Tuning.DisasterFloodErosionPerDay), 1e-4f) &&
		FMath::IsNearlyEqual(
			DTDisasterOverlay::Evaluate(SliceAtDay(13.0, 0.5), Tuning).FloodErosionThisSlice,
			static_cast<float>(Tuning.DisasterFloodErosionPerDay) * 0.5f, 1e-4f));

	// ---- 4. EnvTemp follows direction and clamps to floor/ceil -----------
	TestTrue(TEXT("heat raises and clamps EnvTemp to ceiling"),
		FMath::IsNearlyEqual(Heat.EnvTemp, static_cast<float>(Tuning.DisasterTempBase), 1e-4f) &&
		FMath::IsNearlyEqual(
			DTDisasterOverlay::Evaluate(SliceAtDay(5.0), Tuning).EnvTemp,
			static_cast<float>(Tuning.DisasterTempCeil), 1e-4f));
	TestTrue(TEXT("ice lowers and clamps EnvTemp to floor"),
		FMath::IsNearlyEqual(Ice.EnvTemp, static_cast<float>(Tuning.DisasterTempBase), 1e-4f) &&
		FMath::IsNearlyEqual(
			DTDisasterOverlay::Evaluate(SliceAtDay(34.0), Tuning).EnvTemp,
			static_cast<float>(Tuning.DisasterTempFloor), 1e-4f));
	TestTrue(TEXT("neutral overlays stay at base temperature"),
		FMath::IsNearlyEqual(Respite.EnvTemp, static_cast<float>(Tuning.DisasterTempBase), 1e-4f) &&
		FMath::IsNearlyEqual(Apocalypse.EnvTemp, static_cast<float>(Tuning.DisasterTempBase), 1e-4f));

	// ---- 5. IF-2 producer unchanged --------------------------------------
	TestTrue(TEXT("IF-2 producer is CORE-Disaster"),
		IFExpectedProducer(EIFKind::IF2_Disaster) == FName(TEXT("CORE-Disaster")) &&
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF2_Disaster,
			IFExpectedProducer(EIFKind::IF2_Disaster)));

	return true;
}

#endif // WITH_AUTOMATION_WORKER
