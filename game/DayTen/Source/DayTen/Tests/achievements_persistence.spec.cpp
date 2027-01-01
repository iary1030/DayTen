#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

#include "../Core/Achievements/DTAchievementsLogic.h"
#include "../Core/MetaPersistence/DTMetaPersistenceLogic.h"
#include "../Core/Survival/DTSurvivalTypes.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenAchievementsPersistenceTest,
	TEXT("DayTen.Meta.AchievementsPersistenceRoundtrip"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

namespace
{
	class FTestAchievementFileIO final : public IDTMetaFileIO
	{
	public:
		TMap<FString, FString> Files;

		bool FileExists(const FString& Path) const override { return Files.Contains(Path); }
		bool ReadFile(const FString& Path, FString& OutText) const override
		{
			const FString* Found = Files.Find(Path);
			if (!Found) { return false; }
			OutText = *Found;
			return true;
		}
		bool WriteFileAtomic(const FString& Path, const FString& Text) override
		{
			Files.Add(Path, Text);
			return true;
		}
		bool DeleteFile(const FString& Path) override { return Files.Remove(Path) > 0; }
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

	bool HasAchievement(const FMetaSlot& Meta, const TCHAR* Id)
	{
		return DTAchievementsLogic::IsUnlocked(Meta, Id);
	}
}

bool FDayTenAchievementsPersistenceTest::RunTest(const FString& Parameters)
{
	const FString BaseDir = TEXT("Saved/DayTen");
	FTestAchievementFileIO IO;
	FDTMetaStore Store(IO, BaseDir);
	FMetaLoadResult Load;
	FString Error;
	Store.LoadOrRecover(Load);

	// Fifteen terminal commits cover all endings, cumulative days and counters.
	for (int32 Index = 0; Index < 15; ++Index)
	{
		FDeathContext Death;
		Death.CauseTag = FName(TEXT("Survival.Thirst"));
		Death.Phase = FName(TEXT("Heat"));
		Death.Day = 10;
		Death.SourceEnemyLevel = -1;
		const FString EndingId = FString::Printf(TEXT("E%02d"), Index);
		TestTrue(*FString::Printf(TEXT("commit %s with write barrier"), *EndingId),
			Store.CommitRunEnd(FString::Printf(TEXT("R%06d"), Index + 1), Death,
				10, FRunStats{ 5, 1, 2 }, false, EndingId, Error));
	}

	const FMetaSlot& Meta = Store.GetMeta();
	TestTrue(TEXT("15 endings + collector + cumulative achievements persisted in memory"),
		Meta.EndingsSeen.Num() == 15 &&
		Meta.TotalRuns == 15 && Meta.TotalSurvivedDays == 150 &&
		Meta.Counters.TotalKills == 75 && Meta.Counters.TotalCollectedDays == 30 &&
		HasAchievement(Meta, TEXT("ACH_E04")) &&
		HasAchievement(Meta, TEXT("ACH_A04")) &&
		HasAchievement(Meta, TEXT("ACH_F02")) &&
		Meta.Achievements.Num() >= 12);

	const FString PathA = Store.MetaPathA();
	const FString PathB = Store.MetaPathB();
	TestTrue(TEXT("both A/B slots are CRC sealed and carry achievements"),
		IO.Files.Contains(PathA) && IO.Files.Contains(PathB) &&
		IO.Files[PathA].Contains(TEXT("\"achievements\":[")) &&
		IO.Files[PathB].Contains(TEXT("\"achievements\":[")) &&
		IO.Files[PathA].Contains(TEXT("\"crc32\":")) &&
		IO.Files[PathB].Contains(TEXT("\"crc32\":")));

	// Re-open from the same physical files: achievements roundtrip intact.
	FDTMetaStore Reloaded(IO, BaseDir);
	TestTrue(TEXT("A/B reload preserves achievements and cumulative totals"),
		Reloaded.LoadOrRecover(Load) &&
		Load.Source == EMetaRecoverySource::CleanPrimary &&
		Reloaded.GetMeta().Achievements.Num() == Meta.Achievements.Num() &&
		HasAchievement(Reloaded.GetMeta(), TEXT("ACH_E04")) &&
		Reloaded.GetMeta().TotalSurvivedDays == 150);

	// Event-driven UnlockEnding is idempotent and does not duplicate achievements.
	const int32 BeforeCount = Reloaded.GetMeta().Achievements.Num();
	TestTrue(TEXT("duplicate ending unlock is idempotent"),
		Reloaded.UnlockEnding(TEXT("E12"), FDeathContext(), Error) &&
		Reloaded.GetMeta().Achievements.Num() == BeforeCount);

	// Corrupt the active slot: backup recovery retains the achievement set.
	const FString Active = Reloaded.ActiveMetaPath();
	IO.Files.Add(Active, IO.Files[Active].Left(40));
	FDTMetaStore Recovered(IO, BaseDir);
	// A/B rotation preserves the previous commit as backup (one writeSeq behind).
	TestTrue(TEXT("backup-slot recovery retains achievements after CRC/truncation failure"),
		Recovered.LoadOrRecover(Load) &&
		Load.Source == EMetaRecoverySource::BackupSlot &&
		Recovered.GetMeta().WriteSeq == Meta.WriteSeq - 1 &&
		Recovered.GetMeta().EndingsSeen.Num() == 14 &&
		HasAchievement(Recovered.GetMeta(), TEXT("ACH_E01")) &&
		HasAchievement(Recovered.GetMeta(), TEXT("ACH_A04")) &&
		Recovered.GetMeta().Achievements.Num() >= 12 &&
		Recovered.GetMeta().Achievements.Num() <= BeforeCount);

	return true;
}

#endif // WITH_AUTOMATION_WORKER
