#pragma once

#include "CoreMinimal.h"
#include "DTMetaPersistenceTypes.h"

/** Minimal dependency-free JSON codec used by the local Meta/Run slot files. */
namespace DTMetaJson
{
	struct FValue
	{
		enum class EType : uint8 { Null, Bool, Number, String, Array, Object };
		EType Type = EType::Null;
		bool bBool = false;
		double Number = 0.0;
		FString String;
		TArray<FValue> Array;
		// TMap requires a complete value type, so recursive object members use
		// a TArray of pairs (TArray supports incomplete element types in UE).
		TArray<TPair<FString, FValue>> Object;

		const FValue* Find(const FString& Key) const;
	};

	bool Parse(const FString& Text, FValue& OutValue);
	FString Serialize(const FValue& Value);
	FString EscapeString(const FString& Raw);
}

/** Pure serialization + CRC32 sealing: temp write → flush → checksum → replace. */
namespace DTMetaPersistenceLogic
{
	FString EncodeMetaBody(const FMetaSlot& Meta);
	FString SealWithCrc(const FString& Body);
	bool DecodeMeta(const FString& Text, FMetaSlot& OutMeta, bool& bOutFieldsDefaulted,
		int32& OutVersion);
	FString EncodeRunBody(const FRunSlot& Run);
	bool DecodeRun(const FString& Text, FRunSlot& OutRun);
	uint32 ComputeCrc(const FString& Body);
	bool VerifySealedBody(const FString& Text, FString& OutBody);
	FString SanitizeRunId(const FString& RawRunId);
}

/**
 * A/B double-buffered, CRC32-sealed local store with corruption recovery and
 * terminal write barrier. No IF is produced or consumed.
 */
class FDTMetaStore
{
public:
	FDTMetaStore(IDTMetaFileIO& InIO, const FString& InDirectory);

	bool LoadOrRecover(FMetaLoadResult& OutResult);
	bool SaveMeta(const FMetaSlot& InMeta, FString& OutError);
	bool SaveRunSlot(const FRunSlot& InRun, FString& OutError);
	bool EnforceRunSlotRetention(int32 MaxRuns = DTMetaPersistenceConstants::MaxRetainedRunSlots);

	/** Terminal commit: RunSlot + MetaSlot + retention, then open the write barrier. */
	bool CommitRunEnd(const FString& RunId, const FDeathContext& DeathContext,
		int32 SurvivedDays, const FRunStats& Stats, bool bVictory, const FString& EndingId,
		FString& OutError);

	/** Idempotent codex unlock (EndingsSeen + CodexUnlocked in one batch). */
	bool UnlockEnding(const FString& EndingId, const FDeathContext& DeathContext,
		FString& OutError);

	/** Retry a failed terminal commit before allowing Enter to restart. */
	bool RetryPendingCommit(FString& OutError);

	const FMetaSlot& GetMeta() const { return Meta; }
	const FMetaLoadResult& GetLastLoadResult() const { return LastLoad; }
	bool CanRestart() const { return bWriteBarrierSatisfied || LastLoad.bReadOnlyNewerVersion; }
	bool IsWriteBlocked() const { return LastLoad.bWriteBlocked; }
	bool HasPendingCommit() const { return bPendingCommit; }

	FString MetaPathA() const;
	FString MetaPathB() const;
	FString RunSlotPath(const FString& RunId) const;
	FString ActiveMetaPath() const { return bActiveSlotIsA ? MetaPathA() : MetaPathB(); }

private:
	struct FPendingCommit
	{
		FString RunId;
		FDeathContext DeathContext;
		int32 SurvivedDays = 0;
		FRunStats Stats;
		bool bVictory = false;
		FString EndingId;
	};

	bool TryLoadCandidate(const FString& Path, FMetaSlot& OutMeta,
		bool& bOutFieldsDefaulted, int32& OutVersion, FString& OutError) const;

	IDTMetaFileIO& IO;
	FString Directory;
	FMetaSlot Meta;
	FMetaLoadResult LastLoad;
	bool bActiveSlotIsA = true;
	bool bWriteBarrierSatisfied = false;
	bool bPendingCommit = false;
	FPendingCommit Pending;
};
