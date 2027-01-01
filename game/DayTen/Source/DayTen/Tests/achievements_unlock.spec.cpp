#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Achievements/DTAchievementsLogic.h"
#include "../Core/Endings/DTEndingsLogic.h"
#include "../Core/MetaPersistence/DTMetaPersistenceTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenAchievementsUnlockTest,
	TEXT("DayTen.Meta.AchievementsUnlockAndIdempotency"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenAchievementsUnlockTest::RunTest(const FString& Parameters)
{
	using namespace DTAchievementsLogic;
	TestTrue(TEXT("achievement ending total matches endings library"),
		EndingTotal == DTEndingsLogic::EndingCount() && DTEndingsLogic::EndingCount() == 15);

	// ---- 1. 36-definition table, 6 categories, hint policy ratio --------
	const TArray<FAchievementDef>& Table = AllAchievements();
	TestTrue(TEXT("achievement library has 6x6 = 36 entries"),
		Count() == 36 && Table.Num() == 36);
	bool bCatsOk = true;
	for (int32 Index = 0; Index < CategoryCount; ++Index)
	{
		bCatsOk &= CountForCategory(static_cast<ECategory>(Index)) == 6;
	}
	TSet<FString> Ids;
	const TArray<FString> Forbidden = {
		FString::Chr(0x660E) + FString::Chr(0x6606),
		FString::Chr(0x6EC7) + FString::Chr(0x6C60),
		FString::Chr(0x4E91) + FString::Chr(0x5357)
	};
	bool bTextOk = true;
	for (const FAchievementDef& Def : Table)
	{
		Ids.Add(Def.Id);
		if (Def.Id.IsEmpty() || Def.Title.IsEmpty() || Def.Snark.IsEmpty() ||
			Def.Condition.IsEmpty() || Def.Condition.Contains(TEXT("#")) ||
			Def.Title.Contains(TEXT("#")) || Def.Snark.Contains(TEXT("#")))
		{
			bTextOk = false;
		}
		for (const FString& Term : Forbidden)
		{
			if (Def.Snark.Contains(Term) || Def.Title.Contains(Term)) { bTextOk = false; }
		}
	}
	TestTrue(TEXT("each category has exactly 6 unique achievements"),
		bCatsOk && Ids.Num() == 36 && DefForId(TEXT("ACH_E04")) != nullptr);
	TestTrue(TEXT("all titles/conditions/snark are present and compliance-clean"), bTextOk);

	int32 Explicit = 0, Vague = 0, Hidden = 0;
	HintPolicyCounts(Explicit, Vague, Hidden);
	TestTrue(TEXT("hint policy split is 22 explicit / 9 vague / 5 hidden"),
		Explicit == 22 && Vague == 9 && Hidden == 5 &&
		FString(HintPolicyName(EAchievementHintPolicy::Explicit)) == TEXT("EXPLICIT") &&
		FString(HintPolicyName(EAchievementHintPolicy::Vague)) == TEXT("VAGUE") &&
		FString(HintPolicyName(EAchievementHintPolicy::Hidden)) == TEXT("HIDDEN"));

	const FMetaSlot EmptyMeta;
	TestTrue(TEXT("hidden/vague locks hide condition or title without revealing spoilers"),
		FormatPanelLine(*DefForId(TEXT("ACH_E04")), EmptyMeta).Contains(TEXT("???")) &&
		!FormatPanelLine(*DefForId(TEXT("ACH_E04")), EmptyMeta).Contains(TEXT("15 个结局")) &&
		FormatPanelLine(*DefForId(TEXT("ACH_E05")), EmptyMeta).Contains(TEXT("???")) &&
		FormatPanelLine(*DefForId(TEXT("ACH_A02")), EmptyMeta).Contains(TEXT("35")));
	TestTrue(TEXT("ASCII panel line reports unlocked and ending counts"),
		BuildAsciiPanelLine(EmptyMeta) == TEXT("ACHIEVEMENTS 0/36 | ENDINGS 0/15 | RUNS 0 | DAYS 0"));

	// ---- 2. Counters + single-run / cumulative settlement ---------------
	FMetaSlot Meta;
	FRunSlot Run;
	Run.Day = 36;
	Run.DeathContext.CauseTag = FName(TEXT("Combat.Zombie"));
	Run.DeathContext.SourceEnemyLevel = 5;
	Run.Stats = FRunStats{ 12, 3, 2 };
	ApplyRunStatsToCounters(Meta.Counters, Run.Stats, false);
	TestTrue(TEXT("run stats update cumulative counters exactly once"),
		Meta.Counters.TotalKills == 12 && Meta.Counters.TotalCollectedDays == 2 &&
		Meta.Counters.TotalDeaths == 1 && Meta.Counters.TotalVictories == 0);

	const TArray<FMetaAchievementRecord> First = EvaluateAchievements(Meta, Run, 1000);
	auto ContainsId = [](const TArray<FMetaAchievementRecord>& Records, const TCHAR* Id)
	{
		for (const FMetaAchievementRecord& R : Records)
		{
			if (R.AchId == Id) { return true; }
		}
		return false;
	};
	TestTrue(TEXT("single-run survival/kill/building achievements unlock"),
		ContainsId(First, TEXT("ACH_A01")) && ContainsId(First, TEXT("ACH_A02")) &&
		ContainsId(First, TEXT("ACH_A06")) && ContainsId(First, TEXT("ACH_B01")) &&
		ContainsId(First, TEXT("ACH_B05")) && ContainsId(First, TEXT("ACH_C01")) &&
		ContainsId(First, TEXT("ACH_C02")) && ContainsId(First, TEXT("ACH_F01")));
	TestTrue(TEXT("far-tier achievements do not unlock prematurely"),
		!ContainsId(First, TEXT("ACH_A03")) && !ContainsId(First, TEXT("ACH_A04")) &&
		!ContainsId(First, TEXT("ACH_E04")));

	for (const FMetaAchievementRecord& Rec : First)
	{
		Meta.Achievements.Add(Rec);
	}
	const TArray<FMetaAchievementRecord> Second = EvaluateAchievements(Meta, Run, 2000);
	TestTrue(TEXT("unlock is idempotent (no duplicate records)"), Second.IsEmpty());

	// ---- 3. Ending collector linkage E-category ------------------------
	FMetaSlot EndingsMeta;
	for (int32 Index = 0; Index <= 14; ++Index)
	{
		EndingsMeta.EndingsSeen.AddUnique(FString::Printf(TEXT("E%02d"), Index));
	}
	EndingsMeta.TotalSurvivedDays = 100;
	EndingsMeta.TotalRuns = 1;
	const TArray<FMetaAchievementRecord> EndingUnlocks =
		EvaluateAchievements(EndingsMeta, FRunSlot(), 3000);
	TestTrue(TEXT("all 15 endings unlock the ending collector and E-series"),
		ContainsId(EndingUnlocks, TEXT("ACH_E01")) &&
		ContainsId(EndingUnlocks, TEXT("ACH_E02")) &&
		ContainsId(EndingUnlocks, TEXT("ACH_E03")) &&
		ContainsId(EndingUnlocks, TEXT("ACH_E04")) &&
		ContainsId(EndingUnlocks, TEXT("ACH_A04")) &&
		ContainsId(EndingUnlocks, TEXT("ACH_D01")));
	FMetaSlot FourteenMeta = EndingsMeta;
	FourteenMeta.EndingsSeen.Remove(TEXT("E14"));
	TestTrue(TEXT("14 of 15 endings do not unlock the collector"),
		!ContainsId(EvaluateAchievements(FourteenMeta, FRunSlot(), 3000), TEXT("ACH_E04")));

	return true;
}

#endif // WITH_AUTOMATION_WORKER
