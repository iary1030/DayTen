# VERSION.md ·《第十日》UE5 引擎版本与实测登记

| 项 | 内容 |
|---|---|
| 文档性质 | **实机验证登记**（非预先声明，ADR-006 §4 要求 First Build 通过后据实填写） |
| 登记时间 | 2026-12-16 13:34（First Build 成功构建时刻） |
| 决策依据 | ADR-006（引擎版本钉定 UE 5.5，用户拍板） |
| 主理人 | 游承峰 |

> **知识诚实声明**：本文件所有"验证结果"均来自本机真实构建日志与产物核验，不臆造。构建过程中遇到的沙箱派生限制按实记录，不掩盖。

## 1. 引擎版本（精确到补丁）

| 字段 | 实测值 | 来源 |
|---|---|---|
| 版本 | **Unreal Engine 5.5.4** | `Engine/Build/Build.version` |
| Major / Minor / Patch | 5 / 5 / 4 | 同上 |
| Changelist | 40574608 | 同上 |
| CompatibleChangelist | 37670630 | 同上 |
| BranchName | `++UE5+Release-5.5` | 同上 |
| IsPromotedBuild | 1 | 同上 |
| 安装路径 | `E:\Epic Games\UE_5.5` | 用户提供 + 本机核验 |
| EngineAssociation | `5.5` | `game/DayTen/DayTen.uproject` |
| IncludeOrderVersion | `EngineIncludeOrderVersion.Unreal5_5` | 两个 Target.cs，用真引擎源码核对该枚举存在 |

## 2. 工具链（本机实测齐全）

| 组件 | 版本 | 核验结论 |
|---|---|---|
| UE 自带 .NET SDK | 8.0.300 | 存在，UBT 正常驱动 |
| Visual Studio | 2022 Community | MSVC `14.44.35207`（UBT 识别为 14.44.35230） |
| Windows SDK | `10.0.26100.0` | 满足 ≥ 10.0.22621.0 要求 |
| 编译器偏好警告 | `VS2022 compiler is not a preferred version` | 提示级，不影响构建，忽略 |

## 3. 启用插件集（`.uproject`，均为 UE 5.5 官方插件）

`MassEntity`、`StateTree`、`Niagara`、`GameplayAbilities`、`EnhancedInput`。
`MVVM` **不启用**（按架构 §2 自研 UObject ViewModel）。插件 `.uplugin` 均用真引擎核实存在。
StateTree C++ 模块名 `StateTreeModule` 已核实；Build.cs 当前未加入该依赖（骨架未引用，按需再加）。

## 4. First Build 验证结果 —— **PASS**

| 项 | 结论 |
|---|---|
| 目标 | `DayTen Win64 Development`（Game Target） |
| 最终构建时间 | 2026-12-16 13:34（trace `261216_133336`） |
| 最终构建 action | `Resource Default.rc2` → `Link [x64] DayTen.exe` → `WriteMetadata DayTen.target`，**3/3 完成** |
| 失败标记扫描 | UBT `Log.txt` 中无 error 5 / 9666 / "the build will fail" / "BUILD FAILED" |
| 编译阶段 | 34 个编译 action（10 SharedPCH + 24 模块）全部成功（手动等价执行 `TOTAL=34 FAILURES=0`） |

**产物核验（全部存在，合法 PE）：**

| 产物 | 大小 | 时间戳 |
|---|---:|---|
| `Binaries/Win64/DayTen.exe` | 301,743,616 B | 13:34:37 |
| `Binaries/Win64/DayTen.pdb` | 349,761,536 B | 13:34:37 |
| `Binaries/Win64/DayTen.lib` | 63,772 B | 13:34:21 |
| `Binaries/Win64/DayTen.exp` | 38,745 B | 13:34:21 |
| `Binaries/Win64/DayTen.target` | 102,909 B | 13:34:39 |

`DayTen.exe` MZ 头校验通过（`MZ`），SHA-256 前缀 `ab9f9c4aa6796c3b59…`。

### 4.1 构建过程的环境限制（如实留痕）

- AI 工具执行沙箱**拦截 dotnet 派生二级子进程**（cl.exe / rc.exe）：UBT 直调五种方式（PowerShell 直调、Build.bat 入口、Bash 环境、`-NoUba`、`-MaxParallelActions=1`）一致报 `error 9666` → 回退 `error 5`。
- 决定性对照实验：与 UBT action 完全相同的 `cl.exe @rsp` 命令，由 dotnet 派生返回 error 5，由工具直接执行返回 `MANUAL_CL_EXITCODE=0` —— 证明工具链/SDK/源码/响应文件全部正常，问题纯在执行环境。
- 解决路径：沙箱内手动等价执行 34 个编译 action 产出全部 obj；用户在**本机原生终端**执行 `Build.bat`，UBT 检测中间产物齐全，仅执行资源编译 + 链接 + 元数据 3 个 action，成功产出 `DayTen.exe`。
- 这是**沙箱编译 + 原生链接共同完成的真实构建**，非人工拼装产物。

## 5. Spike 通过状态（Phase 4 计划项，尚未开始实测）

| Spike | 内容 | 状态 |
|---|---|---|
| Spike-1 | 群集 AI：MassEntity/StateTree + GAS；失败回退自研轻量 Agent + HISM | ⏳ 未开始（Sprint 01+ 实测） |
| Spike-2 | UE5 版本钉定 / 通用 API 兼容矩阵 | ✅ **已完成** —— 钉定 5.5.4，First Build PASS（本文 + ADR-006）；DayTenEditor 编译通过、自动化单测累计 **20/20 PASS**（2027-01-01 10:54，EXIT CODE 0，见 §5.1） |
| Spike-3 | Nanite 骨骼网格（群集渲染路径） | ⏳ 未开始 |
| Spike-4 | MVVM 插件 vs 自研 UObject ViewModel | ⏳ 未开始（当前按自研） |
| Spike-5 | 软件 Lumen 回退画质 | ⏳ 未开始 |
| Spike-6 | D47 门槛链经济平衡 playtest | ⏳ 未开始 |

> Spike-2 收口即 Sprint 01 Backlog #1 的 DoD（"结论登记 VERSION.md 或新 ADR"）——已由本文件满足，后续 Story 解禁。

### 5.1 自动化单测累计登记（2026-12-25 12:14）

| 批次 | 测试数 | 结果 | 备注 |
|---|---:|---|---|
| Sprint 01（2026-12-16 14:46） | 5 | 5/5 PASS | 时钟 / IF 契约 / 双空间 / D47 成本 |
| Sprint 02 Slice B（2026-12-19） | 8 | 8/8 PASS | 晶核账本 / 抢夺事务 / IF-6 视图复用 |
| Slice C（2026-12-25 10:43） | 9 | 9/9 PASS | R-2 抢夺 → IF-5 `attack.alert` |
| **Sprint 03 Epic 3（2026-12-25 12:14）** | **12** | **12/12 PASS** | 新增 3 个 `DayTen.Core.Social.*`：代理池/稀疏关系/记忆/32 桶、六大行为/背叛因果、IF 独立性/D38 单异能；`GIsCriticalError=0`，`EXIT CODE: 0` |
| **Sprint 04 Story 4.1a（2026-12-25 12:47）** | **14** | **14/14 PASS** | 新增 2 个 `DayTen.Core.Growth.*`：10×2^(n−1) 曲线与折算衰减、R-1 免疫/归属去重/0 级不掉/IF-6 push-only；`GIsCriticalError=0`，`EXIT CODE: 0` |
| **Sprint 04 Story 4.1b（2026-12-26 10:31）** | **16** | **16/16 PASS** | 新增 2 个 `DayTen.Core.Growth.*`：`AwakeningRateAndFixedStep`（p(t)、0.1 日固定步、第 35 日门、粗/细帧切片确定性、资格过滤、单次觉醒）与 `AwakeningPushAndPools`（两池隔离/无搞笑、4 字段 IF-6 push、必掉晶核等级、不跳级）；`GIsCriticalError=0`，`EXIT CODE: 0` |
| **Sprint 04 Story 4.2（2026-12-26 10:55）** | **19** | **19/19 PASS** | 新增 3 个 `DayTen.Core.Horde.CycleAzimuthAndIntensity`、`DayTen.Core.Disaster.OverlayBoundaries`、`DayTen.Core.City.RebuildTiersAndEndgame`：IF-1 尸潮 35/45/55 与方位角锁定、三灾 Data Layer 覆盖层 34 日边界、IF-3 S0–S3 重建/三来源结构削减、双条件胜利与 R-3 死亡；`GIsCriticalError=0`，`EXIT CODE: 0` |
| **Sprint 04 Story 4.3a（2027-01-01 10:54）** | **20** | **20/20 PASS** | 新增 `DayTen.FND.DataConfig.FourKnobSameSourceAndSaturation`（四旋钮同源/有限性/单调性/饱和钳制/确定性）+ 裁决 #2 强度档按 `maxLevel` 解耦落地（4/7 阈值，与 `HordeScaleFactor` 数量曲线分离）；Build 38/38 EXIT 0；合规门 6/6 + 旋钮同源自检 3/3 + 全仓均 PASS；`GIsCriticalError=0`，`EXIT CODE: 0` |
| **Sprint 05 Story 5.1（2027-01-01 13:09）** | **21** | **21/21 PASS** | 新增 `DayTen.Playable.BootstrapSmoke`：验证 `ADayTenGameMode`/`ADayTenPawn`/`UDTMainHudWidget` 接入与 IF-1/2/3 发布链路；GPU 裸 exe 启动 `BARE_EXIT=0`；`GIsCriticalError=0`，`EXIT CODE: 0` |
| **Sprint 05 Story 5.2（2027-01-01 13:56）** | **22** | **22/22 PASS** | 新增 `DayTen.Playable.DayZeroStockpileTouch`：第 0 日 12 个 5 类物资、E/Q/F 触摸存入禁止空间/灵泉空间与意识提取、活物禁入、D48 计时不冻结、IF-4 唯一生产者；GPU 裸 exe `BARE_EXIT=0`，HUD 显示 `FORBID 0/8 <OK> \| SPRING 0 \| LEVEL 1`；`GIsCriticalError=0`，`EXIT CODE: 0` |
| **Sprint 05 Story 5.3（2027-01-01 15:37）** | **23** | **23/23 PASS** | 新增 `DayTen.Core.PlayableLoopSmoke`：CORE-Survival 六项数值与 `ResolveLethal` 致命漏斗接通 `NotifyPlayerDeath`、击杀掉落 L(N) 晶核、6 据点 S3 收复胜利锁存、T 键 1×/60× 时钟倍率；GPU 裸 exe `BARE_EXIT=0`，HUD 显示真实生存行与 12 物资/6 敌人；`GIsCriticalError=0`，`EXIT CODE: 0` |
| **Sprint 05 Story 5.4（2027-01-01 18:57，主理人独立复验）** | **26** | **26/26 PASS** | 新增 `DayTen.Playable.SupplyRestore`、`DayTen.Meta.PersistenceAtomicity`、`DayTen.Endings.PriorityChain`：食物/水补给拾取、Meta/Run A/B 双缓冲 CRC32 原子落盘与损坏恢复链、E00–E14 五级优先级链与 S8 结局图鉴；原生 Build `Target is up to date`（`EXIT=0`）、Cook/Stage `BUILD SUCCESSFUL`（`EXIT=0`）、GPU 裸 exe S1 与 S8+存档均 `EXIT=0` 且物理 `MetaSlot_B.json` / `RunSlot_*.json` 落盘、写屏障 OK；四脚本全 PASS；`GIsCriticalError=0`，`EXIT CODE: 0` |
| **Sprint 05 Story 5.5（2027-01-01 19:24，主理人独立复验）** | **29** | **29/29 PASS** | 新增 `DayTen.Meta.AchievementsUnlockAndIdempotency`、`DayTen.Meta.AchievementsPersistenceRoundtrip`、`DayTen.Endings.CombatEnemyLevelContext`：36 成就 6 类×6 与明示/模糊/隐藏 22/9/5、局末统一写回同一 MetaSlot 与成就面板、`FDeathContext::SourceEnemyLevel` 可选字段沿致命漏斗→RunSlot→`ResolveEnding` 传递使命题 E05/E06/E11 实机可达；原生 Build `Target is up to date`、Cook/Stage `BUILD SUCCESSFUL`、GPU 裸 exe S1/E06(level=5)/E05(level=0)+跨局继承均 `EXIT=0` 且物理 MetaSlot/RunSlot 落盘；四脚本全 PASS；`GIsCriticalError=0`，`EXIT CODE: 0` |

### 5.2 最小 Content / Cook-Stage 启动闭环（2027-01-01）

新增 `ADayTenGameMode`（`ASpectatorPawn` 默认 Pawn）、`Config/DefaultEngine.ini` 地图与 GameMode 配置、启用 `PythonScriptPlugin`、幂等建图脚本 `tools/ue/create_minimal_map.py`、最小地图资产 `Content/Maps/L_DayTen_Minimal.umap`（`.gitignore` 加精确例外）。`RunUAT.bat BuildCookRun -cook -stage -pak -archive` 成功（446 包，Global-PCD3D_SM5 359 组着色器，`DayTen-Windows.pak` 9.92 MB），UFS 清单含 `GlobalShaderCache-PCD3D_SM5.bin`、`DayTen/AssetRegistry.bin`、`WorldGridMaterial` 与最小地图。staged 裸 `DayTen.exe -NullRHI -unattended -ExecCmds=Quit` 独立复验 **`BARE_EXE_EXIT=0`**，日志 `Saved/Logs/lead_bare_exe_startup.log` 确认 `/Game/Maps/L_DayTen_Minimal` 加载、`DayTenGameMode`、干净 `LogExit: Exiting.`，致命/错误与旧 `Global shader library is missing` / `WorldGridMaterial` 断言 0 命中。详细命令与证据见 `docs/engine-reference/ue5/content-cook-minimal.md`。仅 `-NullRHI` 最小闭环，GPU 渲染/光照/美术/UI/玩法关卡尚未铺开；从此解锁 Story 2.5 / Spike-6 playtest 与 Story 4.3b p95 实测。

### 5.3 首个可玩 Slice + S1 HUD 接入（2027-01-01）

新增 `ADayTenPawn`（胶囊碰撞+相机、WASD/方向键移动+鼠标视角）、`ADayTenSiteBlock`（预挂引擎 `/Engine/BasicShapes/Cube`）、`UDTMainHudWidget` 动态 WidgetTree（`UCanvasPanel` + 6 `UTextBlock`，订阅 IF-1/2/3 委托，ASCII 英文标签+数字+形状条，零 HEX）、`ADayTenGameMode::BeginPlay` 生成地面与 `SITE_00..SITE_05` 六个虚构据点占位体并 `AddToViewport()`；`DefaultEngine.ini` 默认地图切至 `Content/Maps/L_PlayableSlice.umap`（`tools/ue/create_playable_slice_map.py` 幂等生成，`.gitignore` 精确例外）。WorldSubsystem 核查确认无 `ShouldCreateSubsystem`/`DoesSupportWorldType` 覆写，真实 Game World 自动创建并发布 IF。GPU 模式（D3D12 SM5 / RTX 3060）裸 `DayTen.exe -unattended -ExecCmds=Quit` 独立复验 **`BARE_EXIT=0`**，日志 `Saved/Logs/lead_playable_gpu.log` :852/:861/:865–868/:896/:949 确认地图加载、Pawn、几何体、S1 HUD（实时 IF 快照：`DAY 0 STOCKPILE REM 1.0`、`CITY REBUILD 0% SITES 0 STRUCT 100 CAP 6`、`HORDE IN 35D CALM WEAK`）与干净退出，错误模式 0 命中。详细命令与残留限制见 `docs/engine-reference/ue5/playable-slice-bootstrap.md`。

### 5.4 首个完整玩法循环接通（2027-01-01）

新增 L1 `Core/Survival`（`DTSurvivalTypes.h` / `DTSurvivalLogic.h/.cpp` / `DTSurvivalSubsystem.h/.cpp`）：唯一权威 6 项生存数值（HP/无量纲体温指数/饱食/口渴/结构/第 0 日负重），按 ADR-001 固定步消费 IF-2/3/4、不发布任何 IF；统一致命漏斗 `ResolveLethal(CauseTag, SourceId, RelevantValue)` 捕获 `FDeathContext` 并调用 `UDTEndgameSubsystem::NotifyPlayerDeath()`，落实 R-3。`ADayTenPawn` 接通左键/空格击杀（0 级不掉、N 级 `AddStock(N,1)`）、R 键据点收复（+0.25/次，全 6 S3 触发既有胜利锁存）、T 键 1×/60× 时钟倍率（默认 1×，不改 1 日 = 3600 s）。`ADayTenGameMode` 作为 presenter 把生存状态与 IF-3 组装成 `FDTReadOnlySurvivalView` 推送 S1 HUD，生存行不再是占位值。GPU 裸 exe 独立复验 `BARE_EXIT=0`，日志 `Saved/Logs/lead_coreloop_gpu.log` :844/:867–872 确认 `CORE-Survival initialized: HP=100/100 TEMP=38.0 FOOD=1.00 WATER=1.00`、12 物资、6 敌人及真实 S1 生存行；详见 `docs/engine-reference/ue5/playable-core-loop.md`。死亡上下文目前仅内存采集与日志输出，MetaSlot/RunSlot 双缓冲序列化与结局演出留后续。

### 5.5 生存补给 + Meta/Run 双缓冲存档 + 多结局演出（2027-01-01，主理人独立复验 PASS）

新增 `ADayTenSupplyItem`（食物 0.35 / 水 0.40，E 键触摸消耗并回落原 loot 分支，幂等生成 4 个）、`FDTMetaStore`（`Saved/DayTen/MetaSlot_A.json` / `MetaSlot_B.json` / `RunSlot_<runId>.json`，A/B 轮换、CRC32 封包、`.tmp` 写→flush→原子替换、备份槽→A→B→重置损坏恢复链、高位 schema 只读封锁、RunSlot 限 3、终局写屏障与 Enter 重试）、`DTEndingsLogic`（GDD §6 逐字 E00–E14 共 15 条毒舌文案、五级优先级链「专属 > 阶段 > 死法通用 > 阶段兜底 > 通用」、纯叙事零数值/IF 写入）、`UDTEndingWidget`（S8 动态 UMG + `CODEX n/15` + `[ENTER] RESTART`）。`ADayTenGameMode` 订阅 `OnRunFailed/OnVictory` 串联「致命上下文 → MetaSlot 提交 → 写屏障 → S8 演出 → Enter 重开」，并加仅用于自动化实证的 `DayTenDebugLethal` Exec / `-DayTenDebugLethal` 开关。成就解锁与 `FMetaAchievementRecord` 写回留 Story 5.5。

主理人独立复验证据：原生 `Build.bat DayTenEditor Win64 Development` → `Target is up to date`（`EXIT=0`，`Saved/lead_story54_build.log`）；合规门 6/6 + 全仓 PASS、旋钮同源 3/3 + 全仓 PASS；`UnrealEditor-Cmd.exe -NullRHI` Automation 发现 26、26/26 `Result={成功}`、`GIsCriticalError=0`、`EXIT=0`（`Saved/lead_story54_automation.log`）；`RunUAT BuildCookRun -map=/Game/Maps/L_PlayableSlice -cook -stage -pak -archive` `BUILD SUCCESSFUL` / `ExitCode=0`（`Saved/lead_cook_stage_story54.log`、`Saved/LeadStory54Archive`）；GPU 裸 exe S1 与 `-DayTenDebugLethal` S8 均 `EXIT=0`、0 Fatal/Error/assertion（`Saved/lead_story54_s1_gpu.log`、`lead_story54_s8_gpu.log`），S8 日志实证 `atomic commit -> MetaSlot_B.json (writeSeq=1)`、`terminal barrier satisfied`、`S8 ENDING resolved=E12 tier=3 barrier=OK error=NONE`、`CODEX 1/15 E12`，并由 `Saved/LeadStory54Archive/Windows/DayTen/Saved/DayTen/` 下物理 `MetaSlot_B.json`（`endingsSeen:["E12"]`，`crc32:730102591`）与 `RunSlot_R20270101105757_000001.json`（完整 `death` 三元组）确认落盘。详见 `docs/engine-reference/ue5/supply-and-endings-persistence.md`（文中 `Saved/...` 相对工作区根）。

### 5.6 成就解锁写回 + 战斗敌人等级上下文（2027-01-01，主理人独立复验 PASS）

新增纯逻辑 `Core/Achievements/DTAchievementsLogic.h/.cpp`：6 类×6 = 36 成就，提示策略 `EAchievementHintPolicy { Explicit, Vague, Hidden }` 分布 22/9/5（≈61%/25%/14%），`EvaluateAchievements` / `ApplyRunStatsToCounters` / `FormatPanelLine` / `BuildAsciiPanelLine`；结局收集者 `ACH_E04` 消费 15 结局；纯 meta 展示，零数值奖励/零 Buff/零 IF。改 `DTMetaPersistenceLogic.cpp`：`EncodeRunBody`/`DecodeRun` 增可选 `sourceEnemyLevel`（旧档缺省 -1），`CommitRunEnd` 落盘前统一评估成就写入同一 MetaSlot，`UnlockEnding` 事件驱动同步 E 类成就；A/B 轮换、CRC32、写屏障、高位 schema 只读封锁不变。改 `FDeathContext`（非 IF）增 `int32 SourceEnemyLevel = -1`，`ResolveLethal(..., int32 InEnemyLevelHint = -1)` 捕获写入，`HandleRunFailed()` 用 `Death.SourceEnemyLevel` 替代硬编码 `-1`；扩展 `-DayTenDebugLethalCause=` / `-DayTenDebugLethalLevel=` 诊断入口。新增动态 UMG `UDTAchievementsWidget`（`ACHIEVEMENTS n/36`、六类分组、提示策略、ASCII 回退行、零 HEX），S1 HUD 加 `[C] ACHIEVEMENTS`，`DayTenGameMode` C 切换 / C·ESC 关闭。

主理人独立复验证据：原生 `Build.bat DayTenEditor Win64 Development` → `Target is up to date`（`EXIT=0`，`Saved/lead_story55_build.log`）；合规门 6/6 + 全仓 PASS、旋钮同源 3/3 + 全仓 PASS；`UnrealEditor-Cmd.exe -NullRHI` Automation 29/29 `Result={成功}`、`GIsCriticalError=0`、`EXIT=0`（`Saved/lead_story55_automation.log`）；`RunUAT BuildCookRun -map=/Game/Maps/L_PlayableSlice -cook -stage -pak -archive` `BUILD SUCCESSFUL` / `ExitCode=0`（`Saved/lead_cook_stage_story55.log`、`Saved/LeadStory55Archive`）；GPU 裸 exe 三场景均 `EXIT=0`、0 Fatal/Error/assertion：`Saved/lead_story55_s1_gpu.log`（`achievements=0/36`、`[C] ACHIEVEMENTS`）、`lead_story55_s8_e06_gpu.log`（`level=5`、`achievements unlocked=2 total=2/36` ACH_D01/ACH_E01、`MetaSlot_B.json writeSeq=1`、`ending=E06 barrier=OK`）、`lead_story55_s8_e05_gpu.log`（跨局继承 `totalRuns=1 achievements=2/36`、`level=0`、`MetaSlot_A.json writeSeq=2`、`ending=E05`、`CODEX 2/15 E05 E06`）。物理存档 `Saved/LeadStory55Archive/Windows/DayTen/Saved/DayTen/MetaSlot_A.json`（`totalRuns=2`、`endingsSeen:["E06","E05"]`、`achievements:[ACH_D01,ACH_E01]`）与 `RunSlot_R20270101112421_000001.json`（`death.sourceEnemyLevel:5`）确认。详见 `docs/engine-reference/ue5/achievements-and-enemy-level-context.md`。

**UE 5.5 API 实测注意**：`FGameplayTag(FName)` 构造函数为 protected（C2248），须用 `FGameplayTag::RequestGameplayTag(...)`；`TArray` 无 `GetCapacity()`（C2039），元素容量接口为 `Max()`；`FEntityId`（`FNDContractsTypes.h:15`）无 `IsValid()`，判空用 `== FEntityId()`；`FEntityId`/纯 C++ 枚举不可作 `UPROPERTY`；`TMap` 不支持以递归未完成值类型作值类型（Story 5.4 JSON 值树改为 `TArray<TPair<FString, FValue>>`）；`FString::Printf %s` 须传 `*FString`；UE_LOG 中 `FName` 须 `.ToString()`；`FString::Replace` 第二参须 `const TCHAR*`；修改 UObject 头文件新增成员后须重编 unity `Module.DayTen.cpp`，否则 UHT `FClassReloadVersionInfo` sizeof 不匹配触发启动期 `EXCEPTION_ACCESS_VIOLATION`。

## 6. 已知兼容性问题

| 问题 | 影响 | 处置 |
|---|---|---|
| `VS2022 compiler is not a preferred version` | 无 | 提示级警告，编译器实际工作正常 |
| DayTenEditor 构建缺 NETFXSDK（2026-12-16 14:18 实测） | **阻塞 Editor target 的 makefile 阶段**（8.71s 退出，未进入编译）；不影响已通过的 DayTen Game target | 本机无 `Windows Kits\NETFXSDK` 目录、注册表 `HKLM\...\Microsoft SDKs\NETFXSDK` 无项、Reference Assemblies 仅 v3.0/v3.5。根因：`SwarmInterface.Build.cs:29` 要求 `Target.WindowsPlatform.NetFxSdkDir` 非空。UBT `MicrosoftPlatformSDK.TryGetNetFxSdkInstallDir` 按 4.6.2/4.6.1/4.6 顺序查 AutoSDK 或注册表 `KitsInstallationFolder`。修复：安装 .NET Framework 4.6.2 SDK（含 `Include/um/mscoree.h`），装后重跑 |
| MassEntity/StateTree 群集集成 | 未验证 | Spike-1 实测，失败按 ADR-003 回退 |
| Nanite 骨骼网格 | 未验证 | Spike-3 实测 |
| 软件 Lumen 回退画质 | 未验证 | Spike-5 实测 |
| AI 工具沙箱 dotnet 派生限制 | 仅影响 AI 沙箱内构建，不影响本机原生终端与日常开发 | 构建类命令在本机原生终端执行 |
| Editor Python 生成携带 `UStaticMeshComponent` 的 Actor 崩溃（2027-01-01 实测，P5-DIAG-DIVZERO 已定位） | 仅影响编辑器经 ActorFactory 的建图路径（`EXCEPTION_INT_DIVIDE_BY_ZERO`）；与用户配置和 Cube 资产无关；运行时 C++/PIE/staged 独立运行均正常 | 根因是引擎 `SceneViewport.cpp:1823` `FSceneViewport::EnqueueBeginRenderFrame` 对 `BufferedSlateHandles.Num()==0` 未做零守护（反汇编 `UnrealEditor-Engine.dll+0x22C6B58` `idiv` 实证）。采用安全绕行：`tools/ue/create_playable_slice_map.py` 经 `SubobjectDataSubsystem.add_new_subobject` 持久化地面 + 6 个据点网格，`L_PlayableSlice.umap` 现含完整几何；详见 `docs/engine-reference/ue5/editor-python-mesh-crash-diagnosis.md` |

## 7. 回退路径

若后续 5.5 出现阻塞性兼容问题，按 ADR-006 §5 回退 **5.4**（不回退 5.3），须**新开 ADR**，同步更新 `.uproject` 的 `EngineAssociation`、两个 `Target.cs` 的 `IncludeOrderVersion`、本文与安装指南文件名。当前无回退触发条件。

## 8. 门槛结论

**First Build PASS。** Phase 5 硬门槛（"未通过则 Sprint 01 不开工"）已解除，准予放行 **Sprint 01（P5-T1 / Slice A 编码，34 点）**。
