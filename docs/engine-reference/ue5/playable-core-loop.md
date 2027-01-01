# P5-S05-53 首个完整玩法循环验证记录

工作区：`C:/Users/Administrator/WorkBuddy/2026-12-10-13-12-47`
工程：`game/DayTen/DayTen.uproject`；UE：`E:\Epic Games\UE_5.5`（5.5.4）；GPU：NVIDIA GeForce RTX 3060
基线：HEAD `83558f5`（第 0 日交互已入库，22/22 PASS）。
纪律：IF 止于 IF-1~IF-6、不改 `FNDDataConfigTypes.h` 旋钮/D47/R-3、不改既有 22 个测试、零新增 HEX/真实地名/坐标、不改 design/、不提交 git。

## 1. 新增/修改文件

| 文件 | 作用 |
| --- | --- |
| `Core/Survival/DTSurvivalTypes.h`（56 行） | 纯 C++：`FDTSurvivalTuning`（MaxHP=100、体温致死界 36/40、d_hunger=0.08/日、d_thirst=0.14/日）、`FDeathContext`（CauseTag/Day/Phase/PhaseDay/RelevantValue + SourceId/Tick，非 IF）、`FDTSurvivalState`、`EDTSurvivalLethalCause` |
| `Core/Survival/DTSurvivalLogic.h/.cpp`（32/111 行） | 纯逻辑：`MakeInitialState`、`AdvanceDecay`、`AdvanceBodyTemperature`（消费 IF-2 `env.temp`，±2 单位/游戏日，钳制 34/42，基准 38）、`CheckLethal`（固定优先级 Thirst > Hunger > 低温 > 高温 > HP）、`CauseTagFor`、`PhaseName`、`PhaseStartDay` |
| `Core/Survival/DTSurvivalSubsystem.h/.cpp`（78/233 行） | `UWorldSubsystem`（L1 `CORE-Survival`）：订阅 `OnTimeSlice` 固定步推进；只读消费 IF-2/3/4；统一致命漏斗 `ResolveLethal(CauseTag, SourceId, RelevantValue)` 捕获 `FDeathContext` 后调用 `UDTEndgameSubsystem::NotifyPlayerDeath()`；`ApplyDamage` / `RestoreSatiation` / `RestoreThirst`；`OnStateChanged` 供 presenter 只读推送；`BindForTest` 纯单测依赖注入 |
| `Gameplay/DayTenEnemy.h/.cpp`（42/38 行） | `ADayTenEnemy`：引擎 Sphere 占位、零自定义材质/HEX；`FEntityId EntityId`、`int32 Level=0`、`HP/MaxHP=30`、`bAlive`、Tag=`DayTenEnemy`、`ApplyHit` |
| `Gameplay/DayTenPawn.h/.cpp` | 新增左键/空格攻击 `AttackRadius=260cm` 内最近活敌 → 击杀时按 0 级不掉 / N 级 `AddStock(N,1)` 入账并核对 `UDTGrowthSubsystem` 敌方等级登记；`R` 在 `SiteInteractRadius=500cm` 内按方位角派生 `SITE_xx` 并 `+0.25` 推进 `UDTCitySubsystem::SetSiteRebuildProgress`；`T` 在 1×/60× 间切换 `UFNDClockSubsystem::SetTimeDilation`，HUD 提示串与日志显示倍率 |
| `DayTenGameMode.h/.cpp` | `BeginPlay` 幂等生成 6 个分散在 SITE 附近的敌人（等级 0,0,1,1,2,3）并登记 CORE-Growth；fallback 据点补 `DayTenSliceSite` 标签；作为 presenter 在 `AddToViewport` 前绑定 `OnStateChanged` 并调用 `UDTMainHudWidget::SetReadOnlySurvivalView`；`EndPlay` 解绑 |
| `UI/DTMainHudWidget.cpp` | S1 生存行按百分比显示 D45 `[0,1]` 饱食/口渴（形状条 + 数值，灰度可辨）；构造日志输出 `SurvivalLine` |
| `Core/Endgame/DTEndgameSubsystem.h/.cpp` | 注释更新为 `ResolveLethal` 已落地；新增 `BindForTest` |
| `Tests/playable_core_loop.spec.cpp`（176 行） | 新增 `DayTen.Core.PlayableLoopSmoke` |

### 关键约束核对
- **唯一权威**：S1 生存行不再使用默认占位值；`FDTReadOnlySurvivalView` 由 GameMode presenter 从 `UDTSurvivalSubsystem::GetState()` + IF-3 `StructureIntegrity` 组装后写入 widget，widget 不持有游戏状态。
- **固定步**：第 0 日囤货日不衰减；第 1 日起按 `FGameTimeSlice` 的 `(TickEnd-TickStart)/216000` 游戏日结算，绝不用真实 delta。
- **统一致命漏斗**：口渴/饱食归零、体温越界 36/40、战斗 HP 归零全部经 `ResolveLethal` → `FDeathContext` → `NotifyPlayerDeath()`（R-3）；同帧归零按 Thirst > Hunger 固定顺序。无存档落盘（MetaSlot/RunSlot 留后续）。
- **晶核与终局**：0 级敌人击杀不入账，N 级击杀入账 L(N) 晶核；晶核只以日志与单测验证，S1 不显示晶核行（S2 第 35 日前不渲染）；6 据点全 S3 由现有 CORE-Endgame 自动锁存胜利并冻结时钟。
- **时间加速**：`T` 仅调 `SetTimeDilation(1/60)`，1 游戏日 = 3600 游戏秒设计值不变；ADR-001 `MaxCatchUpTicksPerFrame=5` 仍生效，高倍率下有效步长受帧率上限约束（不修改时钟常量）。

## 2. 构建期修复记录（UE 5.5 / 沙箱）

1. `UE_LOG` 中 `*Death.Phase`（FName 不可解引用）→ `*Death.Phase.ToString()`；`FString::Replace` 第二参传 `FString` → `*Suffix`。
2. 单测中 `Clock->GetCurrentSlice()` 在广播手工 `FGameTimeSlice` 时不前进，改为 `CORE-Survival` 记录 `LastSlice`；IF-2 未发布前 `EnvTemp=0` 会导致第 0 日体温朝下限漂移，改为 `EnvTemp<=0` 时钳到 `DisasterTempBase=38`。
3. 修改 UObject 头文件新增成员后，统一模块 `Module.DayTen.cpp` 必须同步重编，否则 UHT `FClassReloadVersionInfo` 的 `sizeof` 不匹配会在启动期触发 `EXCEPTION_ACCESS_VIOLATION`（已通过重编 unity + 重链彻底消除）。
4. 沙箱内 UBT 派生 `cl.exe`/`dotnet WriteMetadata` 报 error 5 / 9666；通过 `.obj.rsp` 直调 `cl.exe`、`lib.exe` 与 `link.exe (/MANIFEST:NO)` 生成模块产物，并直调 UBT `-Mode=WriteMetadata` 补齐元数据，随后 UBT 原生 Build 与 BuildCookRun 均 EXIT=0。

## 3. 实机命令与回归结果

| 检查 | 命令 / 证据 | 结果 |
| --- | --- | --- |
| Editor Build | `Build.bat DayTenEditor Win64 Development`；`Saved/build_coreloop.log` | `Target is up to date`，`BUILD_EDITOR_EXIT=0` |
| Automation | `UnrealEditor-Cmd.exe ... -ExecCmds="Automation RunTests DayTen;Quit"`；`Saved/automation_coreloop_final.log:1251,1430` | `Found 23`，23/23 `Result={成功}`，0 失败，`GIsCriticalError=0`，`AUTOMATION_EXIT=0` |
| 合规门 | `compliance_gate.sh --self-test` + 全仓 | 6/6 + `COMPLIANCE GATE: PASS` |
| 四旋钮同源 | `knob_single_source_check.sh --self-test` + 全仓 | 3/3 + `KNOB SOURCE CHECK: PASS` |
| Cook/Stage/Pak/Archive | `RunUAT.bat BuildCookRun ... -map=/Game/Maps/L_PlayableSlice`；`Saved/cook_stage_coreloop_final.log` | `BUILD SUCCESSFUL` / `ExitCode=0` / `COOK_STAGE_EXIT=0` |
| GPU 裸 exe | `timeout 120 ./DayTen.exe -unattended -log ... "-ExecCmds=Quit"`；`Saved/bare_coreloop_gpu_final.log` | `BARE_EXE_GPU_EXIT=0`，954 行，`Fatal|Error:|Assertion failed` 0 命中 |

`Saved/bare_coreloop_gpu_final.log` 关键行：

| 行号 | 关键内容 |
| --- | --- |
| 844 / 861 | `CORE-Survival initialized: HP=100/100 TEMP=38.0 FOOD=1.00 WATER=1.00` |
| 867 | `DayTenPawn ready (WASD/arrows move, mouse look, E/Q/F dual-space touch)` |
| 868 | `Playable slice geometry loaded from map: 1 ground + 6 sites (SITE_00..SITE_05)` |
| 869 | `Day-zero loot spawned: 12 items across 5 kinds` |
| 870 | `Day-zero enemies spawned: 6 near SITE_00..SITE_05` |
| 871 | `S1 HUD constructed: ... \| HP [##########] 100/100 TEMP [##########] 38.0 FOOD [##########] 100% WATER [##########] 100% STRUCT [##########] 100 MATL [----------] 0 \| ... \| WASD MOVE \| E STORE / TOUCH` |
| 872 | `S1 HUD added to viewport (SURVIVAL: ... \| IF: ... \| HORDE IN 35D PHASE CALM #0 AZ 0 INT WEAK \| FORBID 0/8 <OK> \| SPRING 0 \| LEVEL 1 \| ...)` |
| 953 | `LogExit: Exiting.` |

## 4. 残留限制与后续

1. 真实键鼠操作（走近敌人左键/空格击杀、按 `R` 四次收复单个据点、按 `T` 加速观察天灾/生存推进、按 `E/Q/F` 双空间交互）由人工 playtest 验证；自动化层已覆盖固定步生存、死亡漏斗、晶核掉落与 6 据点胜利锁存。
2. 生存补给（拾取食物/水、灵泉产出接入 `RestoreSatiation`/`RestoreThirst`）与 D46 第 0 日负重致死链留后续批次；本轮 `Restore*` 入口已就绪但尚无世界拾取物。
3. `FDeathContext` 当前仅内存采集与日志输出，MetaSlot/RunSlot 双缓冲序列化与结局演出留后续；S2 异能/晶核面板第 35 日前不渲染，未向 S1 强加晶核行。
