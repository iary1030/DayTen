#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "../Core/Endings/DTEndingsLogic.h"
#include "../Core/Survival/DTSurvivalTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenEndingsPriorityChainTest,
	TEXT("DayTen.Endings.PriorityChain"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	FDeathContext Ctx(const TCHAR* Cause, const TCHAR* Phase, int32 Day)
	{
		FDeathContext Death;
		Death.CauseTag = FName(Cause);
		Death.Phase = FName(Phase);
		Death.Day = Day;
		Death.PhaseDay = Day;
		Death.Tick = static_cast<uint64>(Day) * 216000ULL;
		return Death;
	}
}

bool FDayTenEndingsPriorityChainTest::RunTest(const FString& Parameters)
{
	using namespace DTEndingsLogic;

	// ---- 1. Verbatim 15-entry text table + compliance -------------------
	TestTrue(TEXT("ending library has E00..E14 (15 entries)"),
		EndingCount() == 15 && AllEndings().Num() == 15);
	bool bTableValid = IsValidEndingId(TEXT("E00")) &&
		!IsValidEndingId(TEXT("E99")) && TextForEnding(TEXT("E99")).IsEmpty();
	// Build forbidden tokens from code points so the test source itself stays clean.
	const TArray<FString> Forbidden = {
		FString::Chr(0x660E) + FString::Chr(0x6606),
		FString::Chr(0x6EC7) + FString::Chr(0x6C60),
		FString::Chr(0x4E91) + FString::Chr(0x5357),
		FString::Chr(0x7FE0) + FString::Chr(0x6E56)
	};
	for (const FEndingDef& Def : AllEndings())
	{
		if (Def.Text.IsEmpty() || Def.Title.IsEmpty() ||
			Def.Text != TextForEnding(Def.Id) || Def.Text.Contains(TEXT("#")))
		{
			bTableValid = false;
		}
		for (const FString& Term : Forbidden)
		{
			if (Def.Text.Contains(Term)) { bTableValid = false; }
		}
	}
	TestTrue(TEXT("all 15 texts are non-empty, verbatim and compliance-clean"), bTableValid);
	TestTrue(TEXT("E12/E13/E14 D45/D46 texts present"),
		TextForEnding(TEXT("E12")).Contains(TEXT("第 3 天，你渴死了")) &&
		TextForEnding(TEXT("E13")).Contains(TEXT("第 0 天，你把半个超市塞进了背包")) &&
		TextForEnding(TEXT("E14")).Contains(TEXT("你饿死了")));

	// ---- 2. Tier 1: exclusive (cause + phase + specific day segment) ----
	struct FCase { const TCHAR* Cause; const TCHAR* Phase; int32 Day; int32 Level; int32 Wave; const TCHAR* Id; EPriorityTier Tier; };
	const FCase Exclusive[] = {
		{ TEXT("Disaster.Heat"), TEXT("Heat"), 5, -1, 0, TEXT("E01"), EPriorityTier::Exclusive },
		{ TEXT("Disaster.Flood"), TEXT("Flood"), 15, -1, 0, TEXT("E02"), EPriorityTier::Exclusive },
		{ TEXT("Disaster.Cold"), TEXT("Ice"), 28, -1, 0, TEXT("E03"), EPriorityTier::Exclusive },
		{ TEXT("Combat.Zombie"), TEXT("PostDay35"), 35, -1, 0, TEXT("E04"), EPriorityTier::Exclusive },
		{ TEXT("Combat.Zombie"), TEXT("PostDay35"), 60, 5, 0, TEXT("E06"), EPriorityTier::Exclusive },
		{ TEXT("Horde.Group"), TEXT("HordeNight"), 45, -1, 3, TEXT("E10"), EPriorityTier::Exclusive },
		{ TEXT("Combat.MutantAnimal"), TEXT("PostDay35"), 40, 4, 0, TEXT("E11"), EPriorityTier::Exclusive },
		{ TEXT("Survival.Thirst"), TEXT("Heat"), 3, -1, 0, TEXT("E12"), EPriorityTier::Exclusive },
		{ TEXT("Survival.OverloadDay0"), TEXT("Day0"), 0, -1, 0, TEXT("E13"), EPriorityTier::Exclusive }
	};
	for (const FCase& C : Exclusive)
	{
		const FEndingResolution Res = ResolveEnding(Ctx(C.Cause, C.Phase, C.Day), C.Level, C.Wave);
		TestTrue(*FString::Printf(TEXT("tier1 exclusive -> %s"), C.Id),
			Res.EndId == C.Id && Res.Tier == C.Tier && Res.Text == TextForEnding(C.Id));
	}

	// ---- 3. Tier 2: cause + phase ---------------------------------------
	const FCase CausePhase[] = {
		{ TEXT("Combat.Zombie"), TEXT("PostDay35"), 40, 0, 0, TEXT("E05"), EPriorityTier::CauseAndPhase },
		{ TEXT("Combat.MutantAnimal"), TEXT("PostDay35"), 40, -1, 0, TEXT("E07"), EPriorityTier::CauseAndPhase },
		{ TEXT("Combat.MutantInsect"), TEXT("PostDay35"), 40, -1, 0, TEXT("E08"), EPriorityTier::CauseAndPhase },
		{ TEXT("Horde.Group"), TEXT("HordeNight"), 45, -1, 1, TEXT("E10"), EPriorityTier::CauseAndPhase }
	};
	for (const FCase& C : CausePhase)
	{
		const FEndingResolution Res = ResolveEnding(Ctx(C.Cause, C.Phase, C.Day), C.Level, C.Wave);
		TestTrue(*FString::Printf(TEXT("tier2 cause+phase -> %s"), C.Id),
			Res.EndId == C.Id && Res.Tier == C.Tier);
	}

	// ---- 4. Tier 3: cause only ------------------------------------------
	const FCase CauseOnly[] = {
		{ TEXT("Combat.Npc"), TEXT("Respite2"), 20, -1, 0, TEXT("E09"), EPriorityTier::CauseOnly },
		{ TEXT("Survival.Hunger"), TEXT("Flood"), 18, -1, 0, TEXT("E14"), EPriorityTier::CauseOnly },
		{ TEXT("Survival.Thirst"), TEXT("Ice"), 30, -1, 0, TEXT("E12"), EPriorityTier::CauseOnly },
		{ TEXT("Combat.Zombie"), TEXT("Respite1"), 12, 0, 0, TEXT("E05"), EPriorityTier::CauseOnly },
		{ TEXT("Combat.Zombie"), TEXT("Respite1"), 12, 5, 0, TEXT("E06"), EPriorityTier::CauseOnly },
		{ TEXT("Combat.MutantAnimal"), TEXT("Respite2"), 24, -1, 0, TEXT("E07"), EPriorityTier::CauseOnly },
		{ TEXT("Combat.MutantInsect"), TEXT("Respite2"), 24, -1, 0, TEXT("E08"), EPriorityTier::CauseOnly }
	};
	for (const FCase& C : CauseOnly)
	{
		const FEndingResolution Res = ResolveEnding(Ctx(C.Cause, C.Phase, C.Day), C.Level, C.Wave);
		TestTrue(*FString::Printf(TEXT("tier3 cause-only -> %s"), C.Id),
			Res.EndId == C.Id && Res.Tier == C.Tier);
	}

	// ---- 5. Tier 4: phase fallback, Tier 5: E00 default -----------------
	const FCase PhaseFallback[] = {
		{ TEXT("Unknown"), TEXT("Heat"), 5, -1, 0, TEXT("E01"), EPriorityTier::PhaseFallback },
		{ TEXT("Unknown"), TEXT("Flood"), 15, -1, 0, TEXT("E02"), EPriorityTier::PhaseFallback },
		{ TEXT("Unknown"), TEXT("Ice"), 28, -1, 0, TEXT("E03"), EPriorityTier::PhaseFallback },
		{ TEXT("Unknown"), TEXT("PostDay35"), 50, -1, 0, TEXT("E04"), EPriorityTier::PhaseFallback },
		{ TEXT("Unknown"), TEXT("Day0"), 0, -1, 0, TEXT("E13"), EPriorityTier::PhaseFallback }
	};
	for (const FCase& C : PhaseFallback)
	{
		const FEndingResolution Res = ResolveEnding(Ctx(C.Cause, C.Phase, C.Day));
		TestTrue(*FString::Printf(TEXT("tier4 phase-fallback -> %s"), C.Id),
			Res.EndId == C.Id && Res.Tier == C.Tier);
	}
	const FEndingResolution Default = ResolveEnding(Ctx(TEXT("Unknown"), TEXT("Respite2"), 24));
	TestTrue(TEXT("tier5 universal fallback is E00"),
		Default.EndId == TEXT("E00") && Default.Tier == EPriorityTier::Default &&
		Default.Text == TextForEnding(TEXT("E00")));

	// Every ending E00..E14 is reachable through the priority chain.
	TSet<FString> Seen;
	const FCase AllCases[] = {
		Exclusive[0], Exclusive[1], Exclusive[2], Exclusive[3], Exclusive[4],
		CausePhase[0], CausePhase[1], CausePhase[2], CauseOnly[0], CausePhase[3],
		FCase{ TEXT("Unknown"), TEXT("Respite2"), 24, -1, 0,
			TEXT("E00"), EPriorityTier::Default },
		CauseOnly[1], Exclusive[7], Exclusive[8], Exclusive[6]
	};
	for (const FCase& C : AllCases)
	{
		Seen.Add(ResolveEnding(Ctx(C.Cause, C.Phase, C.Day), C.Level, C.Wave).EndId);
	}
	TestTrue(TEXT("all 15 endings are reachable"), Seen.Num() == 15);

	const TArray<FString> Codex = { TEXT("E12"), TEXT("E03"), TEXT("E12"), TEXT("E99") };
	TestTrue(TEXT("ASCII codex line deduplicates and reports count"),
		BuildAsciiCodexLine(Codex) == TEXT("CODEX 2/15 E03 E12"));

	return true;
}

#endif // WITH_AUTOMATION_WORKER
