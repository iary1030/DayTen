# Epic 拆分与首个冲刺计划 ·《第十日》(Day Ten)

| 项 | 内容 |
|---|---|
| 文档类型 | Phase 4 预制作 · 主理人综合产物（Epic & Sprint 01） |
| 版本 | v1.0 |
| 作者 | 游承峰 · 主理人 / 制作编排（综合三份规格） |
| 综合输入 | `ux-spec.md` v1.0（8 界面）、`asset-spec.md` v1.0（8 类 34 卡）、`vertical-slice-plan.md` v1.0（Slice A–D + 6 spike + 129 Story 点） |
| 编排依据 | 概念 v3.3（D1–D48）、GDD 13 份、架构 9 份、控制清单 §4 门禁、架构评审 §7 |
| 纪律 | 本轮只出规格与计划、不落地代码；不新增 IF（止于 IF-6）；D47 固定成本 100+1；D48 任务计时不冻结；零新增色相（裁定 E/E-1）；合规虚构化一票否决 |

> **阶段定位**：Phase 1/2/3 + 扩张 + D47/D48 全部 PASS，Phase 4 三份规格已交付并经主理人跨成员一致性核验。**本文档 = Phase 4 收口产物**，向下承接 Phase 5 制作。所有工期/点数为建议初值，Phase 5 冲刺规划时由团队细化。

---

## 1. Phase 4 交付物总览与一致性核验

| 产物 | 路径 | 规模 | 一致性核验 |
|---|---|---|---|
| UX 规格 | `docs/preproduction/ux-spec.md` | 8 界面（S1–S8）、6 章 | ✅ D47 口径逐字正确、零新增 IF、零 HEX、字段全来自 IF-1~IF-6 + 本地存档 |
| 资产规格 | `docs/preproduction/asset-spec.md` | 8 类 34 卡（首批 20） | ✅ AG_ 命名、零新增色相、两族等级视觉隔离、R-4 第四类冠环、与 ux-spec 组件对位 |
| 垂直切片计划 | `docs/preproduction/vertical-slice-plan.md` | Slice A–D + 6 spike、129 点 | ✅ Slice 遵循四波次依赖、群集 AI 回退已拍板、p95 全指标、证据路径齐备 |

**主理人在核验中闭环的跨成员问题（均已定点修复，非成员本轮产物改动）**：
1. **D45 遗留冲突**（4 处）：`art-bible.md` §7.2 T1 层、`art-bible.md` §7.2 一致性说明、`00-system-decomposition.md` SYS-09、`06-disaster-system.md` §7-3 —— 全部由"砍口渴/简化饱食度"旧口径改为"D45 恢复、独立双值、归零致死"。
2. **D48 新拍板**：禁止空间"任务计时照常走、不冻结"—— `01-space-anomaly-system.md` §7-3/§9 待办回写，概念文档新增 §8.2.10 登记。
3. **`enemy.awakened[]` 字段差异过时留痕**（3 处）：`art-bible-r4-addendum.md` 字段表/差异提示、`accessibility-standard-spec.md` §4.1/§风险表 —— 02/03 GDD §5 实际已统一为 4 字段（含 abilityId），清理旧"02 三字段"提示，保留字段缺失时的文字降级容错。
4. **ux-spec §5 Q-UX1/Q-UX2**：标记为已关闭（上述第 1 项已修复），Q-UX3/4/5/6 按既有拍板处理。

---

## 2. Epic 拆分（Phase 5 制作全景）

> 按垂直切片的技术依赖切成 6 个 Epic。Epic 内部 Story 粒度到"可独立验收"，点数为建议初值。编号 `E-P0x`。

### E0 · 平台与合规底座（Foundation & Compliance）
| Story | 内容 | 点 | 依赖 |
|---|---|---:|---|
| E0-1 | FND-Clock 唯一时钟 + FGameTimeSlice 广播 + 具名 RNG（ADR-001） | 5 | — |
| E0-2 | FND-Contracts：IF-1~IF-6 契约冻结 + 复合视图复用 + 单测 | 5 | — |
| E0-3 | FND-DataConfig：四旋钮同源 + 固定成本参数 + 饱和阈值（ADR-005） | 3 | E0-1 |
| E0-4 | CI 合规审计器 `tests/ci/compliance_gate.sh` + 虚构词库 + 域名白名单 | 5 | — |
| E0-5 | 证据路径目录 + p95 工具链 / Insights channel 约定 | 3 | — |
| E0-6 | 本地 meta 存档 A/B 双缓冲 + 校验和（架构附录 01） | 5 | E0-2 |
| | **小计** | **23** | 对应 Slice A 前置 + 公共支撑 |

### Epic-1 · 前 34 日可玩基线（对应 Slice A · W0）
| Story | 内容 | 点 |
|---|---|---:|
| 1.1 | CORE-Disaster：三灾相位 + IF-2（禁硬编码天数）+ 休整期状态 | 6 |
| 1.2 | CORE-Space：禁止空间 timeScale=0 + 零动效 + 灵泉触摸收取（R-1 entityClaim） | 8 |
| 1.3 | 生存数值 6 项（D45）+ 两级文字预警 + CORE-Survival 固定步衰减 | 5 |
| 1.4 | 主 HUD（S1）+ 双空间面板（S3）UI 按 ux-spec 接入（只读 IF 快照） | 5 |
| 1.5 | 合规截图基线 + 禁止空间零动效纳入截图基线 | 3 |
| | **小计** | **27** |

### Epic-2 · 晶核经济与异能（对应 Slice B · W1）
> 承接 D47 固定成本与 R-2 抢夺四旋钮，是全项目技术风险最高的经济枢纽。

| Story | 主要工作 | 点 |
|---|---|---|
| 2.1 | CORE-AbilityNuclei / IF-6 十类字段 + L(N) 分栏复合视图 | 8 |
| 2.2 | 解锁/升级事务：`U_unlock` + 固定 100 L(N)+1 L(N+1)、无抵扣、主体/引子分别校验 | 5 |
| 2.3 | 抢夺事务四边界（保护期/冷却/单次上限/locked 库存）+ raidLog[] 必写 | 5 |
| 2.4 | S2 异能/晶核面板 UX 落地（主体/引子分行、门槛来源提示、抢夺事件提示） | 3 |
| 2.5 | Spike-6 D47 门槛链经济平衡（B 段成本断言 + 前期空窗 playtest） | 8 |
| | **小计** | **29** |

### Epic 3 · 社会与接口张力（Slice C · W2）
| Story | 主要工作 | 点 |
|---|---|---:|
| 3.1 | CORE-Social 结构体池 + 稀疏关系 O(N·K) + 32 桶错峰 + Tier A/B/C | 8 |
| 3.2 | 背叛因果链（负面记忆/仇恨来源）+ 20 次抽测可追溯 | 5 |
| 3.3 | IF-1↔IF-5 独立性（尸潮方向 vs NPC 攻击预警不合并） | 3 |
| 3.4 | NPC 觉醒异能只升级已觉醒的一种（D38）+ 搞笑异能喜剧性保留 | 5 |
| 3.5 | Spike-1 群集 AI（MassEntity/StateTree+GAS；失败回退 C++/HISM，已拍板） | 8 |
| | **小计** | **29** |

### Epic 4 · 成长、尸潮与终局（Slice D · W3+W4 接缝）
| Story | 主要工作 | 点 |
|---|---|---:|
| 4.1 | CORE-Growth 完整：吞噬 ×2 曲线、觉醒固定时间步、四旋钮同源 | 8 |
| 4.2 | CORE-Horde IF-1 + 三灾 Data Layer 覆盖层 + CORE-City IF-3 + 终局接缝 | 8 |
| 4.3 | 饱和遥测 + 同屏单位/天灾切换 p95 收敛 + 四旋钮同源检查 | 5 |
| — | （Slice D 与 Spike-6 联动验证 D47 门槛链） | — |
| — | **小计** | **21** |

### Epic 5 · 技术 spike 前置（横向，P0 优先）
| Story | 目的 / 回退 | 点 |
|---|---|---:|
| Spike-2 UE5 版本钉定（**最前置**） | API 兼容矩阵，结论登记 VERSION.md/ADR 才解禁；当前通用 UE5 API | 3 |
| Spike-3 骨骼网格 Nanite | 失败回退非 Nanite + HISM + 手动 LOD | 5 |
| Spike-4 MVVM 插件 | 失败回退自研 UObject ViewModel | 3 |
| Spike-5 软件 Lumen 回退 | 降粒子/Nanite 密度 | 5 |
| 群集 AI（Spike-1）已并入 Epic 3 | 失败回退 C++ Agent + HISM | — |
| — | **小计** | **16** |

### Epic 6 · UI / 资产 / 内容实现（横向，承接三份规格）
| Story | 来源规格 | 点（估） |
|---|---|---:|
| 8 界面 UMG + ViewModel（只读消费 IF 快照） | ux-spec S1–S8 | 21 |
| 首批 20 张 First Sprint 资产（AG_ 命名、参数化） | asset-spec §2 | 24 |
| meta 存档（成就/结局图鉴/死亡上下文，A/B 双缓冲） | 扩张附录 01 | 13 |
| — | **小计** | **58** |

> **总规模**：Epic 1–4（Slice A–D 主链）≈ 89 点 + Epic 5 spike 16 点 + Epic 6 UI/资产/内容 58 点 ≈ **163 点**（垂直切片计划 129 点 + UI/资产/存档实现，均为建议初值，Phase 5 细化）。

---

## 3. 首个冲刺（Sprint 01）Backlog

> **冲刺目标**：打通"Slice A 前门禁"——唯一全局时钟 + IF 契约冻结 + 合规审计器接入 CI + 第 0~34 日天灾基线可玩。这是所有后续系统的地基，必须先立。
> **容量**：以 34 点计（建议初值，团队按实际人力调整）。**Spike-2（UE5 版本）排在最前**，3 点。

| # | Story | Epic | 点 | 验收标准（DoD） |
|---|---|---|---:|---|
| 1 | Spike-2 UE5 版本钉定 | 5 | 3 | 通用 API 兼容矩阵通过；结论登记 VERSION.md 或新 ADR；后续 Story 解禁 |
| 2 | FND-Clock 唯一时钟（UWorldSubsystem） | 1 | 5 | 60fps/144fps 下游戏日推进一致；具名 RNG；`clock_tick.test.cpp` 通过 |
| 3 | FND-Contracts IF-1~IF-6 快照 + 委托 | 1 | 5 | 一 IF 一产出方；IF-6 不声明 SpaceLevel；`if_contracts.spec.cpp` 通过 |
| 4 | FND-DataConfig 集中旋钮 | 1 | 3 | D47 固定成本 100+1、四旋钮、awaken_eval_step 集中；无散落魔数 |
| 5 | CORE-Disaster IF-2（三灾相位） | 1 | 5 | 34 日周期正确；休整期状态；UI 不硬编码天数；天灾切换单帧 ≤33ms |
| 6 | CORE-Space IF-4（双空间） | 1 | 5 | 禁止空间 timeScale=0/活物禁入/零动效；灵泉触摸收取；entityClaim 互斥；截图基线含零动效检查 |
| 7 | 合规审计器接入 CI | 1 | 5 | CI 失败即阻断；虚构词库 + 域名白名单（仅腾讯/高德/百度/天地图）；零可用 API Key；`compliance_gate.sh` 通过 |
| 8 | 首批 UI 骨架（S1 主 HUD + S3 双空间面板） | 6 | 3 | 只读消费 IF-2/IF-4；文字+数字+形状多通道；D45 六项生存数值（含口渴/饱食度） |
| — | **合计** | — | **34** | — |

**Sprint 01 完成 Definition of Done**：控制清单 §4 "Slice A 前"门禁全绿——时钟/IF-4/IF-2 单测通过、合规审计器在 CI 运行、禁止空间零动效纳入截图基线。达标后方可进 Sprint 02（Slice B：晶核经济）。

### 3.1 Sprint 02 执行登记（已收口）

> **范围**：Epic-2 Story 2.1–2.4（Slice B 晶核经济）+ Slice C R-2 闭环（CORE-Social 订阅 `OnNucleiRaided` → IF-5 `attack.alert`）。Story 2.5 与 Spike-6 playtest 按 D51 后置到 Content/cook 后。
> **结果**：UE 5.5.4 编译 PASS；自动化单测 **9/9 PASS**，`EXIT CODE 0`；D49–D51 裁决登记于概念文档 §8.2.11；合规门与 GitHub Actions 分支保护三要素实证闭环（见 `docs/setup/ci-branch-protection-postmortem.md`）。
> **基线提交**：`6ba52a5`。

### 3.2 Sprint 03 Backlog（Epic 3 · 完整社会模拟）

> **冲刺目标**：把 `CORE-Social` 从「仅落地 R-2 抢夺预警」升级为完整社会模拟，按 ADR-003 落地代理池、稀疏关系、32 桶错峰与三层 LOD，兑现 04 GDD 四子系统/六大行为/背叛因果与 D38 单异能约束。
> **容量**：21 点（Story 3.1–3.4；Story 3.5 Spike-1 群集 AI 独立排期，按用户拍板先 spike、失败回退自研轻量池 + HISM）。

| # | Story | 主要工作 | 点 | 验收标准（DoD） |
|---|---|---|---:|---|
| 3.1 | CORE-Social 结构体池 + 稀疏关系 O(N·K) + 32 桶错峰 + Tier A/B/C | 8 | `FNPCAgent` 预分配池；稀疏邻接 K=16（淘汰最弱正/中性边、保留伤害/背叛负面记忆）；记忆 16 条环形缓冲，惰性衰减 `s0×2^(-(t−t0)/60)`；32 桶稳定哈希按 `T_dec=0.5 游戏日=108000 fixed tick` 推进；Tier A 每周期必算、Tier B 分桶、Tier C 每 4 桶；即时重估双闸（每代理 2 秒真实冷却 + 每帧全局 ≤8 次）；预分配 Scratch，单一 apply 写回；同 seed 结果确定 |
| 3.2 | 效用决策 + 六大行为 + 背叛因果链 | 5 | `U=w1·需求+w2·关系+w3·记忆+w4·环境+ε`（w1..w4=1.0/1.0/1.2/0.8，ε=0.05，集中 `FDayTenTuning`）；覆盖厮杀/破房/外出（死亡·受伤·得物）/结盟/背叛/多场景攻击玩家；背叛须显著负面记忆 + 仇恨过 `T_betray=0.7+负面记忆加成`，ε 不可单独触发，20 次抽测均可定位结构化因果记录；结盟需信任≥0.6 且无背叛记忆；关键 NPC 叙事护栏 |
| 3.3 | IF-1↔IF-5 独立性 + IF-5 八类字段齐全 | 3 | IF-5 唯一产出方仍为 `CORE-Social`（`PublishIF5(IFExpectedProducer(EIFKind::IF5_NpcSocial))`）；八类字段随决策/需求/关系/记忆/健康更新发布；既有 `attack.alert` 抢夺映射继续生效；测试证明改 IF-1 不影响 IF-5、改 IF-5 不影响 IF-1；不新增 IF 编号 |
| 3.4 | NPC 觉醒异能只升级已觉醒的一种（D38）+ 搞笑异能池 | 5 | 权威 4 项搞笑异能仅进 NPC 池（`Ability.Comedy.StickyNote` / `Sneeze` / `SockGremlin` / `VoiceLoop`，零伤害/弱控制/硬上限，玩家池无搞笑项）；每 NPC 觉醒定型 1 种、可升级不新增种类，`CD_up=1 游戏日`；通过既有事件/推送供 IF-6 `npc.awakened[]` 对齐 IF-5，不直接写 IF-6 字段 |

**Sprint 03 完成 Definition of Done**：新增 ≥3 个 `DayTen.Core.Social.*` 自动化单测覆盖 Story 3.1–3.4；UE 5.5.4 原生终端编译与 Automation 全绿（含既有 9 测，无回归）；`bash tests/ci/compliance_gate.sh --self-test` 与全仓扫描 PASS；零新增 IF、零硬编码真实地名/坐标、零新增 HEX。Sprint 03 不触发分支保护合并，待验收后由主理人决定入库路径。

> **收口登记（2026-12-25 12:14）**：**PASS**。UE 5.5.4 `Build.bat DayTenEditor Win64 Development` 6/6 action 成功，产出 `UnrealEditor-DayTen.dll`（12:13:54）；`Automation RunTests DayTen` 发现 **12** 个测试，**12/12 成功**（新增 `AgentPoolSparseMemoryAndBuckets` / `UtilitySixBehaviorsAndBetrayalCausality` / `IfIndependenceAndSingleAbility` 全绿，既有 9 测无回归），`GIsCriticalError=0`，`TEST COMPLETE. EXIT CODE: 0`。首轮编译曾因 UE 5.5 API 误用（`FGameplayTag(FName)` 为 protected、`TArray::GetCapacity()` 不存在）失败并导致旧 DLL 跑出 9 测；已统一改为 `FGameplayTag::RequestGameplayTag(...)` 与 `TArray::Max()` 后复验通过。合规门自检 6/6 + 全仓 PASS。

### 3.3 Sprint 04 Backlog（Epic 4 · Slice D 主链）

> **冲刺目标**：补齐吞噬成长、尸潮/城市/终局接缝，把 Sprint 03 的完整社会模拟接入主玩法闭环。按用户指示分批推进，**先做 CORE-Growth 吞噬 ×2 曲线**。
> **当前批次**：Story 4.1a + 4.1b + 4.2（CORE-Growth 吞噬曲线/觉醒状态机 + IF-1/覆盖层/IF-3/终局接缝）——**均已收口**，4.1a+4.1b 已入库（`61896fd`），4.2 待入库。

| # | Story | 主要工作 | 点 | 状态 / 验收标准（DoD） |
|---|---|---|---:|---|
| 4.1a | CORE-Growth 吞噬 ×2 曲线主链 | 纯逻辑层 `DTGrowthTypes.h` / `DTGrowthLogic.h/.cpp` + `UDTGrowthSubsystem`；`F(n)=10×2^(n−1)`（复用 `FDayTenMath`）、折算衰减 `0.5^Δ`、吞噬对象对称（人类/非变异按 0 级）、R-1 玩家锁定免疫、归属去重、0 级不掉/N 级掉 L(N)、IF-6 `enemy.level[]` push-only | 5 | ✅ **PASS（2026-12-25 12:47）**：UE 5.5.4 Build PASS；Automation **14/14 PASS**（新增 `DayTen.Core.Growth.DevourCurveAndDecay`、`DevourTransactionAndIf6Push`）；`GIsCriticalError=0`，`EXIT CODE: 0`；无 `maxLevel` 字段（static_assert 验证）；合规门 6/6 + 全仓 PASS |
| 4.1b | CORE-Growth 觉醒状态机 p(t) | `p(t)=0.001%+(1%−0.001%)×(1−e^(−0.05t))`，固定游戏时间步 0.1 日 Bernoulli（不随 FPS 漂移），丧尸/变异觉醒池各 4 个攻击向 tag 不含搞笑异能，产出 `enemy.awakened[]` 4 字段 + 必掉晶核事件 | 3 | ✅ **PASS（2026-12-26 10:31）**：UE 5.5.4 Build PASS；Automation **16/16 PASS**（新增 `DayTen.Core.Growth.AwakeningRateAndFixedStep`、`AwakeningPushAndPools`）；粗/细帧切片确定性一致；`GIsCriticalError=0`，`EXIT CODE: 0`；合规门 6/6 + 全仓 PASS |
| 4.2 | CORE-Horde IF-1 + 三灾 Data Layer 覆盖层 + CORE-City IF-3 + 终局接缝 | 尸潮方向/方位角、天灾覆盖、城市重建度/结构完整度、全地图收复通关 | 8 | ✅ **PASS（2026-12-26 10:55）**：UE 5.5.4 Build PASS；Automation **19/19 PASS**（新增 `CycleAzimuthAndIntensity` / `OverlayBoundaries` / `RebuildTiersAndEndgame`）；`GIsCriticalError=0`，`EXIT CODE: 0`；合规门 6/6 + 全仓 PASS |

> **4.2 工程初值登记与 6 项裁决闭环（2027-01-01）**：用户「全部按 A」拍板 6 项策划裁决并已全部落地。①尸潮强度档由 `<0.60/<0.85` 语义倒挂修正为按敌方最高等级 `maxLevel <= 4 Weak / 5–7 Medium / >= 8 Strong`（旋钮 `HordeIntensityWeakMax=4.0` / `HordeIntensityMediumMax=7.0`），与数量系数 `HordeScaleFactor` 解耦，代码与 05 GDD §3.3/§4/§5 一致；②`recoveredTier = recoveredSites = S3 据点数 0..6` 已回写 07 GDD §3.3（上限 18、仅限生成）；③`EnvTemp` 基准 38、越界 36/40、钳制 34/42、±2 无量纲单位/游戏日，已回写 06 GDD §3.2/§4 + UX S1；④尸潮 Assault 结构削减 10 点/游戏日、单次 0.3 日 = 3 点，20~25 列为 Slice D 标定候选，已回写 07 GDD §4/§8-1；⑤源码树无 `ResolveLethal` 符号，CORE-Endgame 已在头文件注释登记与 CORE-Survival 致命漏斗的接入位置。R1–R5 既有口径残留（概念 `°C/min`、D45「生存数值 4 项」等）已清理，三类旧措辞全量扫描零命中。
| 4.3a | 饱和遥测 + 四旋钮同源检查 | `FNDTelemetryLogic::EvaluateFourKnobs` / `Summarize`；`tests/ci/knob_single_source_check.sh` 同源门禁；裁决 #2 强度档代码落地 | 3 | ✅ **PASS（2027-01-01 10:54）**：UE 5.5.4 Build **38/38 action、BUILD_EXIT=0**；Automation **20/20 PASS**（新增 `DayTen.FND.DataConfig.FourKnobSameSourceAndSaturation`），`GIsCriticalError=0`，`EXIT CODE: 0`；合规门自检 6/6 + 全仓 PASS、旋钮同源自检 3/3 + 全仓 PASS |
| 4.3b | p95 收敛 | RTX 3060 / R5 5600，1080p 高画质 p95 实测与调优 | 2 | ⏳ 待实测（最小 Content/Cook 与首个可玩 Slice 已具备 GPU 裸 exe 运行条件，待铺开真实场景负载后同 Story 2.5 / Spike-6 playtest 执行） |
| 5.1 | 首个可玩 Content + S1 HUD 接入 | `ADayTenPawn` 可交互移动、S1 HUD 动态 WidgetTree 上屏消费真实 IF-1/2/3、`L_PlayableSlice.umap` 与 `DayTen.Playable.BootstrapSmoke` | 5 | ✅ **PASS（2027-01-01 13:09）**：UE 5.5.4 Build `EXIT=0`；Automation **21/21 PASS**；GPU 裸 `DayTen.exe`（D3D12 SM5 / RTX 3060）`BARE_EXIT=0`，日志确认 Pawn/几何体/S1 HUD 与真实 IF 快照；合规门 6/6 + 旋钮同源 3/3 + 全仓 PASS；详见 `VERSION.md` §5.3 与 `docs/engine-reference/ue5/playable-slice-bootstrap.md` |
| 5.2 | 第 0 日囤货 + 双空间触摸交互 | `ADayTenLootItem` 5 类物资 12 个、E/Q/F 触摸存入/取出/意识提取、S1 HUD IF-4 提示与 D46 负重预警、`DayTen.Playable.DayZeroStockpileTouch` | 5 | ✅ **PASS（2027-01-01 13:56）**：UBT `Target is up to date`（`BUILD_EXIT=0`）；Automation **22/22 PASS**；GPU 裸 exe `BARE_EXIT=0`，日志确认 12 物资生成与 HUD `FORBID 0/8 <OK> \| SPRING 0 \| LEVEL 1`；四门禁全 PASS；详见 `docs/engine-reference/ue5/day-zero-stockpile-interaction.md` |
| 5.3 | 首个完整玩法循环 | L1 `CORE-Survival` 六项数值与 `ResolveLethal` 接通 R-3、左键/空格击杀掉落 L(N) 晶核、R 键据点收复全 S3 胜利、T 键 1×/60× 时钟倍率 | 8 | ✅ **PASS（2027-01-01 15:37）**：UBT `Target is up to date`（`BUILD_EXIT=0`）；Automation **23/23 PASS**；GPU 裸 exe `BARE_EXIT=0`，日志确认 CORE-Survival 真实生存行、12 物资 + 6 敌人、0 Fatal/Error；四门禁全 PASS；详见 `VERSION.md` §5.4 与 `docs/engine-reference/ue5/playable-core-loop.md` |
| 5.4 | 生存补给 + Meta/Run 双缓冲存档 + 多结局演出 | 食物/水补给与 E 键消耗；A/B 双槽 CRC32 原子落盘与损坏恢复链、RunSlot 与终局写屏障；E00–E14 五级优先级链与 S8 毒舌演出/图鉴；`Enter` 写屏障确认后重开 | 8 | ✅ **PASS（2027-01-01 18:57，主理人独立复验）**：原生 Build `Target is up to date`（`EXIT=0`）；Automation **26/26 PASS**，`GIsCriticalError=0`；Cook/Stage `BUILD SUCCESSFUL`（`EXIT=0`）；GPU 裸 exe S1 与 `-DayTenDebugLethal` S8 均 `EXIT=0`，物理 `MetaSlot_B.json` / `RunSlot_*.json` 落盘、写屏障 `OK`、`CODEX 1/15 E12`；四门禁全 PASS；详见 `VERSION.md` §5.5 与 `docs/engine-reference/ue5/supply-and-endings-persistence.md` |
| 5.5 | 成就解锁写回 + 战斗敌人等级上下文接线 | 6 类×6 共 36 成就与明示/模糊/隐藏策略、局末统一写回同一 MetaSlot、动态成就面板；`FDeathContext::SourceEnemyLevel` 沿致命漏斗→RunSlot→`ResolveEnding` 传递使 E05/E06/E11 实机可达 | 5 | ✅ **PASS（2027-01-01 19:24，主理人独立复验）**：原生 Build `Target is up to date`（`EXIT=0`）；Automation **29/29 PASS**，`GIsCriticalError=0`；Cook/Stage `BUILD SUCCESSFUL`（`EXIT=0`）；GPU 裸 exe S1/E06(level=5)/E05(level=0)+跨局继承均 `EXIT=0`，物理 MetaSlot/RunSlot 落盘（`sourceEnemyLevel:5`、成就 2/36、`CODEX 2/15 E05 E06`）；四门禁全 PASS；详见 `VERSION.md` §5.6 与 `docs/engine-reference/ue5/achievements-and-enemy-level-context.md` |

> **4.1a 编译踩坑留痕**：`growth_transaction.spec.cpp:52` 误用 `FEntityId::IsValid()`（该结构只有 `uint64 Value` 与 `operator==/!=`），连带 `TestTrue` 报 C2661；改为 `ConsumedBy == FEntityId()` 后复验全绿。至此 UE 5.5 / 工程 API 三类坑已全部登记于 `VERSION.md` §5.1。

---

## 4. 风险与依赖登记（Phase 5 承接）

| # | 风险 / 依赖 | 缓解 | 归属 |
|---|---|---|---|
| 1 | Spike-2 版本未钉定阻塞版本敏感 API | 排 Sprint 01 首位；未结论前只用通用 UE5 API | 主程 |
| 2 | 群集 AI Mass/StateTree 集成失败 | 回退 C++ Agent + HISM（已拍板，不额外计缓冲） | 主程 |
| 3 | D47 固定成本的经济平衡未知 | Spike-6 在 Slice B/D playtest；口径不动，只调敌人等级/引子掉落门槛 | 策划 + 主程 |
| 4 | p95 预算在标定硬件上不达标 | 按主文档回退策略降画质档/密度，不改设计数值；记录 Insights 截图 | 主程 |
| 5 | 11 套信息认知过载 | S1 周期时钟 + 单一目标提示、S2/S3 统一入口、S5 意图可视化；垂直切片实测 | 策划 + UX |
| 6 | 长局存档损坏/超时 | meta 与 RunSlot 分离、A/B 双缓冲、校验和；回归测试 | 主程 |
| 7 | 合规红线（真实地名/海外地图源/密钥） | CI 审计器一票否决；文旅抽象转译；域名白名单 | 全员 |

---

## 5. Phase 4 质量门判定

| 门禁项 | 状态 |
|---|---|
| P4-T1 UX 规格（8 界面全覆盖、零新增 IF、D47 正确） | ✅ PASS |
| P4-T2 资产规格（8 类 34 卡、裁定 E/E-1、两族隔离、R-4 冠环） | ✅ PASS |
| P4-T3 垂直切片计划（Slice A–D、6 spike、p95、证据路径、合规门禁） | ✅ PASS |
| 跨成员一致性（D45/D48 回写、字段差异过时留痕清理、三规格互相对位） | ✅ PASS |
| 用户范围确认（四项交付物全做、只出文档不落地代码） | ✅ 符合 |
| 合规红线（零 HEX、零真实地名、IF 止于 IF-6、D47/D48 口径） | ✅ 全绿 |

> **判定：PASS — Phase 4 预制作质量门通过，准予进入 Phase 5 制作。**
> 三份规格 + 主理人综合计划齐备；所有跨成员冲突已闭环；无 FAIL、无合规红线突破。
> 待办（属 Phase 5，不阻塞本门）：spike 实测、p95 收敛、UGC 内容量定稿（36 成就/14+兜底结局为建议初值）、UE5 版本钉定。

---

*文档结束 · 00-epic-and-sprint-plan.md v1.0 · Phase 4 预制作交付门 PASS*
