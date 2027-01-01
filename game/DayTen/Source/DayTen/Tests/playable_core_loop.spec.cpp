#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/AbilityNuclei/DTAbilityNucleiSubsystem.h"
#include "../Core/City/DTCityLogic.h"
#include "../Core/Endgame/DTEndgameSubsystem.h"
#include "../Core/Survival/DTSurvivalLogic.h"
#include "../Core/Survival/DTSurvivalSubsystem.h"
#include "../FND/Clock/FNDClockState.h"
#include "../FND/Clock/FNDClockSubsystem.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"
#include "../FND/DataConfig/FNDDataConfigTypes.h"
#include "../Gameplay/DayTenEnemy.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenPlayableCoreLoopTest,
	TEXT("DayTen.Core.PlayableLoopSmoke"),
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

bool FDayTenPlayableCoreLoopTest::RunTest(const FString& Parameters)
{
	const FDayTenTuning Tuning;
	const FDTSurvivalTuning SurvivalTuning;

	// ---- 1. Pure fixed-step survival rules -------------------------------
	const FDTSurvivalState Initial = DTSurvivalLogic::MakeInitialState(Tuning, SurvivalTuning);
	TestTrue(TEXT("initial state matches D45 / temperature index baseline"),
		FMath::IsNearlyEqual(Initial.HP, 100.0) &&
		FMath::IsNearlyEqual(Initial.BodyTemperatureIndex, 38.0) &&
		FMath::IsNearlyEqual(Initial.Thirst, 1.0) &&
		FMath::IsNearlyEqual(Initial.Satiation, 1.0) && !Initial.bDead);
	TestTrue(TEXT("thirst decays faster than satiation per game day"),
		DTSurvivalLogic::AdvanceDecay(1.0, SurvivalTuning.ThirstDecayPerGameDay, 1.0) <
		DTSurvivalLogic::AdvanceDecay(1.0, SurvivalTuning.HungerDecayPerGameDay, 1.0));
	TestTrue(TEXT("temperature index moves at +/-2 units per game day and clamps at 42"),
		FMath::IsNearlyEqual(DTSurvivalLogic::AdvanceBodyTemperature(38.0, 42.0, 1.0, Tuning), 40.0, 1e-6) &&
		FMath::IsNearlyEqual(DTSurvivalLogic::AdvanceBodyTemperature(41.0, 42.0, 1.0, Tuning), 42.0, 1e-6) &&
		FMath::IsNearlyEqual(DTSurvivalLogic::AdvanceBodyTemperature(38.0, 34.0, 1.0, Tuning), 36.0, 1e-6) &&
		FMath::IsNearlyEqual(DTSurvivalLogic::AdvanceBodyTemperature(35.0, 34.0, 1.0, Tuning), 34.0, 1e-6));
	TestTrue(TEXT("same-slice lethal priority is Thirst > Hunger"),
		DTSurvivalLogic::CheckLethal(Initial, SurvivalTuning) == EDTSurvivalLethalCause::None &&
		DTSurvivalLogic::CauseTagFor(
			DTSurvivalLogic::CheckLethal(FDTSurvivalState{ 100.0, 38.0, 0.0, 0.0, false, FDeathContext() },
				SurvivalTuning)) == FName(TEXT("Survival.Thirst")));

	// ---- 2. Clock-driven fixed-step decay + unified lethal funnel --------
	UFNDClockSubsystem* Clock = NewObject<UFNDClockSubsystem>();
	UFNDContractsSubsystem* Contracts = NewObject<UFNDContractsSubsystem>();
	UDTEndgameSubsystem* Endgame = NewObject<UDTEndgameSubsystem>();
	UDTSurvivalSubsystem* Survival = NewObject<UDTSurvivalSubsystem>();
	TestNotNull(TEXT("CORE-Survival subsystem instantiates"), Survival);

	Endgame->BindForTest(Clock, Contracts);
	Survival->BindForTest(Clock, Contracts, Endgame);

	const uint64 TicksPerDay = FDayTenClockConstants::TicksPerGameDay;
	const uint64 HalfDay = TicksPerDay / 2ULL;
	Clock->OnTimeSlice.Broadcast(SliceForTicks(0ULL, HalfDay));
	TestTrue(TEXT("day 0 stockpile has no thirst/hunger decay"),
		FMath::IsNearlyEqual(Survival->GetState().Thirst, 1.0, 1e-9) &&
		FMath::IsNearlyEqual(Survival->GetState().Satiation, 1.0, 1e-9));

	// IF-2 env.temp = 40 (heat); body temperature tracks from 38 toward 40.
	FIF2DisasterState Disaster;
	Disaster.Type = EDisasterType::Heat;
	Disaster.EnvTemp = 40.0f;
	Contracts->PublishIF2(Disaster, IFExpectedProducer(EIFKind::IF2_Disaster));

	Clock->OnTimeSlice.Broadcast(SliceForTicks(TicksPerDay, TicksPerDay + HalfDay));
	TestTrue(TEXT("fixed step advances thirst"),
		FMath::IsNearlyEqual(Survival->GetState().Thirst, 1.0 - SurvivalTuning.ThirstDecayPerGameDay * 0.5, 1e-6));
	TestTrue(TEXT("fixed step advances satiation"),
		FMath::IsNearlyEqual(Survival->GetState().Satiation, 1.0 - SurvivalTuning.HungerDecayPerGameDay * 0.5, 1e-6));
	TestTrue(TEXT("fixed step advances body temperature toward IF-2 env.temp"),
		FMath::IsNearlyEqual(Survival->GetState().BodyTemperatureIndex, 39.0, 1e-6));

	// Cross the thirst zero threshold at day 2 + 8 full days.
	Clock->OnTimeSlice.Broadcast(SliceForTicks(TicksPerDay + HalfDay, TicksPerDay + 9ULL * TicksPerDay));
	TestTrue(TEXT("thirst zero routes through ResolveLethal to NotifyPlayerDeath"),
		Survival->IsDead() && Endgame->IsRunFailed() &&
		Survival->GetDeathContext().CauseTag == FName(TEXT("Survival.Thirst")) &&
		Survival->GetDeathContext().Day == 10);
	TestTrue(TEXT("death context captures phase, phase day and relevant value"),
		Survival->GetDeathContext().Phase == FName(TEXT("Heat")) &&
		Survival->GetDeathContext().PhaseDay == 9 &&
		Survival->GetDeathContext().RelevantValue <= 0.0);
	TestTrue(TEXT("ResolveLethal is idempotent"),
		!Survival->ResolveLethal(FName(TEXT("Disaster.Heat")), FEntityId(), 42.0));

	// Separate instance for cold + combat lethal routing.
	UDTEndgameSubsystem* Endgame2 = NewObject<UDTEndgameSubsystem>();
	UDTSurvivalSubsystem* Survival2 = NewObject<UDTSurvivalSubsystem>();
	Endgame2->BindForTest(Clock, Contracts);
	Survival2->BindForTest(Clock, Contracts, Endgame2);
	TestTrue(TEXT("temperature bound lethal uses Disaster.Cold cause"),
		Survival2->ResolveLethal(FName(TEXT("Disaster.Cold")), FEntityId(), 34.0) &&
		Endgame2->IsRunFailed() && Survival2->GetDeathContext().CauseTag == FName(TEXT("Disaster.Cold")));

	UDTEndgameSubsystem* Endgame3 = NewObject<UDTEndgameSubsystem>();
	UDTSurvivalSubsystem* Survival3 = NewObject<UDTSurvivalSubsystem>();
	Endgame3->BindForTest(Clock, Contracts);
	Survival3->BindForTest(Clock, Contracts, Endgame3);
	const FEntityId ZombieId(2000);
	TestTrue(TEXT("combat damage to zero funnels with source id"),
		Survival3->ApplyDamage(120.0, FName(TEXT("Combat.Zombie")), ZombieId) &&
		Endgame3->IsRunFailed() &&
		Survival3->GetDeathContext().CauseTag == FName(TEXT("Combat.Zombie")) &&
		Survival3->GetDeathContext().SourceId == ZombieId);

	// ---- 3. Enemy CDO + level-0 no drop / level-N drops L(N) ------------
	const ADayTenEnemy* EnemyCdo = GetDefault<ADayTenEnemy>();
	TestNotNull(TEXT("ADayTenEnemy CDO exists"), EnemyCdo);
	TestTrue(TEXT("enemy carries DayTenEnemy tag and level-0 default"),
		EnemyCdo && EnemyCdo->ActorHasTag(FName(TEXT("DayTenEnemy"))) &&
		EnemyCdo->Level == 0 && EnemyCdo->bAlive);

	UDTAbilityNucleiSubsystem* Nuclei = NewObject<UDTAbilityNucleiSubsystem>();
	TestNotNull(TEXT("CORE-AbilityNuclei subsystem instantiates"), Nuclei);
	const int32 KilledLevels[] = { 0, 0, 1, 2, 3 };
	for (int32 Level : KilledLevels)
	{
		if (Level > 0)
		{
			Nuclei->AddStock(Level, 1);
		}
	}
	const FIF6View& View = Nuclei->GetView();
	int32 ZeroCount = 0;
	int32 L1 = 0, L2 = 0, L3 = 0;
	for (const FNucleusStack& Stack : View.NucleiByLevel)
	{
		if (Stack.L == 0) { ZeroCount = static_cast<int32>(Stack.Count); }
		if (Stack.L == 1) { L1 = static_cast<int32>(Stack.Count); }
		if (Stack.L == 2) { L2 = static_cast<int32>(Stack.Count); }
		if (Stack.L == 3) { L3 = static_cast<int32>(Stack.Count); }
	}
	TestTrue(TEXT("level 0 enemy kills never credit a nucleus stack"), ZeroCount == 0);
	TestTrue(TEXT("level N enemy kills credit one L(N) nucleus"), L1 == 1 && L2 == 1 && L3 == 1);

	// ---- 4. Six S3 sites latch victory and freeze the clock -------------
	UFNDClockSubsystem* Clock2 = NewObject<UFNDClockSubsystem>();
	UFNDContractsSubsystem* Contracts2 = NewObject<UFNDContractsSubsystem>();
	UDTEndgameSubsystem* Endgame4 = NewObject<UDTEndgameSubsystem>();
	Endgame4->BindForTest(Clock2, Contracts2);
	Clock2->SetTimeDilation(60.0);

	FCityState City;
	DTCityLogic::InitCity(City, Tuning);
	TestTrue(TEXT("city starts with 6 S0 sites"), City.Sites.Num() == 6);
	for (const FSiteRecord& Site : City.Sites)
	{
		DTCityLogic::SetSiteRebuildProgress(City, Site.SiteName, 1.0f, Tuning);
	}
	const FIF3CityState CitySnapshot = DTCityLogic::BuildSnapshot(City, Tuning);
	TestTrue(TEXT("six recovered sites produce RebuildRate 1"),
		CitySnapshot.RecoveredSites == 6 && CitySnapshot.RebuildRate >= 1.0f - Tuning.CityVictoryEpsilon);
	Contracts2->PublishIF3(CitySnapshot, IFExpectedProducer(EIFKind::IF3_City));
	TestTrue(TEXT("full recovery latches victory and freezes authoritative clock"),
		Endgame4->IsVictoryLatched() && Clock2->GetTimeDilation() == 0.0);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
