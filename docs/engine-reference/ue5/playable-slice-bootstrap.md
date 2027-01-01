# UE 5.5.4 首个可玩 Slice + S1 HUD 启动验证记录

工作区：`C:/Users/Administrator/WorkBuddy/2026-12-10-13-12-47`
工程：`game/DayTen/DayTen.uproject`；UE：`E:\Epic Games\UE_5.5`
基线：最小启动闭环（`L_DayTen_Minimal`）之后；本轮不提交、不改设计数值与 IF-1~IF-6 契约。

## 1. 新增/修改资产与代码

| 文件 | 作用 |
| --- | --- |
| `game/DayTen/Source/DayTen/DayTenPawn.h/.cpp` | `ADayTenPawn`：胶囊碰撞 + 相机；WASD/方向键移动、鼠标视角；`BeginPlay` 打印准备日志 |
| `game/DayTen/Source/DayTen/DayTenSiteBlock.h/.cpp` | `ADayTenSiteBlock`：构造函数预挂引擎 `/Engine/BasicShapes/Cube`，无自定义材质/HEX、无游戏状态 |
| `game/DayTen/Source/DayTen/DayTenGameMode.h/.cpp` | 设 `DefaultPawnClass=ADayTenPawn`、`PlayerControllerClass=APlayerController`；`BeginPlay` 优先加载地图持久化的地面 + `SITE_00..SITE_05`（按 `DayTenSliceGround` 标签检测，缺失时运行时兜底）并 `CreateWidget<UDTMainHudWidget>` + `AddToViewport()` |
| `game/DayTen/Source/DayTen/UI/DTMainHudWidget.h/.cpp` | `NativeConstruct` 动态构建 `UCanvasPanel` + 6 个 `UTextBlock`（四角 T1、顶部 T3 预警、底部 T2 单一目标）；订阅 IF-1/IF-2/IF-3 委托，订阅时从实时快照刷新；全 ASCII 英文标签 + 形状条，零 HEX、不靠颜色单独编码 |
| `game/DayTen/Source/DayTen/Tests/playable_bootstrap.spec.cpp` | 新增冒烟测试 `DayTen.Playable.BootstrapSmoke` |
| `game/DayTen/Source/DayTen/DayTen.Build.cs` | 增加 `InputCore` 依赖（EKeys 轮询） |
| `game/DayTen/Config/DefaultEngine.ini` | `EditorStartupMap` / `GameDefaultMap` 切到 `/Game/Maps/L_PlayableSlice.L_PlayableSlice`，保留 `GlobalDefaultGameMode=/Script/DayTen.DayTenGameMode` |
| `game/DayTen/Content/Maps/L_PlayableSlice.umap` | 可玩地图资产：持久化地面 + `SITE_00..SITE_05` Cube 网格、PlayerStart、方向光、天空光（`.gitignore` 精确例外；P5-DIAG-DIVZERO 后由运行时生成升级为持久化网格） |
| `tools/ue/create_playable_slice_map.py` | 幂等建图脚本：经 `SubobjectDataSubsystem.add_new_subobject` 持久化网格，规避引擎 `FSceneViewport` 除零缺陷 |
| `.gitignore` | 追加 `!game/DayTen/Content/Maps/L_PlayableSlice.umap` |

### WorldSubsystem 核查结论
逐项检查 `FNDClock`/`FNDContracts`/`FNDDataConfig` 与全部 CORE-* 子系统：均无 `ShouldCreateSubsystem`/`DoesSupportWorldType` 覆写，继承 `UWorldSubsystem` 默认实现（支持 `Game`/`Editor`/`PIE`，见引擎 `WorldSubsystem.cpp:40-43`）；`InitializeDependency` 声明了完整依赖顺序。裸 exe 日志证实真实 Game World 下时钟、IF-1/IF-2/IF-3 发布与 HUD 委托刷新链路正常，无需改动子系统代码。

## 2. 实机命令与结果

```powershell
# 1) 幂等建图（两次执行均 EXIT=0）
& "E:\Epic Games\UE_5.5\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
  "C:\...\game\DayTen\DayTen.uproject" `
  "-ExecutePythonScript=C:/.../tools/ue/create_playable_slice_map.py" `
  -unattended -nop4 -NullRHI -log "-abslog=...\Saved\create_playable_map.log"

# 2) Build + Cook + Stage + Pak + Archive（GPU/D3D12 可用，无需 -NullRHI）
& "E:\Epic Games\UE_5.5\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun `
  "-project=C:\...\game\DayTen\DayTen.uproject" -noP4 -platform=Win64 `
  -clientconfig=Development -build -nocompileeditor -cook -stage -pak -archive `
  "-archivedirectory=C:\...\Saved\ArchivedPlayable" `
  "-map=/Game/Maps/L_PlayableSlice" -unattended -nop4 -utf8output
# 结果：BUILD SUCCESSFUL / AutomationTool ExitCode=0 / COOK_STAGE_EXIT=0

# 3) Editor 目标编译
&B "E:\Epic Games\UE_5.5\Engine\Build\BatchFiles\Build.bat" DayTenEditor Win64 Development ...
# 结果：6 action, BUILD_EDITOR_EXIT=0

# 4) 裸 DayTen.exe 启动（staged 根目录，GPU 模式）
cd game\DayTen\Saved\StagedBuilds\Windows
timeout 120 ./DayTen.exe -unattended -log "-abslog=...\Saved\bare_playable_gpu.log" "-ExecCmds=Quit"
# 结果：BARE_EXE_GPU_EXIT=0
```

UFS 清单（`FinalCopyWin64_UFSFiles.txt`）包含 `GlobalShaderCache-PCD3D_SM5.bin`、`AssetRegistry.bin`、`WorldGridMaterial.uasset/.uexp`、`L_PlayableSlice.umap/.uexp`。

## 3. 裸 exe 启动证据

日志：`Saved/bare_playable_gpu.log`（950 行，GPU：D3D12 SM5 / NVIDIA GeForce RTX 3060，第 635–703 行）。

| 行号 | 关键内容 |
| --- | --- |
| 852 | `LoadMap: /Game/Maps/L_PlayableSlice?Name=Player` |
| 861 | `Game class is 'DayTenGameMode'` |
| 865 | `DayTenPawn ready (WASD/arrows move, mouse look)` |
| 866 | `Playable slice geometry ready: 1 ground + 6 sites (SITE_00..SITE_05)` |
| 867 | `S1 HUD constructed: S1 READY ... \| DAY 0 PHASE 0.00 NIGHT <X> \| [=] STOCKPILE[0] REM 1.0 \| CITY REBUILD 0% SITES 0 STRUCT(IF-3) 100 CAP 6` |
| 868 | `S1 HUD added to viewport (IF: ... \| HORDE IN 35D PHASE CALM #0 AZ 0 INT WEAK)` |
| 870 | `Load map complete /Game/Maps/L_PlayableSlice` |
| 896 | `Engine is initialized. Leaving FEngineLoop::Init()` |
| 934–949 | `LogExit: Preparing to exit.` → `LogExit: Exiting.` |

`Fatal|Error:|Global shader library is missing|Seeked past end of file|Assertion failed` 全 0 命中；无新增 Crash。S1 HUD 全部数值来自真实 IF-1/IF-2/IF-3 快照（IF-2 第 0 日 STOCKPILE，IF-3 6 据点 / 100 结构 / 天花板 6，IF-1 距第 35 日首潮 35 天），非硬编码。

## 4. 回归核验

- `Build.bat DayTenEditor Win64 Development`：`BUILD_EDITOR_EXIT=0`
- Automation `RunTests DayTen`：21/21 `Result={成功}`，0 Error，`GIsCriticalError=0`，`EXIT CODE: 0`（`Saved/automation_playable.log:1405-1406`）；新增 `DayTen.Playable.BootstrapSmoke` 通过（第 1398–1400 行）
- `compliance_gate.sh --self-test` 6/6 + 全仓 PASS
- `knob_single_source_check.sh --self-test` 3/3 + 全仓 `KNOB SOURCE CHECK: PASS`

## 5. 残留限制与工程备注

1. **编辑器端网格 Actor 生成崩溃（P5-DIAG-DIVZERO 已定位并绕行）**：崩溃根因是引擎 `SceneViewport.cpp:1823` `FSceneViewport::EnqueueBeginRenderFrame` 对 `BufferedSlateHandles.Num()==0` 未做零守护，与用户配置和 Cube 资产无关。`tools/ue/create_playable_slice_map.py` 已升级为经 `SubobjectDataSubsystem.add_new_subobject` 持久化地面 + 6 个据点网格（带 `DayTenSliceGround`/`DayTenSliceSite` 标签），`ADayTenGameMode::BeginPlay` 检测到持久化几何时不再运行时重复生成；BuildCookRun / Automation 21/21 / GPU 裸 exe 全绿。详见 `docs/engine-reference/ue5/editor-python-mesh-crash-diagnosis.md`。
2. **输入与 HUD**：移动与视角通过 `APlayerController` 键鼠轮询实现，未引入 EnhancedInput 资产；HUD 为 ASCII 英文 + 形状条，中文字形与正式 UI 资产留后续中文字体批次；S2 面板第 35 日前不创建。
3. **合规**：全部据点名为虚构 `SITE_00..SITE_05`，零新增 HEX、零真实地名/坐标/外部地图源。
