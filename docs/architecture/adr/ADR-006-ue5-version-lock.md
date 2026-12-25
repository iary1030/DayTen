# ADR-006 · 引擎版本钉定 UE 5.5

| 项 | 内容 |
|---|---|
| 状态 | **accepted · `[用户拍板]`**（用户改主意后翻转，以本 ADR 为最终口径） |
| 阶段 | Phase 5 制作前置 · P5-T0（版本口径纠偏） |
| 日期 | Phase 5 启动 · 用户翻转裁定后修订 |
| 决策者 | 用户（明确倾向 UE 5.5，最终拍板）+ 主理人（确认翻转）+ 程基岩（技术总监 / 主程，执行纠偏） |
| 相关 | `00-master-architecture.md` §1.3/§8；`99-architecture-review.md` §7-2；`ADR-001`~`ADR-005`；`docs/preproduction/vertical-slice-plan.md` §3.2 Spike-2 |
| 覆盖关系 | **本 ADR 覆盖**原"UE5 小版本暂不钉定"拍板（主架构 §8、`99-architecture-review.md` §7-2 第 2 条、ADR-003/004/005 中标注 `[待 Phase 4 原型验证]` 的版本相关表述），**同时覆盖 P5-T0 首版曾写入的 5.4 版本口径**（该口径已被用户推翻，5.4 仅作为回退选项保留）。**不修改 ADR-001~005 正文** |

> **一句话结论**：引擎版本最终**钉定 Unreal Engine 5.5**（用户拍板）。`EngineAssociation = "5.5"`，项目所有 `[待 Phase 4 原型验证]` 项从"待定版本上验证"改为"在 5.5 上实测"。若 5.5 实机 First Build 出现阻塞性兼容问题，允许**回退 5.4**，但**必须新开 ADR**，不得自行改工程版本。5.3 仍不采用。

## 背景

版本口径经历三次演进，按时间如实留痕：

1. **Phase 3–4：暂不钉定**。理由是本机无可编译引擎（仅 `D:\Epic Games\UE_5.0` 残缺目录：`Engine/Binaries/Win64` 为空，无 `UnrealEditor.exe`、无 `Build.version`、无 `Source`/`Content`），无法对版本敏感 API 做实机验证。
2. **P5-T0 首版：主理人裁定 5.4**。基于 5.3 稳定性不足、5.5 偏新的权衡，选 5.4 为"最佳平衡点"，并已落地相应工程骨架。
3. **用户翻转：钉定 5.5**。用户在看到首版交付后改主意，**明确倾向 UE 5.5**。用户是决策者，尊重其选择：5.5 为最新版本，Nanite 骨骼网格与 MassEntity/StateTree 支持更成熟，对项目所需的群集 AI 与骨骼群集渲染路径更有利。原 5.4 裁定降为**保守回退选项**。

三版本横向权衡（修订后口径）：

| 候选 | 最终裁定 | 技术含义 |
|---|---|---|
| UE 5.3 | **不采用（不变）** | MassEntity 与 Nanite 骨骼网格稳定性不足，无法支撑群集 AI spike（ADR-003 / Spike-1）与群集渲染路径 |
| UE 5.4 | **回退选项（保守备选）** | 曾在 P5-T0 首版被裁定为"最佳平衡点"，现被用户选择推翻；仅在 5.5 实机 First Build 出现阻塞性兼容问题时作为回退目标，且须新开 ADR |
| **UE 5.5** | **钉定（用户拍板）** | 版本最新；Nanite 骨骼网格与 MassEntity / StateTree 支持更成熟；是用户明确倾向的选择。本机尚未实机编译，稳定性以 First Build 实测为准 |

## 决定

1. **钉定 Unreal Engine 5.5**。`game/DayTen/DayTen.uproject` 中 `EngineAssociation = "5.5"`；`Source/*/Target.cs` 中 `IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_5`。该枚举值在本机无法验证是否存在于 5.5，代码按用户拍板写入，**若编译报错以 5.5 引擎头文件为准修正**。
2. **覆盖原口径**：主架构 §8 "UE5 小版本 `[用户已拍板：暂不钉定]`"、架构评审 §7-2 "暂不钉定，Phase 4 spike 验证后再定"，以及 P5-T0 首版的 5.4 版本口径，自本 ADR 起由**"钉定 5.5"**取代。原 `[待 Phase 4 原型验证]` 项**不因此自动通过**，而是转为**在 5.5 上实测**。
3. **插件启用集**（写入 `.uproject`，均为 UE 5.5 官方插件）：`MassEntity`、`StateTree`、`Niagara`、`GameplayAbilities`、`EnhancedInput`。**MVVM 插件不启用**，按架构 §2 走自研 `UObject` ViewModel；若日后拟启用，须按 `docs/preproduction/vertical-slice-plan.md` §3.4 的判定标准实测并新开 ADR。
4. **VERSION.md 登记口径**：最终版本与实测结论登记于 `docs/engine-reference/ue5/VERSION.md`，至少包含：版本号（5.5，精确到补丁版本）、启用插件集、编译/打开验证结果、各 spike 通过状态、已知兼容性问题。**本轮只登记口径，不预先生成该文件**——本机 5.5 尚未安装、未实机验证，文件须在安装与 First Build 通过后据实填写，不得臆造验证结果（知识诚实）。
5. **回退路径**：若 5.5 实机 First Build 出现阻塞性兼容问题（含 MassEntity/StateTree 群集集成、Nanite 骨骼、软件 Lumen 回退画质、平台原子替换 API 无法工作），允许**回退 5.4**（P5-T0 首版基线，非 5.3），但须**新开 ADR**（按序编号，不复用本 ADR、不自增 IF 或改设计数值），并同步更新 `.uproject` 的 `EngineAssociation`、`Target.cs` 的 `IncludeOrderVersion` 及安装指南文件名。**不回退 5.3**（稳定性不足）。
6. **ADR-001~005 正文不动**：本 ADR 只改版本口径与设计验证场所。日期、决策者、备选方案等历史记录保持原样，以便追溯。

## 影响面

| 原标注 | 条目 | 5.5 下的处置 |
|---|---|---|
| `[待 Phase 4 原型验证]` | MassEntity / StateTree 承担群集与 NPC 行为（ADR-003、Spike-1） | 在 5.5 上执行 spike；5.5 支持更成熟，但失败仍回退 C++ 轻量 Agent + HISM（用户拍板不变） |
| `[待 Phase 4 原型验证]` | GAS 在 Mass 代理上的挂载（架构评审 §5、Spike-1） | 在 5.5 上测 ASC 挂载成本；过高则"玩家/TierA 用 GAS、群集简化状态机" |
| `[待 Phase 4 原型验证]` | Nanite 骨骼网格（架构 §2、Spike-3） | 在 5.5 上测；5.5 支持更成熟，但验证前群集仍用 HISM |
| `[待 Phase 4 原型验证]` | MVVM 插件（架构 §2、Spike-4） | 默认不启用、自研 ViewModel；如评估启用须新 ADR |
| `[待 Phase 4 原型验证]` | 软件 Lumen 回退画质（Spike-5） | 在 5.5 上测三灾 × 画质档 |
| `[待 Phase 4 原型验证]` | 平台原子替换 API（`01-meta` §2.2） | 在 5.5 上核对确切 API 后实现，不臆造 |
| `[待 Phase 4 原型验证]` | Data Layer 组织 / 流送半径（ADR-004） | 在 5.5 上调参 |
| `[待 Phase 4 标定]` | 全部 p95 工程预算 | 硬件基线不变：RTX 3060 / Ryzen 5 5600，1080p 高画质档 |

**不受影响**：IF 表仍止于 IF-6；D47 固定成本 100 颗 L(N)+1 颗 L(N+1) 口径不变；不指定美术 HEX；ADR-001 时钟、ADR-002 晶核事务、ADR-005 数值安全的 `[阶段决策]` 内容不变。

## 后果

**正面**

- 采用用户明确倾向的最新版本，Nanite 骨骼网格与 MassEntity/StateTree 支持更成熟，对群集 AI 与骨骼群集渲染路径更有利。
- 三道门槛（无引擎 / 无工程 / 无版本）中的"版本"关闭，Spike-2 从"计划"进入可执行状态，其余 spike 可在同一 5.5 基线上并行验证。
- `.uproject` 与 `Target.cs` 有明确版本锚点，避免"用 5.5 写、用其他版本开"的隐式切换。
- 回退到 5.4 的路径被显式约束为新 ADR，防止静默漂移。

**负面 / 成本**

- 本机 5.5 尚未安装，当前所有 5.5 特定 API、插件模块名与 `IncludeOrderVersion.Unreal5_5` 枚举**均未实机验证**；首版骨架只能保证结构与规范正确，First Build 须等安装后验证。
- 最新版本相对 5.4 存在更高的未知兼容风险（用户已知悉并选择承担）；若 First Build 阻塞，须走回退 5.4 的新 ADR 流程，产生返工成本。
- 钉定后任何版本变更都需走 ADR 流程，增加变更成本（这是有意的护栏）。

## 备选方案

| 备选 | 未采纳原因 |
|---|---|
| UE 5.3 | MassEntity / Nanite 骨骼稳定性不足，直接削弱 Spike-1 与群集渲染路径的可验证性；也不作为回退目标 |
| UE 5.4 | 保留为**回退选项**：保守、曾在 P5-T0 首版落地，但用户已明确选择 5.5；仅在 5.5 阻塞时经新 ADR 启用 |
| 继续暂不钉定 | Phase 5 已进入制作，工程文件必须有 `EngineAssociation`；继续悬置会阻塞安装指南与 First Build |
| 钉定后允许直接改 `.uproject` 回退 | 会造成 spike 结论与版本脱钩，破坏可追溯性 |

## 知识诚实声明

- 本机仅存残缺 `UE_5.0`，**无 5.5 引擎、无 Epic 启动器引擎目录、无 UE 环境变量**；版本选择依据为用户拍板与版本成熟度判断，而非本机实测。
- `EngineIncludeOrderVersion.Unreal5_5` 枚举值、5.5 的 C++ API 与插件名均**未在 5.5 实机编译验证**；代码按规范写入，若编译报错以 5.5 引擎头文件为准修正，并在 `VERSION.md` 记录。
- `.uproject` 中的插件名按 UE 5.5 官方 `.uplugin` 名称填写；具体安装界面与组件名称以实际版本界面为准，安装指南中不确定处已显式标注。
- `DayTen.Build.cs` **未加入** `MassEntity` / `StateTree` 的 C++ 模块依赖：骨架代码尚不引用它们，且 StateTree 的确切 C++ 模块名（记忆中可能为 `StateTreeModule`）本机无法核对，写入错误模块名会导致 First Build 失败。Sprint 01 在装好 5.5 后核对并按需加入。插件本身已在 `.uproject` 启用，不受影响。

---

*ADR-006 · 引擎版本钉定 UE 5.5 · accepted · 覆盖"暂不钉定"及 P5-T0 首版 5.4 口径*
