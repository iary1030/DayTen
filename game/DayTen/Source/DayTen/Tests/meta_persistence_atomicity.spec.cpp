#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

#include "../Core/MetaPersistence/DTMetaPersistenceLogic.h"
#include "../Core/Survival/DTSurvivalTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenMetaPersistenceAtomicityTest,
	TEXT("DayTen.Meta.PersistenceAtomicity"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	class FInMemoryMetaFileIO final : public IDTMetaFileIO
	{
	public:
		TMap<FString, FString> Files;
		bool bFailWrites = false;
		int32 AtomicWriteCalls = 0;

		bool FileExists(const FString& Path) const override
		{
			return Files.Contains(Path);
		}
		bool ReadFile(const FString& Path, FString& OutText) const override
		{
			const FString* Found = Files.Find(Path);
			if (!Found) { return false; }
			OutText = *Found;
			return true;
		}
		bool WriteFileAtomic(const FString& Path, const FString& Text) override
		{
			++AtomicWriteCalls;
			if (bFailWrites) { return false; }
			Files.Add(Path, Text);
			return true;
		}
		bool DeleteFile(const FString& Path) override
		{
			return Files.Remove(Path) > 0;
		}
		TArray<FString> ListFiles(const FString& Directory, const FString& Pattern) const override
		{
			TArray<FString> Out;
			const int32 Star = Pattern.Find(TEXT("*"));
			const FString Prefix = Star == INDEX_NONE ? Pattern : Pattern.Left(Star);
			const FString Suffix = Star == INDEX_NONE ? TEXT("") : Pattern.Mid(Star + 1);
			for (const TPair<FString, FString>& Pair : Files)
			{
				const FString Name = FPaths::GetCleanFilename(Pair.Key);
				if (Pair.Key.StartsWith(Directory) &&
					Name.StartsWith(Prefix) && Name.EndsWith(Suffix))
				{
					Out.Add(Pair.Key);
				}
			}
			return Out;
		}
	};

	FDeathContext MakeDeath(FName Cause, int32 Day)
	{
		FDeathContext Death;
		Death.CauseTag = Cause;
		Death.Day = Day;
		Death.Phase = FName(TEXT("Heat"));
		Death.PhaseDay = Day;
		Death.RelevantValue = 0.0;
		Death.Tick = static_cast<uint64>(Day) * 216000ULL;
		return Death;
	}

	int32 CountRunSlots(const FInMemoryMetaFileIO& IO)
	{
		int32 Count = 0;
		for (const TPair<FString, FString>& Pair : IO.Files)
		{
			if (FPaths::GetCleanFilename(Pair.Key).StartsWith(
				DTMetaPersistenceConstants::RunSlotPrefix))
			{
				++Count;
			}
		}
		return Count;
	}
}

bool FDayTenMetaPersistenceAtomicityTest::RunTest(const FString& Parameters)
{
	const FString BaseDir = TEXT("Saved/DayTen");
	FInMemoryMetaFileIO IO;
	FDTMetaStore Store(IO, BaseDir);
	FMetaLoadResult Load;
	FString Error;

	TestTrue(TEXT("empty store resets to empty meta"),
		Store.LoadOrRecover(Load) &&
		Load.Source == EMetaRecoverySource::ResetEmpty &&
		Store.GetMeta().TotalRuns == 0 && Store.CanRestart() == false);

	// ---- 1. A/B double-buffer rotation ----------------------------------
	TestTrue(TEXT("first terminal commit succeeds"),
		Store.CommitRunEnd(TEXT("R000001"), MakeDeath(FName(TEXT("Survival.Thirst")), 3),
			3, FRunStats(), false, TEXT("E12"), Error) && Store.CanRestart());
	const FString FirstActive = Store.ActiveMetaPath();
	TestTrue(TEXT("second terminal commit alternates active slot"),
		Store.CommitRunEnd(TEXT("R000002"), MakeDeath(FName(TEXT("Survival.Hunger")), 9),
			9, FRunStats(), false, TEXT("E14"), Error) &&
		Store.ActiveMetaPath() != FirstActive);
	TestTrue(TEXT("both A and B slots exist and are CRC-sealed"),
		IO.Files.Contains(Store.MetaPathA()) && IO.Files.Contains(Store.MetaPathB()) &&
		Store.GetMeta().EndingsSeen.Num() == 2 &&
		Store.GetMeta().CodexUnlocked.Num() == 2);

	// Verify RunSlot round-trip preserves the deathContext triplet.
	FRunSlot Decoded;
	TestTrue(TEXT("RunSlot decodes deathContext and stats"),
		DTMetaPersistenceLogic::DecodeRun(
			IO.Files.FindChecked(Store.RunSlotPath(TEXT("R000002"))), Decoded) &&
		Decoded.DeathContext.CauseTag == FName(TEXT("Survival.Hunger")) &&
		Decoded.DeathContext.Day == 9 && Decoded.Day == 9);

	// ---- 2. CRC32 tamper detection + backup recovery --------------------
	const FString TamperedPath = Store.ActiveMetaPath();
	FString Tampered = IO.Files.FindChecked(TamperedPath);
	Tampered = Tampered.Replace(TEXT("\"totalRuns\":2"), TEXT("\"totalRuns\":999"));
	IO.Files.Add(TamperedPath, Tampered);
	FDTMetaStore Recovered(IO, BaseDir);
	TestTrue(TEXT("CRC32 detects tampering and recovers from backup slot"),
		Recovered.LoadOrRecover(Load) &&
		Load.Source == EMetaRecoverySource::BackupSlot &&
		Recovered.GetMeta().TotalRuns == 1 && Load.Events.Num() > 0);

	// ---- 3. Truncation recovery -----------------------------------------
	IO.Files.Add(TamperedPath, TEXT("{\"version\":1,\"totalRuns\":2"));
	FDTMetaStore TruncStore(IO, BaseDir);
	TestTrue(TEXT("truncated active slot recovers from other valid slot"),
		TruncStore.LoadOrRecover(Load) &&
		Load.Source == EMetaRecoverySource::BackupSlot &&
		TruncStore.GetMeta().TotalRuns == 1);

	// ---- 4. Version out-of-range: read-only, never overwrite ------------
	const FString NewerPath = TruncStore.ActiveMetaPath();
	const FString NewerBody = TEXT("{\"version\":99,\"writeSeq\":7,\"totalRuns\":42}");
	IO.Files.Add(NewerPath, DTMetaPersistenceLogic::SealWithCrc(NewerBody));
	FDTMetaStore NewerStore(IO, BaseDir);
	TestTrue(TEXT("higher schema version opens read-only and blocks writes"),
		NewerStore.LoadOrRecover(Load) &&
		Load.bReadOnlyNewerVersion && Load.bWriteBlocked &&
		Load.Source == EMetaRecoverySource::NewerVersionReadOnly);
	TestTrue(TEXT("read-only newer version is not overwritten"),
		!NewerStore.SaveMeta(FMetaSlot(), Error) &&
		IO.Files.FindChecked(NewerPath).Contains(TEXT("\"version\":99")));

	// ---- 5. Missing-field defaulting + unknown-field preservation ------
	FInMemoryMetaFileIO SparseIO;
	FDTMetaStore SparseStore(SparseIO, BaseDir);
	const FString SparseBody =
		TEXT("{\"version\":1,\"writeSeq\":1,\"futureFlag\":{\"v\":7}}");
	SparseIO.Files.Add(SparseStore.MetaPathA(),
		DTMetaPersistenceLogic::SealWithCrc(SparseBody));
	TestTrue(TEXT("missing fields default and unknown fields are retained"),
		SparseStore.LoadOrRecover(Load) && Load.bFieldsDefaulted &&
		SparseStore.GetMeta().TotalRuns == 0 &&
		SparseStore.GetMeta().UnknownFields.Contains(TEXT("futureFlag")));
	TestTrue(TEXT("unknown fields survive write-back"),
		SparseStore.SaveMeta(SparseStore.GetMeta(), Error));
	bool bPreserved = false;
	for (const TPair<FString, FString>& Pair : SparseIO.Files)
	{
		if (Pair.Value.Contains(TEXT("\"futureFlag\""))) { bPreserved = true; }
	}
	TestTrue(TEXT("unknown field literal present after A/B commit"), bPreserved);

	// ---- 6. RunSlot limit 3 + write barrier retry -----------------------
	FInMemoryMetaFileIO RetainIO;
	FDTMetaStore RetainStore(RetainIO, BaseDir);
	RetainStore.LoadOrRecover(Load);
	for (int32 Index = 1; Index <= 5; ++Index)
	{
		RetainStore.CommitRunEnd(FString::Printf(TEXT("R%06d"), Index),
			MakeDeath(FName(TEXT("Survival.Thirst")), Index), Index,
			FRunStats(), false, TEXT("E12"), Error);
	}
	TestTrue(TEXT("RunSlot retention keeps at most 3 recent runs"),
		CountRunSlots(RetainIO) == DTMetaPersistenceConstants::MaxRetainedRunSlots);

	RetainIO.bFailWrites = true;
	const int32 PrevRuns = RetainStore.GetMeta().TotalRuns;
	TestTrue(TEXT("failed terminal write opens no restart barrier"),
		!RetainStore.CommitRunEnd(TEXT("R000006"), MakeDeath(FName(TEXT("Unknown")), 1),
			1, FRunStats(), false, TEXT("E00"), Error) &&
		!RetainStore.CanRestart() && RetainStore.HasPendingCommit());
	RetainIO.bFailWrites = false;
	TestTrue(TEXT("retry satisfies write barrier and preserves in-memory meta"),
		RetainStore.RetryPendingCommit(Error) && RetainStore.CanRestart() &&
		RetainStore.GetMeta().TotalRuns == PrevRuns + 1);

	TestTrue(TEXT("meta paths contain no real place names"),
		!Store.MetaPathA().Contains(TEXT("Kunming")) &&
		!Store.RunSlotPath(TEXT("R000001")).Contains(TEXT("Yunnan")));

	return true;
}

#endif // WITH_AUTOMATION_WORKER
