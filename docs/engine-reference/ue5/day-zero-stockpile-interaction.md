# P5-S05-52 第 0 日囤货 + 双空间触摸交互验证记录

工作区：`C:/Users/Administrator/WorkBuddy/2026-12-10-13-12-47`
工程：`game/DayTen/DayTen.uproject`；UE：`E:\Epic Games\UE_5.5`（5.5.4）；GPU：NVIDIA GeForce RTX 3060
目标：把「可看可走」推进为首个真实可交互玩法闭环（第 0 日物资收集 + 禁止空间存放 + 灵泉空间触摸收取），解锁 Story 2.5 / Spike-6 playtest。
本轮不提交 git、不改 design/、不新增 IF（止于 IF-6）、不破坏 IF-4 唯一 producer `CORE-Space`。

## 1. 代码与职责

| 文件 | 作用 |
| --- | --- |
| `game/DayTen/Source/DayTen/Gameplay/DayTenLootTypes.h`（81 行） | 纯逻辑 `ELootKind`（5 类）、`ELootSpaceTarget`、`DayTenLootLogic::{IsWithinTouchRadius, SpaceTargetForKind, IsForbiddenKind, IsSpringKind, PromptVerbForKind, KindName}`；无 UObject/World，可直接单测 |
| `game/DayTen/Source/DayTen/Gameplay/DayTenLootItem.h/.cpp`（62/54 行） | `ADayTenLootItem`：引擎 `/Engine/BasicShapes/Cube` 占位（零自定义材质/HEX）；`FEntityId EntityId`、`ELootKind LootKind`、ASCII `Label`、`TouchRadius=180.0f`、`bStored`；Tag=`DayTenLootItem`；`SetStoredInForbidden`/`SetStoredInSpring`/`RestoreToWorld`/`MarkMindExtracted` |
| `game/DayTen/Source/DayTen/DayTenPawn.h/.cpp`（56/258 行） | `PollInteraction`：`E` 在 `TouchRadius` 内选最近未存放物资；贵金属/古董/玉石走 `TryEnterForbidden(PlayerEntityId,true)`（活体恒拒）+ `TryDepositItem`；非变异动植物经 `TryAcquireTouchClaim` + `TryTouchCollect`；超半径拒绝并提示 `OUT OF TOUCH RANGE`；`Q` 走 `TryWithdrawItem` + `RestoreToWorld`；`F` 走 `TryMindExtract` + `MarkMindExtracted`，不要求触摸距离。Pawn 只持有瞬时提示串，不持有 IF-4 状态 |
| `game/DayTen/Source/DayTen/DayTenGameMode.cpp`（144 行） | `BeginPlay` 幂等 `SpawnDayZeroLoot`：仅当无 `DayTenLootItem` 标签 Actor 时生成 12 个物资（5 类全覆盖，位置分散无重叠，`EntityId=1000+Index`，`TouchRadius=180cm`）；HUD 挂载日志追加 `GetSpaceLine()` / `GetInteractionLine()` |
| `game/DayTen/Source/DayTen/Core/Space/DTSpaceSubsystem.h/.cpp` | 新增 D22 入口 `TryAcquireTouchClaim(FEntityId)` → `FEntityClaimRegistry::TryClaimForPlayer`，与 hostile claim 互斥；IF-4 发布逻辑不变 |
| `game/DayTen/Source/DayTen/UI/DTUiTypes.h` | 新增 D46 展示常量 `ForbidLoadWarningMarginSlots = 1`（仅预警，不接死亡漏斗） |
| `game/DayTen/Source/DayTen/UI/DTMainHudWidget.h/.cpp`（98/299 行） | 底部新增单行 `BottomHintText`：`InteractionLine + "  |  " + SpaceLine`；订阅 `OnIF4Changed`；`NativeTick` 只读拉取 Pawn 提示；`RefreshSpaceLine` 输出 `FORBID x/y <OK/STOP> \| SPRING n \| LEVEL k`，接近上限时追加 `LOAD WARNING`；全 ASCII + 形状条，零 HEX |
| `game/DayTen/Source/DayTen/Tests/day_zero_stockpile.spec.cpp`（106 行） | 新增自动化单测 `DayTen.Playable.DayZeroStockpileTouch` |

### 硬约束核对
- **禁止空间活物必拒**：`TryEnterForbidden(PlayerEntityId, true)` 恒 false；非生命意识投影 `false` 允许；`ADayTenPawn` 在存放贵金属前显式调用一次用于实证该硬门（`Verbose` 日志）。
- **D22 触摸 claim 互斥**：`TryAcquireTouchClaim` 仅对 free 实体成功；hostile claim 阻断 `FSpringGardenState::TryCollect`，`TryMindExtract` 不接收触摸距离参数。
- **D48 时间语义**：`UDTSpaceSubsystem::AdvanceTaskTimer` 不接收冻结标志；测试对比 `AdvancePhysicalTimer(..., true)` 冻结物理计时而任务计时继续推进。
- **IF-4 唯一 producer**：`CORE-Space` 独有，HUD 与 Pawn 只读消费，未直接写 IF-4 字段。

## 2. 构建期修复（UE 5.5 UHT / 编译坑）

1. `DayTenLootItem.h` 中 `FEntityId` 与 `ELootKind` 是纯 C++ 契约类型（无 `USTRUCT`/`UENUM`），UHT 报 `Unable to find 'class', 'delegate', 'enum', or 'struct' with name 'FEntityId' / 'ELootKind'`。改为普通 public 成员（与 `DayTenPawn.h:50`、`DTNPCSocialSubsystem.h:66` 同风格），不标 `UPROPERTY`。
2. 头文件包含路径修正为 `"../FND/Contracts/FNDContractsTypes.h"`（模块包含根是 `game/DayTen/Source`，`Gameplay/` 下 `../../` 越界）。
3. `DTMainHudWidget.cpp:225` 的 `FString::Printf %s` 传 `FString` 触发 `C2338/C4840`，改为 `*DTUiChannels::YesNoShape(...)`。

沙箱内 UBT 派生 `cl.exe` 曾报 error 5 / 9666，最终通过编译响应文件直调 `cl.exe` + `lib.exe` + `link.exe`（`/MANIFEST:NO`）生成 `UnrealEditor-DayTen.dll`，并直调 UBT `WriteMetadata` 补齐目标元数据；随后 UBT `DayTenEditor` 与 `BuildCookRun`（`DayTen.exe` 全部 15 action）均原生 EXIT=0。

## 3. 实机命令与回归结果

| 检查 | 命令 / 证据 | 结果 |
| --- | --- | --- |
| Editor Build | `Build.bat DayTenEditor Win64 Development ...`；`Saved/build_dayzero_final.log` | `Target is up to date`，`BUILD_EDITOR_EXIT=0` |
| Automation | `UnrealEditor-Cmd.exe ... -ExecCmds="Automation RunTests DayTen;Quit"`；`Saved/automation_dayzero.log:1249,1407,1412` | `Found 22`，22/22 `Result={成功}`，0 失败，`GIsCriticalError=0`，`AUTOMATION_EXIT=0` |
| 合规门 | `compliance_gate.sh --self-test` + `compliance_gate.sh` | 6/6 + `COMPLIANCE GATE: PASS` |
| 四旋钮同源 | `knob_single_source_check.sh --self-test` + `knob_single_source_check.sh` | 3/3 + `KNOB SOURCE CHECK: PASS` |
| Cook/Stage/Pak/Archive | `RunUAT.bat BuildCookRun ... -map=/Game/Maps/L_PlayableSlice`；`Saved/cook_stage_dayzero.log` | `BUILD SUCCESSFUL` / `AutomationTool ExitCode=0` / `COOK_STAGE_EXIT=0` |
| GPU 裸 exe | `timeout 120 ./DayTen.exe -unattended -log ... "-ExecCmds=Quit"`；`Saved/bare_dayzero_gpu.log` | `BARE_EXE_GPU_EXIT=0` |

`Saved/bare_dayzero_gpu.log`（951 行，`Fatal|Error:` 0 命中）关键行：

| 行号 | 关键内容 |
| --- | --- |
| 640 / 703 | D3D12 SM5 / NVIDIA GeForce RTX 3060 |
| 865 | `DayTenPawn ready (WASD/arrows move, mouse look, E/Q/F dual-space touch)` |
| 866 | `Playable slice geometry loaded from map: 1 ground + 6 sites (SITE_00..SITE_05)` |
| 867 | `Day-zero loot spawned: 12 items across 5 kinds` |
| 868 | `S1 HUD constructed: ... \| FORBID 0/8 <OK> \| SPRING 0 \| LEVEL 1 \| WASD MOVE \| E STORE / TOUCH` |
| 869 | `S1 HUD added to viewport (IF: ... \| HORDE IN 35D PHASE CALM #0 AZ 0 INT WEAK \| FORBID 0/8 <OK> \| SPRING 0 \| LEVEL 1 \| WASD MOVE \| E STORE / TOUCH)` |
| 935–950 | `LogExit: Preparing to exit.` → `LogExit: Exiting.` |

## 4. 残留限制

1. 本批物资为引擎 Cube 占位、ASCII 英文 HUD；美术资产、中文字形与正式 UI 留后续批次。
2. 手动交互（真实键鼠走近物资按 `E`/`Q`/`F`）由 playtest 执行；自动化层验证触摸半径门禁、双空间路由、claim 互斥、活体必拒与 D48 时间语义。
3. 第 0 日负重 `LOAD WARNING` 只做展示预警（D46），不接死亡漏斗；`ForbidCapacity=8` 来自 CORE-Space 当前 IF-4 快照。
