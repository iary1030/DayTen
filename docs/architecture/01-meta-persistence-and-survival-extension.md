# 扩张附录 · 本地持久层与生存数值扩展

| 项 | 内容 |
|---|---|
| 文档 | `docs/architecture/01-meta-persistence-and-survival-extension.md` · v1.0 |
| 阶段 | Phase 3 扩张回写 · P3-EXP1（本文件为**扩张附录**，不改既有架构文档正文） |
| 作者 | 程基岩（Cheng Jiyan）· 技术总监 / 主架构 |
| 新增输入 | `design/gdd/09-achievement-system.md`、`10-multiple-endings-system.md`、`11-expansion-cross-review.md`；概念 v3.2 §8.2.8（D42–D46）、§8.3（D45/D46 修订） |
| 基线 | `00-master-architecture.md`、`ADR-001`~`ADR-005`、`00-control-checklist.md` |
| 纪律 | **IF 表仍止于 IF-6，不新增编号、不改既有 IF 字段**；不指定美术 HEX；数值均为建议范围 + 标定方法；成就/结局纯 meta，不写回本局数值 |

> **一句话结论**：跨局 meta（成就/计数器/结局图鉴/累计统计）与单局运行存档**物理分离、单向只读**，以带 schema 版本的双缓冲原子写入本地；D45/D46 生存数值挂到新 L1 模块 `CORE-Survival`，走 ADR-001 固定游戏时间步，死亡时通过统一致命伤害漏斗采集 `deathContext` 供结局判定与图鉴写入，全程不产生新 IF、不做在线同步。

---

## 1. 范围与边界

| 新增内容 | 架构归属 | 性质 |
|---|---|---|
| 成就解锁/累计统计 | `META-Persistence` + `META-Achievements` | 跨局 meta，纯展示 |
| 结局图鉴/已见结局/deathContext 记录 | `META-Persistence` + `META-Endings` | 跨局 meta，纯叙事 |
| 口渴/饱食度/第 0 日轻量负重 | `CORE-Survival`（新 L1 模块） | 本局数值，归零致死 |
| deathContext 采集 | `CORE-Survival` + `FND-Events` | 本局事件数据，**非 IF 字段** |
| 成就/结局面板 UI | `PRES-HUD` 扩展 ViewModel | 只读 meta 快照 |

**不做什么**：不新增 IF-7；不给成就/结局任何数值加成；不做云同步、排行榜、在线校验；不引入完整硬核负重（D46 仅第 0 日）；不改 D7 胜利条件与 D37 失败态。

---

## 2. 本地存档架构

### 2.1 分区与字段归属

物理上分成两个文件，避免"跨局 meta 被本局回滚"或"本局数据污染 meta"：

| 分区 | 文件（逻辑名） | 生命周期 | 内容 |
|---|---|---|---|
| **Meta 跨局区** | `MetaSlot`（双缓冲 A/B + 备份） | 永久，重开保留 | `meta.version`、`meta.totalRuns`、`meta.totalSurvivedDays`、`meta.achievements[]`、`meta.counters{}`、`meta.endingsSeen[]`、`codex.unlocked[]`、累计击杀/建造/结盟/收取日/昆虫计数 |
| **Run 本局区** | `RunSlot_<runId>` | 单局，D37 重开即失效 | IF-1~IF-6 快照、`clock.t`/固定步索引、RNG 状态、生存数值（HP/体温/口渴/饱食/负重）、本局统计、`deathContext`、SEED |
| **配置区** | `DA_AchievementDefs` / `DA_EndingDefs` / `DA_SurvivalTuning` | 随构建发布，只读 | 成就定义与阈值、结局优先级与文案、生存数值旋钮；**文案存在 DataAsset，不重复存进存档** |

RunSlot 采用有限保留策略（建议保留最近 3–5 局供回滚/审计，超出即清理），避免长期游玩下文件膨胀；保留数量为工程预算，Phase 4 标定。

**跨局 vs 本局判定规则**：只有"重开后仍应存在"的数据进 MetaSlot；`deathContext` 与单局统计先存在 RunSlot，终局结算时**只把压缩摘要**（endId + 三元组 + 当日统计快照）写入 MetaSlot，不保存整局事件历史。

> 字段命名统一：GDD 09 §3.3 的 `meta.unlocked[]` 与 §5 的 `meta.achievements[]` 是同一数据的两种称呼；工程统一为 `meta.achievements[] = array<{achId, unlockedAt, progress}>`，读取旧字段时兼容映射（见 §2.3）。`codex.unlocked[] = array<{endId, cause, phase, day, unlockedAt}>` 与 `meta.endingsSeen[] = array<endId>` **幂等双写**，两者在同一事务内提交，避免 09/10 GDD 不一致（11 评审 C-3）。

### 2.2 写入时机与原子性

- **RunSlot**：在日边界自动存档 + 主菜单手动存档 + 终局前强制存档；序列化走后台任务，游戏线程只做快照捕获（目标 ≤1ms/次），后台写完后回主线程确认。
- **MetaSlot**：写入时机 = ①成就解锁（事件驱动，合并到帧末，最多 1 次/5 秒）②结局解锁（演出结束或跳过后）③局末统一结算（死亡/胜利）④退出前 flush。多处解锁在同一帧发生只写一次。
- **原子写入**：临时文件写 → flush → 校验和（CRC32/xxHash 级）→ 平台原子替换（A/B 双槽轮换 + 保留上一版备份）。**禁止直接覆盖唯一文件**；平台替换 API 的具体实现 `[待 Phase 4 原型验证]`，不臆造 UE 版本相关 API。
- **写屏障**：死亡→结局演出→写图鉴→重开的时序中，重开前必须确认 meta 写已排队且备份槽可用；若写失败，保留内存 meta、提示玩家并重试，不带着未落盘的 meta 直接进入新局。
- **并发**：所有 meta 变更先在游戏线程合并到单一 `FMetaWriteBatch`，后台唯一写者；不存在双写竞争。成就系统**只读** `FMetaSnapshot`，不直接改文件。

### 2.3 Schema version 与迁移

- `meta.version: int` 为权威结构版本。读取时按链式迁移：`V(n) → V(n+1) → … → V(current)`，每步独立可测、幂等。
- 缺字段 → 用默认值补齐；未知字段 → 保留原值回写（前向兼容）；已解锁集合按 `achId`/`endId` 去重，兼容旧命名 `meta.unlocked[]`。
- 读到**高于当前程序支持的版本** → 只读打开、备份原文件、提示"存档来自更新版本"，**不得覆盖**（防数据丢失）；玩家可选择新建 meta，不阻塞开局。
- 迁移日志写入本地文本，供故障定位；迁移函数不依赖在线服务。

### 2.4 损坏恢复

按优先级尝试：备份槽 → A/B 另一槽 → 当前槽 → 重置为空 meta。任何一步校验和失败都记遥测并提示玩家（09 GDD §7：重置 meta 不阻塞开局）。故障注入测试覆盖：截断文件、校验和错误、版本越界、字段缺失、双写中途崩溃。

---

## 3. 恢复的生存数值数据流（D45 / D46）

### 3.1 模块挂接

新增 **`CORE-Survival`（L1）**，作为玩家生存数值的唯一权威（HP/体温/口渴/饱食/第 0 日负重），不新增 IF：

```
FND-Clock 固定步 FGameTimeSlice
   ├→ CORE-Disaster (IF-2) ──环境压力(高温/寒冰/洪水)──┐
   ├→ CORE-Space (IF-4) ──灵泉产出/禁止空间保鲜────────┤
   ├→ CORE-City (IF-3) ──庇护/火源/修复───────────────┼→ CORE-Survival ─→ PRES-HUD（内部只读快照）
   ├→ FND-Events ──战斗致命伤害/来源标签──────────────┤                 └→ FND-Events.OnLethalDamage（死亡漏斗）
   └→ FND-DataConfig ──DA_SurvivalTuning 旋钮─────────┘
```

- `CORE-Survival` **消费** IF-2/3/4 与事件，不被既有系统反向写入；HUD 新增口渴/饱食/负重条读取其内部快照，属于表现层扩展，不是新 IF。
- IF-6 不变：口渴/饱食/负重不进入异能/晶核数据模型；成就/结局也不写 IF-6。

### 3.2 口渴值与饱食度（D45）

两值**分列独立**，均 `[0,1]`，归零致死；衰减按 ADR-001 的 `FGameTimeSlice` 推进（禁止用真实 delta，防帧率漂移）。

| 参数 | 符号 | 建议初值范围 | 标定方法 |
|---|---|---|---|
| 初始满值 | `THIRST_0` / `HUNGER_0` | 1.0 / 1.0 | 开局即满，第 0 日不衰减（仍属囤货日，仅 D46 负重生效） |
| 口渴衰减 | `d_thirst` | 0.08–0.20 / 游戏日 | Slice A：无水状态下 5–12 游戏日出现致命预警；目标 5–8 日 |
| 饱食衰减 | `d_hunger` | 0.04–0.10 / 游戏日 | Slice A：无食物 10–25 日归零；必须与灵泉产出略高于消耗的现状对齐（01 GDD `GROW_1`） |
| 单次补给恢复 | `r_drink` / `r_eat` | 0.25–0.50 | 补给可及性测试： attentive 玩家不应因找不到补给而死亡 |
| 预警阈值 | `WARN_25` / `WARN_10` | 0.25 / 0.10 | UI 文字预警两次，灰度可辨、非颜色单一通道 |

- **可主动应对（D45 硬要求）**：来源包括世界拾取的水/食物、灵泉产出（01 GDD `spring.growthProgress[]`/`entityCount`）、禁止空间保鲜（存入不腐坏）、天灾期庇护与水源（06）、据点补给点（07）、NPC 外出带回（04）。补给可得性须在 Slice A 实测，缺货时给文字提示与来源指引。
- **致死归因**：衰减跨过 0 时触发 `OnLethalDamage(CauseTag=Survival.Thirst / Survival.Hunger, SourceId=null)`，死亡漏斗按 §4 采集；两值同时归零时按"先归零者"归因，同帧归零按固定顺序 `Thirst > Hunger` 裁决并记日志。
- **数值安全（ADR-005 思路）**：衰减用 `double` 累积并 `clamp[0,1]`，写入 UI/引擎 float 前饱和；固定步跨日不丢步；阈值集中在 `DA_SurvivalTuning`，不得硬编码在 HUD。

### 3.3 第 0 日轻量负重与"囤货意外"（D46）

- **只在第 0 日生效**：以 ADR-001 的 `clock.t == 0` 为启用条件，在 `OnDayBoundary(0→1)` 时永久关闭判定并隐藏负重 UI；之后不做完整负重系统（概念 §8.3）。
- 数据结构：`carryLoad: int32`（轻量负重点数，单件物品 1–4 点）、`W_overload` 阈值。
  | 参数 | 符号 | 建议初值范围 | 标定方法 |
  |---|---|---|---|
  | 超限阈值 | `W_overload` | 24–40 点 | Slice A 第 0 日：正常囤货不越线，明显贪多才越线 |
  | 预警阈值 | `W_warn` | 0.7× / 0.9× `W_overload` | 给两次文字预警"背包抗议中" |
  | 宽限窗口 | `T_grace` | 10–20 秒真实时间 | 给玩家丢弃物品的机会，不是瞬杀 |
- **致命链**：`carryLoad > W_overload` → 文字预警 + 宽限倒计时 → 超时仍未降至阈值下 → `OnLethalDamage(CauseTag=Survival.OverloadDay0)` → 结局 E13。**玩家可主动应对**：丢弃物品、放入禁止空间（封存不占负重）、停止搬运。不得在预警前直接致死。
- `carryLoad` 为 `int32`，累加前饱和到 `INT32_MAX`；不按物品种类分配数组；与 01 GDD 封存容量（格）是两套独立量纲，不混用。

### 3.4 与天灾/建城/存档的关系

- 天灾（06）仍负责体温与环境侧结构削减；`CORE-Survival` 只消费其 IF-2 压力，不重写天灾逻辑。洪水造成的"结构损毁次生死亡"由 `CORE-Survival` 收到结构归零事件后按 `CauseTag=Disaster.Flood` 归因。
- 建城（07）提供庇护/火源/补给点，通过 IF-3 与事件被 survival 读取；`CORE-Survival` 不修改 IF-3。
- 存档：口渴/饱食/负重属 **RunSlot**；死亡后不继承（D37）。跨局累计的"累计生存天数/死法计数"在局末写入 MetaSlot，供成就与图鉴统计。

---

## 4. 死亡上下文采集与 D37 时序

### 4.1 标准化结构（内部数据，非 IF）

```
FDeathContext {
  FGameplayTag Cause;      // Survival.Thirst / Survival.Hunger / Survival.OverloadDay0 /
                           // Disaster.Heat / Disaster.Cold / Disaster.Flood /
                           // Combat.Zombie / Combat.Mutant / Combat.Npc / Horde.Group / Unknown
  FGameplayTag Phase;      // Day0 / Heat / Respite1 / Flood / Respite2 / Ice / PostDay35 / HordeNight
  int32        Day;        // clock.t
  FEntityId    SourceId;   // 可选：致命来源实体（NPC/丧尸/变异）
  uint64       Tick;       // FND-Clock 的 GameTick
  bool         bDay0Overload;
}
```

### 4.2 采集漏斗

所有致命来源统一调用 `CORE-Survival.ResolveLethal(CauseTag, SourceId)`，禁止各系统直接置玩家死亡：

- 战斗/环境来源在造成伤害事件时携带 `CauseTag`；缺标签落 `Unknown` 并记遥测（10 GDD §7：不崩溃，走阶段兜底或 E00）。
- `Phase` 从 IF-2 `disaster.type` 与 `clock.t` 现取；`HordeNight` 由 IF-1 `horde.phase` 判定；不得由结局系统自行推算。
- `Day`/`Tick` 来自 ADR-001 唯一时钟；死亡瞬间冻结时间片后再采集，避免跨日边界读到不一致值。

### 4.3 死亡 → 结局 → 重开时序（D37 挂接）

```
[ResolveLethal] → [冻结本局 + 捕获 FDeathContext + 定格 IF 快照]
  → [失败结算（08 GDD，统计照常）]
  → [META-Endings 优先级链判定：cause+phase+daySeg > cause+phase > cause > phase > E00]
  → [毒舌文字演出（4s 可跳过；不改写结算数值）]
  → [写入 codex.unlocked[] + meta.endingsSeen[]（幂等双写，合并为一次批量写）]
  → [触发死法类/收集类成就（只读 meta 判定）]
  → [写屏障确认落盘/备份可用] → [重开新局：新 runId、meta 保留、RunSlot 重置]
```

- 优先级链与打分制备选均从 `DA_EndingDefs` 读，默认优先级链；已解锁结局再触发只播放文字（10 GDD §3.2）。
- 跳过演出仍执行写图鉴与成就；写失败不阻塞重开但保留内存 meta 并重试，给玩家文字提示。
- 结局/图鉴**不写任何本局数值**，也不改难度/胜利条件（D43/D7）。

---

## 5. 对现有 ADR 的影响评估（仅建议补充点，不改正文）

| ADR | 结论 | 建议补充点（若日后改版） |
|---|---|---|
| **ADR-001 全局时钟** | 核心决策不变 | ①D45 生存衰减必须走 `FGameTimeSlice`，禁止真实 delta；②D46 轻量负重以 `t==0` 启用、`OnDayBoundary(0→1)` 关闭，判定幂等；③死亡后时钟停止但 meta 异步写继续，用独立时间戳记录解锁时间；④`deathContext.Day/Tick` 只能取自唯一时钟 |
| **ADR-002 IF-6 数据模型** | 无需改动 | ①meta 不进入 IF-6，IF 表仍止于 IF-6；②成就/结局只读 IF 快照与统计事件，**代码审查须确认无写入 `CORE-AbilityNuclei` 的路径**（纯展示红线）；③局末统计来自 IF-1~6 的只读汇总 |
| **ADR-003 NPC 更新** | 不受影响 | 无（NPC 行为与成就/结局只读关系事件，判定仍由 CORE-Social 负责） |
| **ADR-004 地图合规** | 无需改动 | ①成就名/结局文案/图鉴文本也须过 §6.5 词库审计（禁真实地名/地标/人身攻击/影射）；②MetaSlot 本地路径与文件名不含真实地名；③无在线同步，域名白名单不变 |
| **ADR-005 数值安全** | 思路沿用 | ①把口渴/饱食的 `[0,1]` clamp、负重 `int32` 饱和、阈值集中 `DA_SurvivalTuning` 纳入同一纪律；②生存数值归零是设计致死，不属于"饱和削平"，不得被遥测告警误判为溢出；③第 0 日负重与 01 GDD 封存容量是两套量纲，禁止混算 |

---

## 6. 性能与合规

| 项 | 预算 / 规则 | 标定方法 |
|---|---|---|
| Meta 读 | 启动期一次异步读，目标 ≤10ms 后台；不阻塞首屏 | Slice A 冷启动计时 |
| Meta 写 | 游戏线程打包 ≤1ms；合并写 ≤1 次/5 秒；后台完成 | Insights trace channel + 写延迟 p95 |
| Run 存档 | 日边界自动存档，游戏线程快照 ≤1ms | Slice A 自动存档计时 |
| Meta 文件大小 | 建议 <256KB（36 成就 + 24 结局 + 计数器，文案在 DataAsset） | 序列化后实测 |
| 面板内存 | 只加载当前分类 ViewModel；不复制全量文案 | `stat mem` + 面板切换 profile |
| 演出 | 文字 4s 可跳过（2–8s 可调）；不阻塞输入锁死 | playtest 阅读完成率 |
| 在线能力 | **无云同步、无排行榜、无在线校验、无网络域名新增** | 配置审查 + CI 网络检查 |
| 合规 | 成就/结局文案、图鉴文本、存档路径全部过虚构词库；玩梗毒舌无伤大雅、无人身攻击/真实人物地域影射 | 文本审计 + 文案审阅 |

性能回退：写延迟超预算时降低合并频率或延后到菜单；面板内存超预算时按分类分页加载；不改变设计数值。

---

## 7. 阶段决策 vs Phase 4 验证

| 项 | 归类 |
|---|---|
| Meta/Run 双区物理分离、只读单向、原子双缓冲 + schema 迁移、损坏恢复顺序 | `[阶段决策]` |
| 不新增 IF、无数值加成、无在线同步/排行榜 | `[阶段决策]` |
| 统一致命漏斗 `ResolveLethal`、deathContext 五字段、D37 时序与写屏障 | `[阶段决策]` |
| D45 两值独立归零致死、D46 仅第 0 日轻量负重与宽限窗口 | `[阶段决策]`（设计层，来自用户拍板） |
| 具体旋钮数值（衰减率/恢复量/负重阈值/宽限时长/预警阈值） | `[待 Phase 4 垂直切片标定]`（§3 表给范围） |
| 平台原子替换 API、后台写入调度、迁移耗时、面板内存 | `[待 Phase 4 原型验证]`（不臆造版本 API） |
| 结局演出时长与文案尺度最终验收 | `[待用户/主理人过目]`（拍板③尺度） |

---

## 8. 需回写 / 需确认项（不阻塞本附录）

1. **10 GDD §8 验收第 8 条与 §7 待办①仍写"E12 默认不启用、C-1 待裁决"**，与用户 D45 拍板冲突；§2/§7 正文已启用。建议 design-strategist 定点删除该旧口径，11 评审 C-1 同步标"已由 D45 关闭"。架构按 D45 **启用** E12 实现。
2. **09 GDD 字段命名不一致**：§3.3 `meta.unlocked[]` vs §5 `meta.achievements[]`。架构统一为 `meta.achievements[]` 并兼容映射，建议 GDD 统一口径（不改代码路径）。
3. **第 0 日之外是否显示负重 UI**：架构按"第 0 日后隐藏、不参与玩法"处理（概念 §8.3 未明说 UI 可见性）；若用户想常驻显示需拍板。
4. `DA_AchievementDefs`/`DA_EndingDefs` 文案与阈值需主理人汇总后录入；本附录不生成文案，不指定视觉色值。

## 9. 测试证据路径规划（Phase 4 建立）

`tests/integration/meta_save_atomic.spec.cpp`（A/B 双槽、校验和、崩溃恢复） · `tests/unit/meta_schema_migration.test.cpp` · `tests/integration/death_context_pipeline.spec.cpp` · `tests/unit/survival_decay_fixed_step.test.cpp` · `tests/integration/day0_overload.spec.cpp` · `tests/ci/meta_text_compliance.sh`

---

*文档结束 · 01-meta-persistence-and-survival-extension.md v1.0 · 扩张附录（不改既有架构正文）*
