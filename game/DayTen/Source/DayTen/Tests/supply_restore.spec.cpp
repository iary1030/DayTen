#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Endgame/DTEndgameSubsystem.h"
#include "../Core/Survival/DTSurvivalLogic.h"
#include "../Core/Survival/DTSurvivalSubsystem.h"
#include "../FND/Clock/FNDClockState.h"
#include "../FND/Clock/FNDClockSubsystem.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"
#include "../Gameplay/DayTenSupplyItem.h"
#include "../Gameplay/DayTenSupplyTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenSupplyRestoreTest,
	TEXT("DayTen.Playable.SupplyRestore"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	FGameTimeSlice SliceForTicks(uint64 StartTick, uint64 EndTick)
	{
		FDayTenClockState State;
		State.GameTick = StartTick;
		return State.MakeSlice(StartTick, EndTick);
	}
}

bool FDayTenSupplyRestoreTest::RunTest(const FString& Parameters)
{
	// ---- 1. Pure D45 supply rules ---------------------------------------
	TestTrue(TEXT("Food/Water restore amounts lie in GDD [0.25, 0.50]"),
		DayTenSupplyLogic::RestoreAmountFor(ESupplyKind::Food) >= 0.25 &&
		DayTenSupplyLogic::RestoreAmountFor(ESupplyKind::Food) <= 0.50 &&
		DayTenSupplyLogic::RestoreAmountFor(ESupplyKind::Water) >= 0.25 &&
		DayTenSupplyLogic::RestoreAmountFor(ESupplyKind::Water) <= 0.50);
	TestTrue(TEXT("HUD prompts are exact ASCII strings"),
		FString(DayTenSupplyLogic::PromptForKind(ESupplyKind::Food)) == TEXT("[E] CONSUME FOOD") &&
		FString(DayTenSupplyLogic::PromptForKind(ESupplyKind::Water)) == TEXT("[E] CONSUME WATER"));
	TestTrue(TEXT("touch radius gate uses squared distance"),
		DayTenSupplyLogic::IsWithinTouchRadius(FVector::ZeroVector, FVector(100.0f, 0.0f, 0.0f), 180.0f) &&
		!DayTenSupplyLogic::IsWithinTouchRadius(FVector::ZeroVector, FVector(200.0f, 0.0f, 0.0f), 180.0f) &&
		!DayTenSupplyLogic::IsWithinTouchRadius(FVector::ZeroVector, FVector::ZeroVector, 0.0f));

	// ---- 2. ADayTenSupplyItem CDO ---------------------------------------
	const ADayTenSupplyItem* SupplyCdo = GetDefault<ADayTenSupplyItem>();
	TestNotNull(TEXT("ADayTenSupplyItem CDO exists"), SupplyCdo);
	TestTrue(TEXT("supply item carries tag, 180cm radius and food default"),
		SupplyCdo && SupplyCdo->ActorHasTag(FName(TEXT("DayTenSupplyItem"))) &&
		FMath::IsNearlyEqual(SupplyCdo->TouchRadius, 180.0f) &&
		SupplyCdo->SupplyKind == ESupplyKind::Food && !SupplyCdo->bConsumed);

	// ---- 3. CORE-Survival supply restore with [0,1] clamp ---------------
	UFNDClockSubsystem* Clock = NewObject<UFNDClockSubsystem>();
	UFNDContractsSubsystem* Contracts = NewObject<UFNDContractsSubsystem>();
	UDTEndgameSubsystem* Endgame = NewObject<UDTEndgameSubsystem>();
	UDTSurvivalSubsystem* Survival = NewObject<UDTSurvivalSubsystem>();
	Endgame->BindForTest(Clock, Contracts);
	Survival->BindForTest(Clock, Contracts, Endgame);

	const uint64 TicksPerDay = FDayTenClockConstants::TicksPerGameDay;
	Clock->OnTimeSlice.Broadcast(SliceForTicks(TicksPerDay, TicksPerDay + 3ULL * TicksPerDay));
	const double ThirstBefore = Survival->GetState().Thirst;
	const double FoodBefore = Survival->GetState().Satiation;
	TestTrue(TEXT("fixed-step decay creates headroom for supplies"),
		ThirstBefore < 0.70 && FoodBefore < 0.90 && !Survival->IsDead());

	const double WaterAmount = DayTenSupplyLogic::RestoreAmountFor(ESupplyKind::Water);
	const double FoodAmount = DayTenSupplyLogic::RestoreAmountFor(ESupplyKind::Food);
	TestTrue(TEXT("Water supply restores thirst"),
		Survival->RestoreThirst(WaterAmount) &&
		FMath::IsNearlyEqual(Survival->GetState().Thirst,
			FMath::Min(1.0, ThirstBefore + WaterAmount), 1e-9));
	TestTrue(TEXT("Food supply restores satiation"),
		Survival->RestoreSatiation(FoodAmount) &&
		FMath::IsNearlyEqual(Survival->GetState().Satiation,
			FMath::Min(1.0, FoodBefore + FoodAmount), 1e-9));
	TestTrue(TEXT("repeated supplies clamp at 1.0"),
		Survival->RestoreThirst(5.0) && Survival->RestoreSatiation(5.0) &&
		FMath::IsNearlyEqual(Survival->GetState().Thirst, 1.0, 1e-9) &&
		FMath::IsNearlyEqual(Survival->GetState().Satiation, 1.0, 1e-9));
	TestTrue(TEXT("non-positive restore is rejected"),
		!Survival->RestoreThirst(0.0) && !Survival->RestoreSatiation(-1.0));

	TestTrue(TEXT("dead player cannot consume supplies"),
		Survival->ResolveLethal(FName(TEXT("Survival.Thirst")), FEntityId(), 0.0) &&
		!Survival->RestoreThirst(0.4) && !Survival->RestoreSatiation(0.35));

	return true;
}

#endif // WITH_AUTOMATION_WORKER
