#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Endgame/DTEndgameSubsystem.h"
#include "../Core/Endings/DTEndingsLogic.h"
#include "../Core/MetaPersistence/DTMetaPersistenceLogic.h"
#include "../Core/Survival/DTSurvivalSubsystem.h"
#include "../FND/Clock/FNDClockSubsystem.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenCombatEnemyLevelContextTest,
	TEXT("DayTen.Endings.CombatEnemyLevelContext"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	FDeathContext MakeDeath(const TCHAR* Cause, const TCHAR* Phase, int32 Day, int32 Level)
	{
		FDeathContext Death;
		Death.CauseTag = FName(Cause);
		Death.Phase = FName(Phase);
		Death.Day = Day;
		Death.PhaseDay = Day;
		Death.Tick = static_cast<uint64>(Day) * 216000ULL;
		Death.SourceEnemyLevel = Level;
		return Death;
	}
}

bool FDayTenCombatEnemyLevelContextTest::RunTest(const FString& Parameters)
{
	// ---- 1. Default context + ResolveLethal funnel propagation ----------
	TestTrue(TEXT("FDeathContext defaults source enemy level to -1"),
		FDeathContext().SourceEnemyLevel == -1);

	UFNDClockSubsystem* Clock = NewObject<UFNDClockSubsystem>();
	UFNDContractsSubsystem* Contracts = NewObject<UFNDContractsSubsystem>();
	UDTEndgameSubsystem* Endgame = NewObject<UDTEndgameSubsystem>();
	UDTSurvivalSubsystem* Survival = NewObject<UDTSurvivalSubsystem>();
	Endgame->BindForTest(Clock, Contracts);
	Survival->BindForTest(Clock, Contracts, Endgame);

	const FEntityId SourceId(2000);
	TestTrue(TEXT("ResolveLethal captures optional enemy level and routes R-3"),
		Survival->ResolveLethal(FName(TEXT("Combat.Zombie")), SourceId, 0.0, 5) &&
		Endgame->IsRunFailed() &&
		Survival->GetDeathContext().SourceEnemyLevel == 5 &&
		Survival->GetDeathContext().SourceId == SourceId);

	UDTEndgameSubsystem* Endgame2 = NewObject<UDTEndgameSubsystem>();
	UDTSurvivalSubsystem* Survival2 = NewObject<UDTSurvivalSubsystem>();
	Endgame2->BindForTest(Clock, Contracts);
	Survival2->BindForTest(Clock, Contracts, Endgame2);
	TestTrue(TEXT("existing callers without a level stay at -1"),
		Survival2->ApplyDamage(120.0, FName(TEXT("Combat.Zombie")), SourceId) &&
		Survival2->GetDeathContext().SourceEnemyLevel == -1);

	// ---- 2. RunSlot JSON roundtrip + legacy save compatibility ----------
	FRunSlot Run;
	Run.RunId = TEXT("R_LEVEL_TEST");
	Run.Day = 60;
	Run.DeathContext = Survival->GetDeathContext();
	const FString Sealed = DTMetaPersistenceLogic::SealWithCrc(
		DTMetaPersistenceLogic::EncodeRunBody(Run));
	FRunSlot Decoded;
	TestTrue(TEXT("RunSlot JSON roundtrips sourceEnemyLevel"),
		DTMetaPersistenceLogic::DecodeRun(Sealed, Decoded) &&
		Decoded.DeathContext.SourceEnemyLevel == 5 &&
		Decoded.DeathContext.CauseTag == FName(TEXT("Combat.Zombie")));

	const FString LegacyBody =
		TEXT("{\"version\":1,\"runId\":\"R_LEGACY\",\"day\":35,\"tick\":0,")
		TEXT("\"death\":{\"causeTag\":\"Combat.Zombie\",\"day\":35,\"phase\":\"PostDay35\",")
		TEXT("\"phaseDay\":0,\"relevantValue\":0,\"sourceId\":0,\"tick\":0},")
		TEXT("\"stats\":{\"kills\":0,\"sitesRecovered\":0,\"suppliesConsumed\":0}}");
	FRunSlot Legacy;
	TestTrue(TEXT("legacy RunSlot without sourceEnemyLevel defaults to -1"),
		DTMetaPersistenceLogic::DecodeRun(
			DTMetaPersistenceLogic::SealWithCrc(LegacyBody), Legacy) &&
		Legacy.DeathContext.SourceEnemyLevel == -1);

	// ---- 3. E05 / E06 / E11 become reachable in the priority chain -----
	const FDeathContext ZeroZombie = MakeDeath(
		TEXT("Combat.Zombie"), TEXT("PostDay35"), 40, 0);
	const FDeathContext HighZombie = MakeDeath(
		TEXT("Combat.Zombie"), TEXT("PostDay35"), 60, 5);
	const FDeathContext HighMutant = MakeDeath(
		TEXT("Combat.MutantAnimal"), TEXT("PostDay35"), 40, 4);
	const FDeathContext UnknownLevel = MakeDeath(
		TEXT("Combat.Zombie"), TEXT("PostDay35"), 40, -1);

	TestTrue(TEXT("E05 triggers for level-0 zombie in the apocalypse"),
		DTEndingsLogic::ResolveEnding(
			ZeroZombie, ZeroZombie.SourceEnemyLevel).EndId == TEXT("E05"));
	TestTrue(TEXT("E06 triggers for high-level zombie after day 55"),
		DTEndingsLogic::ResolveEnding(
			HighZombie, HighZombie.SourceEnemyLevel).EndId == TEXT("E06"));
	TestTrue(TEXT("E11 triggers for high-level combat source"),
		DTEndingsLogic::ResolveEnding(
			HighMutant, HighMutant.SourceEnemyLevel).EndId == TEXT("E11"));
	TestTrue(TEXT("unknown enemy level never misroutes to E05/E06"),
		DTEndingsLogic::ResolveEnding(
			UnknownLevel, UnknownLevel.SourceEnemyLevel).EndId == TEXT("E04"));

	return true;
}

#endif // WITH_AUTOMATION_WORKER
