#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DTMetaPersistenceLogic.h"
#include "DTMetaPersistenceSubsystem.generated.h"

/**
 * Local Meta/Run persistence subsystem (META-Persistence). Owns the A/B
 * double-buffered CRC32-sealed MetaSlot files and limited RunSlot history.
 * Reads/writes no IF and performs no cloud sync.
 */
UCLASS()
class DAYTEN_API UDTMetaPersistenceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FMetaSlot& GetMeta() const { return Store->GetMeta(); }
	const FMetaLoadResult& GetLastLoadResult() const { return Store->GetLastLoadResult(); }
	bool CanRestart() const { return Store->CanRestart(); }
	bool IsWriteBlocked() const { return Store->IsWriteBlocked(); }
	bool HasPendingCommit() const { return Store->HasPendingCommit(); }
	const FString& GetCurrentRunId() const { return CurrentRunId; }
	const FString& GetBaseDirectory() const { return BaseDirectory; }

	/** Called when a new run starts; allocates a fresh RunId without touching meta. */
	FString BeginRun();

	/** Terminal commit (death or victory) with enforced write barrier. */
	bool CommitRunEnd(const FDeathContext& DeathContext, int32 SurvivedDays,
		const FRunStats& Stats, bool bVictory, const FString& EndingId, FString& OutError);

	/** Idempotent codex write; used by the S8 presentation pipeline. */
	bool UnlockEnding(const FString& EndingId, const FDeathContext& DeathContext,
		FString& OutError);

	bool RetryPendingCommit(FString& OutError);

private:
	class FPhysicalMetaFileIO final : public IDTMetaFileIO
	{
	public:
		bool FileExists(const FString& Path) const override;
		bool ReadFile(const FString& Path, FString& OutText) const override;
		bool WriteFileAtomic(const FString& Path, const FString& Text) override;
		bool DeleteFile(const FString& Path) override;
		TArray<FString> ListFiles(const FString& Directory, const FString& Pattern) const override;
	};

	FPhysicalMetaFileIO IO;
	FString BaseDirectory;
	TUniquePtr<FDTMetaStore> Store;
	FString CurrentRunId;
	int32 RunSequence = 0;
};
