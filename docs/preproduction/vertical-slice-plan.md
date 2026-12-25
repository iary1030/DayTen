# 垂直切片实施计划 ·《第十日》(Day Ten)

| 项 | 内容 |
|---|---|
| 文档类型 | Phase 4 预制作 · 垂直切片实施计划（P4-T3） |
| 版本 | v1.0 |
| 作者 | 程基岩（Cheng Jiyan）· 技术总监 / 主程 |
| 产出文件 | `docs/preproduction/vertical-slice-plan.md`（本轮唯一产出） |
| 权威输入 | `docs/architecture/00-master-architecture.md` §4/§5/§7/§8/§9；`docs/architecture/00-control-checklist.md` §0~§5；`docs/architecture/99-architecture-review.md` §7（放行意见与 Slice 结束须关闭 2 项）；`docs/architecture/adr/ADR-001`~`ADR-005`；`docs/architecture/01-meta-persistence-and-survival-extension.md`；`design/gdd/00-system-decomposition.md` §2 IV-Rank 矩阵 / §3 四波次 / §7 Playtest Slices |
| 配套基线 | 用户已拍板：标定硬件 RTX 3060 / Ryzen 5 5600，1080p 高画质档；UE5 小版本**暂不钉定**，Phase 4 spike 验证后再定 |

> **纪律声明**
> 1. 本轮 Phase 4 **只出规格与计划文档，不落地任何代码/工程，不做 spike 实测，不建工程**。文中 spike 均为"计划在 Slice 中执行"的清单、判定标准与回退路径，本轮不执行。
> 2. **不新增 IF 编号**（接口表止于 IF-6）；**不修改 GDD 设计数值**；**不指定美术 HEX**（表现只用材质参数名与语义描述）。
> 3. **D47 晶核成本口径**：固定 **100 颗 L(N) + 1 颗 L(N+1)**，主体与引子为两种独立晶核、**互不抵扣**、**不再 ×10**、**每级恒定**；ADR-005 已将成本判定简化为 `int64` 直接比较，**不存在 log10 域成本**，本计划按此实现，不复活任何"曲线爆炸/软封顶"表述。
> 4. 群集 AI 走用户拍板路径：**先 spike，失败回退 C++ 轻量 Agent + HISM**。UE5 小版本维持"暂不钉定"口径，spike 结论登记 `docs/engine-reference/<engine>/VERSION.md` 或新 ADR 后才解禁版本敏感 API。
> 5. 工程量估算均为**建议初值，待 Phase 5 冲刺规划细化**；任何提交、删除、上线等动作须人工审批。

---

## 1. 实施总览

### 1.1 Slice 路线图（遵循四波次依赖）

系统拆解 §3 的波次顺序为 **W0（天灾 IF-2 + 空间 IF-4）→ W1（晶核 IF-6）→ W2（成长 ∥ NPC）→ W3（尸潮 IF-1 + 建城 IF-3）→ W4（终局）**。Slice A–D 严格映射该顺序，不倒置依赖：

| Slice | 主题 | 覆盖系统/波次 | 对应控制清单 §4 门禁 | 依赖前置 | 结束时关闭的架构评审项 |
|---|---|---|---|---|---|
| **A** | 前 34 日可玩基线 | SYS-06 天灾 + SYS-01 空间（W0） | Slice A 前：时钟/IF-4/IF-2 单测通过；合规审计器在 CI 运行；禁止空间零动效纳入截图基线 | 无（起点） | p95 基线建立（§7-5 收敛的前半） |
| **B** | 晶核经济与交易原子性 | SYS-02 晶核（W1）+ SYS-03 成长简化接入 | Slice B 前：IF-6 字段复用对照通过；晶核公式与抢夺四边界单测通过；固定成本测试通过 | A（FND-Clock / FND-Contracts / FND-DataConfig / 合规门禁） | D47 固定成本可玩性结论（Spike-6 第一段） |
| **C** | 社会张力与接口独立性 | SYS-04 NPC（W2）；IF-1/IF-5 契约级独立性；成长觉醒判定接入 | Slice C 前：NPC 单桶 p95 达标；背叛因果日志抽测 20 次可追溯；IF-1/IF-5 独立性检查通过 | B（IF-6 晶核来源/抢夺事件） | **群集 AI spike 结论**（评审 §7-4，见 §3.1）；p95 压力段 |
| **D** | 后期强度与集成 | SYS-03 成长（完整）+ SYS-05 尸潮 + SYS-07 建城（W3）；终局只读消费（W4 接缝） | Slice D 前：四旋钮同源检查通过；饱和遥测可用；同屏单位与天灾切换预算达标 | C（NPC/成长状态）+ B（晶核枢纽） | **工程预算 p95 实测收敛**（评审 §7-5，见 §4）；D47 门槛链平衡结论（Spike-6 第二段） |

**依赖要点**

- W2 的 SYS-03 与 SYS-04 彼此只通过"吞噬/攻击事件"弱耦合，可并行；但 Slice C 的门禁只验 NPC 侧，成长完整验证放到 Slice D，避免把 W3 尸潮压力提前塞进 C。
- **IF-1/IF-5 独立性在 Slice C 是"契约级"检查**（字段定义冻结于 `FND-Contracts`，IF-1 与 IF-5 `attack.alert` 字段/视觉不共用）；IF-1 的完整产出方 `CORE-Horde` 属 W3，在 Slice D 才落地同屏压力测试。二者不矛盾，分别对应"接口边界冻结"与"生产者压测"。
- `CORE-Endgame` W4 在 Slice D 只做只读消费接缝（IF-3 收复率 + `deathContext`），不做完整终局演出；meta 双缓冲/`ResolveLethal` 契约在 Slice A 冻结、在 D 做回归。

### 1.2 可观测性通道约定（每 Slice 可独立开关）

> 命名为本计划的**工程约定**，不写入生产代码；具体 trace channel 注册 API 属版本敏感点，归 Spike-2 验证后实现（R-8）。每通道需有独立开关，可单开单关而不影响其他子系统。

| Slice | `stat` 组（建议名） | Insights trace channel（建议名） | 主要用途 |
|---|---|---|---|
| A | `stat DT_Clock` / `stat DT_IF` / `stat DT_Compliance` | `dt.clock.tick`、`dt.if2.phase`、`dt.if4.space`、`dt.compliance.audit` | 固定步、日边界、IF-2/IF-4 快照、审计耗时 |
| B | `stat DT_Nuclei` / `stat DT_Raid` | `dt.if6.view`、`dt.nuclei.tx`、`dt.d47.cost` | IF-6 复合视图去抖、抢夺事务、100+1 比较 |
| C | `stat DT_Social` / `stat DT_Buckets` | `dt.npc.bucket`、`dt.npc.betray`、`dt.if.contract` | 32 桶错峰、背叛因果、IF-1/IF-5 独立 |
| D | `stat DT_Growth` / `stat DT_Horde` / `stat DT_Disaster` / `stat DT_Viz` | `dt.growth.awaken`、`dt.horde.swarm`、`dt.disaster.transition`、`dt.numeric.saturate`、`dt.save.serialize` | 觉醒判定、同屏单位、天灾切换、饱和遥测、存档 |

### 1.3 阶段决策 / 待验证分界（沿用主架构 §8）

| 归类 | 条目 | 本计划处理 |
|---|---|---|
| `[阶段决策]` | 分层/IF 所有权/时钟唯一源/晶核事务模型/合规离线数据流/数值饱和、Meta-Run 物理分离、`ResolveLethal` 统一漏斗 | 直接作为 Slice 实现基线，改动需新 ADR |
| `[用户已拍板]` | UE5 小版本暂不钉定；硬件 RTX 3060 / R5 5600、1080p 高画质档；群集 AI 先 spike 失败回退 | 保留口径，不自行决断（§8） |
| `[Phase 4 验证]` | MassEntity/StateTree + GAS 群集、Nanite 骨骼、MVVM 插件、软件 Lumen 回退、UE5 小版本 | 全部进 §3 spike 清单，本轮不执行 |
| `[Slice 标定]` | 全部工程预算数值、饱和阈值、D47 门槛链可玩性 | §4 p95 方案 + §3.6 平衡 spike |

---

## 2. Slice A–D 详述

### 2.1 Slice A · 前 34 日可玩基线（W0）

| 项 | 内容 |
|---|---|
| **目标（引用门禁）** | 满足控制清单 §4「Slice A 前」：时钟/IF-4/IF-2 单测通过；合规审计器在 CI 中运行；禁止空间零动效检查纳入截图基线。回答拆解 §7 的问题："无丧尸的前 34 日，仅靠双空间经营 + 天灾应对 + 城建，是否足够好玩不空窗？" |
| **依赖前置** | 起点，无前置 Slice；需先冻结 `FND-Clock`/`FND-Contracts`/`FND-DataConfig` 契约与合规词库（Spike-2 通用 API 口径先行） |
| **实施内容** | ① `UFNDClockSubsystem`：固定步 `uint64 GameTick`、1 日 = 216000 tick、`FGameTimeSlice`、`OnDayBoundary` 幂等、单帧最多补 5 步并记遥测（ADR-001）；② `CORE-Disaster` 34 日状态机 → IF-2（六字段，`clock.t` 透出但权威在 FND-Clock）；③ `CORE-Space` → IF-4（八字段，禁止 `timeScale=0` 局部域、活物禁入、升级零动效）；④ `FND-Save`/Meta 分区与 `ResolveLethal` **契约冻结**（实现落地按扩张附录，本 Slice 只定边界与字段归属）；⑤ `FND-Compliance` 编辑器 Validator + CI 审计器接入（见 §6）；⑥ 生存衰减（D45/D46）只在此处冻结"走固定步、不写真实 delta"的契约与旋钮 DataAsset 结构 |
| **验收标准** | 同种子 + 同 tick 序列结果可复现；60/144fps 下第 35 日边界与日相位一致；IF-2/IF-4 字段与架构 §3.5 对照零漂移；禁止空间升级后**零动效**截图基线入库；合规审计器在首个可运行版本前于 CI 跑通且红项阻断；Meta/Run 分区字段归属评审通过 |
| **证据路径** | `tests/architecture/clock_tick.test.cpp`；`tests/ci/compliance_gate.sh`；`tests/integration/if_contracts.spec.cpp`（IF-2/IF-4 部分）；截图基线目录（禁止空间零动效） |
| **stat / channel** | `stat DT_Clock` / `DT_IF` / `DT_Compliance`；`dt.clock.tick`、`dt.if2.phase`、`dt.if4.space`、`dt.compliance.audit`（可独立开关） |
| **回退** | 固定步丢步超阈值时按 ADR-001 记遥测 + 性能提示，不改时钟口径；合规红项一律 FAIL，无例外通道 |

### 2.2 Slice B · 晶核经济与交易原子性（W1）

| 项 | 内容 |
|---|---|
| **目标（引用门禁）** | 满足控制清单 §4「Slice B 前」：IF-6 字段复用对照通过；晶核公式与抢夺四边界单测通过；固定成本测试通过。回答拆解 §7 的 D47 后问题："100+1 恒定成本 + 高阶引子需对应等级敌人的门槛链，是否形成可读成长曲线？前期空窗是否可接受？"（重点验门槛链，不验曲线爆炸） |
| **依赖前置** | Slice A 完成（唯一时钟、IF-4 `space.level` 可供 IF-6 复用、合规门禁在 CI）；`FND-Contracts` 已冻结 IF-6 十类字段 |
| **实施内容** | ① `UDTAbilityNucleiSubsystem` 作为 IF-6 唯一所有者；② `FIF6View` **复合视图**：结构体**不声明 `SpaceLevel`**，由 `GetSpaceLevel()` 从 IF-4 现取；`npc.awakened[]` 由 SYS-04 推送、`npcId` 对齐 IF-5 且不复制身份字段（ADR-002）；③ `TryUnlock`/`TryUpgrade` 成本固定 **100 颗 L(N) + 1 颗 L(N+1)**，主体/引子互不抵扣，`int64` 直接比较（ADR-005，**无 log10 域**）；④ `TryRaidNuclei` 单一游戏线程事务：依次校验 `protect_window` → `NPC_raid_cd` → `NPC_raid_cap` → `locked[]` 库存，成功一次性转移并写 `raidLog[]` + 发 `OnNucleiRaided`（→ IF-5 既有 `attack.alert` 标注来源，→ HUD 文字反馈），**不新增 IF-7**；⑤ GAS 仅用于能力执行，不承载库存/交易；⑥ 版本号去抖的视图重建与剖析 |
| **验收标准** | IF-6 结构体字段对照表无 `SpaceLevel`、无 IF-5 身份字段重复；任意 N→N+1 成本恒为 100 L(N)+1 L(N+1)（含 N=0、极大 N）；四边界各有一条失败用例且库存不变、`raidLog[]` 仅在成功时追加；保护期/冷却/超限/库存不足均给出文字反馈；抢夺来源在 IF-5 可见且未新建接口；复合视图重建按版本号去抖、Slice B 剖析记录入库 |
| **证据路径** | `tests/integration/if6_raid_transaction.spec.cpp`；`tests/unit/nuclei_cost_d47.test.cpp`（**D47 固定成本单测**）；`tests/unit/numeric_safety.test.cpp`；`tests/integration/if_contracts.spec.cpp`（IF-6 字段复用对照） |
| **stat / channel** | `stat DT_Nuclei` / `DT_Raid`；`dt.if6.view`、`dt.nuclei.tx`、`dt.d47.cost`（可独立开关） |
| **回退** | 视图重建超预算 → 加强去抖/按需重建，不改 IF-6 复用纪律；平衡不可接受时**不改 100+1 口径**，转 §3.6 门槛链验证与主理人裁决 |

### 2.3 Slice C · 社会张力与接口独立性（W2）

| 项 | 内容 |
|---|---|
| **目标（引用门禁）** | 满足控制清单 §4「Slice C 前」：NPC 单桶 p95 达标（≤1.5ms，80 NPC / 32 桶）；背叛因果日志抽测 20 次可追溯；IF-1/IF-5 独立性检查通过。回答拆解 §7："NPC 结盟/背叛是否可追溯因果、是否制造 P4 双刃剑张力而非纯挫败？" |
| **依赖前置** | Slice B 完成（IF-6 晶核来源、`OnNucleiRaided` 事件已可用）；成长觉醒判定按 ADR-001 固定步接入（完整成长压力留 Slice D） |
| **实施内容** | ① `UDTNPCSocialSubsystem`：预分配 `FNPCAgent` 结构体池、`FEntityId` 索引；稀疏邻接 K≤16、有界环形记忆≤16 条、惰性衰减（ADR-003）；② 三层更新 Tier A(≤12)/B(≤40)/C(其余)，Tier 切换滞后区防抖；③ `T_dec=0.5 游戏日` 切 32 桶按 `FEntityId` 稳定哈希错峰，桶索引由固定时间片推进；④ 即时重估双闸（每代理 2s 冷却 + 每帧全局 ≤8 次）；⑤ 背叛必须有负面记忆/仇恨来源，写因果日志；⑥ IF-5 八类字段；抢夺来源在既有 `attack.alert` 标注；⑦ IF-1 与 IF-5 `attack.alert` **字段与视觉不共用**（契约级冻结，完整 IF-1 生产者属 W3/Slice D）；⑧ 表现层 Tier B/C 走 HISM custom data + 共享贴花图集，禁逐个体动态材质实例；⑨ 群集 AI spike 在本 Slice 执行并出结论（§3.1） |
| **验收标准** | 32 桶单桶决策 p95 ≤1.5ms（Insights 单 channel 证据）；20 次背叛抽样均可定位触发记忆/仇恨来源且无因背叛为 0；关系边≤16/代理、记忆≤16/代理；即时重估双闸生效（尸潮预警模拟下无尖峰）；IF-1/IF-5 字段与视觉通道对照独立、无合并；热路径无 UObject 新建/容器扩容；群集 AI spike 结论落文档并通过主理人确认（回退路径已拍板） |
| **证据路径** | `tests/integration/social_stagger.spec.cpp`；`tests/integration/if_contracts.spec.cpp`（IF-1/IF-5 独立性）；`tests/integration/if6_raid_transaction.spec.cpp`（抢夺→IF-5 来源联动回归）；spike 报告（§3.1，登记路径见 §8 前的说明） |
| **stat / channel** | `stat DT_Social` / `DT_Buckets`；`dt.npc.bucket`、`dt.npc.betray`、`dt.if.contract`（可独立开关） |
| **回退** | 单桶超 1.5ms → 增桶 / Tier 降级 / AI 感知距离下调（不改设计数值）；群集 AI spike 失败 → **C++ 轻量 Agent + HISM**（用户拍板回退），架构不改 |

### 2.4 Slice D · 后期强度与集成（W3 + W4 接缝）

| 项 | 内容 |
|---|---|
| **目标（引用门禁）** | 满足控制清单 §4「Slice D 前」：四旋钮同源检查通过；饱和遥测可用；同屏单位与天灾切换预算达标。回答拆解 §7："等级无上限下四旋钮能否把后期强度控制在可玩区间？"并关闭架构评审 §7-5（p95 实测收敛）与 §3.6 门槛链平衡结论 |
| **依赖前置** | Slice C（NPC/成长状态）+ Slice B（晶核枢纽）；`CORE-Growth` 完整实现、`CORE-Horde`/`CORE-City` W3 就位 |
| **实施内容** | ① `CORE-Growth`：`F(n)=10×2^(n−1)` 吞噬成长、`entityClaim` 归属先到先得（R-1）、觉醒 `p(t)` 每固定游戏时间步（建议 0.1 游戏日）判定一次（W-1 已回写 GDD）；② 四旋钮集中 `FND-DataConfig`：强度曲线 / 区域天花板 / 尸潮规模 / 吞噬折算衰减，`SYS-03/05/07` 只引用同一 DataAsset；③ ADR-005 数值三层：逻辑 `int32` / 数学 `double` / 引擎 `float` 写入前饱和截断（建议阈值 1e9，Slice D 标定）+ 遥测告警，**不修改 D20/D33 无上限语义**；④ `CORE-Horde` 第 35 日 `(t−35)%10` 尸潮 → IF-1，与 IF-5 独立；⑤ `CORE-Disaster` 三灾 Data Layer 覆盖层切换 + PSO 预编译；⑥ `CORE-City` IF-3 S0–S3 状态跃迁；⑦ `CORE-Endgame` 只读消费接缝 + `deathContext` 回归；⑧ 群集 AI spike 若通过则按结论迁移（§3.1）；⑨ D47 门槛链 playtest（§3.6）；⑩ 软件 Lumen 回退画质与 Nanite 骨骼 spike 结论落地（§3.3/§3.5） |
| **验收标准** | 四旋钮仅一处定义、三系统引用对照零复制；饱和触发写遥测且 UI 仍显示真实逻辑等级；同屏 150–250 单位（高档 ≤400）p95 达标；天灾切换 ≤2s、单帧卡顿 ≤33ms；觉醒判定 ≤0.2ms/次；存档 IF 全快照 ≤50ms；Meta/Run 双缓冲与 `deathContext` 回归通过；全部 p95 指标按 §4 收敛或有记录的回退动作；D47 门槛链 playtest 结论登记 |
| **证据路径** | `tests/unit/growth_curve.test.cpp`；`tests/unit/numeric_safety.test.cpp`；`tests/integration/if_contracts.spec.cpp`（IF-3 胜利判定 + IF-1/IF-5 复核）；`tests/ci/compliance_gate.sh`（全量回归）；Insights/CSV 录制证据（§4） |
| **stat / channel** | `stat DT_Growth` / `DT_Horde` / `DT_Disaster` / `DT_Viz`；`dt.growth.awaken`、`dt.horde.swarm`、`dt.disaster.transition`、`dt.numeric.saturate`、`dt.save.serialize`（可独立开关） |
| **回退** | 同屏超预算 → 降密度/LOD/群集聚合；天灾切换超预算 → PSO 预热 + 降粒子/Nanite 密度；饱和阈值过低削平体验 → 按标定上调阈值，**不改设计语义**；群集 AI spike 失败维持 C++/HISM |

---

## 3. spike 清单（计划执行；本轮不实测）

> 所有 spike 的**目的/假设/验证方法/通过标准/失败回退/优先级/归属 Slice**如下。Spike-2（UE5 小版本）为其他 spike 的前置：先验证通用 API 兼容性并钉定版本，再判定版本敏感特性。**结论统一登记 `docs/engine-reference/<engine>/VERSION.md` 或新 ADR 后才解禁版本敏感 API**。

### 3.1 Spike-1 · 群集 AI：MassEntity/StateTree + GAS 集成

| 字段 | 内容 |
|---|---|
| 目的 | 判定 UE5 钉定版本的 MassEntity/StateTree 能否承担丧尸/变异/昆虫群集感知与移动，并在 Mass 代理上挂载 GAS 能力执行；决定 Slice C/D 群集实现路径 |
| 假设 | Mass 代理 + StateTree 可表达群集行为，GAS 可挂 ASC/GameplayEffect 且成本可控；若挂 ASC 过重则退回分层方案 |
| 验证方法 | 建最小原型（非生产工程）：① 百级群集实体的感知/移动/行为切换；② Mass 代理挂 ASC 与 GameplayEffect 激活开销；③ 同场景对照 C++ 轻量 Agent + HISM 的 Insights profile（GameThread / 单帧卡顿 / 内存）；④ 对照架构 §7 同屏 150–250（高档 ≤400）预算 |
| 通过标准 | 群集决策与感知 p95 不劣于 C++ Agent + HISM 基线且满足 §7 同屏预算；GAS 在 Mass 代理上激活无异常；无版本敏感 API 臆造、结论可写 VERSION.md/ADR |
| 失败回退 | **用户已拍板：回退 C++ 轻量 Agent + HISM**（ADR-003 既定方案）；GAS 若挂 Mass 成本过高 → "玩家/TierA 用 GAS、群集用简化状态机"（架构评审 §5 备选）。架构不改 |
| 优先级 | **P0**（关闭评审 §7-4，阻塞 Slice C/D 群集路径） |
| 归属 Slice | Slice C（执行出结论）→ Slice D（按结论迁移/复核） |

### 3.2 Spike-2 · UE5 小版本钉定（通用 API 兼容性验证）

| 字段 | 内容 |
|---|---|
| 目的 | 验证通用 UE5 API（Subsystem/GAS/World Partition/HISM/Insights）在候选小版本的一致性，确定最终小版本 |
| 假设 | 存在一个候选小版本能同时满足本计划全部 `[阶段决策]` 机制且无需改造生产代码；版本敏感 API 只在钉定后解禁 |
| 验证方法 | 按候选小版本逐项编译/运行最小 API 兼容矩阵（含 trace channel 注册、平台原子替换 API、Data Layer 组合）；记录失败项与规避方式；不改任何 GDD 数值 |
| 通过标准 | 兼容矩阵无阻断项；结论与最终小版本登记 `docs/engine-reference/<engine>/VERSION.md` 或新 ADR；在此之前生产代码只用通用 UE5 API |
| 失败回退 | 维持 **"暂不钉定"** 口径，继续通用 API 子集；任何版本敏感 API 不写入生产路径；由主理人裁决候选版本（§8） |
| 优先级 | **P0**（Spike-1/3/4/5 的前置） |
| 归属 Slice | Slice A（启动验证，先于其他 spike）→ 结论在 Slice C/D 前完成登记 |

### 3.3 Spike-3 · Nanite 骨骼网格

| 字段 | 内容 |
|---|---|
| 目的 | 验证骨骼网格 Nanite 在目标硬件/画质档下的可用性，决定群集单位是否可用 Nanite 骨骼 |
| 假设 | 若 Nanite 骨骼稳定且收益为正，可在高画质档用于群集；验证前一律 HISM |
| 验证方法 | 高画质档下对骨骼群集开/关 Nanite 做 A/B（Insights GPU/内存 + 截图语义一致性），覆盖三灾覆盖层；对照 §7 draw call ≤1200/峰值 ≤2000、内存工作集 6–10GB |
| 通过标准 | Nanite 骨骼不引入单帧卡顿/显存超预算，且群集表现可辨；通过后才允许在对应画质档启用 |
| 失败回退 | **验证前群集一律用 HISM**；未通过则维持 HISM + LOD + 共享材质实例，不引入 Nanite 骨骼 |
| 优先级 | P1 |
| 归属 Slice | Slice A（建立 HISM 基线）→ Slice D（压力验证与结论） |

### 3.4 Spike-4 · MVVM 插件

| 字段 | 内容 |
|---|---|
| 目的 | 验证 UE5 MVVM 插件是否值得启用，决定 UI ViewModel 载体 |
| 假设 | MVVM 插件能降低 IF 快照绑定成本且不引入版本风险；否则自研 `UObject` ViewModel 足够 |
| 验证方法 | 以 IF-4/IF-6 只读快照为样本，分别用插件与自研 `UObject` ViewModel 做绑定原型；对比版本号去抖、重建开销、调试体验与插件依赖面 |
| 通过标准 | 插件方案在去抖/开销/依赖面均不劣于自研，且不触碰版本敏感 API；结论登记 VERSION.md/ADR |
| 失败回退 | **默认用自研 `UObject` ViewModel**（架构 §2 已定默认），禁用插件依赖；UI 仍只消费 IF 快照、不持有游戏状态 |
| 优先级 | P2 |
| 归属 Slice | Slice A（UI 基线）→ Slice B/C（IF-6/IF-5 面板复核） |

### 3.5 Spike-5 · 软件 Lumen 回退画质

| 字段 | 内容 |
|---|---|
| 目的 | 验证中低档 Software Lumen / 烘焙回退在目标硬件上的画质与性能可接受性 |
| 假设 | 高画质档 Lumen 达标；中低档可回退到 Software Lumen 而不破坏三灾语义区分（美术 §8.1） |
| 验证方法 | 三灾覆盖层 × 多画质档 A/B 截图语义复核 + Insights GPU profile；对照帧率 p95 ≥55fps 与天灾切换 ≤2s/单帧 ≤33ms |
| 通过标准 | 回退档帧率 p95 达标，三灾光照/氛围语义可辨（按美术参数名与语义验收，**不指定 HEX**），切换无超预算卡顿 |
| 失败回退 | 降粒子/Nanite 密度并维持 Software Lumen；极端情况用烘焙静态光照 + 参数化天灾覆盖层，不改 IF/设计数值 |
| 优先级 | P1 |
| 归属 Slice | Slice A（基线）→ Slice D（三灾压力复核） |

### 3.6 Spike-6 · D47 固定成本经济平衡（门槛链可玩性）

| 字段 | 内容 |
|---|---|
| 目的 | 验证新曲线——**100+1 恒定、无抵扣、无软顶**——在 Slice B/D 的可玩性与平衡，重点验证"高阶引子需对应等级敌人掉落"的门槛链，而不是成本曲线爆炸 |
| 假设 | 成本恒定后成长节奏由敌人等级/掉落门槛链传导；前期空窗可接受，后期不因恒定成本而失去成长反馈 |
| 验证方法 | Slice B：固定 N→N+1 成本断言 + 前 34 日无晶核来源的可读性 playtest；Slice D：高等级区间门槛链（L(N+1) 引子供给）可达性、四旋钮同源下后期强度曲线观测、`dt.d47.cost`/`dt.numeric.saturate` 遥测；记录"卡在引子"的时长分布 |
| 通过标准 | 任意 N 成本恒为 100 L(N)+1 L(N+1)（单测锁定）；playtest 中成长反馈可读、门槛链不产生死局；饱和遥测能反映后期强度而不误判为设计封顶 |
| 失败回退 | **不改 100+1 口径、不复活 ×10/抵扣/log10 域**；回退为调整敌人等级分布与 L(N+1) 引子掉落门槛链（GDD 侧另行裁决，§8），或用四旋钮调平后期强度；任何设计数值调整须主理人/策划批准 |
| 优先级 | **P0**（Slice B/D 放行相关） |
| 归属 Slice | Slice B（成本正确性 + 前期空窗）→ Slice D（门槛链 + 后期平衡结论） |

---

## 4. p95 标定方案

### 4.1 标定前提与方法

- **硬件/画质档（用户已拍板）**：RTX 3060 / Ryzen 5 5600，1080p 高画质档。换硬件或换档须重新标定。
- **工具**：Unreal Insights + CSV Profiler；每个 Slice 各录约 10 分钟，取 **p95 而非均值**（帧时间类同时记录均值与 p95）。
- **采样纪律**：每指标对应 §1.2 的独立 channel，可单开单关；超预算必须留存 Insights 截图/CSV 到证据路径，先降画质档/密度，**不改设计数值**（控制清单 §0 第 9 条）。
- **关闭条件**：架构评审 §7-5 要求 Slice 结束时收敛的项——NPC 单桶 ≤1.5ms、同屏 150–250 单位、天灾切换 ≤2s、内存 6–10GB——全部在 Slice D 汇总判定。

### 4.2 核心十项指标（主架构 §7 / 控制清单 §2）

| # | 指标 | 目标范围 | 标定 Slice | 采集方法（工具 / channel） | 超预算回退动作 |
|---|---|---|---|---|---|
| 1 | 帧率 | 1080p–1440p 60fps，**p95 ≥55fps** | A/B/C/D 全程各 10min | CSV Profiler；`stat unit` | 降画质档 |
| 2 | GameThread | ≤10ms 均值 / **≤14ms p95** | A 基线，C/D 压力 | Insights；`stat DT_Social`/`DT_Horde` | 降 NPC 桶数、AI 感知距离 |
| 3 | NPC 单桶决策 | **≤1.5ms p95**（80 NPC / 32 桶） | C 主测，D 复核 | Insights 单 channel `dt.npc.bucket` | 增桶 / Tier 降级 |
| 4 | 三方混战同屏单位 | 150–250，高档 **≤400** | D（尸潮 Slice 录制） | Insights；`dt.horde.swarm` | 降密度 / LOD / 群集聚合 |
| 5 | Draw call | 常态 ≤1200 / 峰值 ≤2000 | A 基线，D 峰值 | `stat RHI` | HISM 合并、贴花图集 |
| 6 | 材质参数更新 | ≤200 次/帧 | C（NPC 贴花/参数），D | 自定义计数器；`stat DT_Viz` | HISM custom data 批处理 |
| 7 | 天灾切换 | 过渡 ≤2s，单帧卡顿 ≤33ms | A（IF-2 阶段机），D（覆盖层 profile） | Insights；`dt.disaster.transition` | PSO 预热、降粒子/Nanite 密度 |
| 8 | 内存工作集 | 6–10GB，流送池 ≤2GB | A 基线，D 峰值 | `stat streaming` / `stat mem` | 降 Nanite 密度 / HLOD |
| 9 | 觉醒判定 | 每 0.1 游戏日一次，**≤0.2ms** | C（实现），D（后期高压） | 单测 + Insights `dt.growth.awaken` | 调判定粒度（**不改 p(t) 公式**） |
| 10 | 存档序列化 | IF 全快照 **≤50ms** | A（基线），D（长局回归） | 自动存档计时；`dt.save.serialize` | 增量序列化 |

### 4.3 附录扩展指标（扩张附录 §6，Meta/Run 分区）

> 这四项不在主架构 §7 的十项内，但因 Slice A/D 需冻结并回归 Meta 双缓冲与 `ResolveLethal`，纳入同一标定流程。

| # | 指标 | 目标范围 | 标定 Slice | 采集方法 | 超预算回退动作 |
|---|---|---|---|---|---|
| E1 | Meta 读 | 启动期异步读 ≤10ms 后台，不阻塞首屏 | A（冷启动） | 启动计时 | 延后到菜单后加载 |
| E2 | Meta 写 | 游戏线程打包 ≤1ms；合并写 ≤1 次/5 秒 | A/D | Insights trace + 写延迟 p95 | 降低合并频率或延后到菜单 |
| E3 | Run 存档快照 | 游戏线程捕获 ≤1ms（日边界自动存档） | A/D | 自动存档计时 | 增量快照 |
| E4 | Meta 文件大小 | 建议 <256KB（文案在 DataAsset，不重复存） | D | 序列化后实测 | 按分类分页加载面板 |

**合计：p95 指标 14 项（核心 10 + 附录扩展 4）。**

---

## 5. 测试证据路径规划

> 落地控制清单 §5 的七条路径，并按任务要求**新增 D47 固定成本单测与门槛链验证**。所有路径为 Phase 4 建立时的落点规划，本轮只列路径不写测试代码。

| # | 证据路径 | 验证对象 | 归属 Slice | 来源 |
|---|---|---|---|---|
| 1 | `tests/architecture/clock_tick.test.cpp` | 固定步 / 第 35 日边界 / 暂停与快进 / 多帧率一致性 | A | 控制清单 §5 |
| 2 | `tests/integration/if6_raid_transaction.spec.cpp` | IF-6 字段复用与抢夺四边界（保护期/冷却/单次上限/locked 库存）、`raidLog[]` 因果 | B（C 回归） | 控制清单 §5 |
| 3 | `tests/integration/if_contracts.spec.cpp` | IF-1 与 IF-5 独立性、IF-3 胜利判定、IF-2/IF-4/IF-6 字段对照 | A/B/C/D | 控制清单 §5 |
| 4 | `tests/integration/social_stagger.spec.cpp` | NPC 决策错峰、背叛因果（20 次抽样）、桶性能 | C | 控制清单 §5 |
| 5 | `tests/unit/growth_curve.test.cpp` | 觉醒率 `p(t)`（固定游戏时间步）、吞噬折算、四旋钮同源 | C/D | 控制清单 §5 |
| 6 | `tests/unit/numeric_safety.test.cpp` | 数值饱和截断与遥测、`int64` 库存比较 | B/D | 控制清单 §5 |
| 7 | `tests/ci/compliance_gate.sh` | 合规审计器（词库/坐标/域名/文本/隐私/领土要素） | A 接入，全 Slice 回归 | 控制清单 §5 |
| 8 | `tests/unit/nuclei_cost_d47.test.cpp` | **D47 固定成本单测**：任意 N 恒为 100 L(N)+1 L(N+1)，互不抵扣、无 ×10、无 log10 域 | B | 本计划新增（任务要求） |
| 9 | `tests/integration/nuclei_gate_chain.spec.cpp` | **门槛链验证**：L(N+1) 引子掉落/敌人等级供给可达性、无死局、后期平衡 | B（正确性）/ D（平衡） | 本计划新增（任务要求） |

**附录扩展（扩张附录 §9，按同一纪律建立）**：`tests/integration/meta_save_atomic.spec.cpp`（A/B 双槽、校验和、崩溃恢复） · `tests/unit/meta_schema_migration.test.cpp` · `tests/integration/death_context_pipeline.spec.cpp` · `tests/unit/survival_decay_fixed_step.test.cpp` · `tests/integration/day0_overload.spec.cpp` · `tests/ci/meta_text_compliance.sh`。归属 Slice A（契约冻结）与 D（回归）。

**spike 报告落点（非代码）**：各 spike 结论写入 `docs/engine-reference/<engine>/VERSION.md` 或新 ADR；群集 AI 与 p95 收敛结论汇总到架构评审 §7 关闭记录（由主理人归档，本计划不新建编号文件）。

---

## 6. 合规门禁接入计划

**硬红线**：合规未通过 = 构建失败，**一票否决，不进入任何评审门**（架构 §6、ADR-004、控制清单 §3/§4）。

### 6.1 接入时点

- **必须在第一个可运行版本（Slice A 首个 build）之前接入 CI 合规审计器**，并随版本留存审计记录。
- Slice A 门禁明确要求"合规审计器在 CI 中运行"；接入未完成则 Slice A 不予放行，后续 B/C/D 及任何评审门顺延。

### 6.2 检查面（四类数据 + 两项扩展）

| 检查面 | 规则 | 审计落点 |
|---|---|---|
| 资产名 / 场景节点 / 任务文本 / UI 文案 | 虚构词库 + `AG_` 前缀；命中真实地名/地标/地址即失败 | `FND-Compliance` 编辑器 Validator + `tests/ci/compliance_gate.sh` |
| 地图坐标 | 仅来自虚构 DataAsset `DA_YunhuMapLayout`；禁经纬度、真实 POI、军事禁区/涉密单位/未公开敏感坐标；生成区/热点逐条复核 C-4 | CI 脚本 + 人工复核记录 |
| 网络域名 | 默认无地图 SDK；若接入仅腾讯/高德/百度/天地图，GCJ-02；禁 Google Maps / OSM 海外源 / Mapbox；**代码与配置零可用 API Key** | 构建配置白名单检查 |
| 位置数据隐私 | 不采集/存储/公开他人位置；如涉用户位置按 PIPL 本地私有化 | 配置审查 + 文本审计 |
| 扩展：文本合规（meta） | 成就名/结局文案/图鉴文本过词库，无人身攻击/真实人物地域影射；MetaSlot 路径/文件名不含真实地名 | `tests/ci/meta_text_compliance.sh` |
| 扩展：领土要素 | 国界、台湾、南海诸岛符合国家标准；不标注敏感设施 | 人工复核 + 审查记录 |

### 6.3 门禁执行规则

1. CI 每次构建跑 `tests/ci/compliance_gate.sh`；任一红项 → 构建失败，PR/评审门阻断，**无例外通道**。
2. 词库误报走白名单例外，需留审计记录（谁批准、为何例外、何时失效），不得静默加白。
3. Slice A 起每个评审门先验"合规检查项全绿"，再看功能与 p95 门禁；顺序不可颠倒。
4. 昆明元素仅做高原湖滨气候/植被/坡地路网的抽象氛围转译，不 1:1 复刻、不用可识别真实建筑轮廓（控制清单 §3）。
5. 合规审计器自身的改动须经技术总监复核，防止"改检查器让它通过"。

---

## 7. 首个冲刺工程量估算

> **建议初值，待 Phase 5 冲刺规划细化**。单位为 Story 点（规模）与人日（建议区间）；spike 可与 Slice 并行，日历工期短于人日累加。不含美术资产制作（交 art-director）与测试执行（交严守真）。

| 项 | 主要工作 | Story 点 | 人日（建议区间） |
|---|---|---:|---:|
| Slice A | FND-Clock/Contracts/DataConfig、CORE-Disaster IF-2、CORE-Space IF-4、合规门禁接入、截图基线、Meta/Run 契约冻结 | 21 | 18–24 |
| Slice B | CORE-AbilityNuclei / IF-6 复合视图、100+1 固定成本、抢夺事务四边界、日志与事件联动 | 21 | 18–24 |
| Slice C | CORE-Social 结构体池/稀疏关系/32 桶/Tier A-C/背叛因果、IF-1↔IF-5 契约、群集 spike 执行 | 26 | 24–32 |
| Slice D | CORE-Growth 完整、四旋钮同源、饱和遥测、CORE-Horde IF-1、三灾覆盖层、CORE-City IF-3、终局接缝、p95 收敛 | 21 | 20–28 |
| Spike-1 群集 AI | MassEntity/StateTree + GAS 原型与对照 profile | 8 | 6–10 |
| Spike-2 UE5 版本钉定 | API 兼容矩阵、结论登记 VERSION.md/ADR | 3 | 2–4 |
| Spike-3 Nanite 骨骼 | A/B profile 与截图语义复核 | 5 | 3–6 |
| Spike-4 MVVM 插件 | 绑定原型对照 | 3 | 2–4 |
| Spike-5 软件 Lumen 回退 | 三灾 × 画质档 A/B 与切换 profile | 5 | 4–6 |
| Spike-6 D47 门槛链平衡 | B 段成本断言 + 前期空窗、D 段门槛链 playtest | 8 | 6–10 |
| 公共支撑 | p95 工具链/channel 约定、CI 合规门禁脚本、证据路径目录 | 8 | 6–10 |
| **合计** | — | **129** | **109–158** |

> 说明：①上表未含扩张附录的 meta 实现明细（按 `01-meta` §7 归 Phase 5 冲刺规划细化，本切片序列只冻结契约与做回归）；②Spike-2 为 P0 前置，应排在最前；③若 Spike-1 失败回退 C++/HISM，可省去迁移工时（回退路径已拍板，不额外计风险缓冲）。

---

## 8. 待主理人裁决项（登记，不自行决断）

| # | 事项 | 来源 | 本计划采用的暂定口径 | 需裁决时点 |
|---|---|---|---|---|
| 1 | UE5 最终小版本 | 主架构 §1.3 / 评审 §7-2 | 暂不钉定，通用 API；Spike-2 后登记 VERSION.md/ADR 才解禁 | Spike-2 结论后，Slice C 前 |
| 2 | 群集 AI spike 结论确认 | 评审 §7-4 / 用户拍板③ | 先 spike，失败回退 C++ Agent + HISM（回退已拍板，仅结论需确认） | Slice C 结束 |
| 3 | 01 GDD §7.3：任务计时是否在禁止空间冻结 | 评审 §6 | 架构按"冻结腐坏/老化，**不冻结**任务计时"处理 | 主理人确认后若翻转需新 ADR |
| 4 | C-1 收取 vs 吞噬优先级最终值 | 系统拆解 §8 / 概念 D35 | 按"玩家意图优先"（`entityClaim` 先到先得）实现 | 若用户取向不同须回写 GDD + 新 ADR |
| 5 | D47 门槛链 playtest 结果 | Spike-6 / 拆解 §7 | 100+1 口径不动；不可接受则调敌人等级/引子掉落门槛链（GDD 侧） | Slice B/D 结论后 |
| 6 | 饱和阈值 / 库存软上限 / 衰减系数具体值 | ADR-005 §决策 4-7 | 建议 1e9 / 99999 每栏 / 待标定，Slice D 实测后定值 | Slice D 标定后 |
| 7 | 三方混战新增攻击来源 | 主架构 §3.5 硬规则 | 不动 IF 表、不新增 IF-7，先报主理人 | 出现需求时 |
| 8 | 结局演出时长与文案尺度 | 扩张附录 §7 | 4s 可跳过（2–8s 可调），文案待汇总录入 | 用户/主理人过目 |
| 9 | 第 0 日之外是否显示负重 UI | 扩张附录 §8.3 | 第 0 日后隐藏、不参与玩法 | 用户拍板 |
| 10 | 平台原子替换 API 的具体版本实现 | 扩张附录 §2.2 / R-8 | 不臆造版本 API，随 Spike-2 钉定后实现 | Spike-2 结论后 |

---

*文档结束 · vertical-slice-plan.md v1.0 · Phase 4 P4-T3*
