#include "DTMetaPersistenceSubsystem.h"

#include "HAL/FileManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "../../DayTen.h"

bool UDTMetaPersistenceSubsystem::FPhysicalMetaFileIO::FileExists(const FString& Path) const
{
	return IFileManager::Get().FileExists(*Path);
}

bool UDTMetaPersistenceSubsystem::FPhysicalMetaFileIO::ReadFile(
	const FString& Path, FString& OutText) const
{
	return FFileHelper::LoadFileToString(OutText, *Path);
}

bool UDTMetaPersistenceSubsystem::FPhysicalMetaFileIO::WriteFileAtomic(
	const FString& Path, const FString& Text)
{
	// Temp file -> flush (close) -> platform atomic replace. The previous A/B
	// slot is never overwritten in place, so a crash mid-write leaves a valid backup.
	const FString TempPath = Path + TEXT(".tmp");
	if (!FFileHelper::SaveStringToFile(Text, *TempPath,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
		&IFileManager::Get(), FILEWRITE_None))
	{
		return false;
	}
	return IFileManager::Get().Move(*Path, *TempPath, true, true);
}

bool UDTMetaPersistenceSubsystem::FPhysicalMetaFileIO::DeleteFile(const FString& Path)
{
	return IFileManager::Get().Delete(*Path, false, true);
}

TArray<FString> UDTMetaPersistenceSubsystem::FPhysicalMetaFileIO::ListFiles(
	const FString& Directory, const FString& Pattern) const
{
	TArray<FString> BareNames;
	IFileManager::Get().FindFiles(BareNames, *(Directory / Pattern), true, false);
	TArray<FString> FullPaths;
	for (const FString& Name : BareNames)
	{
		FullPaths.Add(FPaths::Combine(Directory, Name));
	}
	return FullPaths;
}

void UDTMetaPersistenceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	BaseDirectory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("DayTen"));
	IFileManager::Get().MakeDirectory(*BaseDirectory, true);
	Store = MakeUnique<FDTMetaStore>(IO, BaseDirectory);

	FMetaLoadResult Result;
	Store->LoadOrRecover(Result);
	BeginRun();
}

void UDTMetaPersistenceSubsystem::Deinitialize()
{
	if (Store.IsValid() && Store->HasPendingCommit())
	{
		FString Error;
		Store->RetryPendingCommit(Error);
	}
	Store.Reset();
	Super::Deinitialize();
}

FString UDTMetaPersistenceSubsystem::BeginRun()
{
	++RunSequence;
	CurrentRunId = FString::Printf(TEXT("R%s_%06d"),
		*FDateTime::UtcNow().ToString(TEXT("%Y%m%d%H%M%S")), RunSequence);
	UE_LOG(LogDayTen, Display, TEXT("META-Persistence: run started id=%s totalRuns=%d endingsSeen=%d"),
		*CurrentRunId, Store ? Store->GetMeta().TotalRuns : 0,
		Store ? Store->GetMeta().EndingsSeen.Num() : 0);
	return CurrentRunId;
}

bool UDTMetaPersistenceSubsystem::CommitRunEnd(const FDeathContext& DeathContext,
	int32 SurvivedDays, const FRunStats& Stats, bool bVictory,
	const FString& EndingId, FString& OutError)
{
	if (!Store)
	{
		OutError = TEXT("store unavailable");
		return false;
	}
	return Store->CommitRunEnd(CurrentRunId, DeathContext, SurvivedDays, Stats,
		bVictory, EndingId, OutError);
}

bool UDTMetaPersistenceSubsystem::UnlockEnding(const FString& EndingId,
	const FDeathContext& DeathContext, FString& OutError)
{
	if (!Store)
	{
		OutError = TEXT("store unavailable");
		return false;
	}
	return Store->UnlockEnding(EndingId, DeathContext, OutError);
}

bool UDTMetaPersistenceSubsystem::RetryPendingCommit(FString& OutError)
{
	if (!Store)
	{
		OutError = TEXT("store unavailable");
		return false;
	}
	return Store->RetryPendingCommit(OutError);
}
