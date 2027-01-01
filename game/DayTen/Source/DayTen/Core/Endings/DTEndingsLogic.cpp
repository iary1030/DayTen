#include "DTEndingsLogic.h"

namespace
{
	/** Verbatim GDD section 6 snarky text table (playful, no real place names). */
	const DTEndingsLogic::FEndingDef EndingTable[] = {
		{ TEXT("E00"), TEXT("UNPREPARED"),
			TEXT("你死了。具体点说，是以一种连系统都没准备好台词的方式。策划正在连夜补文案，请先重开。") },
		{ TEXT("E01"), TEXT("HUMAN DRIED SPECIMEN"),
			TEXT("你被热浪烤成了人形风干标本。遮阳棚就在五米外，你当时觉得\"再收一个箱子就过去\"。景观很美，你很像标本。") },
		{ TEXT("E02"), TEXT("PHYSICS WON"),
			TEXT("洪水冲垮了你修了三次的墙。墙代表了你的坚持，洪水代表了物理。物理赢了，它一向如此。") },
		{ TEXT("E03"), TEXT("QUIET SCULPTURE"),
			TEXT("你冻成了城里最安静的雕塑。火源就在背包里——但冻僵的手指也忘了怎么打开背包。这叫对称性。") },
		{ TEXT("E04"), TEXT("DAY THIRTY FIVE"),
			TEXT("第 35 天，丧尸来了。你囤了 34 天的物资，唯独没囤\"跑\"这个技能。它们跑了，你没有。") },
		{ TEXT("E05"), TEXT("GRADUATION THESIS"),
			TEXT("你被一只 0 级丧尸挠死了。它今天刚学会走路，你是它的毕业答辩。恭喜，你通过了。") },
		{ TEXT("E06"), TEXT("ACCUMULATION GAP"),
			TEXT("死在 5 级丧尸爪下。它吞噬了 310 个同类才长这么大，你只吞噬了便利店货架。差距，是积累出来的。") },
		{ TEXT("E07"), TEXT("FOUR LEGS WIN"),
			TEXT("你被畸变犬追了三条街。它四条腿，你两条；它不累，你中途还停下来看了眼地图。合理。") },
		{ TEXT("E08"), TEXT("SINGLE-ENTITY RULE"),
			TEXT("你想'触摸收取'一只蚀甲虫，手指伸出去才想起：变异体不可收取。虫子没想起这规矩，它直接收了你的手指——而且按单体判定，很守规矩。") },
		{ TEXT("E09"), TEXT("TRUST LOG"),
			TEXT("最信任的盟友给了你背后一刀。翻因果日志，一切从你抢了他三块建材那天开始。系统提示过'信任下降'，你选择了'他不会的'。") },
		{ TEXT("E10"), TEXT("THIRD WAVE"),
			TEXT("血月尸潮第三波，你的墙倒了。你提前 9 天修墙，也提前 9 天知道墙会倒——只是没想到是第三波。血月很美，你没心情看。") },
		{ TEXT("E11"), TEXT("TUITION FEE"),
			TEXT("你养的高等级丧尸终于反过来养了你——它掉的高级晶核你还没捡到，它先把你捡走了。'养怪刷核'是门学费昂贵的课。") },
		{ TEXT("E12"), TEXT("THREE STEPS SHORT"),
			TEXT("第 3 天，你渴死了。水就在你背后十米。十米，大约是半个身位加三步，你差三步。") },
		{ TEXT("E13"), TEXT("EFFICIENT FAILURE"),
			TEXT("第 0 天，你把半个超市塞进了背包。背包不干了，你也就不干了。游戏甚至还没开始，你却已经结束了——这是效率最高的一种失败。") },
		{ TEXT("E14"), TEXT("PACKED FOR THE AFTERLIFE"),
			TEXT("你饿死了。背包里塞着三天的口粮，你一路扛着它们、舍不得吃，终于把它们完整地带进了来世。它们现在归你了，你却用不上了。") }
	};

	const DTEndingsLogic::FEndingDef* FindDef(const FString& Id)
	{
		for (const DTEndingsLogic::FEndingDef& Def : EndingTable)
		{
			if (Def.Id == Id) { return &Def; }
		}
		return nullptr;
	}

	DTEndingsLogic::FEndingResolution Make(const TCHAR* Id, DTEndingsLogic::EPriorityTier Tier)
	{
		DTEndingsLogic::FEndingResolution Res;
		Res.EndId = Id;
		Res.Tier = Tier;
		const DTEndingsLogic::FEndingDef* Def = FindDef(Id);
		Res.Text = Def ? Def->Text : FString();
		return Res;
	}

	bool IsApocalypsePhase(FName Phase)
	{
		return Phase == FName(TEXT("PostDay35")) || Phase == FName(TEXT("HordeNight"));
	}

	bool IsHighLevelEnemy(int32 EnemyLevelHint)
	{
		return EnemyLevelHint >= 4;
	}
}

namespace DTEndingsLogic
{
	const TArray<FEndingDef>& AllEndings()
	{
		static TArray<FEndingDef> Table;
		if (Table.IsEmpty())
		{
			for (const FEndingDef& Def : EndingTable)
			{
				Table.Add(Def);
			}
		}
		return Table;
	}

	int32 EndingCount()
	{
		return UE_ARRAY_COUNT(EndingTable);
	}

	bool IsValidEndingId(const FString& Id)
	{
		return FindDef(Id) != nullptr;
	}

	FString TextForEnding(const FString& Id)
	{
		const FEndingDef* Def = FindDef(Id);
		return Def ? Def->Text : FString();
	}

	FString TitleForEnding(const FString& Id)
	{
		const FEndingDef* Def = FindDef(Id);
		return Def ? Def->Title : FString();
	}

	FEndingResolution ResolveEnding(const FDeathContext& Death,
		int32 EnemyLevelHint, int32 HordeWaveIndex)
	{
		const FName Cause = Death.CauseTag;
		const FName Phase = Death.Phase;
		const int32 Day = Death.Day;

		// Tier 1: exclusive (cause + phase + specific day segment).
		if (Cause == FName(TEXT("Disaster.Heat")) && Phase == FName(TEXT("Heat")) &&
			Day >= 4 && Day <= 10)
		{
			return Make(TEXT("E01"), EPriorityTier::Exclusive);
		}
		if (Cause == FName(TEXT("Disaster.Flood")) && Phase == FName(TEXT("Flood")) &&
			Day >= 13 && Day <= 22)
		{
			return Make(TEXT("E02"), EPriorityTier::Exclusive);
		}
		if (Cause == FName(TEXT("Disaster.Cold")) && Phase == FName(TEXT("Ice")) &&
			Day >= 25 && Day <= 34)
		{
			return Make(TEXT("E03"), EPriorityTier::Exclusive);
		}
		if (Cause == FName(TEXT("Combat.Zombie")) && IsApocalypsePhase(Phase) && Day == 35)
		{
			return Make(TEXT("E04"), EPriorityTier::Exclusive);
		}
		if (Cause == FName(TEXT("Combat.Zombie")) && IsApocalypsePhase(Phase) &&
			Day >= 55 && IsHighLevelEnemy(EnemyLevelHint))
		{
			return Make(TEXT("E06"), EPriorityTier::Exclusive);
		}
		if (Cause == FName(TEXT("Horde.Group")) && Phase == FName(TEXT("HordeNight")) &&
			HordeWaveIndex >= 3)
		{
			return Make(TEXT("E10"), EPriorityTier::Exclusive);
		}
		if (IsHighLevelEnemy(EnemyLevelHint) && Day >= 35 &&
			Cause.ToString().StartsWith(TEXT("Combat.")))
		{
			return Make(TEXT("E11"), EPriorityTier::Exclusive);
		}
		if (Cause == FName(TEXT("Survival.Thirst")) && Day >= 1 && Day <= 10)
		{
			return Make(TEXT("E12"), EPriorityTier::Exclusive);
		}
		if (Cause == FName(TEXT("Survival.OverloadDay0")) && Day == 0)
		{
			return Make(TEXT("E13"), EPriorityTier::Exclusive);
		}

		// Tier 2: cause + phase.
		if (Cause == FName(TEXT("Combat.Zombie")) && IsApocalypsePhase(Phase) &&
			EnemyLevelHint == 0)
		{
			return Make(TEXT("E05"), EPriorityTier::CauseAndPhase);
		}
		if (Cause == FName(TEXT("Combat.MutantAnimal")) && IsApocalypsePhase(Phase))
		{
			return Make(TEXT("E07"), EPriorityTier::CauseAndPhase);
		}
		if (Cause == FName(TEXT("Combat.MutantInsect")) && IsApocalypsePhase(Phase))
		{
			return Make(TEXT("E08"), EPriorityTier::CauseAndPhase);
		}
		if (Cause == FName(TEXT("Horde.Group")) && Phase == FName(TEXT("HordeNight")))
		{
			return Make(TEXT("E10"), EPriorityTier::CauseAndPhase);
		}

		// Tier 3: cause only.
		if (Cause == FName(TEXT("Combat.Npc")) || Cause == FName(TEXT("Social.Betrayal")))
		{
			return Make(TEXT("E09"), EPriorityTier::CauseOnly);
		}
		if (Cause == FName(TEXT("Survival.Hunger")))
		{
			return Make(TEXT("E14"), EPriorityTier::CauseOnly);
		}
		if (Cause == FName(TEXT("Survival.Thirst")))
		{
			return Make(TEXT("E12"), EPriorityTier::CauseOnly);
		}
		if (Cause == FName(TEXT("Survival.OverloadDay0")))
		{
			return Make(TEXT("E13"), EPriorityTier::CauseOnly);
		}
		if (Cause == FName(TEXT("Combat.Zombie")) && EnemyLevelHint == 0)
		{
			return Make(TEXT("E05"), EPriorityTier::CauseOnly);
		}
		if (Cause == FName(TEXT("Combat.Zombie")) && IsHighLevelEnemy(EnemyLevelHint))
		{
			return Make(TEXT("E06"), EPriorityTier::CauseOnly);
		}
		if (Cause == FName(TEXT("Combat.MutantAnimal")))
		{
			return Make(TEXT("E07"), EPriorityTier::CauseOnly);
		}
		if (Cause == FName(TEXT("Combat.MutantInsect")))
		{
			return Make(TEXT("E08"), EPriorityTier::CauseOnly);
		}

		// Tier 4: phase fallback -> most specific phase-flavoured existing ending.
		if (Phase == FName(TEXT("Heat")) && Day >= 4 && Day <= 10)
		{
			return Make(TEXT("E01"), EPriorityTier::PhaseFallback);
		}
		if (Phase == FName(TEXT("Flood")) && Day >= 13 && Day <= 22)
		{
			return Make(TEXT("E02"), EPriorityTier::PhaseFallback);
		}
		if (Phase == FName(TEXT("Ice")) && Day >= 25 && Day <= 34)
		{
			return Make(TEXT("E03"), EPriorityTier::PhaseFallback);
		}
		if (IsApocalypsePhase(Phase))
		{
			return Make(TEXT("E04"), EPriorityTier::PhaseFallback);
		}
		if (Phase == FName(TEXT("Day0")))
		{
			return Make(TEXT("E13"), EPriorityTier::PhaseFallback);
		}

		// Tier 5: universal default.
		return Make(TEXT("E00"), EPriorityTier::Default);
	}

	FString BuildAsciiCodexLine(const TArray<FString>& EndingsSeen)
	{
		TArray<FString> Unique;
		for (const FString& Id : EndingsSeen)
		{
			if (IsValidEndingId(Id)) { Unique.AddUnique(Id); }
		}
		Unique.Sort();
		return FString::Printf(TEXT("CODEX %d/%d %s"),
			Unique.Num(), EndingCount(),
			Unique.Num() > 0 ? *FString::Join(Unique, TEXT(" ")) : TEXT("???"));
	}
}
