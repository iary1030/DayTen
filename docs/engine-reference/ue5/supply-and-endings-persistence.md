# P5-S05-54 Story 5.4 生存补给 + Meta/Run 双缓冲存档 + 多结局演出验证记录

工作区：`C:/Users/Administrator/WorkBuddy/2026-12-10-13-12-47`
工程：`game/DayTen/DayTen.uproject`；UE：`E:\Epic Games\UE_5.5`（5.5.4）；GPU：NVIDIA GeForce RTX 3060
基线：HEAD `bfb3143`（PR #11 已入库，23/23 PASS）。
纪律：IF 止于 IF-1~IF-6；不改 `FNDDataConfigTypes.h` 旋钮、D47、R-2、D7/D37、既有 22 个测试；成就解锁逻辑留 Story 5.5（MetaSlot 仅预留字段）；零新增 HEX/真实地名/坐标；不改 design/；不提交 git。

## 1. 逐文件清单

| 文件 | 作用 |
| --- | --- |
| `Gameplay/DayTenSupplyTypes.h` | 纯 C++：`ESupplyKind { Food, Water }`；`DayTenSupplyLogic` 恢复量 0.35/0.40（GDD §3.2 建议范围 0.25–0.50）、ASCII 提示 `[E] CONSUME FOOD/WATER`、触摸半径门禁 |
| `Gameplay/DayTenSupplyItem.h/.cpp` | `ADayTenSupplyItem`：引擎 `/Engine/BasicShapes/Cube` 占位、零新增材质/HEX；`FEntityId EntityId`、`ESupplyKind SupplyKind`、ASCII `Label`、`TouchRadius=180cm`、`bConsumed`、Tag=`DayTenSupplyItem`、`MarkConsumed()` |
| `Core/MetaPersistence/DTMetaPersistenceTypes.h` | 纯 C++：`FMetaSlot`（Version/WriteSeq/TotalRuns/TotalSurvivedDays/EndingsSeen/CodexUnlocked/Achievements[预留]/Counters/UnknownFields）、`FRunSlot`、`FDeathContext` 嵌入、`FMetaLoadResult`、`IDTMetaFileIO` 接口 |
| `Core/MetaPersistence/DTMetaPersistenceLogic.h/.cpp` | 纯逻辑：无外部 JSON 依赖的最小 JSON 编解码 + CRC32 封包（`SealWithCrc`/`VerifySealedBody`）、`FDTMetaStore` A/B 双槽轮换、损坏恢复链（备份槽 → A → B → 重置；高位版本只读封锁）、RunSlot 限 3、终局写屏障与重试、未知字段回写保留 |
| `Core/MetaPersistence/DTMetaPersistenceSubsystem.h/.cpp` | `UWorldSubsystem`：物理 IO 实现（`.tmp` 写 → 关闭 flush → `IFileManager::Move(..., Replace=true)` 原子替换），路径 `Saved/DayTen/MetaSlot_A.json`、`MetaSlot_B.json`、`RunSlot_<runId>.json`；`BeginRun()`、`CommitRunEnd()`、`UnlockEnding()`、`RetryPendingCommit()` |
| `Core/Endings/DTEndingsLogic.h/.cpp` | 纯叙事逻辑：GDD §6 逐字 15 条毒舌文案表（E00–E14）；`ResolveEnding(Death, EnemyLevelHint, HordeWaveIndex)` 实现五级优先级链「专属 > 阶段 > 死法通用 > 阶段兜底 > 通用」；只读消费 `FDeathContext`，不写任何数值/IF；ASCII 图鉴行 |
| `UI/DTEndingWidget.h/.cpp` | S8 动态 UMG：`UCanvasPanel` + 5 个 `UTextBlock`（结局编号、中文毒舌、ASCII 回退行、图鉴 `CODEX n/15`、`[ENTER] RESTART`）；纯 presenter |
| `DayTenGameMode.h/.cpp` | 幂等生成 4 个补给（2 Food + 2 Water，避开 12 物资/6 敌人/6 据点）；订阅 `OnRunFailed`/`OnVictory` 触发判定、S8 演出、MetaSlot 提交与写屏障；`Enter` 满足写屏障后 `OpenLevel` 重开（新 runId、meta 保留、RunSlot 重置）；`DayTenDebugLethal` 诊断 Exec / `-DayTenDebugLethal` 命令行开关仅用于 S8 自动化实证 |
| `DayTenPawn.h/.cpp` | `E` 优先检测半径内最近未消耗 `ADayTenSupplyItem`，Food→`RestoreSatiation`、Water→`RestoreThirst`，再回落原 loot 分支；HUD 提示 `[E] CONSUME FOOD` / `[E] CONSUME WATER` |
| `Core/Survival/DTSurvivalTypes.h` | 注释更新：`FDeathContext` 现于局末持久化进 RunSlot（仍非 IF 字段） |
| `Tests/meta_persistence_atomicity.spec.cpp` | `DayTen.Meta.PersistenceAtomicity` |
| `Tests/endings_priority_chain.spec.cpp` | `DayTen.Endings.PriorityChain` |
| `Tests/supply_restore.spec.cpp` | `DayTen.Playable.SupplyRestore` |

### 关键约束核对
- **分区与原子性**：跨局 Meta 与本局 Run 物理分离；Meta 写入永远落 inactive 槽、保留上一槽为备份，绝不原地覆盖唯一文件；CRC32 覆盖精确 JSON body；写屏障未满足时 `Enter` 重开被阻断并支持重试。
- **损坏恢复与版本**：CRC 篡改、文件截断、缺失字段、高位 schema 版本、未知字段回写均有独立断言；高位版本只读打开并禁止覆盖原文件。
- **结局纯叙事**：`DTEndingsLogic` 仅读 `FDeathContext` 与可选敌人等级/尸潮波次；15 条文案与 GDD §6 逐字一致，零 HEX/真实地名/人身攻击；`E12/E13/E14` 按 D45/D46 正式启用。
- **重开时序**：`ResolveLethal` → `FDeathContext` → `NotifyPlayerDeath()` → 优先级链 → S8 演出 → RunSlot + MetaSlot（含 `endingsSeen[]` 与 `codexUnlocked[]` 幂等双写）→ 写屏障确认 → `Enter` 重开；成就解锁仍预留 Story 5.5。

## 2. 构建期修复与沙箱说明

1. UE `TMap` 不支持以未完成的递归类型作值类型（`DTMetaJson::FValue::Object`）：改用 `TArray<TPair<FString, FValue>>` + `Find()` 线性查找。
2. `endings_priority_chain.spec.cpp` 的 `AllCases` 数组误放 `FEndingResolution`：改为显式 `FCase`。
3. 测试内 `FInMemoryMetaFileIO::ListFiles` 通配符匹配初次用 `Contains` 导致 RunSlot 限 3 失败：改为 prefix/suffix 模式匹配。
4. 结局文案合规测试避免把禁用词原文写进源码：以 Unicode 码点构造断言词表。
5. **沙箱 UBT 派生进程限制（如实报告）**：本轮原生 `Build.bat` 在编译/链接/WriteMetadata 阶段多次出现 `error 9666` + `error 5`（UBT 派生 `cl.exe`/`link.exe`/`dotnet` 被沙箱拒绝）。未手工拼装 DLL：全部编译链接参数均直接取自 UBT 生成的 `.obj.rsp` / `.dll.rsp` / `.lib.rsp` 与 `WriteMetadata -Input=TargetMetadata.dat`，逐条执行 UBT 自身动作后，原生 `Build.bat DayTenEditor Win64 Development` 最终 `Target is up to date`，`BUILD_EDITOR_EXIT=0`。日志：`game/DayTen/Saved/build_story54_exec.log`、`build_story54_switch.log`、`build_story54_final.log`。

## 3. 实机命令与回归结果

| 检查 | 命令 / 证据 | 结果 |
| --- | --- | --- |
| Editor Build | `Build.bat DayTenEditor Win64 Development -Project=... -WaitMutex -NoHotReloadFromIDE`；`game/DayTen/Saved/build_story54_final.log` | `Target is up to date`，`BUILD_EDITOR_EXIT=0` |
| 合规门 | `bash tests/ci/compliance_gate.sh --self-test` + 全仓 | `SELFTEST: 6 passed, 0 failed` + `COMPLIANCE GATE: PASS` |
| 四旋钮同源 | `bash tests/ci/knob_single_source_check.sh --self-test` + 全仓 | `3 passed, 0 failed` + `KNOB SOURCE CHECK: PASS` |
| Automation | `UnrealEditor-Cmd.exe ... -NullRHI -unattended -ExecCmds="Automation RunTests DayTen;Quit"`；`Saved/automation_story54_final.log:1490` | `Found 26`，26/26 `Result={成功}`，`GIsCriticalError=0`，`AUTOMATION_EXIT=0` |
| Cook/Stage/Pak/Archive | `RunUAT.bat BuildCookRun ... -cook -stage -pak -archive -map=/Game/Maps/L_PlayableSlice`；`Saved/cook_stage_story54_final.log:762,764` | `BUILD SUCCESSFUL` / `ExitCode=0` / `COOK_STAGE_EXIT=0` |
| GPU 裸 exe（S1） | `timeout 120 ./DayTen.exe -unattended -log "-ExecCmds=Quit"`；`Saved/bare_story54_gpu.log` | `BARE_EXE_GPU_EXIT=0`，966 行，0 Fatal/Error/assertion |
| GPU 裸 exe（S8 + 存档） | `timeout 120 ./DayTen.exe -DayTenDebugLethal -unattended -log "-ExecCmds=Quit"`；`Saved/bare_story54_s8_gpu_final.log` | `BARE_EXE_GPU_EXIT=0`，968 行，0 Fatal/Error/assertion |

`Saved/bare_story54_s8_gpu_final.log` 关键行：

| 行号 | 关键内容 |
| --- | --- |
| 844 / 845 / 846 | `META-Persistence: load source=3 events=1 writeSeq=0` / `no valid slot; reset to empty meta` / `run started id=R20270101104927_000001 totalRuns=0 endingsSeen=0` |
| 876 | `Day-zero supplies spawned: 4 (2 food + 2 water)` |
| 878 | `META-Persistence initialized: dir=../../../DayTen/Saved/DayTen ... writeBlocked=false` |
| 879 | `S1 HUD constructed: ... HP [##########] 100/100 TEMP [##########] 38.0 FOOD [##########] 100% WATER [##########] 100% STRUCT [##########] 100 MATL [----------] 0` |
| 881 / 882 | `S8 diagnostic lethal requested` / `CORE-Survival: lethal cause=Survival.Thirst day=0 phase=Day0 phaseDay=0 value=0.000 src=0` |
| 883 / 884 | `META-Persistence: atomic commit -> .../MetaSlot_B.json (writeSeq=1)` / `terminal barrier satisfied run=R20270101104927_000001 ending=E12 totalRuns=1` |
| 885 / 886 | `S8 ENDING resolved=E12 tier=3 ... barrier=OK error=NONE` / `S8 ENDING presented: S8 ENDING E12 ... CODEX 1/15 E12` |
| 967 | `LogExit: Exiting.` |

物理落盘（归档运行目录，git 忽略）：`Saved/ArchivedStory54/Windows/DayTen/Saved/DayTen/MetaSlot_B.json`（含 `endingsSeen:["E12"]`、`codexUnlocked`、`crc32:730102591`）与 `RunSlot_R20270101104927_000001.json`（含完整 `death` 三元组、`crc32:1461619285`）。

## 4. 残留限制与后续

1. 真实键鼠 playtest（`E` 走近补给消耗、`F`/`Q`/`R`/`T`、死亡后 `Enter` 重开）由人工执行；自动化层已覆盖补给恢复、A/B 原子性/损坏恢复、优先级链与结局图鉴。
2. 成就解锁与 `FMetaAchievementRecord` 写入留 Story 5.5；本轮 MetaSlot 仅预留字段与计数器。
3. 结局演出当前固定常驻直到 `Enter` 重开（GDD §4 建议 4s 可跳过）；后续可加计时自动淡出，不影响图鉴与写屏障。
4. 战斗来源的敌人等级提示（`EnemyLevelHint`）当前默认 -1；E05/E06/E11 的等级分支已在纯逻辑单测覆盖，实机接入需战斗伤害携带等级。
