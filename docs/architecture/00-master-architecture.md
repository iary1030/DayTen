# 主架构文档 ·《第十日》(Day Ten)

| 项目 | 内容 |
|---|---|
| 文档 | `docs/architecture/00-master-architecture.md` · v1.0 |
| 阶段 | Phase 3 技术搭建 · P3-T1（Phase 1/2 已 PASS，full 评审强度） |
| 作者 | 程基岩（Cheng Jiyan）· 技术总监 / 主架构 |
| 引擎 / 平台 | Unreal Engine 5 ｜ PC / Steam（用户拍板，沿用） |
| 权威输入 | `design/concept/game-concept.md` v3.2（§3、§6.5、§8.2.5 D19–D34、§8.2.6 D35–D37、§8.4 IF-1~IF-6）；`design/gdd/00` + `01`–`08` + `99`（Phase 2 交付）；`design/art/art-bible.md` v3.1（裁定 E/E-1、§5.7、§8.6）；`.workbuddy/memory/2026-12-10.md` |
| 配套 | `adr/ADR-001`~`ADR-005`、`99-architecture-review.md`、`00-control-checklist.md` |

> **纪律声明**：本文只定义模块边界、数据流、引擎机制与工程预算；不修改 GDD 设计数值、不指定美术 HEX、不新增 IF 编号（接口表止于 IF-6）。标注 `[阶段决策]` 的为本期定案，标注 `[待 Phase 4 原型验证]` 的为必须实测后才能定案。地图合规为硬红线，一票否决。

---

## 1. 架构目标与非功能约束

### 1.1 从 GDD 推导出的技术需求

| 来源 | 技术需求 | 架构落点 |
|---|---|---|
| 概念 §8.2.2 / 06 GDD §3.3 | 1 游戏日 = 60 分钟；`clock.t` 从第 0 日累计、第 35 日后继续；昼夜相位 | `FND-Clock` 唯一时钟源（ADR-001） |
| D25 / D31 / 03 GDD §3.5 | 觉醒率 `p(t)` 时间基准统一；丧尸与变异生物同基准 | `FND-Clock` + `FND-RNG` 固定游戏时间步判定 |
| D19/D27/D32/D36/D47 / 02 GDD §5 | 晶核唯一货币、L(N) 分栏、`nuclei.locked[]`、`nuclei.raidLog[]` | `CORE-AbilityNuclei` = IF-6 唯一所有者（ADR-002） |
| D21/D22/D28/D35 / 01↔03 GDD | `entityClaim` 归属标记；玩家意图优先；昆虫单体收取 | `FND-Identity` 的 Claim 标签 + `CORE-Growth` 归属裁决 |
| D33 / 03 GDD §3.1/§3.6 | 等级无上限 + 四旋钮兜底；固定 100+1 晶核成本（D47）与 ×2 吞噬曲线 | `FND-DataConfig` 集中旋钮 + 数值安全（ADR-005） |
| D7 / 04 GDD §3/§7 | NPC 需求·关系·记忆·效用；六大行为；无因背叛禁止 | `CORE-Social` 分层更新 + 因果事件日志（ADR-003） |
| 05/06/07/08 GDD | 尸潮 IF-1、天灾 IF-2、建城 IF-3、终局只读消费 | `CORE-Horde/Disaster/City/Endgame` |
| 概念 §6.5 / 07 GDD §7 / 美术 §8.7 | 虚构「云湖城」、禁真实地名/地标/海外地图源 | `FND-Compliance` + 离线数据资产（ADR-004） |
| 美术 §8.6 | 1080p–1440p/60fps 中端 PC；三灾 VFX、NPC、群集独立剖析 | §7 性能预算 + Preset 分级 |

### 1.2 非功能目标（工程口径，非设计数值）

- **单一权威**：每个 IF 只有 1 个产出方；消费方只读快照 + 订阅变更委托，禁止反向写入。
- **确定性可复现**：给定种子与游戏时间步序号，模拟结果可复现；不做跨平台 bit-exact、不做网络回滚（纯单人 PvE）。
- **无热路径分配**：`core` 层每帧决策路径使用预分配缓冲与结构体池，避免 UObject 新建、TArray 频繁扩容。
- **可剖析**：每个核心子系统有独立的 `stat` 组与 Insights trace channel，能在 Slice A–D 中单独开关。
- **合规内建**：地图坐标、资产名、UI 文本、网络域名四类数据都有构建期检查，不靠人工记忆。

### 1.3 知识缺口（必须显式留痕）

- 项目内**未找到 `CLAUDE.md`**，也没有 `docs/engine-reference/`。**用户已拍板：UE5 小版本暂不钉定，Phase 4 spike 验证后再定**。当前按通用 UE5 API 设计；MassEntity、StateTree、Nanite 骨骼网格、MVVM 插件保持 `[待 Phase 4 原型验证]`，不臆造 API。
- 钉定前的纪律：不得把版本敏感 API 写入生产代码；spike 结论与最终小版本登记入 `docs/engine-reference/<engine>/VERSION.md` 或新 ADR 后再解禁。
- 美术 R-4（变异觉醒个体 V9/V10 标识）由 art-director 复核中；架构侧已在 IF-6 `enemy.awakened[]` 保留 `kind` 字段，可表达第四类持有者，结果不阻塞本架构。

---

## 2. Unreal 技术栈选型评估

| 能力 | 结论 | 用途与边界 |
|---|---|---|
| **C++ 主实现 + Blueprint 内容胶水** | `[阶段决策]` 采用 | 所有 L0/L1 系统用 C++；Blueprint 只做数据驱动配置、关卡脚本、表现层绑定。逻辑规则不得写在关卡 BP 里。 |
| **Gameplay Ability System (GAS)** | `[阶段决策]` 限定采用 | 用于**能力执行**：玩家 A1–A8、NPC/丧尸/变异觉醒异能的激活、冷却、持续时间、GameplayTag、GameplayEffect。**不用于**晶核库存/解锁/抢夺交易、吞噬成长、城市重建、时钟（理由见 ADR-002）。 |
| **World Partition + Data Layers + HLOD** | `[阶段决策]` 采用 | 云湖城单张大地图分区流送；三灾用**覆盖层**切换，不复制三套完整场景（ADR-004）。 |
| **Nanite** | `[阶段决策]` 有限采用 | 静态废墟/建筑/地形高模；空间入口低面数不走 Nanite；**骨骼网格 Nanite 支持待 Phase 4 验证**，验证前群集一律用 HISM。 |
| **Lumen** | `[阶段决策]` 采用 + 回退 | 动态 GI；三灾光照预设由 DataAsset 驱动；中低档 Software Lumen / 烘焙回退（美术 §8.1）。PSO 预编译防切换卡顿。 |
| **MassEntity / StateTree** | `[待 Phase 4 原型验证]` | 候选用于丧尸/变异/昆虫群集感知与移动、NPC 行为树替代。**验证前**先用 C++ 轻量 Agent + HISM 交付 Slice C/D；API 未验证不写入生产路径。 |
| **UMG + ViewModel** | `[阶段决策]` 采用 | UI 只消费 IF 快照，不持有游戏状态；MVVM 插件是否启用 `[待 Phase 4 原型验证]`，默认用自研 `UObject` ViewModel 避免插件依赖。 |
| **GameplayTags** | `[阶段决策]` 采用 | 统一阵营/异能来源/实体状态标签；集中登记，禁止散落字符串。 |
| **PrimaryDataAsset / DataAsset** | `[阶段决策]` 采用 | 全部可调旋钮、异能池、尸潮构成、据点状态阈值集中资产化；代码中禁止硬编码 GDD 数值。 |
| **Unreal Insights / CSV Profiler / BuildGraph / Gauntlet** | `[阶段决策]` 采用 | 性能证据、自动化构建与冒烟测试；CI 强制跑合规检查器。 |

---

## 3. 系统分层与模块划分

依赖方向严格单向：**L0 → L1 → L2**；L3 作为平台服务被各层调用，不含玩法规则。L1 兄弟模块之间**只通过 IF 快照与事件通信**，禁止互相 include 内部头文件。

### 3.1 L0 基础层（Foundation）

| 模块 ID | 职责 | Unreal 载体 | 依赖 |
|---|---|---|---|
| `FND-Clock` | 唯一时间源；游戏时间片 `FGameTimeSlice` 广播；日/相位/是否夜间 | `UWorldSubsystem` | 无 |
| `FND-Contracts` | IF-1~IF-6 的 DTO、快照访问器、变更委托定义 | C++ `USTRUCT` + `DECLARE_MULTICAST_DELEGATE` | FND-Clock |
| `FND-Identity` | `FEntityId`、阵营/种类 Tag、`entityClaim`（R-1）、存活/觉醒标记 | `UActorComponent` + 轻量注册表 | FND-Contracts |
| `FND-Events` | 类型化事件总线 + 因果日志（背叛/抢夺可追溯） | `UWorldSubsystem` | FND-Contracts |
| `FND-DataConfig` | 四旋钮与全部可调参数的 DataAsset 仓库；配置校验 | `UPrimaryDataAsset` | 无 |
| `FND-RNG` | 具名随机流（`growth.awaken` / `npc.decision` / `npc.pool` …） | `FRandomStream` 容器 | FND-Clock |
| `FND-Save` | 存档边界：IF 快照 + 因果日志 + 时钟刻度 | `USaveGame` | FND-Contracts |
| `FND-Compliance` | 虚构词库、坐标白名单、域名白名单、构建期审计 | Editor Validator + CI 脚本 | FND-DataConfig |

### 3.2 L1 核心层（Core · 对应 GDD 8 系统）

| 模块 ID | GDD | 唯一产出的 IF | Unreal 载体 | 关键约束 |
|---|---|---|---|---|
| `CORE-Space` | SYS-01 | IF-4（`space.level` 供 IF-6 复用） | `UWorldSubsystem` + 空间容器组件 | 禁止空间为 `timeScale=0` 局部域，不冻结全局时钟；活物禁入；零动效 |
| `CORE-AbilityNuclei` | SYS-02 | **IF-6（主）** | `UWorldSubsystem` | 晶核 L(N) 分栏 + locked + raidLog；R-2 抢夺单事务入口 |
| `CORE-Growth` | SYS-03 | IF-6 的 `enemy.level[]`/`enemy.awakened[]`（推送） | `UWorldSubsystem` + 解析器 | 吞噬归属先到先得；觉醒固定游戏时间步判定；四旋钮同源 |
| `CORE-Social` | SYS-04 | IF-5（+ IF-6 `npc.awakened[]` 推送） | `UWorldSubsystem` | 分层更新 + 决策错峰；背叛因果硬约束 |
| `CORE-Horde` | SYS-05 | IF-1 | `UWorldSubsystem` + 波次生成器 | 与 IF-5 攻击预警严格独立；规模旋钮引用 FND-DataConfig |
| `CORE-Disaster` | SYS-06 | IF-2（含 `clock.t` 透出，权威源仍是 FND-Clock） | `UWorldSubsystem` + 阶段状态机 | 34 日算式；第 35 日后 `type=丧尸末日` 但 t 继续 |
| `CORE-City` | SYS-07 | IF-3 | `UWorldSubsystem` + 建造组件 | S0–S3 状态跃迁不套等级；区域天花板只限生成 |
| `CORE-Endgame` | SYS-08 | 不产出 IF | `UWorldSubsystem` | 只读消费 IF-3/1/4/5/6 + t；胜利即结束（D7） |

> SYS-09（生存数值）并入 `CORE-Disaster`（体温/环境）与 `CORE-City`（结构）；SYS-10（晶核掉落回收）并入 `CORE-AbilityNuclei`，由 `CORE-Growth`/`CORE-Social` 供给事件。不新建文档碎片。

### 3.3 L2 表现层（Presentation）

| 模块 ID | 职责 | 约束 |
|---|---|---|
| `PRES-ViewModel` | 每个 IF 一个只读 ViewModel；按需重建快照、版本号去抖 | 不写回 L1；不缓存业务规则 |
| `PRES-HUD` | UMG：周期时钟、异能/晶核统一面板、V7 意图、V9/V10 等级标识 | 文字/数字/形状多通道；不硬编码天数；UI 数字字段无固定宽度 |
| `PRES-WorldViz` | 世界空间箭头/爪痕、NPC 攻击贴花、等级边框、晶核来源章 | 材质实例参数驱动：`State`/`Damage`/`Dirt`/`WarmLight`/`Relation`/`Behavior`/`Health`/`Wound`/`Dead`/`Tier`/`CoreLevel`/`DropSource`/`ZombieLevel`/`MutantLevel`/`Tribe`/`SwarmCluster`；参数名与美术 §8.3 一致，**不指定色值** |
| `PRES-VFX` | 三灾覆盖层、吞噬/收取/觉醒一次性演出 | 禁止空间升级仍零动效；昆虫群集整体标识；演出 ≤200ms/1.5–2s 按美术规格 |

### 3.4 L3 平台与工具层

`PLAT-Streaming`（World Partition 流送源/HLOD）、`PLAT-GAS`（ASC/AttributeSet/GameplayEffect 注册）、`PLAT-AI`（导航、感知、群集；Mass 待验证）、`PLAT-Profiling`（stat 组/trace channel）、`PLAT-CI`（UBT/BuildGraph/Gauntlet/合规审计）。

### 3.5 接口契约（IF-1~IF-6 工程落地）

| IF | 快照类型 | 唯一产出方 | 消费方 | 更新语义 |
|---|---|---|---|---|
| IF-1 | `FIF1HordeState` | `CORE-Horde` | `PRES-WorldViz`、`CORE-City` | 阶段切换/预警确定时发布 |
| IF-2 | `FIF2DisasterState` | `CORE-Disaster` | HUD、`CORE-Horde`、`CORE-City` | 阶段切换发布；相位每帧只读 |
| IF-3 | `FIF3CityState` | `CORE-City` | V5 表现、`CORE-Endgame` | 据点跃迁/受击时发布 |
| IF-4 | `FIF4SpaceState` | `CORE-Space` | 双空间 UI、`CORE-AbilityNuclei`（复用 `space.level`） | 升级/存取时发布 |
| IF-5 | `FIF5NpcSocialState` | `CORE-Social` | V7 表现、抢夺预警来源 | 关系/行为/预警变化时发布 |
| IF-6 | `FIF6View`（复合视图，**非独立存储**） | `CORE-AbilityNuclei` | 统一面板、V9/V10 | 变化时重建视图；`space.level` 从 IF-4 现取、`npc.awakened[]` 由 SYS-04 推送且 `npcId` 对齐 IF-5（不复制身份字段） |

**硬规则**：IF-6 结构体**不得声明 `SpaceLevel` 字段**（复用而非重复定义，概念 §8.4 / 02 GDD §5）；觉醒 NPC 身份字段只在 IF-5 定义；`IF-1` 与 `IF-5.attack.alert` 不得合并（05/04 GDD 双向声明）；三方混战若新增攻击来源，先经主理人裁决，不新增 IF-7。

---

## 4. 关键数据流

### 4.1 日推进主链（唯一时间源驱动）

```
FND-Clock (固定步 FGameTimeSlice)
  ├→ CORE-Disaster: 阶段机 34 日 → IF-2(type/remainingDays)
  ├→ CORE-Horde: t≥35 且 (t-35)%10==0 → IF-1(azimuth/phase/nextDay)
  ├→ CORE-Growth: 固定游戏时间步按 p(t) 判觉醒 → IF-6.enemy.awakened[]
  ├→ CORE-Social: 分桶决策（T_dec=0.5 游戏日，错峰）→ IF-5
  └→ PRES-HUD: 只读 IF 快照；禁止自行计算 t / 天数
```

**不允许**任何系统用 `GetWorld()->GetDeltaSeconds()`、`FPlatformTime::Seconds()` 或 TimerManager 自行推算游戏日。表现层 VFX 可用真实 delta，但不参与规则判定（ADR-001）。

### 4.2 晶核抢夺事务（R-2 / D36）

```
CORE-Social 效用决策（仇恨/关系/记忆/晶核缺口）
  → CORE-AbilityNuclei.TryRaidNuclei(npcId, need)
      校验 protect_window → NPC_raid_cd → NPC_raid_cap → locked 库存
      →  transfers（单一游戏线程事务，无中间态）
      →  nuclei.raidLog[] += {npcId, L, count, timestamp}
      →  FND-Events.OnNucleiRaided
            ├→ CORE-Social: IF-5 attack.alert 标注来源（不新增接口）
            └→ PRES-HUD: 文字事件「谁抢/抢何种/多少/可从尸体夺回」
  → NPC 死亡：未用晶核回世界掉落 → 玩家可夺回（博弈闭环）
```

四旋钮与保护窗口全部读 `FND-DataConfig`；保护期内、冷却内、超单次上限均不转移，且给出文字反馈。

### 4.3 吞噬 vs 灵泉收取互斥（R-1 / D35）

```
玩家触摸非变异生物 → FND-Identity.SetClaim(entityId, player)
  → CORE-Space 允许收取入灵泉（个体判定，昆虫逐只）
  → CORE-Growth 吞噬解析前查 Claim：claimed==player → 免疫吞噬
未锁定中立个体 → 可被丧尸/变异吞噬，先到先得 + ClaimId 去重
```

### 4.4 后期强度兜底数据流（连锁效应③）

`FND-DataConfig` 集中定义四旋钮：`①强度曲线 attr(n)=attr0×(1+a·n^b)`（CORE-Growth）、`②区域天花板 levelCap(region)`（CORE-City → 生成限制）、`③尸潮规模 scaleFactor(maxLevel)`（CORE-Horde）、`④吞噬折算衰减 decay^Δlevel`（CORE-Growth）。SYS-05/07 只引用同一 DataAsset，不得各自复制参数。

---

## 5. 数值与内存安全（D20/D33/D47 无上限与固定成本的工程护栏）

- 逻辑等级 `int32`，`[阶段决策]`；派生数学用 `double`；**禁止按等级分配数组**。
- 晶核升级成本固定为每级 100 颗 L(N) + 1 颗 L(N+1)（D47），直接用 `int64` 库存比较即可，无 `10^N` 整数问题；晶核库存每栏 `int64` + 软上限（GDD 02 §7 建议 99999/栏）。
- 引擎面向的 HP/伤害/速度等 `float` 字段在写入前做**饱和截断**（如 1e9 量级，阈值标定见 ADR-005）；触发时写遥测告警，**不静默改设计数值**。数值饱和 ≠ 设计封顶，D20/D33 语义保持不变。
- UI 等级文本无固定宽度；视觉边框层数按美术规则封顶后仅换数字/文字（美术 §5.7），不新增色相。

---

## 6. 地图与合规数据流（硬红线）

```
[阶段决策] 云湖城 = 本地虚构 DataAsset（纯局部网格坐标，无经纬度、无真实 POI）
  ├→ World Partition 单元 + Data Layers（三灾覆盖层/尸潮夜/第0日道具）
  ├→ CORE-City 据点/生成区坐标来自同一虚构资产
  └→ FND-Compliance 构建期检查：资产名/场景节点/UI 文本/坐标/网络域名
```

- 禁止真实地名/地标/地址、军事禁区、涉密单位、未公开敏感坐标；变异生成区与三方混战热点同样受约束（概念 C-1~C-5 / 07 GDD §7）。
- **默认无在线地图接入**。若未来必须接入，仅允许腾讯地图／高德／百度／天地图四家国内合规商；禁 Google Maps / OpenStreetMap 海外源 / Mapbox；使用 GCJ-02；**代码与配置中禁止内嵌任何可用地图 API Key**，密钥走后端代理与域名白名单；领土要素（国界、台湾、南海诸岛）须符合国家标准；如涉用户位置数据按 PIPL 本地私有存储。
- 合规检查未通过 = 构建失败，一票否决，不进入评审门。

---

## 7. 性能策略与工程预算

> 以下为**工程预算建议范围**（不是 GDD 设计数值），须在**用户已拍板的标定硬件基线：RTX 3060 / Ryzen 5 5600，1080p 高画质档**上，按 Slice A–D 用 Unreal Insights/CSV Profiler 以 **p95 而非均值**标定。该硬件与画质档为所有 p95 预算的标定前提，换硬件或换档须重新标定。

| 指标 | 阶段目标范围 | 标定方法 | 超预算回退 |
|---|---|---|---|
| 帧率 | 1080p–1440p 60fps，p95 ≥55fps | Slice A–D 各录 10 分钟 CSV | 降画质档 |
| GameThread | ≤10ms 均值 / ≤14ms p95 | `stat unit` + Insights | 降 NPC 桶数、AI 感知距离 |
| NPC 决策单桶 | ≤1.5ms p95（80 NPC / 32 桶） | Insights 单 channel | 桶↑ / Tier 降级 |
| 三方混战同屏 | 150–250 战斗单位，高档 ≤400 | 尸潮 Slice 录制 | 密度上限/LOD |
| Draw call | 常态 ≤1200 / 峰值 ≤2000 | `stat RHI` | HISM 合并、贴花图集 |
| 材质参数更新 | ≤200 次/帧 | 自定义计数器 | HISM custom data 批处理 |
| 天灾切换 | 过渡 ≤2s，单帧卡顿 ≤33ms | 逐灾 profile + PSO 预编译 | 降粒子/Nanite 密度 |
| 内存工作集 | 6–10GB，流送池 ≤2GB | `stat streaming` | 降 Nanite 密度/HLOD |
| 觉醒判定 | 每 0.1 游戏日一次，≤0.2ms | 单测 + Insights | 调粒度（不改 p(t) 公式） |
| 存档序列化 | IF 全快照 ≤50ms | 自动存档计时 | 增量序列化 |

**主要性能杠杆**：决策错峰（ADR-003）、HISM/共享材质实例与贴花图集（美术 §8.6）、World Partition 流送、群集聚合（昆虫不逐只标注）、事件驱动而非轮询、固定步判定替代逐帧判定。

---

## 8. 阶段决策 vs Phase 4 原型验证

| 项 | 归类 | 说明 |
|---|---|---|
| 分层/IF 所有权/时钟唯一源/晶核事务模型/合规离线数据流/数值饱和 | `[阶段决策]` | 本期定案，改动需新 ADR |
| UE5 小版本 | `[用户已拍板：暂不钉定]` | Phase 4 spike 验证后再定；当前按通用 UE5 API 设计，版本敏感 API 不入生产 |
| 性能标定硬件基线 | `[用户已拍板]` | RTX 3060 / Ryzen 5 5600，1080p 高画质档；所有 p95 预算的标定前提 |
| MassEntity / StateTree 是否承担群集与 NPC 行为 | `[待 Phase 4 原型验证]` | 失败回退 C++ Agent + HISM |
| GAS 在 Mass 代理上的挂载方式 | `[待 Phase 4 原型验证]` | 失败回退 TierA/玩家用 GAS，群集用简化状态机 |
| Nanite 骨骼网格、MVVM 插件、软件 Lumen 回退画质 | `[待 Phase 4 原型验证]` | 以实机 profile 为准 |
| 全部工程预算数值 | `[待 Phase 4 标定]` | 在已拍板硬件（RTX 3060 / Ryzen 5 5600，1080p 高画质）上按 Slice A–D 以 p95 收敛 |
| 觉醒判定频率口径（逐帧 → 固定游戏时间步） | `[需回写 GDD]` | 见 `99-architecture-review.md` §6 |

---

## 9. 测试证据路径规划（Phase 4 建立，本期不产出代码）

| 验证对象 | 建议证据路径 |
|---|---|
| 时钟固定步 / 第 35 日边界 / 暂停与快进 | `tests/architecture/clock_tick.test.cpp` |
| IF-6 字段复用与抢夺四边界 | `tests/integration/if6_raid_transaction.spec.cpp` |
| IF-1 与 IF-5 独立性、IF-3 胜利判定 | `tests/integration/if_contracts.spec.cpp` |
| NPC 决策错峰/背叛因果/性能桶 | `tests/integration/social_stagger.spec.cpp` |
| 觉醒率 p(t) 与吞噬折算 | `tests/unit/growth_curve.test.cpp` |
| 数值饱和与固定成本（D47） | `tests/unit/numeric_safety.test.cpp` |
| 合规审计器（词库/坐标/域名） | `tests/ci/compliance_gate.sh` |

---

> **文档结束 · 00-master-architecture.md v1.0** · 配套 5 条 ADR、架构评审与控制清单。
