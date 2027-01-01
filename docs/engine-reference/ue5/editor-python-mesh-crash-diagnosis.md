# Editor Python 网格 Actor 崩溃根因诊断（UE 5.5.4 CL 40574608）

任务：P5-DIAG-DIVZERO；无损排查，未删除/重置任何用户配置，未改已入库资产以外的设计契约。

## 1. 根因结论（已实证）

崩溃**不是**用户配置问题、**不是** `/Engine/BasicShapes/Cube` 资产损坏、**也不在** `UStaticMeshComponent` 或 ActorFactory 通用路径；根因是 UE 5.5.4 引擎源码中的一个**未守护的取模除零**：

`Engine/Source/Runtime/Engine/Private/Slate/SceneViewport.cpp:1822-1823`（`FSceneViewport::EnqueueBeginRenderFrame`）：
```cpp
CurrentBufferedTargetIndex = NextBufferedTargetIndex;
NextBufferedTargetIndex = (CurrentBufferedTargetIndex + 1) % BufferedSlateHandles.Num();
```
当编辑器命令行的 Slate 视口尚未建立 `BufferedSlateHandles`（`Num()==0`）时，该行触发 `EXCEPTION_INT_DIVIDE_BY_ZERO`。

反汇编实证（`UnrealEditor-Engine.dll` 首选基址 `0x180000000`，崩溃 PC `0x1822C6B58`，最近导出 `?EnqueueBeginRenderFrame@FSceneViewport@@UEAAX_N@Z` @ RVA `0x22C6A00`）：
```asm
1822C6B49: mov  eax, dword ptr [rsi+314h]      ; NextBufferedTargetIndex
1822C6B4F: mov  dword ptr [rsi+310h], eax      ; CurrentBufferedTargetIndex
1822C6B55: inc  eax
1822C6B57: cdq
1822C6B58: idiv eax, dword ptr [rsi+2D8h]      ; BufferedSlateHandles.Num() == 0 -> DIV/0
1822C6B5E: mov  dword ptr [rsi+314h], edx
```
`rsi+0x2D8` 对应 `BufferedSlateHandles.Num()`，与源码 `(CurrentBufferedTargetIndex + 1) % BufferedSlateHandles.Num()` 一一对应。调用链 `PythonScriptPlugin → CoreUObject → EditorScriptingUtilities → UnrealEd(ActorFactory/Spawn) → Engine(FSceneViewport::EnqueueBeginRenderFrame)` 解释了为何崩溃看似发生在生成网格 Actor 时：带 `UStaticMeshComponent` 的 Actor 注册会触发视口重绘入队，从而进入该未守护的引擎函数；空 `AActor`、PlayerStart、灯光不触发该分支。

社区「reset all local user and editor settings」建议仅对某些视口状态污染有效，本机对照实验直接排除了用户配置因素，因此**不应对本机配置做任何重置/删除**。

## 2. 对照实验表

复现工具：`tools/ue/diag_spawn_mesh.py`（仅写临时地图 `/Game/Maps/L_DiagMeshRepro`，不触碰正式地图；支持 `mesh / assetcheck / subobject / native / verify` 模式与 `DAYTEN_DIAG_MAP` 覆盖）。

| # | 实验 | 命令/关键条件 | 结果 | 日志证据 |
|---|---|---|---|---|
| 1 | Cube 资产完整性 | `DAYTEN_DIAG_MODE=assetcheck`，正常本地配置 | PASS：`StaticMesh`，bounds extent `50,50,50`，1 section | `Saved/diag_assetcheck.log:1229-1233` |
| 2 | 基线复现 | `DAYTEN_DIAG_MODE=mesh`，正常本地配置，NullRHI | CRASH（EXIT=3），停在 `SPAWN AStaticMeshActor` 之后 | `Saved/diag_mesh_baseline.log:1243-1250` |
| 3 | 隔离用户配置 | 同上 + 临时 `LOCALAPPDATA`/`APPDATA` + `-UserDir=Saved/DiagUserDir` | **仍 CRASH（EXIT=3）** → 排除用户配置 | `Saved/diag_mesh_isolated.log:1242-1248` |
| 4 | 绕行② Subobject | `DAYTEN_DIAG_MODE=subobject`：空 `AActor` + `SubobjectDataSubsystem.add_new_subobject(StaticMeshComponent)` + 赋 Cube + 保存 | **PASS（EXIT=0）**，重载 `verify` 确认 `Actor2` 持久化 `mesh=/Engine/BasicShapes/Cube.Cube` | `Saved/diag_subobject.log:1249-1261`；`Saved/diag_verify.log:1243-1245` |
| 5 | 正式建图升级 | 用上述 Subobject 路径重写 `tools/ue/create_playable_slice_map.py`，连续执行两次 | 两次均 **EXIT=0**，幂等，7 个网格 Actor（`DT_Ground` + `SITE_00..05`）全部落盘并带标签 | `Saved/create_playable_map_persisted.log:1246-1298`；`Saved/create_playable_map_idempotent.log` |
| 6 | 持久化内容核验 | `DAYTEN_DIAG_MODE=verify` + `DAYTEN_DIAG_MAP=/Game/Maps/L_PlayableSlice` | PASS：10 个 Actor（1 Cube 地面带 `DayTenSliceGround`、6 Cube 据点带 `DayTenSliceSite`、PlayerStart、方向光、天空光） | `Saved/diag_verify_playable.log:1243-1254` |
| 7 | 全链路回归 | BuildCookRun + Editor Build + Automation + GPU 裸 exe | 全绿（见 §3） | 见 §3 |

## 3. 处置方案（采用 b：安全绕行，持久化网格）

- `tools/ue/create_playable_slice_map.py` 升级：不再经 ActorFactory 生成 `AStaticMeshActor` / `ADayTenSiteBlock`，而是先生成空 `AActor`，再用 `SubobjectDataSubsystem.add_new_subobject` 添加 `StaticMeshComponent` 并赋 `/Engine/BasicShapes/Cube.Cube`；地面 `DT_Ground`（scale 80/80/1，tag `DayTenSliceGround`）与 `SITE_00..SITE_05`（scale 3/3/3，tag `DayTenSliceSite`）全部持久化在 `L_PlayableSlice.umap`。脚本保持幂等（按托管标签清理后重建）。
- `ADayTenGameMode::BeginPlay` 改为先按 `DayTenSliceGround` 标签检测地图内持久化几何：存在则直接使用（日志 `Playable slice geometry loaded from map`），不存在才走原 `ADayTenSiteBlock` 运行时兜底，避免重复生成。
- 地图语义与之前完全一致：1 地面 + 6 虚构据点占位体 + PlayerStart + 默认方向光/天空光；零新增 HEX/真实地名。

升级后实机验证：
- `RunUAT BuildCookRun ... -map=/Game/Maps/L_PlayableSlice`：`BUILD SUCCESSFUL`，`COOK_STAGE_EXIT=0`（`Saved/cook_stage_persisted.log`）；UFS 含 `GlobalShaderCache-PCD3D_SM5.bin`、`AssetRegistry.bin`、`WorldGridMaterial`、`L_PlayableSlice.umap/.uexp`。
- `Build.bat DayTenEditor Win64 Development`：`BUILD_EDITOR_EXIT=0`（`Saved/build_persisted.log`）。
- `Automation RunTests DayTen`：21/21 成功，0 Error，`GIsCriticalError=0`，`EXIT CODE: 0`（`Saved/automation_persisted.log:1406-1407`）。
- GPU 裸 exe（`DayTen.exe -unattended -log -ExecCmds=Quit`，D3D12 SM5 / RTX 3060）：`BARE_EXE_GPU_EXIT=0`，`Saved/bare_playable_persisted.log:852-949` 确认 `L_PlayableSlice`、`DayTenGameMode`、`DayTenPawn`、`Playable slice geometry loaded from map`、`S1 HUD`、IF 快照与干净 `LogExit`；Fatal/Error/assertion 全 0 命中。
- 四脚本：`compliance_gate.sh --self-test` 6/6 + 全仓 PASS；`knob_single_source_check.sh --self-test` 3/3 + 全仓 `KNOB SOURCE CHECK: PASS`。

## 4. 残留限制与后续建议

1. 本次绕行仅覆盖项目建图脚本；若将来直接在编辑器 UI 中拖入 `AStaticMeshActor` 或触发同款空 `BufferedSlateHandles` 视口渲染，仍可能命中相同的引擎缺陷。
2. 根治需引擎侧在 `SceneViewport.cpp:1823` 对 `BufferedSlateHandles.Num()` 加零守护（如 `const int32 Num = BufferedSlateHandles.Num(); NextBufferedTargetIndex = Num > 0 ? (CurrentBufferedTargetIndex + 1) % Num : 0;`）；安装版 UE 5.5.4 无引擎源码补丁权限，故保留本绕行。
3. 临时诊断地图 `L_DiagMeshRepro.umap` 与临时 `UserDir` 已清理；`tools/ue/diag_spawn_mesh.py` 保留为可重复复现工具。用户配置（`%LOCALAPPDATA%\UnrealEngine\5.5\Saved\Config\WindowsEditor\` 与项目 `Saved/Config`）全程零修改。
