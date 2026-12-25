# 架构评审 ·《第十日》(Day Ten) Phase 3 技术搭建交付门

| 项 | 内容 |
|---|---|
| 文档 | `docs/architecture/99-architecture-review.md` · v1.0 |
| 评审对象 | `00-master-architecture.md`、`adr/ADR-001`~`ADR-005`、`00-control-checklist.md` |
| 评审框架 | GDD 需求覆盖 + 决策/接口兑现 + 性能与可扩展 + 引擎一致性 + 合规红线 + 知识诚实 |
| 权威输入 | 概念 v3.2 D19–D37、四连锁效应、IF-1~IF-6；Phase 2 GDD 10 份；美术 v3.1 §5.7/§8.6 |

> **评审结论（先给结果）：PASS — 准予进入 Phase 4 原型；Slice 结束时须关闭 2 项（群集 AI spike 结论、p95 预算收敛）。** 无 FAIL 级问题，无合规红线突破。架构覆盖 Phase 2 全部 8 系统、6 接口、21 项用户决策（D19–D41）与四个连锁效应。原 3 项启动条件已全部关闭：①UE5 小版本暂不钉定、Phase 4 spike 验证后再定（当前按通用 UE5 API 设计）；②性能标定硬件基线 RTX 3060 / Ryzen 5 5600、1080p 高画质档，作为所有 p95 预算的标定前提；③W-1 觉醒判定频率口径——GDD 已回写为"每固定游戏时间步（建议 0.1 游戏日）判定 p(t)"，与 ADR-001 对齐，`P_BASE`/递增公式/`P_CAP` 不变（D25/D31 语义完整保留），02/03 GDD 的 `enemy.awakened[]` 亦统一为含 `abilityId` 的 4 字段。维持跟踪仅因 spike 与 p95 收敛仍待 Slice 验证（属 Phase 4 预制作范畴，不阻塞阶段切换）。

---

## 1. GDD 系统覆盖核对（8/8）

| GDD 系统 | 架构模块 | 覆盖方式 | 结论 |
|---|---|---|---|
| SYS-01 空间异能 | `CORE-Space` | IF-4 八字段；禁止空间局部 `timeScale=0`；`entityClaim` 互斥（R-1）；珍宝线与晶核线独立 | ✅ |
| SYS-02 异能与晶核 | `CORE-AbilityNuclei` | IF-6 主产出；L(N) 分栏 + locked/raidLog；纯晶核解锁；固定成本 100+1（D47） | ✅ |
| SYS-03 吞噬成长 | `CORE-Growth` | F(n)=10×2^(n−1)；四旋钮集中；p(t) 觉醒；掉落事件供 SYS-02 | ✅（判定频率需回写） |
| SYS-04 NPC 社会 | `CORE-Social` | IF-5 八类字段；四子系统/六大行为；分层更新 + 因果日志；抢夺来源标注 | ✅ |
| SYS-05 尸潮与血月 | `CORE-Horde` | IF-1 六字段；`(t−35)%10` 命中；规模旋钮；与 IF-5 独立 | ✅ |
| SYS-06 天灾 | `CORE-Disaster` + `FND-Clock` | 34 日状态机；IF-2 六字段；`clock.t` 唯一源；第 35 日后继续累计 | ✅ |
| SYS-07 建城收复 | `CORE-City` | IF-3 五字段；S0–S3 状态跃迁；区域天花板；合规坐标源 | ✅ |
| SYS-08 终局 | `CORE-Endgame` | 只读消费 IF-3 等；双条件胜利；死亡失败 R-3；无新增 IF | ✅ |
| SYS-09/SYS-10（并入项） | 并入 `CORE-Disaster/City` 与 `CORE-AbilityNuclei` | 未新增文档/接口 | ✅ |

## 2. 决策与连锁效应兑现（19/19 + 4/4）

| 决策组 | 架构落点 | 结论 |
|---|---|---|
| D19 纯晶核解锁 / D20 名义无上限 / D47 固定 100+1 成本（软顶作废） | ADR-002 + ADR-005（固定成本 100+1、饱和护栏） | ✅ |
| D21 非变异计入吞噬 / D22 触摸收取意识取出 / D28 昆虫单体 / D35 玩家意图优先 | `FND-Identity.entityClaim` + `CORE-Space/Growth` 互斥裁决 | ✅ |
| D23 双通道变异判定 / D29 同类对称 / D30 0 级不掉 / D33 等级无上限 | `CORE-Growth` + ADR-005；视觉判定由美术 E-1 承担 | ✅ |
| D24 搞笑只进 NPC 池 / D27 NPC 按异能等级掉 / D32 NPC 可升级 / D36 允许抢夺 | ADR-002 单事务 + IF-6 推送；具名 RNG 池 | ✅ |
| D25/D31 觉醒率随时间递增（含变异第四类） | ADR-001 固定步 + `enemy.awakened[].kind` 可表达第四类 | ✅（频率需回写） |
| D34 升级只扩表现/参数层 | 美术参数化 + `FND-DataConfig` 旋钮；不新增系统 | ✅ |
| D37 玩家死亡=本局失败重开 | `CORE-Endgame` 只读判定 + 存档边界 | ✅ |
| 连锁①晶核唯一枢纽/前 34 日静默 | 晶核子系统 IV-Rank 第 1；天灾期不渲染晶核面板 | ✅ |
| 连锁②无上限（D47 后无数量软顶，成本恒定） | ADR-005 + UI 只展示当前可达的下一级 | ✅ |
| 连锁③后期膨胀/滚雪球 | 四旋钮集中 DataConfig + 饱和遥测 + Slice D 验证 | ✅ |
| 连锁④吞噬 vs 收取冲突 / t 基准统一 | Claim 标记 + ADR-001 唯一时钟 | ✅ |

## 3. IF 接口契约核对（6/6）

| IF | 唯一产出方 | 架构约束 | 结论 |
|---|---|---|---|
| IF-1 | `CORE-Horde` | 与 IF-5 `attack.alert` 独立，字段/视觉不共用 | ✅ |
| IF-2 | `CORE-Disaster` | 六字段；UI 禁硬编码天数；t 透出但权威在 FND-Clock | ✅ |
| IF-3 | `CORE-City` | S0–S3 状态跃迁不套等级；供 SYS-08 胜利判定 | ✅ |
| IF-4 | `CORE-Space` | 八字段；`space.level` 被 IF-6 复用 | ✅ |
| IF-5 | `CORE-Social` | 八类字段；抢夺来源在既有攻击预警中体现，不新增接口 | ✅ |
| IF-6 | `CORE-AbilityNuclei` | 10 类字段；**结构体不声明 SpaceLevel**；npc.awakened 由 SYS-04 推送并对齐 IF-5 身份 | ✅ |
| 接口表边界 | 全部 | 不产生 IF-7；三方混战新攻击来源须先经主理人裁决 | ✅ |

## 4. 性能与可扩展性评审

| 风险 | 架构应对 | 剩余风险 |
|---|---|---|
| NPC 数 × 需求/关系/记忆 × 材质实例/贴花 draw call | ADR-003：稀疏关系 O(N·K)、决策 32 桶错峰、Tier A/B/C、共享贴花图集 + HISM | 稀疏边淘汰策略与 Tier 切换滞后需 Slice C 标定 |
| 三方混战同屏单位（丧尸+变异+NPC） | 空间哈希 + 候选上限；昆虫群集聚合；HISM/Niagara；150–250 起步上限 | 高档 ≤400 需实机 p95 验证 |
| 三灾环境切换 | Data Layer 覆盖层 + 材质参数 + LUT 渐变 + PSO 预编译 | 切换卡顿阈值 ≤33ms 待实测 |
| 虚构大地图 | World Partition + HLOD + Data Layer；离线虚构 DataAsset | 流送半径/Data Layer 组合需 Phase 4 调参 |
| D33 无上限数值 / D47 固定成本 | ADR-005：int32/double/float 三层 + 固定成本 100+1 + 饱和遥测 | 饱和阈值待标定；过低会削平体验 |
| 存档与长局（66–86h） | IF 快照 + GameTick + RNG 状态；分级存档 | 存档大小/序列化耗时待 Phase 4 测 |

**工程预算**（详见主文档 §7）采用范围 + p95 标定法，未把 GDD 的建议初值当最终数值，符合写作纪律。

## 5. 引擎一致性与知识诚实

- 所有 ADR 基于 UE5 通用机制（Subsystem、GAS、World Partition、Nanite、Lumen、HISM、GameplayTags、DataAsset）。项目未找到 `CLAUDE.md`；**用户已拍板：UE5 小版本暂不钉定，Phase 4 spike 验证后再定**。当前按通用 UE5 API 设计，MassEntity/StateTree、Nanite 骨骼网格、MVVM 插件、软件 Lumen 回退均标为 `[待 Phase 4 原型验证]`，未在架构中臆造具体 API。
- GAS 使用范围被明确限定为能力执行，不承载经济事务（ADR-002）；若 Phase 4 发现 Mass 代理挂 ASC 成本过高，可退回"玩家/TierA 用 GAS、群集简化状态机"的备选路径，架构不改。
- 美术裁定 E/E-1（零新增色相、V10 判定不依赖颜色）在表现层通过材质参数名与多通道规格承接；**架构文档不含任何 HEX**。

## 6. 与 GDD 冲突需回写的问题（1 项实质）

| # | 问题 | 现状 | 建议回写 | 严重度 |
|---|---|---|---|---|
| W-1 | 03 GDD §3.5 写"每游戏帧判定 p(t)" | 逐帧 roll 会使觉醒率随 FPS 漂移（60fps 与 144fps 结果不同），且 D25/D31 要求统一 t 基准 | 改为"每固定游戏时间步（建议 0.1 游戏日）按 p(t) 判定一次"，与 ADR-001 对齐；公式与 0.001% 基准不变 | ✅ **已关闭**（GDD 已回写，含 `awaken_eval_step` 旋钮与确定性验收） |

另需确认但不阻塞的两项（来自 Phase 2 移交、非本轮引入）：
- 04 GDD §7.8：NPC 是否解锁多种异能——用户已拍板"只升级已觉醒的一种"，已派 design-strategist 定点回写 04 GDD；架构按此实现，无需改动。
- 01 GDD §7.3：任务计时是否在禁止空间冻结——架构按"冻结腐坏/老化，不冻结任务计时"处理；待主理人确认。

## 7. 自评判定与关闭条件

**判定：PASS（无 FAIL，无合规红线；原型启动前条件全部关闭）**

**原型启动前条件（3 项，现已全部关闭）**

1. **W-1 回写 GDD** ✅ **已关闭**：03 GDD §3.5 判定频率已由主理人定点回写为"每固定游戏时间步判定 p(t)（建议 0.1 游戏日）"，新增 `awaken_eval_step` 旋钮与多帧率确定性验收；架构按 ADR-001 实现。`P_BASE`/p(t) 公式/`P_CAP` 不变。
2. **UE5 小版本口径** ✅ **用户已拍板关闭**（原"钉定版本"条件）：暂不钉定，Phase 4 spike 验证后再定；当前按通用 UE5 API 设计，版本敏感 API 不入生产，最终结论登记入 `docs/engine-reference/<engine>/VERSION.md` 或新 ADR 后再解禁。
3. **性能标定硬件基线** ✅ **用户已拍板关闭**（原"确认硬件"条件）：RTX 3060 / Ryzen 5 5600，1080p 高画质档；所有 p95 预算以此为前提。

**Slice 结束时关闭（2 项）**

4. **群集 AI spike（用户拍板③，维持原架构口径）**：先 spike 验证，MassEntity/StateTree 与 GAS 在群集上的集成通过则迁移，失败则回退自研轻量池 + HISM；结论待 Slice C/D 验证。
5. 工程预算 p95 实测收敛：在已拍板硬件（RTX 3060 / Ryzen 5 5600、1080p 高画质）上测得 NPC 单桶 ≤1.5ms、同屏 150–250 单位、天灾切换 ≤2s、内存 6–10GB；不达标按主文档回退策略降档。

**放行意见**：除上述条件外，架构满足 Phase 1/2 全部已拍板需求，可作为 Phase 4 原型实现基线。合规检查器必须在第一个可运行版本前接入 CI，未通过不得进入任何评审门。

---

*文档结束 · 99-architecture-review.md v1.0 · Phase 3 架构评审门*
