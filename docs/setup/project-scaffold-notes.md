# 工程骨架说明 · DayTen（UE 5.5）

| 项 | 内容 |
|---|---|
| 文档类型 | Phase 5 前置 · 工程骨架配套说明（P5-T0） |
| 版本 | v1.0（版本口径纠偏：5.4 → 5.5） |
| 依据 | `ADR-006-ue5-version-lock.md`（版本由用户拍板为 5.5；5.4 仅作回退选项）；`00-master-architecture.md` §3/§4；`ue55-installation-guide.md` |
| 工程根 | `game/DayTen/` |
| 纪律 | 本轮只建**可编译骨架**，**不写任何玩法逻辑**；不新增 IF 编号（止于 IF-6）；不指定 HEX；不提交 |

---

## 1. 工程目录结构（已落地）

```
game/DayTen/
├── DayTen.uproject                       # UE 5.5 工程描述，EngineAssociation = "5.5"
└── Source/
    ├── DayTen.Target.cs                  # Game target（IncludeOrderVersion.Unreal5_5）
    ├── DayTenEditor.Target.cs            # Editor target（IncludeOrderVersion.Unreal5_5）
    └── DayTen/                           # 唯一物理模块 DayTen
        ├── DayTen.Build.cs               # 模块依赖
        ├── DayTen.h / DayTen.cpp         # IMPLEMENT_PRIMARY_GAME_MODULE
        ├── FND/
        │   ├── Clock/FNDClockSubsystem.h/.cpp
        │   ├── Contracts/FNDContractsSubsystem.h/.cpp
        │   └── DataConfig/FNDDataConfigSubsystem.h/.cpp
        └── Core/
            ├── AbilityNuclei/DTAbilityNucleiSubsystem.h/.cpp
            ├── Growth/DTGrowthSubsystem.h/.cpp
            ├── Social/DTNPCSocialSubsystem.h/.cpp
            ├── Space/DTSpaceSubsystem.h/.cpp
            ├── Disaster/DTDisasterSubsystem.h/.cpp
            ├── Horde/DTHordeSubsystem.h/.cpp
            ├── City/DTCitySubsystem.h/.cpp
            └── Endgame/DTEndgameSubsystem.h/.cpp
```

**已落地文件计数**：1 个 `.uproject` + 2 个 `Target.cs` + 1 个 `Build.cs` + 1 对主模块文件（2 个）+ **11 对（22 个）子系统空壳** = **28 个工程文件**；配套文档 3 份（ADR-006、安装指南、本说明）。

---

## 2. 逻辑模块职责（架构 §3 的一句话映射）

| 逻辑模块 ID | 空壳类名 | 一句话职责 | 权威依据 |
|---|---|---|---|
| FND-Clock | `UFNDClockSubsystem` | 唯一游戏时间源，固定步 `GameTick` 与 `OnDayBoundary` | ADR-001 |
| FND-Contracts | `UFNDContractsSubsystem` | IF-1~IF-6 的 DTO / 快照访问器 / 变更委托；IF-6 不声明 `SpaceLevel` | ADR-002 |
| FND-DataConfig | `UFNDDataConfigSubsystem` | 集中旋钮与阈值的**访问器外壳**（最终载体为 `UPrimaryDataAsset`） | ADR-005 |
| CORE-AbilityNuclei | `UDTAbilityNucleiSubsystem` | IF-6 唯一所有者；晶核 L(N) 分栏、固定 100+1 成本、抢夺单事务 | ADR-002 / D47 |
| CORE-Growth | `UDTGrowthSubsystem` | 吞噬成长与觉醒；向 IF-6 推送敌方状态 | ADR-001 / ADR-005 |
| CORE-Social | `UDTNPCSocialSubsystem` | IF-5 唯一产出方；分层更新、错峰决策、背叛因果 | ADR-003 |
| CORE-Space | `UDTSpaceSubsystem` | IF-4 唯一产出方；`space.level` 供 IF-6 复用 | ADR-002 |
| CORE-Disaster | `UDTDisasterSubsystem` | IF-2 唯一产出方；34 日三灾状态机 | 06 GDD |
| CORE-Horde | `UDTHordeSubsystem` | IF-1 唯一产出方；第 35 日起每 10 日尸潮，与 IF-5 独立 | 05 GDD |
| CORE-City | `UDTCitySubsystem` | IF-3 唯一产出方；据点 S0–S3 状态跃迁 | ADR-004 |
| CORE-Endgame | `UDTEndgameSubsystem` | 不产出 IF；只读消费 IF-3/1/4/5/6 与 `clock.t` | 08 GDD |

> 架构 §3 的模块 ID 是**逻辑模块**，不是 UE 物理模块。本骨架用**单一物理模块 `DayTen`** 承载全部 11 个逻辑模块的子目录，以优先保证 First Build 通过；拆分为多物理模块属 Sprint 01+ 决策，届时若改变需在本说明记录并由技术总监复核。

---

## 3. 已落地 vs 待 Sprint 01

| 类别 | 内容 |
|---|---|
| **已落地（本轮）** | `.uproject` 版本/插件声明（5.5）；2 个 Target；Build.cs 依赖；主模块注册；11 个 `UWorldSubsystem` 空壳（仅 `Initialize` / `Deinitialize` 空实现 + 注释） |
| **待 Sprint 01（Slice A）** | `FND-Clock` 固定步与边界事件；`FND-Contracts` 的 IF-2/IF-4 DTO；`FND-DataConfig` 的 DataAsset；`CORE-Disaster` 34 日状态机；`CORE-Space` IF-4；时钟/IF-4/IF-2 单测；CI 合规审计器接入 |
| **待 Sprint 01+（Slice B–D）** | IF-6 复合视图与 100+1 固定成本事务（B）；NPC 池/桶/因果（C）；成长、尸潮、建城、四旋钮与饱和遥测（D） |
| **本轮明确不做** | 任何玩法逻辑、DataAsset 资产、关卡/地图、美术资产、测试用例、spike 实测、提交 |

**空壳约定**：每个空壳只含 `GENERATED_BODY()` 与空的 `Initialize(FSubsystemCollectionBase&)` / `Deinitialize()`，调用 `Super`；头文件注释标明逻辑模块、权威文档与"无玩法逻辑"。类前缀 `FND`/`DT`、API 宏 `DAYTEN_API` 遵循模块命名。

---

## 4. First Build 验证步骤（装好 UE 5.5 后执行）

> 前置：完成 `ue55-installation-guide.md` 第 1–15 步。

1. 右键 `game\DayTen\DayTen.uproject` → **Generate Visual Studio project files**（以实际版本界面为准），确认生成 `DayTen.sln`。
2. 用 **Visual Studio 2022** 打开 `DayTen.sln`，配置选 **Development Editor** / **Win64**。
3. 生成解决方案（`Ctrl+Shift+B`）；期望结果为 0 error，无 `Missing Module`、无 generated header 缺失。
4. 双击 `.uproject` 打开编辑器；Output Log 中不应有 `MassEntity` / `StateTree` / `Niagara` / `GameplayAbilities` / `EnhancedInput` 插件加载失败。
5. 在编辑器 Output Log 用 `DumpSubsystems` 类命令或 C++ 断点确认 `UFNDClockSubsystem` 等世界子系统可注册（若该命令在 5.5 不可用，以实际界面为准，改用断点验证）。
6. 将精确补丁版本、编译结果与插件加载状态写入 `docs/engine-reference/ue5/VERSION.md`，并回报技术总监。

**验收门槛**：第 3 步未通过 → Sprint 01 不开工，先修复骨架或环境；不得通过"先写玩法再修编译"绕过。若失败属 5.5 阻塞性兼容问题，回报主理人按 ADR-006 走**回退 5.4** 的新 ADR 流程，不得自行改版本。

---

## 5. 已知限制与需主理人/本机复核的技术风险

| # | 风险 / 限制 | 现状 | 应对 |
|---|---|---|---|
| 1 | **本机无法实机编译** | UE 5.5 未安装；`D:\Epic Games\UE_5.0` 为残缺目录（空 `Win64`、无 `Build.version`/`Source`/`Content`） | 按 `ue55-installation-guide.md` 执行；First Build 结果以本机实测为准，本轮不声称已编译通过 |
| 2 | **插件名未在 5.5 实机核对** | `.uproject` 使用 5.5 官方名 `MassEntity` / `StateTree` / `Niagara` / `GameplayAbilities` / `EnhancedInput` | 打开工程后若提示插件缺失，以 5.5 安装目录 `.uplugin` 实际文件名为准修正，并回报技术总监 |
| 3 | **StateTree / MassEntity 的 C++ 模块名未写入 Build.cs** | 骨架不引用它们；StateTree 的确切 C++ 模块名（记忆中可能为 `StateTreeModule`）本机无法核对 | Sprint 01 查 `Engine/Plugins/.../*.uplugin` 与模块目录后加入 `PublicDependencyModuleNames`；插件已在 `.uproject` 启用，不受影响 |
| 4 | `EngineIncludeOrderVersion.Unreal5_5` | 按 UE 5.5 对应枚举值书写，**该枚举是否存在未在 5.5 实机核对** | 若 5.5 编译报枚举不存在，以 5.5 引擎头文件实际枚举为准修正，并记录到 `VERSION.md`；不自作主张改回 5.4 |
| 5 | `UWorldSubsystem::Initialize(FSubsystemCollectionBase&)` 签名 | 按 UE5 通用签名书写，未在 5.5 实机核对 | 若签名不符以 5.5 引擎头文件为准修正 11 个空壳；不影响架构决策 |
| 6 | FND-DataConfig 载体 | 本轮为子系统外壳；架构 §3.1 规定最终载体是 `UPrimaryDataAsset` | Sprint 01 落地 DataAsset 时决定保留外壳作访问器或移除，不视为设计变更 |
| 7 | MVVM 插件 | 未启用，走自研 `UObject` ViewModel（架构 §2 默认） | 如需启用须按垂直切片计划 §3.4 实测并新开 ADR |
| 8 | 物理模块拆分 | 当前单模块承载 11 逻辑模块 | 若 Sprint 01 需拆模块，补充 Build.cs/Target.cs 变更记录；不擅自改架构 §3 |
| 9 | 版本口径翻转 | 用户推翻 P5-T0 首版 5.4 裁定，改为 5.5；5.4 降为回退选项 | 全部产物已纠偏；若需回退 5.4 须新开 ADR，不得静默切换 |

> **知识诚实声明**：本轮所有 C++ 与 `.uproject` 均为按 UE 5.5 公开规范编写的可编译骨架，因本机无 5.5 引擎，**未做实机编译验证**；`Unreal5_5` 枚举与插件名均未核对。凡"以实际版本界面为准 / 以引擎头文件为准"处，均不得以推测代替实测。

---

*文档结束 · project-scaffold-notes.md v1.0 · Phase 5 P5-T0*
