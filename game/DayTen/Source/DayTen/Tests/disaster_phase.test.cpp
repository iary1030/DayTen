#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Disaster/DTDisasterPhase.h"
#include "../FND/Contracts/FNDContractsTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenDisasterPhaseTest,
	TEXT("DayTen.Core.Disaster.Phase34DayCycle"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenDisasterPhaseTest::RunTest(const FString& Parameters)
{
	using Phase = FDTDisasterPhaseState;

	// 06 GDD section 3.1: 10 + 2 + 10 + 2 + 10 = 34 days, day 35 handoff.
	TestTrue(TEXT("cycle constant is 34 days"), Phase::DisasterCycleDays == 34);
	TestTrue(TEXT("day 0 is stockpile"), Phase::TypeForDay(0) == EDisasterType::Stockpile);

	for (int32 Day = 1; Day <= 10; ++Day)
	{
		TestTrue(TEXT("days 1-10 are heat"), Phase::TypeForDay(Day) == EDisasterType::Heat);
	}
	for (int32 Day = 11; Day <= 12; ++Day)
	{
		TestTrue(TEXT("days 11-12 are respite"), Phase::TypeForDay(Day) == EDisasterType::Respite);
	}
	for (int32 Day = 13; Day <= 22; ++Day)
	{
		TestTrue(TEXT("days 13-22 are flood"), Phase::TypeForDay(Day) == EDisasterType::Flood);
	}
	for (int32 Day = 23; Day <= 24; ++Day)
	{
		TestTrue(TEXT("days 23-24 are respite"), Phase::TypeForDay(Day) == EDisasterType::Respite);
	}
	for (int32 Day = 25; Day <= 34; ++Day)
	{
		TestTrue(TEXT("days 25-34 are ice"), Phase::TypeForDay(Day) == EDisasterType::Ice);
	}
	for (int32 Day = 35; Day <= 45; ++Day)
	{
		TestTrue(TEXT("day 35+ is zombie apocalypse with no further rotation"),
			Phase::TypeForDay(Day) == EDisasterType::ZombieApocalypse);
	}

	// Respite predicate drives the neutral HUD state; it must be exact.
	TestTrue(TEXT("respite predicate accepts respite"), Phase::IsRespite(EDisasterType::Respite));
	TestTrue(TEXT("respite predicate rejects heat"), !Phase::IsRespite(EDisasterType::Heat));
	TestTrue(TEXT("respite predicate rejects ice"), !Phase::IsRespite(EDisasterType::Ice));

	// Remaining days are the only countdown source; UI must read them, never
	// hardcode 10/2. DayPhase is in [0,1), so a full day counts down to 0 at end.
	TestTrue(TEXT("heat day 1 start reports 10 days"),
		FMath::IsNearlyEqual(Phase::RemainingDays(1, 0.0f), 10.0f, 1e-4f));
	TestTrue(TEXT("heat day 10 end reports ~0 days"),
		FMath::IsNearlyEqual(Phase::RemainingDays(10, 0.999999f), 0.0f, 1e-4f));
	TestTrue(TEXT("first respite reports 2 days"),
		FMath::IsNearlyEqual(Phase::RemainingDays(11, 0.0f), 2.0f, 1e-4f));
	TestTrue(TEXT("second respite reports 2 days"),
		FMath::IsNearlyEqual(Phase::RemainingDays(23, 0.0f), 2.0f, 1e-4f));
	TestTrue(TEXT("flood day 13 start reports 10 days"),
		FMath::IsNearlyEqual(Phase::RemainingDays(13, 0.0f), 10.0f, 1e-4f));
	TestTrue(TEXT("ice day 25 start reports 10 days"),
		FMath::IsNearlyEqual(Phase::RemainingDays(25, 0.0f), 10.0f, 1e-4f));
	TestTrue(TEXT("zombie apocalypse reports zero remaining days"),
		FMath::IsNearlyEqual(Phase::RemainingDays(35, 0.5f), 0.0f, 1e-4f));

	// IF-2 mirrors the clock rather than computing its own day. The pure helper
	// must not accept a delta; only a complete slice goes in.
	FGameTimeSlice Slice;
	Slice.TickStart = 216000ULL;
	Slice.TickEnd = 216000ULL;
	Slice.GameSeconds = 3600.0;
	Slice.DayIndex = 11;
	Slice.DayPhase = 0.25f;
	Slice.bIsNight = false;

	FIF2DisasterState Snapshot = Phase::MakeSnapshot(Slice);
	TestTrue(TEXT("snapshot mirrors clock.t"), Snapshot.ClockT == 11);
	TestTrue(TEXT("snapshot mirrors day phase"), FMath::IsNearlyEqual(Snapshot.DayPhase, 0.25f, 1e-5f));
	TestTrue(TEXT("snapshot type comes from mirrored day"), Snapshot.Type == EDisasterType::Respite);
	TestTrue(TEXT("snapshot is not night"), !Snapshot.bIsNight);
	TestTrue(TEXT("snapshot carries a computed remaining-day countdown"),
		FMath::IsNearlyEqual(Snapshot.RemainingDays, 1.75f, 1e-4f));
	TestTrue(TEXT("CORE-Disaster does not simulate env temperature"),
		FMath::IsNearlyEqual(Snapshot.EnvTemp, 0.0f, 1e-6f));

	// Day 35 handoff keeps clock.t advancing while the disaster stops rotating.
	FGameTimeSlice LateSlice;
	LateSlice.DayIndex = 40;
	LateSlice.DayPhase = 0.5f;
	LateSlice.bIsNight = true;
	FIF2DisasterState LateSnapshot = Phase::MakeSnapshot(LateSlice);
	TestTrue(TEXT("day 40 stays zombie apocalypse"), LateSnapshot.Type == EDisasterType::ZombieApocalypse);
	TestTrue(TEXT("clock.t keeps advancing past the disaster window"), LateSnapshot.ClockT == 40);
	TestTrue(TEXT("night flag is mirrored after handoff"), LateSnapshot.bIsNight);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
