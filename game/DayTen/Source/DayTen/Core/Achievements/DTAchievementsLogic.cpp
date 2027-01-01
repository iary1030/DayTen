#include "DTAchievementsLogic.h"

#include "../../DayTen.h"

namespace
{
	using namespace DTAchievementsLogic;

	/** Verbatim 6x6 table; playful snark only, no HEX and no real place names. */
	const FAchievementDef AchievementTable[] = {
		// A. Survival (6 x Explicit)
		{ TEXT("ACH_A01"), ECategory::Survival, EAchievementHintPolicy::Explicit,
			TEXT("七日不倒"), TEXT("单局生存 >= 7 日"),
			TEXT("活过第 7 日——水还没喝完，算你运气好。") },
		{ TEXT("ACH_A02"), ECategory::Survival, EAchievementHintPolicy::Explicit,
			TEXT("活过第 35 日"), TEXT("单局生存 >= 35 日，进入丧尸末日"),
			TEXT("恭喜，丧尸们表示很遗憾。") },
		{ TEXT("ACH_A03"), ECategory::Survival, EAchievementHintPolicy::Explicit,
			TEXT("六十六日老油条"), TEXT("单局生存 >= 66 日"),
			TEXT("你比墙还耐造，墙表示不服。") },
		{ TEXT("ACH_A04"), ECategory::Survival, EAchievementHintPolicy::Explicit,
			TEXT("累计百日"), TEXT("累计生存 >= 100 日"),
			TEXT("把死亡当成通勤，累计一百天了。") },
		{ TEXT("ACH_A05"), ECategory::Survival, EAchievementHintPolicy::Explicit,
			TEXT("跨年幸存者"), TEXT("累计生存 >= 365 日"),
			TEXT("日历翻了一整圈，你还在这儿囤纸箱。") },
		{ TEXT("ACH_A06"), ECategory::Survival, EAchievementHintPolicy::Explicit,
			TEXT("三十四日没热死"), TEXT("单局生存 >= 11 日且未死于高温"),
			TEXT("高温期结束，你终于不用和太阳讲道理了。") },

		// B. Kills (5 Explicit, 1 Hidden)
		{ TEXT("ACH_B01"), ECategory::Kills, EAchievementHintPolicy::Explicit,
			TEXT("开张第一天"), TEXT("单局击杀 >= 10"),
			TEXT("第一笔生意，丧尸付款方式是躺下。") },
		{ TEXT("ACH_B02"), ECategory::Kills, EAchievementHintPolicy::Explicit,
			TEXT("熟练清仓"), TEXT("累计击杀 >= 50"),
			TEXT("货架清空了，丧尸也清空了，分工明确。") },
		{ TEXT("ACH_B03"), ECategory::Kills, EAchievementHintPolicy::Explicit,
			TEXT("库存清零专家"), TEXT("累计击杀 >= 500"),
			TEXT("统计员已经放弃逐个点数，直接按吨记账。") },
		{ TEXT("ACH_B04"), ECategory::Kills, EAchievementHintPolicy::Explicit,
			TEXT("批量报废"), TEXT("累计击杀 >= 5000"),
			TEXT("你不是在求生，你是在做流水线质检。") },
		{ TEXT("ACH_B05"), ECategory::Kills, EAchievementHintPolicy::Vague,
			TEXT("血月守夜人"), TEXT("守住一次尸潮夜后活过第 35 日"),
			TEXT("墙没倒，你也没倒，血月只能改天再来。") },
		{ TEXT("ACH_B06"), ECategory::Kills, EAchievementHintPolicy::Hidden,
			TEXT("传说级猎手"), TEXT("累计胜利 >= 1 且单局击杀 >= 30"),
			TEXT("觉醒丧尸没写进传记，但你的战绩写了。") },

		// C. Building (5 Explicit, 1 Vague)
		{ TEXT("ACH_C01"), ECategory::Building, EAchievementHintPolicy::Explicit,
			TEXT("第一盏暖光"), TEXT("单局收复据点 >= 1"),
			TEXT("灯亮了，至少今晚不用对着黑墙发呆。") },
		{ TEXT("ACH_C02"), ECategory::Building, EAchievementHintPolicy::Explicit,
			TEXT("半城灯火"), TEXT("单局收复据点 >= 3"),
			TEXT("三处据点亮起来，城市开始有了轮廓。") },
		{ TEXT("ACH_C03"), ECategory::Building, EAchievementHintPolicy::Explicit,
			TEXT("全城点亮"), TEXT("完成一次全图收复胜利"),
			TEXT("全图 S3，钥匙交还给你，别再弄丢了。") },
		{ TEXT("ACH_C04"), ECategory::Building, EAchievementHintPolicy::Explicit,
			TEXT("反复装修"), TEXT("累计 >= 3 局且至少 1 次胜利"),
			TEXT("拆了修、修了拆，装修队比丧尸还熟悉地形。") },
		{ TEXT("ACH_C05"), ECategory::Building, EAchievementHintPolicy::Explicit,
			TEXT("常胜施工队"), TEXT("累计胜利 >= 2"),
			TEXT("两次全图收复，工地终于给你发了安全帽。") },
		{ TEXT("ACH_C06"), ECategory::Building, EAchievementHintPolicy::Vague,
			TEXT("建材收藏家"), TEXT("累计消耗补给 >= 20 次"),
			TEXT("东西都攒着，最后攒成了一座博物馆。") },

		// D. NPC Relations (4 Explicit, 2 Vague)
		{ TEXT("ACH_D01"), ECategory::NpcRelations, EAchievementHintPolicy::Explicit,
			TEXT("也有人挺我"), TEXT("累计 >= 1 局且解锁 >= 1 个结局"),
			TEXT("至少有人记住了你的名字，虽然可能是讣告。") },
		{ TEXT("ACH_D02"), ECategory::NpcRelations, EAchievementHintPolicy::Vague,
			TEXT("被背刺也是一种经历"), TEXT("触发背叛结局 E09"),
			TEXT("信任下降时系统提醒过，你选择了'他不会的'。") },
		{ TEXT("ACH_D03"), ECategory::NpcRelations, EAchievementHintPolicy::Explicit,
			TEXT("邻里往来"), TEXT("已见结局 >= 5"),
			TEXT("街坊间的八卦传播速度比尸潮还快。") },
		{ TEXT("ACH_D04"), ECategory::NpcRelations, EAchievementHintPolicy::Explicit,
			TEXT("这城有人味"), TEXT("累计胜利 >= 1 且累计死亡 >= 1"),
			TEXT("赢过也输过，城里的灯总算没白亮。") },
		{ TEXT("ACH_D05"), ECategory::NpcRelations, EAchievementHintPolicy::Hidden,
			TEXT("收复日的盟友"), TEXT("累计胜利 >= 1 且累计生存 >= 35 日"),
			TEXT("清点人数时，站着的比躺下的多，这就够了。") },
		{ TEXT("ACH_D06"), ECategory::NpcRelations, EAchievementHintPolicy::Vague,
			TEXT("熟面孔"), TEXT("累计 >= 10 局"),
			TEXT("丧尸都认得你的脚步声了，算半个熟人。") },

		// E. Deaths (4 Vague, 2 Hidden) -- consumes Meta.EndingsSeen[]
		{ TEXT("ACH_E01"), ECategory::Deaths, EAchievementHintPolicy::Vague,
			TEXT("死得其所"), TEXT("触发第 1 个结局"),
			TEXT("第一份死法档案归档，策划终于松了口气。") },
		{ TEXT("ACH_E02"), ECategory::Deaths, EAchievementHintPolicy::Vague,
			TEXT("花样去世"), TEXT("已见结局 >= 5"),
			TEXT("死法种类比衣柜里的衣服还多。") },
		{ TEXT("ACH_E03"), ECategory::Deaths, EAchievementHintPolicy::Vague,
			TEXT("死法图鉴半册"), TEXT("已见结局 >= 10"),
			TEXT("翻到这一页需要一点创意，也需要一点倒霉。") },
		{ TEXT("ACH_E04"), ECategory::Deaths, EAchievementHintPolicy::Hidden,
			TEXT("结局收集者"), TEXT("解锁全部 15 个结局"),
			TEXT("十五种死法集齐，系统连台词都写不过你了。") },
		{ TEXT("ACH_E05"), ECategory::Deaths, EAchievementHintPolicy::Vague,
			TEXT("差三步"), TEXT("触发脱水结局 E12"),
			TEXT("水在背后十米，你差三步，剧本也差三步。") },
		{ TEXT("ACH_E06"), ECategory::Deaths, EAchievementHintPolicy::Hidden,
			TEXT("效率最高的失败"), TEXT("触发囤货意外结局 E13"),
			TEXT("游戏还没开始你就结束了，连加载条都替你尴尬。") },

		// F. Collection / misc (4 Explicit, 1 Vague, 1 Hidden)
		{ TEXT("ACH_F01"), ECategory::Collection, EAchievementHintPolicy::Explicit,
			TEXT("第一口补给"), TEXT("累计消耗补给 >= 1"),
			TEXT("终于想起来食物和水是能用的，不是摆设。") },
		{ TEXT("ACH_F02"), ECategory::Collection, EAchievementHintPolicy::Explicit,
			TEXT("补给鉴赏家"), TEXT("累计消耗补给 >= 25"),
			TEXT("压缩饼干吃出仪式感，也算一门手艺。") },
		{ TEXT("ACH_F03"), ECategory::Collection, EAchievementHintPolicy::Explicit,
			TEXT("空间大亨"), TEXT("累计 >= 5 局"),
			TEXT("封存格不够用了，建议把箱子也封存进去。") },
		{ TEXT("ACH_F04"), ECategory::Collection, EAchievementHintPolicy::Explicit,
			TEXT("昆虫学家"), TEXT("累计昆虫计数 >= 100"),
			TEXT("虫子按单体判定，你的笔记也按单体记录。") },
		{ TEXT("ACH_F05"), ECategory::Collection, EAchievementHintPolicy::Vague,
			TEXT("老主顾"), TEXT("累计 >= 10 局"),
			TEXT("重开键被按得比 E 键还熟，熟练得有点心酸。") },
		{ TEXT("ACH_F06"), ECategory::Collection, EAchievementHintPolicy::Hidden,
			TEXT("全档归档"), TEXT("已见结局 >= 15 且已解锁成就 >= 30"),
			TEXT("存档塞满了，成就感也塞满了，可以出门透口气了。") }
	};

	bool ConditionMet(const FString& Id, const FMetaSlot& Meta,
		const FRunSlot& Run, int32 InEndingTotal)
	{
		const int32 RunDay = FMath::Max(0, Run.Day);
		const int32 Seen = Meta.EndingsSeen.Num();
		const bool bHeatDeath = Run.DeathContext.CauseTag == FName(TEXT("Disaster.Heat"));
		const auto bHasEnding = [&Meta](const TCHAR* EndId)
		{
			return Meta.EndingsSeen.Contains(EndId);
		};

		if (Id == TEXT("ACH_A01")) { return RunDay >= 7; }
		if (Id == TEXT("ACH_A02")) { return RunDay >= 35; }
		if (Id == TEXT("ACH_A03")) { return RunDay >= 66; }
		if (Id == TEXT("ACH_A04")) { return Meta.TotalSurvivedDays >= 100; }
		if (Id == TEXT("ACH_A05")) { return Meta.TotalSurvivedDays >= 365; }
		if (Id == TEXT("ACH_A06")) { return RunDay >= 11 && !bHeatDeath; }

		if (Id == TEXT("ACH_B01")) { return Run.Stats.Kills >= 10; }
		if (Id == TEXT("ACH_B02")) { return Meta.Counters.TotalKills >= 50; }
		if (Id == TEXT("ACH_B03")) { return Meta.Counters.TotalKills >= 500; }
		if (Id == TEXT("ACH_B04")) { return Meta.Counters.TotalKills >= 5000; }
		if (Id == TEXT("ACH_B05")) { return RunDay >= 36; }
		if (Id == TEXT("ACH_B06")) { return Meta.Counters.TotalVictories >= 1 && Run.Stats.Kills >= 30; }

		if (Id == TEXT("ACH_C01")) { return Run.Stats.SitesRecovered >= 1; }
		if (Id == TEXT("ACH_C02")) { return Run.Stats.SitesRecovered >= 3; }
		if (Id == TEXT("ACH_C03")) { return Meta.Counters.TotalVictories >= 1; }
		if (Id == TEXT("ACH_C04")) { return Meta.TotalRuns >= 3 && Meta.Counters.TotalVictories >= 1; }
		if (Id == TEXT("ACH_C05")) { return Meta.Counters.TotalVictories >= 2; }
		if (Id == TEXT("ACH_C06")) { return Meta.Counters.TotalCollectedDays >= 20; }

		if (Id == TEXT("ACH_D01")) { return Meta.TotalRuns >= 1 && Seen >= 1; }
		if (Id == TEXT("ACH_D02")) { return bHasEnding(TEXT("E09")); }
		if (Id == TEXT("ACH_D03")) { return Seen >= 5; }
		if (Id == TEXT("ACH_D04")) { return Meta.Counters.TotalVictories >= 1 && Meta.Counters.TotalDeaths >= 1; }
		if (Id == TEXT("ACH_D05")) { return Meta.Counters.TotalVictories >= 1 && Meta.TotalSurvivedDays >= 35; }
		if (Id == TEXT("ACH_D06")) { return Meta.TotalRuns >= 10; }

		if (Id == TEXT("ACH_E01")) { return Seen >= 1; }
		if (Id == TEXT("ACH_E02")) { return Seen >= 5; }
		if (Id == TEXT("ACH_E03")) { return Seen >= 10; }
		if (Id == TEXT("ACH_E04")) { return Seen >= InEndingTotal; }
		if (Id == TEXT("ACH_E05")) { return bHasEnding(TEXT("E12")); }
		if (Id == TEXT("ACH_E06")) { return bHasEnding(TEXT("E13")); }

		if (Id == TEXT("ACH_F01")) { return Meta.Counters.TotalCollectedDays >= 1; }
		if (Id == TEXT("ACH_F02")) { return Meta.Counters.TotalCollectedDays >= 25; }
		if (Id == TEXT("ACH_F03")) { return Meta.TotalRuns >= 5; }
		if (Id == TEXT("ACH_F04")) { return Meta.Counters.TotalInsectKills >= 100; }
		if (Id == TEXT("ACH_F05")) { return Meta.TotalRuns >= 10; }
		if (Id == TEXT("ACH_F06")) { return Seen >= InEndingTotal && Meta.Achievements.Num() >= 30; }

		return false;
	}
}

namespace DTAchievementsLogic
{
	const TArray<FAchievementDef>& AllAchievements()
	{
		static TArray<FAchievementDef> Table;
		if (Table.IsEmpty())
		{
			for (const FAchievementDef& Def : AchievementTable)
			{
				Table.Add(Def);
			}
		}
		return Table;
	}

	int32 Count()
	{
		return UE_ARRAY_COUNT(AchievementTable);
	}

	int32 CountForCategory(ECategory Category)
	{
		int32 Total = 0;
		for (const FAchievementDef& Def : AchievementTable)
		{
			if (Def.Category == Category) { ++Total; }
		}
		return Total;
	}

	const FAchievementDef* DefForId(const FString& Id)
	{
		for (const FAchievementDef& Def : AchievementTable)
		{
			if (Def.Id == Id) { return &Def; }
		}
		return nullptr;
	}

	const TCHAR* CategoryCode(ECategory Category)
	{
		switch (Category)
		{
		case ECategory::Survival:     return TEXT("A");
		case ECategory::Kills:        return TEXT("B");
		case ECategory::Building:     return TEXT("C");
		case ECategory::NpcRelations: return TEXT("D");
		case ECategory::Deaths:       return TEXT("E");
		case ECategory::Collection:   return TEXT("F");
		default:                      return TEXT("?");
		}
	}

	const TCHAR* CategoryName(ECategory Category)
	{
		switch (Category)
		{
		case ECategory::Survival:     return TEXT("SURVIVAL");
		case ECategory::Kills:        return TEXT("KILLS");
		case ECategory::Building:     return TEXT("BUILDING");
		case ECategory::NpcRelations: return TEXT("NPC RELATIONS");
		case ECategory::Deaths:       return TEXT("DEATHS");
		case ECategory::Collection:   return TEXT("COLLECTION/MISC");
		default:                      return TEXT("UNKNOWN");
		}
	}

	const TCHAR* HintPolicyName(EAchievementHintPolicy Policy)
	{
		switch (Policy)
		{
		case EAchievementHintPolicy::Explicit: return TEXT("EXPLICIT");
		case EAchievementHintPolicy::Vague:    return TEXT("VAGUE");
		case EAchievementHintPolicy::Hidden:   return TEXT("HIDDEN");
		default:                               return TEXT("UNKNOWN");
		}
	}

	void HintPolicyCounts(int32& OutExplicit, int32& OutVague, int32& OutHidden)
	{
		OutExplicit = 0;
		OutVague = 0;
		OutHidden = 0;
		for (const FAchievementDef& Def : AchievementTable)
		{
			switch (Def.HintPolicy)
			{
			case EAchievementHintPolicy::Explicit: ++OutExplicit; break;
			case EAchievementHintPolicy::Vague:    ++OutVague; break;
			case EAchievementHintPolicy::Hidden:   ++OutHidden; break;
			}
		}
	}

	bool IsUnlocked(const FMetaSlot& Meta, const FString& Id)
	{
		for (const FMetaAchievementRecord& Rec : Meta.Achievements)
		{
			if (Rec.AchId == Id) { return true; }
		}
		return false;
	}

	void ApplyRunStatsToCounters(FMetaCounters& Counters,
		const FRunStats& Stats, bool bVictory)
	{
		Counters.TotalKills += FMath::Max(0, Stats.Kills);
		Counters.TotalCollectedDays += FMath::Max(0, Stats.SuppliesConsumed);
		Counters.TotalDeaths += bVictory ? 0 : 1;
		Counters.TotalVictories += bVictory ? 1 : 0;
	}

	TArray<FMetaAchievementRecord> EvaluateAchievements(
		const FMetaSlot& Meta, const FRunSlot& Run, int64 NowEpoch)
	{
		TArray<FMetaAchievementRecord> Newly;
		for (const FAchievementDef& Def : AchievementTable)
		{
			if (IsUnlocked(Meta, Def.Id)) { continue; }
			if (!ConditionMet(Def.Id, Meta, Run, EndingTotal)) { continue; }
			FMetaAchievementRecord Rec;
			Rec.AchId = Def.Id;
			Rec.UnlockedAtEpoch = NowEpoch;
			Rec.Progress = 1.0f;
			Newly.Add(MoveTemp(Rec));
		}
		return Newly;
	}

	FString FormatPanelLine(const FAchievementDef& Def, const FMetaSlot& Meta,
		int32 InEndingTotal)
	{
		const bool bUnlocked = IsUnlocked(Meta, Def.Id);
		if (bUnlocked)
		{
			return FString::Printf(TEXT("[<X>] %s %s | %s"),
				*Def.Id, *Def.Title, *Def.Snark);
		}
		switch (Def.HintPolicy)
		{
		case EAchievementHintPolicy::Hidden:
			return FString::Printf(TEXT("[   ] %s ??? | HIDDEN"), *Def.Id);
		case EAchievementHintPolicy::Vague:
			return FString::Printf(TEXT("[   ] %s %s | ???"),
				*Def.Id, *Def.Title);
		default:
			if (Def.Id == TEXT("ACH_E04"))
			{
				return FString::Printf(TEXT("[   ] %s %s | %s (%d/%d)"),
					*Def.Id, *Def.Title, *Def.Condition,
					Meta.EndingsSeen.Num(), InEndingTotal);
			}
			return FString::Printf(TEXT("[   ] %s %s | %s"),
				*Def.Id, *Def.Title, *Def.Condition);
		}
	}

	FString BuildAsciiPanelLine(const FMetaSlot& Meta)
	{
		return FString::Printf(TEXT("ACHIEVEMENTS %d/%d | ENDINGS %d/%d | RUNS %d | DAYS %d"),
			Meta.Achievements.Num(), Count(), Meta.EndingsSeen.Num(), EndingTotal,
			Meta.TotalRuns, Meta.TotalSurvivedDays);
	}
}
