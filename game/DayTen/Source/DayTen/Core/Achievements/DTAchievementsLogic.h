#pragma once

#include "CoreMinimal.h"
#include "../MetaPersistence/DTMetaPersistenceTypes.h"
#include "../Endings/DTEndingsLogic.h"

/**
 * SYS-11 achievements (design/gdd/09-achievement-system.md). Pure meta logic:
 * 6 categories x 6 = 36 definitions, three hint policies, event + end-of-run
 * settlement, idempotent unlock. No IF is produced; no gameplay value, buff or
 * difficulty parameter is ever written by this module.
 */
namespace DTAchievementsLogic
{
	enum class ECategory : uint8
	{
		Survival,
		Kills,
		Building,
		NpcRelations,
		Deaths,
		Collection
	};

	enum class EAchievementHintPolicy : uint8
	{
		Explicit,
		Vague,
		Hidden
	};

	struct FAchievementDef
	{
		FString Id;
		ECategory Category = ECategory::Survival;
		EAchievementHintPolicy HintPolicy = EAchievementHintPolicy::Explicit;
		FString Title;
		FString Condition;
		FString Snark;
	};

	constexpr int32 AchievementTotal = 36;
	constexpr int32 CategoryCount = 6;
	constexpr int32 EndingTotal = 15;

	const TArray<FAchievementDef>& AllAchievements();
	int32 Count();
	int32 CountForCategory(ECategory Category);
	const FAchievementDef* DefForId(const FString& Id);
	const TCHAR* CategoryCode(ECategory Category);
	const TCHAR* CategoryName(ECategory Category);
	const TCHAR* HintPolicyName(EAchievementHintPolicy Policy);
	void HintPolicyCounts(int32& OutExplicit, int32& OutVague, int32& OutHidden);
	bool IsUnlocked(const FMetaSlot& Meta, const FString& Id);

	/** Idempotent cumulative counter update from one ended run (death or victory). */
	void ApplyRunStatsToCounters(FMetaCounters& Counters, const FRunStats& Stats, bool bVictory);

	/**
	 * Pure settlement: returns only newly unlocked records for conditions met by
	 * the already-updated Meta (totals/counters/endingsSeen) and this RunSlot.
	 */
	TArray<FMetaAchievementRecord> EvaluateAchievements(
		const FMetaSlot& Meta, const FRunSlot& Run, int64 NowEpoch);

	/** Read-only panel formatting; honours Explicit/Vague/Hidden for locked entries. */
	FString FormatPanelLine(const FAchievementDef& Def, const FMetaSlot& Meta,
		int32 InEndingTotal = EndingTotal);
	FString BuildAsciiPanelLine(const FMetaSlot& Meta);
}
