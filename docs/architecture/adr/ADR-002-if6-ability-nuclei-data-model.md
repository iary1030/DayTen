# ADR-002 · 四方异能与晶核数据模型（IF-6 落地）

| 项 | 内容 |
|---|---|
| 状态 | **accepted · `[阶段决策]`** |
| 日期 | Phase 3 / P3-T1 |
| 决策者 | 程基岩；输入来自 02 GDD §5（IF-6 精确字段）、01 GDD §5（IF-4）、04 GDD §5（IF-5）、03 GDD §5、概念 D19/D20/D27/D32/D36/D47 |
| 相关 | `00-master-architecture.md` §3.5/§4.2；ADR-005（数值安全） |

## 背景

IF-6 是 IV-Rank 第 1 的系统产出接口，承载：

- 玩家异能 `player.abilities[]`（≤3，每种独立等级/进度）、`abilitySlotsMax=3`
- 晶核 `nuclei.byLevel[]`（按 L(N) 分栏）、R-2 新增的 `nuclei.locked[]`（`lockedBy`）与 `nuclei.raidLog[]`（`npcId/L/count/timestamp`）
- 敌方 `enemy.level[]`、`enemy.awakened[]`（丧尸 D25 / 变异 D31 两类）
- 觉醒 NPC `npc.awakened[]`、七类升级阶段 `upgrade.stage[]`

同时有两条复用纪律：`space.level` **复用 IF-4 不重复定义**；觉醒 NPC 状态**对齐 IF-5**。另有四方（玩家/NPC/丧尸/变异）异能与晶核争抢同一货币，D36 允许 NPC 抢夺玩家已锁定晶核，受 `NPC_raid_rate/cd/cap/protect_window` 四旋钮约束。

若用 GAS 的 AttributeSet 存晶核，L(N) 分栏、locked 状态、跨实体抢夺事务、日志追溯都会被拆散；若给每个实体挂独立组件复制字段，则 IF-4/IF-5 与 IF-6 必然漂移。

## 决策

1. 建立 `UDTAbilityNucleiSubsystem : UWorldSubsystem` 作为 **IF-6 唯一所有者与主产出方**。SYS-03 通过 `RegisterEnemyLevel/RegisterEnemyAwakened` 推送敌方状态；SYS-04 通过 `RegisterNpcAwakened` 推送觉醒 NPC；均按 `FEntityId` 作为连接键。
2. 数据结构：
   - `FAbilityProgress{ FGameplayTag AbilityId; int32 Level; double Progress; }`
   - `FNucleusStack{ int32 L; int64 Count; }`
   - `FLockedNucleusStack{ int32 L; int64 Count; FEntityId LockedBy; }`
   - `FRaidRecord{ FEntityId NpcId; int32 L; int64 Count; uint64 Timestamp; }`（Timestamp 取时钟 `GameTick`）
   - 库存为 `TArray<FNucleusStack>` **按 L 分栏**，绝不按等级分配数组下标。
3. **复合视图而非重复存储**：`FIF6View` 是只读快照，`space.level` 字段**不在 IF-6 结构体中声明**；由 `FIF4SpaceState.SpaceLevel` 在构建视图时现取（提供 `FIF6View::GetSpaceLevel()` 访问器）。`npc.awakened[]` 由 SYS-04 推送到 IF-6，其 `npcId` 与 IF-5 的 NPC 身份同源，不复制关系/行为等已由 IF-5 定义的角色状态字段。
4. GAS 的边界：GAS 只负责**能力执行**（GameplayAbility/Effect/Cooldown/Tags）；晶核库存、解锁、升级支付、抢夺交易全部由本子系统在 C++ 中以事务函数实现：
   - `TryUnlock(AbilityId)` / `TryUpgrade(AbilityId)`：晶核成本固定 100 颗 L(N)+1 颗 L(N+1)（D47），`int64` 直接比较（ADR-005），成功后更新独立进度。
   - `TryRaidNuclei(NpcId, Need, OutTransfer)`：单一游戏线程事务内依次校验 `protect_window` → `NPC_raid_cd` → `NPC_raid_cap` → `locked[]` 库存，成功则一次性转移并追加 `raidLog[]`，发布 `OnNucleiRaided` 事件。**所有 R-2 路径必须走这个函数**，禁止在 NPC 侧直接改库存。
5. 事件联动：`OnNucleiRaided` → `CORE-Social` 在既有 IF-5 `attack.alert` 中标注来源意图；→ `PRES-HUD` 给文字事件（谁抢/抢了哪种多少/可从尸体夺回）。不新增 IF-7。
6. 存档：`FND-Save` 序列化 IF-4/5/6 快照 + `GameTick` + RNG 状态；视图重建按版本号去抖，避免每帧复制全量快照。

## 后果

**正面**

- 晶核经济单一真相源；R-2 四边界有唯一校验点，易写单元测试（保护期/冷却/上限/不足均不越界）。
- IF-6 不重复定义 IF-4/IF-5 字段，满足概念 §8.4 复用纪律与 02 GDD §8 验收。
- 交易日志天然支持"可预判、可追溯、可报复"的 P4 张力与 IF-5 因果。

**负面 / 成本**

- 复合快照构建有开销；以版本号去抖与按需重建缓解，需在 Slice B 剖析。
- CORE-Growth / CORE-Social 必须推送状态而非直接写 IF-6 字段；框架约束需要代码审查与 lint 规则兜底。
- 若 Phase 4 验证 GAS 能承担堆叠型货币 AttributeSet，本决策仍不改动：事务原子性与复用纪律优先。

## 备选方案

| 备选 | 未采纳原因 |
|---|---|
| GAS AttributeSet 存晶核并用 GameplayEffect 支付 | L(N) 分栏与 locked/raidLog 表达生硬；跨实体抢夺难以做成单一原子事务；复用 IF-4/5 困难 |
| 每个实体一个晶核背包 Component，IF-6 聚合读取 | 多份真相源，D36 抢夺后易漂移；聚合顺序不确定 |
| 新增 IF-7「抢夺记录」 | 概念 §8.4 与 08 GDD 明确接口表止于 IF-6；R-2 已在 IF-6 内扩展两字段 |
| 抢夺做成随机事件而非效用决策 | 04 GDD §7 要求"有因可循"，随机剥夺违反 P4 硬约束 |

---

*ADR-002 · 四方异能与晶核数据模型（IF-6 落地） · accepted*
