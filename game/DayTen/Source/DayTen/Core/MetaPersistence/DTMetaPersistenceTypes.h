#pragma once

#include "CoreMinimal.h"
#include "../Survival/DTSurvivalTypes.h"

/**
 * Local Meta/Run persistence (docs/architecture/01 section 2). Pure C++ types,
 * no UObject/World and no IF field: meta is cross-run and read-only to gameplay,
 * RunSlot holds a single run's deathContext and statistics.
 */
namespace DTMetaPersistenceConstants
{
	constexpr int32 CurrentSchemaVersion = 1;
	constexpr int32 MaxRetainedRunSlots = 3;
	constexpr int32 MaxRetainedRunSlotsUpper = 5;
	const TCHAR* const MetaSlotAFile = TEXT("MetaSlot_A.json");
	const TCHAR* const MetaSlotBFile = TEXT("MetaSlot_B.json");
	const TCHAR* const RunSlotPrefix = TEXT("RunSlot_");
	const TCHAR* const RunSlotSuffix = TEXT(".json");
}

struct FEndingCodexEntry
{
	FString EndId;
	FString CauseTag;
	FString Phase;
	int32 Day = 0;
	int64 UnlockedAtEpoch = 0;
};

/** Reserved placeholder; achievement unlock logic is Story 5.5. */
struct FMetaAchievementRecord
{
	FString AchId;
	int64 UnlockedAtEpoch = 0;
	float Progress = 0.0f;
};

struct FMetaCounters
{
	int32 TotalKills = 0;
	int32 TotalDeaths = 0;
	int32 TotalVictories = 0;
	int32 TotalCollectedDays = 0;
	int32 TotalInsectKills = 0;
};

struct FMetaSlot
{
	int32 Version = DTMetaPersistenceConstants::CurrentSchemaVersion;
	int32 WriteSeq = 0;
	int32 TotalRuns = 0;
	int32 TotalSurvivedDays = 0;
	TArray<FString> EndingsSeen;
	TArray<FEndingCodexEntry> CodexUnlocked;
	TArray<FMetaAchievementRecord> Achievements; // reserved, no unlock logic yet
	FMetaCounters Counters;

	/** Unknown JSON keys are retained verbatim for forward-compatible write-back. */
	TMap<FString, FString> UnknownFields;
};

struct FRunStats
{
	int32 Kills = 0;
	int32 SitesRecovered = 0;
	int32 SuppliesConsumed = 0;
};

struct FRunSlot
{
	int32 Version = DTMetaPersistenceConstants::CurrentSchemaVersion;
	FString RunId;
	int32 Day = 0;
	uint64 Tick = 0;
	FDeathContext DeathContext;
	FRunStats Stats;
};

enum class EMetaRecoverySource : uint8
{
	CleanPrimary,
	BackupSlot,
	AlternateSlot,
	ResetEmpty,
	NewerVersionReadOnly
};

struct FMetaLoadResult
{
	FMetaSlot Meta;
	EMetaRecoverySource Source = EMetaRecoverySource::ResetEmpty;
	TArray<FString> Events;
	bool bReadOnlyNewerVersion = false;
	bool bWriteBlocked = false;
	bool bFieldsDefaulted = false;
};

/** Platform-neutral file IO seam so A/B atomicity and corruption are testable. */
class IDTMetaFileIO
{
public:
	virtual ~IDTMetaFileIO() = default;
	virtual bool FileExists(const FString& Path) const = 0;
	virtual bool ReadFile(const FString& Path, FString& OutText) const = 0;
	virtual bool WriteFileAtomic(const FString& Path, const FString& Text) = 0;
	virtual bool DeleteFile(const FString& Path) = 0;
	virtual TArray<FString> ListFiles(const FString& Directory, const FString& Pattern) const = 0;
};
