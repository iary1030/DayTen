# Story 5.5 验证记录：成就解锁写回 + 战斗敌人等级上下文接线

基线：`main @ 2d4f087`（PR #12，Story 5.4 全量合入，26/26 PASS）。UE 5.5.4 `E:/Epic Games/UE_5.5`。
纪律：IF 止于 IF-1~IF-6；不改 `FNDDataConfigTypes.h` 旋钮、D47、R-2、D7/D37；不改 `design/`；零新增 HEX/真实地名/坐标；不提交 git。

## 1. 逐文件清单

| 文件 | 变更 |
| --- | --- |
| `Core/Achievements/DTAchievementsLogic.h/.cpp`（新增） | 纯逻辑成就系统：6 类 ×6 = 36 成就、提示策略 `EAchievementHintPolicy { Explicit, Vague, Hidden }`（22/9/5 ≈ 61%/25%/14%）、`EvaluateAchievements`、`ApplyRunStatsToCounters`、`FormatPanelLine`、`BuildAsciiPanelLine`；结局收集者 `ACH_E04` 消费 15 结局；纯 meta 展示，零数值奖励/零 Buff/零 IF 写入 |
| `Core/MetaPersistence/DTMetaPersistenceLogic.cpp` | `EncodeRunBody`/`DecodeRun` 增可选 `sourceEnemyLevel`（旧档缺省 -1）；`CommitRunEnd` 落盘前统一评估成就并写入同一 MetaSlot；`UnlockEnding` 事件驱动同步 E 类成就；A/B 轮换、CRC32、写屏障、高位 schema 只读封锁不变 |
| `Core/Survival/DTSurvivalTypes.h` | `FDeathContext` 新增可选 `int32 SourceEnemyLevel = -1`（非 IF） |
| `Core/Survival/DTSurvivalSubsystem.h/.cpp` | `ResolveLethal(..., int32 InEnemyLevelHint = -1)` 捕获写入 `Death.SourceEnemyLevel`，日志追加 `level=%d`；既有调用默认 -1，26 测无回归 |
| `UI/DTAchievementsWidget.h/.cpp`（新增） | 动态 UMG 成就面板，纯只读 `FMetaSlot`；`ACHIEVEMENTS n/36`、六类分组、明示/模糊(`???`)/隐藏策略、ASCII 回退行、零 HEX |
| `UI/DTMainHudWidget.h/.cpp` | S1 提示与底部提示行加入 `[C] ACHIEVEMENTS` |
| `DayTenGameMode.h/.cpp` | `PollAchievementsPanel()` / `CloseAchievementsPanel()`，C 切换 / C·ESC 关闭；`HandleRunFailed()` 用 `Death.SourceEnemyLevel` 调 `ResolveEnding`；初始化日志 `achievements=%d/%d`；`DayTenDebugLethal` 扩展 `-DayTenDebugLethalCause=` 与 `-DayTenDebugLethalLevel=` |
| `Tests/achievements_unlock.spec.cpp`（新增） | `DayTen.Meta.AchievementsUnlockAndIdempotency`：36 表/6 类每类 6/22-9-5 策略/锁定隐藏与模糊展示/累计与单局解锁/幂等/15 结局触发 `ACH_E04` |
| `Tests/achievements_persistence.spec.cpp`（新增） | `DayTen.Meta.AchievementsPersistenceRoundtrip`：15 次终局 A/B 提交、成就与累计统计落盘、双槽 CRC32、重载保留、事件驱动幂等、截断备份槽恢复 |
| `Tests/combat_enemy_level.spec.cpp`（新增） | `DayTen.Endings.CombatEnemyLevelContext`：默认 -1、致命漏斗等级传递、RunSlot JSON 往返与旧档兼容、E05/E06/E11 命中与未知等级不误判 |

## 2. 构建与合规门

| 项目 | 结果 |
| --- | --- |
| 原生 `Build.bat DayTenEditor Win64 Development` | `Target is up to date`，`BUILD_EDITOR_EXIT=0`（`game/DayTen/Saved/build_story55_final.log`）；沙箱 UBT 派生 `cl.exe`/`link.exe`/`dotnet` 报 error 9666 + error 5，仅逐条执行 UBT 自身生成的 `.obj.rsp` / `.dll.rsp` / `.lib.rsp` 与 `-Mode=WriteMetadata -Input=TargetMetadata.dat`，未手工拼装 DLL |
| `tests/ci/compliance_gate.sh --self-test` | `SELFTEST: 6 passed, 0 failed` |
| `tests/ci/compliance_gate.sh` | `COMPLIANCE GATE: PASS` |
| `tests/ci/knob_single_source_check.sh --self-test` | `KNOB SOURCE SELF-TEST: 3 passed, 0 failed` |
| `tests/ci/knob_single_source_check.sh` | `KNOB SOURCE CHECK: PASS` |

## 3. Automation

命令：`RunUAT BuildAutomation -project=... -test=DayTen`；日志 `Saved/automation_story55_final.log`。
`AUTOMATION_EXIT=0`，`Result={成功}` = **29/29**，`GIsCriticalError=0`（第 1588 行）。
新增 3 测关键行：

- `1412` `DayTen.Endings.CombatEnemyLevelContext` Result={成功}
- `1509` `DayTen.Meta.AchievementsPersistenceRoundtrip` Result={成功}
- `1515` `DayTen.Meta.AchievementsUnlockAndIdempotency` Result={成功}

## 4. Cook / Stage / Pak / Archive

`MSYS_NO_PATHCONV=1 RunUAT.bat BuildCookRun -map=/Game/Maps/L_PlayableSlice -cook -stage -pak -archive -archivedirectory=Saved/ArchivedStory55`（`Saved/cook_stage_story55.log`）：
`COOK_STAGE_EXIT=0`，`BUILD SUCCESSFUL`（781），`AutomationTool exiting with ExitCode=0 (Success)`（783）；`UnrealPak.exe` 两次 ExitCode=0。

## 5. GPU 裸 exe 实机验证

运行目录 `Saved/ArchivedStory55/Windows`（`./DayTen.exe`，GPU 渲染，非 NullRHI），0 Fatal/Error/assertion。

| 场景 | 命令 | 日志与关键行 |
| --- | --- | --- |
| S1 冒烟 | `timeout 120 ./DayTen.exe -unattended -log "-ExecCmds=Quit"` | `Saved/bare_story55_s1_gpu.log`，`BARE_EXE_S1_EXIT=0`，135 行；`91` `achievements=0/36`；`92`/`93` S1 HUD 含 `[C] ACHIEVEMENTS` |
| S8 E06（等级 5） | `-DayTenDebugLethal -DayTenDebugLethalCause=Combat.Zombie -DayTenDebugLethalLevel=5` | `Saved/bare_story55_s8_gpu.log`，`BARE_EXE_S8_EXIT=0`，144 行；`95` `lethal cause=Combat.Zombie ... level=5`；`96` `achievements unlocked=2 total=2/36`；`97`/`98` `ACH_D01`/`ACH_E01`；`99` 原子提交 `MetaSlot_B.json (writeSeq=1)`；`100`/`101` `ending=E06`、`barrier=OK` |
| S8 E05（等级 0）+ 跨局继承 | `-DayTenDebugLethal -DayTenDebugLethalCause=Combat.Zombie -DayTenDebugLethalLevel=0` | `Saved/bare_story55_s8_e05_gpu.log`，`BARE_EXE_S8_E05_EXIT=0`；`91` `totalRuns=1 endingsSeen=1 achievements=2/36`；`95` `level=0`；`96` 原子提交 `MetaSlot_A.json (writeSeq=2)`；`97`/`98` `ending=E05`、`barrier=OK` |

## 6. 物理存档证据

`Saved/ArchivedStory55/Windows/DayTen/Saved/DayTen/MetaSlot_B.json`（writeSeq=1，crc32=273273275）：
`endingsSeen:["E06"]`；`achievements:[{"achId":"ACH_D01",...},{"achId":"ACH_E01",...}]`；`counters.totalDeaths:1`。

`Saved/ArchivedStory55/Windows/DayTen/Saved/DayTen/RunSlot_R20270101111743_000001.json`（crc32=555227464）：
`death:{"causeTag":"Combat.Zombie","day":0,"phase":"Day0","phaseDay":0,"relevantValue":0,"sourceId":0,"tick":0,"sourceEnemyLevel":5}`。

## 7. 残留限制

1. 常规实机战斗伤害尚未把敌人 `Level` 直接写入 `ResolveLethal`；E05/E06/E11 当前通过纯逻辑单测 + `-DayTenDebugLethalLevel=` 命令行诊断实证。
2. 成就面板 C/ESC 开关与真实键鼠交互仍需人工 playtest。
3. S8 演出常驻至 `Enter` 重开（Story 5.4 既有行为，未改动）。
