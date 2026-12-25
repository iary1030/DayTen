# ADR-001 · 全局时钟与确定性模拟

| 项 | 内容 |
|---|---|
| 状态 | **accepted · `[阶段决策]`**（部分实现细节 `[待 Phase 4 原型验证]`） |
| 日期 | Phase 3 / P3-T1 |
| 决策者 | 程基岩（技术总监）；输入来自 06 GDD §3.3/§5、03 GDD §3.5、05 GDD §3.1、概念 D5/D25/D31 |
| 相关 | `00-master-architecture.md` §4.1；ADR-003（错峰依赖时钟）、ADR-005（无上限数值） |

## 背景

《第十日》有多个系统共用同一个"游戏内日"时间基准：

- 06 GDD：1 游戏日 = 60 分钟真实时间；`clock.t` 从第 0 日累计，第 35 日后天灾结束但 `t` 继续；`dayPhase`/`isNight` 供尸潮夜判定。
- 03 GDD：觉醒率 `p(t) = P_BASE + (P_CAP − P_BASE) × (1 − e^(−k·t))`，D25/D31 要求丧尸与变异生物同基准。
- 05 GDD：第 35 日首潮、此后 `(t−35)%10==0` 命中；预警提前量 `WARN_AHEAD` 跨日须幂等。
- 04 GDD：NPC 决策周期 `T_dec = 0.5 游戏日`，需要按游戏时间错峰，而非按渲染帧。
- 08 GDD：单局时长统计也读同一 `t`。

若各系统自行用 `GetWorld()->GetTimeSeconds()`、`FTimerManager` 或 DeltaSeconds 累加，会出现：帧率改变导致觉醒率漂移、暂停/快进不一致、第 35 日边界竞态、回放/调试不可复现。项目为纯单人 PvE，不做网络回滚，因此目标不是 lockstep，而是"给定种子与步序可复现 + 单一权威时间源"。

## 决策

1. 新建 `UFNDClockSubsystem : UWorldSubsystem`，作为**唯一**游戏时间权威；任何系统不得自行推算游戏日。
2. 时间以**固定步**推进：`uint64 GameTick`，1 游戏日 = 216000 tick（60 分钟 × 60 tick/秒）。对外暴露：
   - `clock.t = GameTick / 216000`（int，第 0 日起算）
   - `clock.dayPhase = (GameTick % 216000) / 216000`（float[0,1)）
   - `clock.isNight = dayPhase ∈ 夜间区间`
   - `FGameTimeSlice{ TickStart, TickEnd, GameSeconds, DayIndex, DayPhase }`
3. 每帧用真实 `DeltaSeconds × TimeDilation` 填入累加器，按固定步消耗；单帧最多补 5 步，超出丢弃并记遥测（防死亡螺旋）。暂停/调试快进只能修改 `TimeDilation`，不得分支计算逻辑。
4. 所有 L1 模拟逻辑订阅 `FND-Clock.OnTimeSlice(slice)` 或在自身 Tick 中读取 `GetCurrentSlice()`；**禁止**用 `GetWorld()->GetDeltaSeconds()` 做规则判定（VFX/动画可用真实 delta）。
5. 随机性统一走 `FND-RNG`：具名 `FRandomStream`（`growth.awaken`、`npc.decision`、`npc.pool`、`horde.composition`），种子来自游戏实例配置并写入存档。禁止 `FMath::Rand()`。可复现性定义为"同种子 + 同 tick 顺序 → 同结果"，不承诺跨平台 bit-exact。
6. **觉醒判定频率**：`p(t)` 在固定游戏时间边界（建议每 0.1 游戏日）评估一次 Bernoulli，而不是每渲染帧。这样概率与帧率解耦。此点对 03 GDD §3.5 "每游戏帧判定 p(t)" 的字面表述构成偏差，需回写设计文档（见架构评审 §6）。
7. 第 35 日边界采用"tick 越过阈值时发一次 `OnDayBoundary` 事件"，事件带 `DayIndex`，消费方需幂等（防止快进跨多日时重复触发尸潮）。

## 后果

**正面**

- 全局唯一基准，D25/D31 觉醒率、尸潮周期、NPC 错峰、单局时长天然一致。
- 固定步 + 具名随机流使 Slice C/D 的 bug 可用种子复现，大幅提升调试与自动化测试能力。
- 暂停/快进/存档恢复行为一致；存档只需保存 `GameTick + RNG 种子状态`。

**负面 / 成本**

- 所有 L1 模块需改造为消费 `FGameTimeSlice`，一次性重构成本；代码审查必须持续拦截"偷偷用真实 delta"的写法。
- 固定步在极低帧率时会丢步并记遥测，需定义可接受阈值（建议连续 3 帧补步溢出时弹性能提示，待 Phase 4 标定）。
- 觉醒判定从"逐帧"改为"固定游戏时间步"属于规格偏差，必须回写 GDD，不能默默实现。

## 备选方案

| 备选 | 未采纳原因 |
|---|---|
| 各系统用 `FTimerManager` 自行按 60 分钟设定时器 | 帧率/暂停/快进口径不一；`t` 会分裂成多份，直接违反 D25/D31 统一基准要求 |
| 每个 Actor 在 Tick 中累加 DeltaSeconds 得 t | 浮点累积漂移；第 35 日边界出现竞态；无法复现 |
| 全量 lockstep 确定性 + 回滚（网络同步级） | 本项目纯单人 PvE，无回滚/联机需求，成本与收益不匹配 |
| 觉醒直接在每次渲染帧 roll 概率 | 概率随 FPS 漂移（60fps 与 144fps 结果不同），属于设计缺陷，不可接受 |

---

*ADR-001 · 全局时钟与确定性模拟 · accepted*
