#include "DTMetaPersistenceLogic.h"

#include "HAL/FileManager.h"
#include "Misc/Crc.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "../Achievements/DTAchievementsLogic.h"
#include "../../DayTen.h"

namespace
{
	const TCHAR* const CrcKey = TEXT("crc32");

	FString IntToString(int32 Value)
	{
		return FString::FromInt(Value);
	}

	FString UInt64ToString(uint64 Value)
	{
		return FString::Printf(TEXT("%llu"), static_cast<unsigned long long>(Value));
	}

	FString BoolString(bool bValue)
	{
		return bValue ? TEXT("true") : TEXT("false");
	}

	FString JsonString(const FString& Value)
	{
		return DTMetaJson::EscapeString(Value);
	}

	FString ArrayToJson(const TArray<FString>& Values)
	{
		FString Out = TEXT("[");
		for (int32 Index = 0; Index < Values.Num(); ++Index)
		{
			if (Index > 0) { Out += TEXT(","); }
			Out += JsonString(Values[Index]);
		}
		Out += TEXT("]");
		return Out;
	}

	bool IsAllDigits(const FString& Text)
	{
		if (Text.IsEmpty()) { return false; }
		for (const TCHAR Ch : Text)
		{
			if (Ch < TEXT('0') || Ch > TEXT('9')) { return false; }
		}
		return true;
	}

	int32 GetInt(const DTMetaJson::FValue& Obj, const TCHAR* Key, int32 Default,
		bool& bOutPresent)
	{
		bOutPresent = false;
		if (const DTMetaJson::FValue* Found = Obj.Find(Key))
		{
			if (Found->Type == DTMetaJson::FValue::EType::Number)
			{
				bOutPresent = true;
				return FMath::RoundToInt(Found->Number);
			}
		}
		return Default;
	}

	FString GetString(const DTMetaJson::FValue& Obj, const TCHAR* Key,
		const FString& Default, bool& bOutPresent)
	{
		bOutPresent = false;
		if (const DTMetaJson::FValue* Found = Obj.Find(Key))
		{
			if (Found->Type == DTMetaJson::FValue::EType::String)
			{
				bOutPresent = true;
				return Found->String;
			}
		}
		return Default;
	}

	uint64 GetUInt64(const DTMetaJson::FValue& Obj, const TCHAR* Key,
		uint64 Default, bool& bOutPresent)
	{
		bOutPresent = false;
		if (const DTMetaJson::FValue* Found = Obj.Find(Key))
		{
			if (Found->Type == DTMetaJson::FValue::EType::Number)
			{
				bOutPresent = true;
				return static_cast<uint64>(FMath::Max(0.0, Found->Number));
			}
		}
		return Default;
	}

	double GetDouble(const DTMetaJson::FValue& Obj, const TCHAR* Key,
		double Default, bool& bOutPresent)
	{
		bOutPresent = false;
		if (const DTMetaJson::FValue* Found = Obj.Find(Key))
		{
			if (Found->Type == DTMetaJson::FValue::EType::Number)
			{
				bOutPresent = true;
				return Found->Number;
			}
		}
		return Default;
	}
}

namespace DTMetaJson
{
	const FValue* FValue::Find(const FString& Key) const
	{
		if (Type != EType::Object) { return nullptr; }
		for (const TPair<FString, FValue>& Pair : Object)
		{
			if (Pair.Key == Key) { return &Pair.Value; }
		}
		return nullptr;
	}

	class FParser
	{
	public:
		explicit FParser(const FString& InText) : Text(InText), Pos(0) {}

		bool Parse(FValue& Out)
		{
			SkipWhitespace();
			if (!ParseValue(Out)) { return false; }
			SkipWhitespace();
			return Pos == Text.Len();
		}

	private:
		void SkipWhitespace()
		{
			while (Pos < Text.Len() &&
				(Text[Pos] == TEXT(' ') || Text[Pos] == TEXT('\t') ||
				 Text[Pos] == TEXT('\n') || Text[Pos] == TEXT('\r')))
			{
				++Pos;
			}
		}

		bool ParseValue(FValue& Out)
		{
			SkipWhitespace();
			if (Pos >= Text.Len()) { return false; }
			const TCHAR Ch = Text[Pos];
			if (Ch == TEXT('{')) { return ParseObject(Out); }
			if (Ch == TEXT('[')) { return ParseArray(Out); }
			if (Ch == TEXT('"'))
			{
				Out = FValue();
				Out.Type = FValue::EType::String;
				return ParseString(Out.String);
			}
			if (Ch == TEXT('t') || Ch == TEXT('f')) { return ParseBool(Out); }
			if (Ch == TEXT('n'))
			{
				if (Text.Mid(Pos, 4) == TEXT("null"))
				{
					Pos += 4;
					Out = FValue();
					return true;
				}
				return false;
			}
			return ParseNumber(Out);
		}

		bool ParseString(FString& Out)
		{
			if (Pos >= Text.Len() || Text[Pos] != TEXT('"')) { return false; }
			++Pos;
			Out.Empty();
			while (Pos < Text.Len())
			{
				const TCHAR Ch = Text[Pos++];
				if (Ch == TEXT('"')) { return true; }
				if (Ch != TEXT('\\'))
				{
					Out.AppendChar(Ch);
					continue;
				}
				if (Pos >= Text.Len()) { return false; }
				const TCHAR Esc = Text[Pos++];
				switch (Esc)
				{
				case TEXT('"'): Out.AppendChar(TEXT('"')); break;
				case TEXT('\\'): Out.AppendChar(TEXT('\\')); break;
				case TEXT('/'): Out.AppendChar(TEXT('/')); break;
				case TEXT('n'): Out.AppendChar(TEXT('\n')); break;
				case TEXT('r'): Out.AppendChar(TEXT('\r')); break;
				case TEXT('t'): Out.AppendChar(TEXT('\t')); break;
				case TEXT('b'): Out.AppendChar(TEXT('\b')); break;
				case TEXT('f'): Out.AppendChar(TEXT('\f')); break;
				default: Out.AppendChar(Esc); break;
				}
			}
			return false;
		}

		bool ParseNumber(FValue& Out)
		{
			const int32 Start = Pos;
			if (Pos < Text.Len() && Text[Pos] == TEXT('-')) { ++Pos; }
			bool bDigits = false;
			while (Pos < Text.Len() && Text[Pos] >= TEXT('0') && Text[Pos] <= TEXT('9'))
			{
				bDigits = true;
				++Pos;
			}
			if (Pos < Text.Len() && Text[Pos] == TEXT('.'))
			{
				++Pos;
				while (Pos < Text.Len() && Text[Pos] >= TEXT('0') && Text[Pos] <= TEXT('9'))
				{
					bDigits = true;
					++Pos;
				}
			}
			if (!bDigits) { return false; }
			if (Pos < Text.Len() && (Text[Pos] == TEXT('e') || Text[Pos] == TEXT('E')))
			{
				++Pos;
				if (Pos < Text.Len() && (Text[Pos] == TEXT('+') || Text[Pos] == TEXT('-')))
				{
					++Pos;
				}
				while (Pos < Text.Len() && Text[Pos] >= TEXT('0') && Text[Pos] <= TEXT('9'))
				{
					++Pos;
				}
			}
			Out = FValue();
			Out.Type = FValue::EType::Number;
			Out.Number = FCString::Atod(*Text.Mid(Start, Pos - Start));
			return true;
		}

		bool ParseBool(FValue& Out)
		{
			Out = FValue();
			Out.Type = FValue::EType::Bool;
			if (Text.Mid(Pos, 4) == TEXT("true"))
			{
				Pos += 4;
				Out.bBool = true;
				return true;
			}
			if (Text.Mid(Pos, 5) == TEXT("false"))
			{
				Pos += 5;
				Out.bBool = false;
				return true;
			}
			return false;
		}

		bool ParseArray(FValue& Out)
		{
			++Pos; // '['
			Out = FValue();
			Out.Type = FValue::EType::Array;
			SkipWhitespace();
			if (Pos < Text.Len() && Text[Pos] == TEXT(']'))
			{
				++Pos;
				return true;
			}
			while (Pos < Text.Len())
			{
				FValue Item;
				if (!ParseValue(Item)) { return false; }
				Out.Array.Add(MoveTemp(Item));
				SkipWhitespace();
				if (Pos >= Text.Len()) { return false; }
				if (Text[Pos] == TEXT(']')) { ++Pos; return true; }
				if (Text[Pos] != TEXT(',')) { return false; }
				++Pos;
			}
			return false;
		}

		bool ParseObject(FValue& Out)
		{
			++Pos; // '{'
			Out = FValue();
			Out.Type = FValue::EType::Object;
			SkipWhitespace();
			if (Pos < Text.Len() && Text[Pos] == TEXT('}'))
			{
				++Pos;
				return true;
			}
			while (Pos < Text.Len())
			{
				SkipWhitespace();
				FString Key;
				if (!ParseString(Key)) { return false; }
				SkipWhitespace();
				if (Pos >= Text.Len() || Text[Pos] != TEXT(':')) { return false; }
				++Pos;
				FValue Item;
				if (!ParseValue(Item)) { return false; }
				Out.Object.Emplace(Key, MoveTemp(Item));
				SkipWhitespace();
				if (Pos >= Text.Len()) { return false; }
				if (Text[Pos] == TEXT('}')) { ++Pos; return true; }
				if (Text[Pos] != TEXT(',')) { return false; }
				++Pos;
			}
			return false;
		}

		const FString& Text;
		int32 Pos;
	};

	FString Serialize(const FValue& Value)
	{
		switch (Value.Type)
		{
		case FValue::EType::Bool:
			return BoolString(Value.bBool);
		case FValue::EType::Number:
			return FString::Printf(TEXT("%.17g"), Value.Number);
		case FValue::EType::String:
			return EscapeString(Value.String);
		case FValue::EType::Array:
		{
			FString Out = TEXT("[");
			for (int32 Index = 0; Index < Value.Array.Num(); ++Index)
			{
				if (Index > 0) { Out += TEXT(","); }
				Out += Serialize(Value.Array[Index]);
			}
			return Out + TEXT("]");
		}
		case FValue::EType::Object:
		{
			TArray<TPair<FString, const FValue*>> Members;
			for (const TPair<FString, FValue>& Pair : Value.Object)
			{
				Members.Emplace(Pair.Key, &Pair.Value);
			}
			Members.Sort([](const TPair<FString, const FValue*>& A,
				const TPair<FString, const FValue*>& B)
			{
				return A.Key < B.Key;
			});
			FString Out = TEXT("{");
			for (int32 Index = 0; Index < Members.Num(); ++Index)
			{
				if (Index > 0) { Out += TEXT(","); }
				Out += EscapeString(Members[Index].Key) + TEXT(":") +
					Serialize(*Members[Index].Value);
			}
			return Out + TEXT("}");
		}
		default:
			return TEXT("null");
		}
	}

	FString EscapeString(const FString& Raw)
	{
		FString Out = TEXT("\"");
		for (const TCHAR Ch : Raw)
		{
			switch (Ch)
			{
			case TEXT('"'): Out += TEXT("\\\""); break;
			case TEXT('\\'): Out += TEXT("\\\\"); break;
			case TEXT('\n'): Out += TEXT("\\n"); break;
			case TEXT('\r'): Out += TEXT("\\r"); break;
			case TEXT('\t'): Out += TEXT("\\t"); break;
			default:
				if (Ch < 0x20)
				{
					Out += FString::Printf(TEXT("\\u%04x"), static_cast<int32>(Ch));
				}
				else
				{
					Out.AppendChar(Ch);
				}
				break;
			}
		}
		return Out + TEXT("\"");
	}

	bool Parse(const FString& Text, FValue& OutValue)
	{
		FParser Parser(Text);
		return Parser.Parse(OutValue);
	}
}

namespace DTMetaPersistenceLogic
{
	uint32 ComputeCrc(const FString& Body)
	{
		return FCrc::StrCrc32(*Body);
	}

	FString SealWithCrc(const FString& Body)
	{
		// Body is a complete JSON object ending in '}'. Insert crc32 as the last
		// field so verification can CRC the exact body prefix byte-for-byte.
		return Body.LeftChop(1) + FString::Printf(TEXT(",\"%s\":%u}"),
			CrcKey, ComputeCrc(Body));
	}

	bool VerifySealedBody(const FString& Text, FString& OutBody)
	{
		const FString Marker = FString::Printf(TEXT(",\"%s\":"), CrcKey);
		const int32 MarkerPos = Text.Find(Marker, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		if (MarkerPos == INDEX_NONE || !Text.EndsWith(TEXT("}")))
		{
			return false;
		}
		OutBody = Text.Left(MarkerPos) + TEXT("}");
		const FString CrcText = Text.Mid(MarkerPos + Marker.Len(),
			Text.Len() - MarkerPos - Marker.Len() - 1);
		if (!IsAllDigits(CrcText))
		{
			return false;
		}
		const uint32 StoredCrc = static_cast<uint32>(FCString::Atoi64(*CrcText));
		return StoredCrc == ComputeCrc(OutBody);
	}

	FString SanitizeRunId(const FString& RawRunId)
	{
		FString Out;
		for (const TCHAR Ch : RawRunId)
		{
			const bool bAllowed = (Ch >= TEXT('a') && Ch <= TEXT('z')) ||
				(Ch >= TEXT('A') && Ch <= TEXT('Z')) ||
				(Ch >= TEXT('0') && Ch <= TEXT('9')) ||
				Ch == TEXT('_') || Ch == TEXT('-');
			if (bAllowed && Out.Len() < 64)
			{
				Out.AppendChar(Ch);
			}
		}
		return Out.IsEmpty() ? TEXT("R000001") : Out;
	}

	FString EncodeMetaBody(const FMetaSlot& Meta)
	{
		FString Out = FString::Printf(
			TEXT("{\"version\":%d,\"writeSeq\":%d,\"totalRuns\":%d,\"totalSurvivedDays\":%d,\"endingsSeen\":"),
			Meta.Version, Meta.WriteSeq, Meta.TotalRuns, Meta.TotalSurvivedDays);
		Out += ArrayToJson(Meta.EndingsSeen) + TEXT(",\"codexUnlocked\":[");
		for (int32 Index = 0; Index < Meta.CodexUnlocked.Num(); ++Index)
		{
			const FEndingCodexEntry& Entry = Meta.CodexUnlocked[Index];
			if (Index > 0) { Out += TEXT(","); }
			Out += FString::Printf(
				TEXT("{\"endId\":%s,\"cause\":%s,\"phase\":%s,\"day\":%d,\"unlockedAt\":%lld}"),
				*JsonString(Entry.EndId), *JsonString(Entry.CauseTag),
				*JsonString(Entry.Phase), Entry.Day,
				static_cast<long long>(Entry.UnlockedAtEpoch));
		}
		Out += TEXT("],\"achievements\":[");
		for (int32 Index = 0; Index < Meta.Achievements.Num(); ++Index)
		{
			const FMetaAchievementRecord& Rec = Meta.Achievements[Index];
			if (Index > 0) { Out += TEXT(","); }
			Out += FString::Printf(TEXT("{\"achId\":%s,\"unlockedAt\":%lld,\"progress\":%.6g}"),
				*JsonString(Rec.AchId), static_cast<long long>(Rec.UnlockedAtEpoch), Rec.Progress);
		}
		Out += FString::Printf(
			TEXT("],\"counters\":{\"totalKills\":%d,\"totalDeaths\":%d,\"totalVictories\":%d,\"totalCollectedDays\":%d,\"totalInsectKills\":%d}"),
			Meta.Counters.TotalKills, Meta.Counters.TotalDeaths, Meta.Counters.TotalVictories,
			Meta.Counters.TotalCollectedDays, Meta.Counters.TotalInsectKills);
		TArray<FString> UnknownKeys;
		Meta.UnknownFields.GetKeys(UnknownKeys);
		UnknownKeys.Sort();
		for (const FString& Key : UnknownKeys)
		{
			Out += TEXT(",") + JsonString(Key) + TEXT(":") + Meta.UnknownFields.FindChecked(Key);
		}
		return Out + TEXT("}");
	}

	bool DecodeMeta(const FString& Text, FMetaSlot& OutMeta, bool& bOutFieldsDefaulted,
		int32& OutVersion)
	{
		bOutFieldsDefaulted = false;
		FString Body;
		if (!VerifySealedBody(Text, Body))
		{
			return false;
		}
		DTMetaJson::FValue Root;
		if (!DTMetaJson::Parse(Body, Root) || Root.Type != DTMetaJson::FValue::EType::Object)
		{
			return false;
		}

		FMetaSlot Parsed;
		bool bPresent = false;
		Parsed.Version = GetInt(Root, TEXT("version"), 0, bPresent);
		bOutFieldsDefaulted |= !bPresent;
		OutVersion = Parsed.Version;
		Parsed.WriteSeq = GetInt(Root, TEXT("writeSeq"), 0, bPresent);
		bOutFieldsDefaulted |= !bPresent;
		Parsed.TotalRuns = GetInt(Root, TEXT("totalRuns"), 0, bPresent);
		bOutFieldsDefaulted |= !bPresent;
		Parsed.TotalSurvivedDays = GetInt(Root, TEXT("totalSurvivedDays"), 0, bPresent);
		bOutFieldsDefaulted |= !bPresent;

		if (const DTMetaJson::FValue* Seen = Root.Find(TEXT("endingsSeen")))
		{
			bOutFieldsDefaulted = true; // field exists
			if (Seen->Type == DTMetaJson::FValue::EType::Array)
			{
				bOutFieldsDefaulted = false;
				for (const DTMetaJson::FValue& Item : Seen->Array)
				{
					if (Item.Type == DTMetaJson::FValue::EType::String)
					{
						Parsed.EndingsSeen.AddUnique(Item.String);
					}
				}
			}
		}
		else
		{
			bOutFieldsDefaulted = true;
		}

		if (const DTMetaJson::FValue* Codex = Root.Find(TEXT("codexUnlocked")))
		{
			if (Codex->Type == DTMetaJson::FValue::EType::Array)
			{
				for (const DTMetaJson::FValue& Item : Codex->Array)
				{
					FEndingCodexEntry Entry;
					Entry.EndId = GetString(Item, TEXT("endId"), TEXT(""), bPresent);
					Entry.CauseTag = GetString(Item, TEXT("cause"), TEXT(""), bPresent);
					Entry.Phase = GetString(Item, TEXT("phase"), TEXT(""), bPresent);
					Entry.Day = GetInt(Item, TEXT("day"), 0, bPresent);
					Entry.UnlockedAtEpoch = static_cast<int64>(
						GetDouble(Item, TEXT("unlockedAt"), 0.0, bPresent));
					if (!Entry.EndId.IsEmpty())
					{
						bool bDuplicate = false;
						for (const FEndingCodexEntry& Existing : Parsed.CodexUnlocked)
						{
							if (Existing.EndId == Entry.EndId) { bDuplicate = true; break; }
						}
						if (!bDuplicate) { Parsed.CodexUnlocked.Add(MoveTemp(Entry)); }
					}
				}
			}
		}

		if (const DTMetaJson::FValue* Achievements = Root.Find(TEXT("achievements")))
		{
			if (Achievements->Type == DTMetaJson::FValue::EType::Array)
			{
				for (const DTMetaJson::FValue& Item : Achievements->Array)
				{
					FMetaAchievementRecord Rec;
					Rec.AchId = GetString(Item, TEXT("achId"), TEXT(""), bPresent);
					Rec.UnlockedAtEpoch = static_cast<int64>(
						GetDouble(Item, TEXT("unlockedAt"), 0.0, bPresent));
					Rec.Progress = static_cast<float>(
						GetDouble(Item, TEXT("progress"), 0.0, bPresent));
					if (!Rec.AchId.IsEmpty()) { Parsed.Achievements.Add(MoveTemp(Rec)); }
				}
			}
		}

		if (const DTMetaJson::FValue* Counters = Root.Find(TEXT("counters")))
		{
			Parsed.Counters.TotalKills = GetInt(*Counters, TEXT("totalKills"), 0, bPresent);
			Parsed.Counters.TotalDeaths = GetInt(*Counters, TEXT("totalDeaths"), 0, bPresent);
			Parsed.Counters.TotalVictories = GetInt(*Counters, TEXT("totalVictories"), 0, bPresent);
			Parsed.Counters.TotalCollectedDays = GetInt(*Counters, TEXT("totalCollectedDays"), 0, bPresent);
			Parsed.Counters.TotalInsectKills = GetInt(*Counters, TEXT("totalInsectKills"), 0, bPresent);
		}

		const TSet<FString> Known = {
			TEXT("version"), TEXT("writeSeq"), TEXT("totalRuns"), TEXT("totalSurvivedDays"),
			TEXT("endingsSeen"), TEXT("codexUnlocked"), TEXT("achievements"),
			TEXT("counters"), CrcKey
		};
		for (const TPair<FString, DTMetaJson::FValue>& Pair : Root.Object)
		{
			if (!Known.Contains(Pair.Key))
			{
				Parsed.UnknownFields.Add(Pair.Key, DTMetaJson::Serialize(Pair.Value));
			}
		}
		// Idempotent dual-write invariant: codex and endingsSeen stay in sync.
		for (const FEndingCodexEntry& Entry : Parsed.CodexUnlocked)
		{
			Parsed.EndingsSeen.AddUnique(Entry.EndId);
		}
		OutMeta = MoveTemp(Parsed);
		return true;
	}

	FString EncodeRunBody(const FRunSlot& Run)
	{
		const FDeathContext& D = Run.DeathContext;
		return FString::Printf(
			TEXT("{\"version\":%d,\"runId\":%s,\"day\":%d,\"tick\":%llu,")
			TEXT("\"death\":{\"causeTag\":%s,\"day\":%d,\"phase\":%s,\"phaseDay\":%d,")
			TEXT("\"relevantValue\":%.17g,\"sourceId\":%llu,\"tick\":%llu,\"sourceEnemyLevel\":%d},")
			TEXT("\"stats\":{\"kills\":%d,\"sitesRecovered\":%d,\"suppliesConsumed\":%d}}"),
			Run.Version, *JsonString(Run.RunId), Run.Day,
			static_cast<unsigned long long>(Run.Tick),
			*JsonString(D.CauseTag.ToString()), D.Day, *JsonString(D.Phase.ToString()),
			D.PhaseDay, D.RelevantValue,
			static_cast<unsigned long long>(D.SourceId.Value),
			static_cast<unsigned long long>(D.Tick), D.SourceEnemyLevel,
			Run.Stats.Kills, Run.Stats.SitesRecovered, Run.Stats.SuppliesConsumed);
	}

	bool DecodeRun(const FString& Text, FRunSlot& OutRun)
	{
		FString Body;
		if (!VerifySealedBody(Text, Body)) { return false; }
		DTMetaJson::FValue Root;
		if (!DTMetaJson::Parse(Body, Root) || Root.Type != DTMetaJson::FValue::EType::Object)
		{
			return false;
		}
		bool bPresent = false;
		FRunSlot Run;
		Run.Version = GetInt(Root, TEXT("version"), 0, bPresent);
		Run.RunId = GetString(Root, TEXT("runId"), TEXT(""), bPresent);
		Run.Day = GetInt(Root, TEXT("day"), 0, bPresent);
		Run.Tick = GetUInt64(Root, TEXT("tick"), 0ULL, bPresent);
		if (const DTMetaJson::FValue* Death = Root.Find(TEXT("death")))
		{
			Run.DeathContext.CauseTag = FName(*GetString(*Death, TEXT("causeTag"), TEXT("Unknown"), bPresent));
			Run.DeathContext.Day = GetInt(*Death, TEXT("day"), 0, bPresent);
			Run.DeathContext.Phase = FName(*GetString(*Death, TEXT("phase"), TEXT("None"), bPresent));
			Run.DeathContext.PhaseDay = GetInt(*Death, TEXT("phaseDay"), 0, bPresent);
			Run.DeathContext.RelevantValue = GetDouble(*Death, TEXT("relevantValue"), 0.0, bPresent);
			Run.DeathContext.SourceId = FEntityId(
				GetUInt64(*Death, TEXT("sourceId"), 0ULL, bPresent));
			Run.DeathContext.Tick = GetUInt64(*Death, TEXT("tick"), 0ULL, bPresent);
			Run.DeathContext.SourceEnemyLevel = GetInt(
				*Death, TEXT("sourceEnemyLevel"), -1, bPresent);
		}
		if (const DTMetaJson::FValue* Stats = Root.Find(TEXT("stats")))
		{
			Run.Stats.Kills = GetInt(*Stats, TEXT("kills"), 0, bPresent);
			Run.Stats.SitesRecovered = GetInt(*Stats, TEXT("sitesRecovered"), 0, bPresent);
			Run.Stats.SuppliesConsumed = GetInt(*Stats, TEXT("suppliesConsumed"), 0, bPresent);
		}
		OutRun = MoveTemp(Run);
		return !OutRun.RunId.IsEmpty();
	}
}

FDTMetaStore::FDTMetaStore(IDTMetaFileIO& InIO, const FString& InDirectory)
	: IO(InIO)
	, Directory(InDirectory)
{
}

FString FDTMetaStore::MetaPathA() const
{
	return FPaths::Combine(Directory, DTMetaPersistenceConstants::MetaSlotAFile);
}

FString FDTMetaStore::MetaPathB() const
{
	return FPaths::Combine(Directory, DTMetaPersistenceConstants::MetaSlotBFile);
}

FString FDTMetaStore::RunSlotPath(const FString& RunId) const
{
	return FPaths::Combine(Directory,
		FString::Printf(TEXT("%s%s%s"), DTMetaPersistenceConstants::RunSlotPrefix,
			*DTMetaPersistenceLogic::SanitizeRunId(RunId),
			DTMetaPersistenceConstants::RunSlotSuffix));
}

bool FDTMetaStore::TryLoadCandidate(const FString& Path, FMetaSlot& OutMeta,
	bool& bOutFieldsDefaulted, int32& OutVersion, FString& OutError) const
{
	FString Text;
	if (!IO.ReadFile(Path, Text))
	{
		OutError = TEXT("read failed");
		return false;
	}
	if (!DTMetaPersistenceLogic::DecodeMeta(Text, OutMeta, bOutFieldsDefaulted, OutVersion))
	{
		OutError = TEXT("checksum or JSON invalid");
		return false;
	}
	return true;
}

bool FDTMetaStore::LoadOrRecover(FMetaLoadResult& OutResult)
{
	OutResult = FMetaLoadResult();
	const FString PathA = MetaPathA();
	const FString PathB = MetaPathB();

	FMetaSlot SlotA, SlotB;
	bool bDefaultedA = false, bDefaultedB = false;
	int32 VersionA = 0, VersionB = 0;
	FString ErrorA, ErrorB;
	const bool bValidA = IO.FileExists(PathA) &&
		TryLoadCandidate(PathA, SlotA, bDefaultedA, VersionA, ErrorA);
	const bool bValidB = IO.FileExists(PathB) &&
		TryLoadCandidate(PathB, SlotB, bDefaultedB, VersionB, ErrorB);

	if (IO.FileExists(PathA) && !bValidA)
	{
		OutResult.Events.Add(FString::Printf(TEXT("MetaSlot_A corrupt (%s)"), *ErrorA));
	}
	if (IO.FileExists(PathB) && !bValidB)
	{
		OutResult.Events.Add(FString::Printf(TEXT("MetaSlot_B corrupt (%s)"), *ErrorB));
	}

	// Higher schema version must never be overwritten; open read-only instead.
	const int32 MaxVersion = (bValidA ? VersionA : 0) > (bValidB ? VersionB : 0)
		? (bValidA ? VersionA : VersionB) : (bValidB ? VersionB : VersionA);
	if (MaxVersion > DTMetaPersistenceConstants::CurrentSchemaVersion)
	{
		OutResult.Source = EMetaRecoverySource::NewerVersionReadOnly;
		OutResult.bReadOnlyNewerVersion = true;
		OutResult.bWriteBlocked = true;
		OutResult.Events.Add(FString::Printf(
			TEXT("newer schema version %d > %d; original slots preserved read-only"),
			MaxVersion, DTMetaPersistenceConstants::CurrentSchemaVersion));
		Meta = FMetaSlot();
		OutResult.Meta = Meta;
		LastLoad = OutResult;
		bWriteBarrierSatisfied = false;
		return true;
	}

	if (bValidA && bValidB)
	{
		const bool bAPrimary = SlotA.WriteSeq >= SlotB.WriteSeq;
		Meta = bAPrimary ? SlotA : SlotB;
		bActiveSlotIsA = bAPrimary;
		OutResult.Source = EMetaRecoverySource::CleanPrimary;
		OutResult.bFieldsDefaulted = bAPrimary ? bDefaultedA : bDefaultedB;
		if (OutResult.bFieldsDefaulted)
		{
			OutResult.Events.Add(TEXT("missing fields defaulted"));
		}
	}
	else if (bValidA || bValidB)
	{
		// Recovery chain: backup slot is the surviving valid A/B file.
		Meta = bValidA ? SlotA : SlotB;
		bActiveSlotIsA = bValidA;
		OutResult.Source = EMetaRecoverySource::BackupSlot;
		OutResult.bFieldsDefaulted = bValidA ? bDefaultedA : bDefaultedB;
		OutResult.Events.Add(FString::Printf(TEXT("recovered from backup slot %s"),
			bValidA ? TEXT("A") : TEXT("B")));
	}
	else
	{
		Meta = FMetaSlot();
		OutResult.Source = EMetaRecoverySource::ResetEmpty;
		OutResult.Events.Add(TEXT("no valid slot; reset to empty meta"));
	}

	OutResult.Meta = Meta;
	LastLoad = OutResult;
	bWriteBarrierSatisfied = false;
	UE_LOG(LogDayTen, Display, TEXT("META-Persistence: load source=%d events=%d writeSeq=%d"),
		static_cast<int32>(OutResult.Source), OutResult.Events.Num(), Meta.WriteSeq);
	for (const FString& Event : OutResult.Events)
	{
		UE_LOG(LogDayTen, Display, TEXT("META-Persistence: %s"), *Event);
	}
	return true;
}

bool FDTMetaStore::SaveMeta(const FMetaSlot& InMeta, FString& OutError)
{
	if (LastLoad.bWriteBlocked)
	{
		OutError = TEXT("newer schema version present; writes blocked");
		return false;
	}
	const FString Target = bActiveSlotIsA ? MetaPathB() : MetaPathA();
	const FString Sealed = DTMetaPersistenceLogic::SealWithCrc(
		DTMetaPersistenceLogic::EncodeMetaBody(InMeta));
	if (!IO.WriteFileAtomic(Target, Sealed))
	{
		OutError = FString::Printf(TEXT("atomic write failed: %s"), *Target);
		return false;
	}
	bActiveSlotIsA = !bActiveSlotIsA;
	Meta = InMeta;
	LastLoad.bReadOnlyNewerVersion = false;
	UE_LOG(LogDayTen, Display, TEXT("META-Persistence: atomic commit -> %s (writeSeq=%d)"),
		*Target, Meta.WriteSeq);
	return true;
}

bool FDTMetaStore::SaveRunSlot(const FRunSlot& InRun, FString& OutError)
{
	const FString Path = RunSlotPath(InRun.RunId);
	const FString Sealed = DTMetaPersistenceLogic::SealWithCrc(
		DTMetaPersistenceLogic::EncodeRunBody(InRun));
	if (!IO.WriteFileAtomic(Path, Sealed))
	{
		OutError = FString::Printf(TEXT("RunSlot atomic write failed: %s"), *Path);
		return false;
	}
	return true;
}

bool FDTMetaStore::EnforceRunSlotRetention(int32 MaxRuns)
{
	MaxRuns = FMath::Clamp(MaxRuns, 1, DTMetaPersistenceConstants::MaxRetainedRunSlotsUpper);
	const FString Pattern = FString::Printf(TEXT("%s*%s"),
		DTMetaPersistenceConstants::RunSlotPrefix, DTMetaPersistenceConstants::RunSlotSuffix);
	TArray<FString> Files;
	// ListFiles returns full paths; filter by prefix/suffix explicitly.
	for (const FString& Candidate : IO.ListFiles(Directory, Pattern))
	{
		const FString Name = FPaths::GetCleanFilename(Candidate);
		if (Name.StartsWith(DTMetaPersistenceConstants::RunSlotPrefix) &&
			Name.EndsWith(DTMetaPersistenceConstants::RunSlotSuffix))
		{
			Files.Add(Name);
		}
	}
	Files.Sort();
	bool bAllDeleted = true;
	for (int32 Index = 0; Index < Files.Num() - MaxRuns; ++Index)
	{
		const FString FullPath = FPaths::Combine(Directory, Files[Index]);
		if (!IO.DeleteFile(FullPath))
		{
			bAllDeleted = false;
			UE_LOG(LogDayTen, Warning, TEXT("META-Persistence: retention delete failed %s"),
				*FullPath);
		}
	}
	return bAllDeleted;
}

bool FDTMetaStore::CommitRunEnd(const FString& RunId, const FDeathContext& DeathContext,
	int32 SurvivedDays, const FRunStats& Stats, bool bVictory, const FString& EndingId,
	FString& OutError)
{
	Pending = FPendingCommit{ RunId, DeathContext, SurvivedDays, Stats, bVictory, EndingId };
	bPendingCommit = true;

	FRunSlot Run;
	Run.Version = DTMetaPersistenceConstants::CurrentSchemaVersion;
	Run.RunId = DTMetaPersistenceLogic::SanitizeRunId(RunId);
	Run.Day = FMath::Max(0, SurvivedDays);
	Run.Tick = DeathContext.Tick;
	Run.DeathContext = DeathContext;
	Run.Stats = Stats;

	FMetaSlot Updated = Meta;
	Updated.WriteSeq = Meta.WriteSeq + 1;
	Updated.TotalRuns = Meta.TotalRuns + 1;
	Updated.TotalSurvivedDays = Meta.TotalSurvivedDays + FMath::Max(0, SurvivedDays);
	DTAchievementsLogic::ApplyRunStatsToCounters(Updated.Counters, Stats, bVictory);

	if (!EndingId.IsEmpty())
	{
		Updated.EndingsSeen.AddUnique(EndingId);
		bool bAlreadyInCodex = false;
		for (const FEndingCodexEntry& Entry : Updated.CodexUnlocked)
		{
			if (Entry.EndId == EndingId) { bAlreadyInCodex = true; break; }
		}
		if (!bAlreadyInCodex)
		{
			FEndingCodexEntry Entry;
			Entry.EndId = EndingId;
			Entry.CauseTag = DeathContext.CauseTag.ToString();
			Entry.Phase = DeathContext.Phase.ToString();
			Entry.Day = DeathContext.Day;
			Entry.UnlockedAtEpoch = FDateTime::UtcNow().GetTicks();
			Updated.CodexUnlocked.Add(MoveTemp(Entry));
		}
	}

	// Unified end-of-run achievement settlement before the single atomic commit.
	// Pure meta display only: never writes gameplay values, buffs or IF fields.
	const int64 NowEpoch = FDateTime::UtcNow().GetTicks();
	const TArray<FMetaAchievementRecord> Newly = DTAchievementsLogic::EvaluateAchievements(
		Updated, Run, NowEpoch);
	for (const FMetaAchievementRecord& Record : Newly)
	{
		Updated.Achievements.Add(Record);
	}
	if (!Newly.IsEmpty())
	{
		UE_LOG(LogDayTen, Display,
			TEXT("META-Persistence: achievements unlocked=%d total=%d/%d"),
			Newly.Num(), Updated.Achievements.Num(), DTAchievementsLogic::Count());
		for (const FMetaAchievementRecord& Record : Newly)
		{
			UE_LOG(LogDayTen, Display, TEXT("META-Persistence: achievement unlocked %s"),
				*Record.AchId);
		}
	}

	// Write RunSlot first, then MetaSlot (A/B rotation), then retention prune.
	const bool bRunOk = SaveRunSlot(Run, OutError);
	const bool bMetaOk = bRunOk && SaveMeta(Updated, OutError);
	const bool bRetainOk = bMetaOk && EnforceRunSlotRetention();
	bWriteBarrierSatisfied = bRunOk && bMetaOk && bRetainOk;
	bPendingCommit = !bWriteBarrierSatisfied;
	if (!bWriteBarrierSatisfied && OutError.IsEmpty())
	{
		OutError = TEXT("RunSlot retention prune failed");
	}
	if (bWriteBarrierSatisfied)
	{
		UE_LOG(LogDayTen, Display,
			TEXT("META-Persistence: terminal barrier satisfied run=%s ending=%s totalRuns=%d"),
			*Run.RunId, EndingId.IsEmpty() ? TEXT("NONE") : *EndingId, Meta.TotalRuns);
	}
	else
	{
		UE_LOG(LogDayTen, Warning,
			TEXT("META-Persistence: terminal write pending (%s); restart blocked until retry"),
			*OutError);
	}
	return bWriteBarrierSatisfied;
}

bool FDTMetaStore::UnlockEnding(const FString& EndingId, const FDeathContext& DeathContext,
	FString& OutError)
{
	if (EndingId.IsEmpty() || LastLoad.bWriteBlocked)
	{
		OutError = TEXT("invalid ending or read-only newer schema");
		return false;
	}
	if (Meta.EndingsSeen.Contains(EndingId))
	{
		return true; // idempotent
	}
	FMetaSlot Updated = Meta;
	Updated.WriteSeq = Meta.WriteSeq + 1;
	Updated.EndingsSeen.AddUnique(EndingId);
	FEndingCodexEntry Entry;
	Entry.EndId = EndingId;
	Entry.CauseTag = DeathContext.CauseTag.ToString();
	Entry.Phase = DeathContext.Phase.ToString();
	Entry.Day = DeathContext.Day;
	Entry.UnlockedAtEpoch = FDateTime::UtcNow().GetTicks();
	Updated.CodexUnlocked.Add(MoveTemp(Entry));
	// Event-driven E-category achievement settlement in the same atomic commit.
	FRunSlot EventRun;
	EventRun.DeathContext = DeathContext;
	const TArray<FMetaAchievementRecord> Newly =
		DTAchievementsLogic::EvaluateAchievements(Updated, EventRun, Entry.UnlockedAtEpoch);
	for (const FMetaAchievementRecord& Record : Newly)
	{
		Updated.Achievements.Add(Record);
	}
	return SaveMeta(Updated, OutError);
}

bool FDTMetaStore::RetryPendingCommit(FString& OutError)
{
	if (!bPendingCommit)
	{
		return bWriteBarrierSatisfied;
	}
	return CommitRunEnd(Pending.RunId, Pending.DeathContext, Pending.SurvivedDays,
		Pending.Stats, Pending.bVictory, Pending.EndingId, OutError);
}
