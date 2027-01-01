#pragma once

#include "CoreMinimal.h"
#include "../Survival/DTSurvivalTypes.h"

/**
 * SYS-12 multiple endings (design/gdd/10-multiple-endings-system.md).
 * Pure narrative logic: consumes local FDeathContext only, never writes any
 * gameplay value, never produces an IF, and never adds rewards or penalties.
 */
namespace DTEndingsLogic
{
	struct FEndingDef
	{
		FString Id;
		FString Title;
		FString Text;
	};

	/** Priority ladder from GDD section 3.2: exclusive > phase > cause > phase fallback > default. */
	enum class EPriorityTier : uint8
	{
		Exclusive = 1,
		CauseAndPhase = 2,
		CauseOnly = 3,
		PhaseFallback = 4,
		Default = 5
	};

	struct FEndingResolution
	{
		FString EndId;
		EPriorityTier Tier = EPriorityTier::Default;
		FString Text;
	};

	/** E00 + E01..E14 in ascending order; 15 entries total. */
	const TArray<FEndingDef>& AllEndings();
	int32 EndingCount();
	bool IsValidEndingId(const FString& Id);
	FString TextForEnding(const FString& Id);
	FString TitleForEnding(const FString& Id);

	/**
	 * Resolve by the five-level priority chain.
	 * EnemyLevelHint is optional (-1 when unknown); HordeWaveIndex is the 1-based
	 * assault index from IF-1 DayIndex when available.
	 */
	FEndingResolution ResolveEnding(const FDeathContext& Death,
		int32 EnemyLevelHint = -1, int32 HordeWaveIndex = 0);

	/** ASCII-only codex summary line (used as a grayscale/fallback channel). */
	FString BuildAsciiCodexLine(const TArray<FString>& EndingsSeen);
}
