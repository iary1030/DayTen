# content-cook-minimal.md · 最小 Content + Cook/Stage 启动闭环实证

| 项 | 内容 |
|---|---|
| 性质 | 实机验证记录（UE 5.5.4，Win64 Development，NullRHI） |
| 基线 | `main @ 9d1c778`，Automation 20/20 PASS |
| 目标 | 修复裸 `DayTen.exe` 在引擎资产加载栈崩溃（`Global shader library is missing` / `WorldGridMaterial`），建立可重复的最小可启动闭环 |
| 范围 | 不铺开美术资产、不改设计数值、不改 IF-1~IF-6、不 commit/push |

## 1. 新增资产与配置

| 文件 | 说明 |
|---|---|
| `game/DayTen/Source/DayTen/DayTenGameMode.h/.cpp` | `ADayTenGameMode : AGameModeBase`，构造仅设 `DefaultPawnClass = ASpectatorPawn::StaticClass()`；不挂 UI/HUD，不改子系统初始化 |
| `game/DayTen/Config/DefaultEngine.ini` | 保留既有 `AndroidFileServerEditor` 段，追加 `[/Script/EngineSettings.GameMapsSettings]`：`EditorStartupMap`、`GameDefaultMap` = `/Game/Maps/L_DayTen_Minimal.L_DayTen_Minimal`，`GlobalDefaultGameMode` = `/Script/DayTen.DayTenGameMode` |
| `game/DayTen/DayTen.uproject` | 启用引擎内置 `PythonScriptPlugin`（用于幂等建图），其余 5 插件不变 |
| `game/DayTen/Content/Maps/L_DayTen_Minimal.umap` | 最小空地图（8,688 B），属项目资产；`.gitignore` 追加 `!game/DayTen/Content/Maps/L_DayTen_Minimal.umap` 例外以解除 `*.umap` 全局忽略 |
| `tools/ue/create_minimal_map.py` | 幂等建图脚本：资产存在则 `load_level`，否则 `new_level`，末尾 `save_current_level` 并校验资产存在 |

## 2. 实机命令与结果

```powershell
# 1) Editor 构建（含新 GameMode 与 PythonScriptPlugin）
Build.bat DayTenEditor Win64 Development -Project="...\game\DayTen\DayTen.uproject" -WaitMutex -NoHotReloadFromIDE
# 39/39 action，BUILD_EXIT=0；日志 Saved/build_content_min.log

# 2) 幂等建图（两次运行均 EXIT=0）
UnrealEditor-Cmd.exe "...\DayTen.uproject" "-ExecutePythonScript=.../tools/ue/create_minimal_map.py" -unattended -nop4 -NullRHI -log "-abslog=...\Saved\create_minimal_map.log"
# 首轮 Saved/create_minimal_map.log:1220 / :1237 -> creating / SAVED /Game/Maps/L_DayTen_Minimal
# 复跑 Saved/create_minimal_map_idempotent.log:1227 / :1247 -> existing map detected, loading / SAVED

# 3) Cook + Stage + Pak + Archive
RunUAT.bat BuildCookRun -project="...\DayTen.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -nocompileeditor -cook -stage -pak -archive "-archivedirectory=...\Saved\ArchivedMinimal" "-map=/Game/Maps/L_DayTen_Minimal" -unattended -utf8output
# 12m16s，BUILD SUCCESSFUL，AutomationTool ExitCode=0；日志 Saved/cook_stage.log
# Cook: Success - 0 error(s), 0 warning(s)；446 包，987+ 着色器编译，Global-PCD3D_SM5 359 组着色器
# Stage: DayTen-Windows.pak（1620 条，9.92 MB）+ global.utoc/ucas + DayTen-Windows.utoc/ucas
```

Cook/UFS 清单（`C:\Users\Administrator\AppData\Roaming\Unreal Engine\AutomationTool\Logs\E+Epic+Games+UE_5.5\FinalCopyWin64_UFSFiles.txt`）确认包含：

- `Engine/GlobalShaderCache-PCD3D_SM5.bin`
- `DayTen/AssetRegistry.bin`
- `Engine/Content/EngineMaterials/WorldGridMaterial.uasset` / `.uexp`
- `DayTen/Content/Maps/L_DayTen_Minimal.umap` / `.uexp`

产物位于 `game/DayTen/Saved/StagedBuilds/Windows/` 与 `Saved/ArchivedMinimal/`（均在 `Saved/` 下，不入库）。

## 3. 裸 exe 启动证据

```powershell
# 工作目录 game/DayTen/Saved/StagedBuilds/Windows
.\DayTen.exe -NullRHI -unattended -log -abslog="...\Saved\bare_exe_startup.log" "-ExecCmds=Quit"
```

日志 `Saved/bare_exe_startup.log`（807 行）：

| 行号 | 关键内容 |
|---:|---|
| 754 / 756 | `UEngine::Browse Started Browse: "/Game/Maps/L_DayTen_Minimal?Name=Player"` / `LogLoad: LoadMap` |
| 764 | `LogLoad: Game class is 'DayTenGameMode'` |
| 765 / 768 / 769 | `Bringing World /Game/Maps/L_DayTen_Minimal.L_DayTen_Minimal up for play` / `Took 0.010596 seconds` / `Load map complete` |
| 771 / 772 | `Engine is initialized. Leaving FEngineLoop::Init()` / `(Engine Initialization) Total time: 1.70 seconds` |
| 781–806 | `BeginTearingDown` → `LogExit: Preparing to exit.` → `Game engine shut down` → `Object subsystem successfully closed.` → `Exiting.` |

判据核验：`Global shader library is missing`、`Seeked past end of file`、`WorldGridMaterial` 断言、`Fatal`/`Error:` 在日志中均为 **0 命中**；`game/DayTen/Saved/Crashes/` 无新增崩溃目录（最新仍为 12/19 旧记录）。

**退出码说明（如实留痕 + 独立复验收口）**：UE 引擎日志显示干净 `LogExit: Exiting.`，但 AI 工具 PowerShell/Bash 包装层在采集被包装的 Windows GUI 子进程退出码时分别返回 `-1073741819` / `139`，并提示“退出码未采集到（终止事件丢失）”。这属于工具进程树监控对 staged bootstrap 的采集问题，非引擎崩溃。**主理人已独立复跑排除该疑点**：直接在 PowerShell 调用 staged `DayTen.exe -NullRHI -unattended -log "-abslog=C:\...\game\DayTen\Saved\Logs\lead_bare_exe_startup.log" "-ExecCmds=Quit"`，取得 **`BARE_EXE_EXIT=0`**；证据日志 `game/DayTen/Saved/Logs/lead_bare_exe_startup.log` 第 756 行 `LoadMap: /Game/Maps/L_DayTen_Minimal?Name=Player`、764 行 `Game class is 'DayTenGameMode'`、769 行 `Load map complete`、771 行 `Engine is initialized`、795–806 行干净 `LogExit: Preparing to exit.` → `Exiting.`，且 `Fatal|Error:|Global shader library is missing|Seeked past end of file|Assertion failed` 全 **0 命中**。结论：**裸 exe 启动闭环退出码已确认干净，无需用户额外复核。**

## 4. 回归核验

| 检查 | 结果 |
|---|---|
| `compliance_gate.sh --self-test` | `SELFTEST: 6 passed, 0 failed` |
| `compliance_gate.sh` | `COMPLIANCE GATE: PASS` |
| `knob_single_source_check.sh --self-test` | `KNOB SOURCE SELF-TEST: 3 passed, 0 failed` |
| `knob_single_source_check.sh` | `KNOB SOURCE CHECK: PASS` |
| `Build.bat DayTenEditor Win64 Development` | 39/39 PASS，`BUILD_EXIT=0` |
| `UnrealEditor-Cmd.exe ... -ExecCmds="Automation RunTests DayTen; Quit"` | 20/20 `Result={成功}`，0 Error，`GIsCriticalError=0`，`EXIT CODE: 0`（`Saved/automation_regression.log:1399-1400`） |
| 裸 exe 独立复跑（主理人 PowerShell） | **`BARE_EXE_EXIT=0`**，日志 `game/DayTen/Saved/Logs/lead_bare_exe_startup.log`（:756/:764/:769/:771/:795–806，错误关键字 0 命中） |

## 5. 残留限制

- 本次仅为**最小启动闭环**：`-NullRHI` 无 GPU 渲染与光照验证，地图为空（无 PlayerStart，`LogGameMode: FindPlayerStart: PATHS NOT DEFINED` 属空地图预期提示），无任何美术内容、UI/HUD 或玩法关卡布局。
- 启用 `PythonScriptPlugin` 仅为编辑器侧建图便利；其 `PythonScriptPlugin` 模块为 `UncookedOnly`，不影响裸 exe 运行（已由启动实证确认）。
- Cook 首轮约 10.5 分钟（567+ 着色器全量编译）；后续增量 Cook 会显著加快。
