# UE 5.5 安装操作清单（Mr.Wen 本机执行）

| 项 | 内容 |
|---|---|
| 文档类型 | Phase 5 前置 · 本机环境操作手册 |
| 版本 | v1.0（版本口径纠偏：5.4 → 5.5） |
| 依据 | `docs/architecture/adr/ADR-006-ue5-version-lock.md`（版本由用户拍板为 5.5；5.4 仅作回退选项）；`game/DayTen/DayTen.uproject` |
| 执行人 | Mr.Wen（本机操作） |
| 纪律 | 本文只列安装与验证步骤；**不代替用户删除/卸载任何已有引擎**；不确定的界面细节一律标注"以实际版本界面为准"，不臆造菜单项 |

> **重要说明**：本清单共 **20 步**，分 6 组。本文写于本机尚未安装 UE 5.5 之前，所有"验证通过"结论必须由执行人按 §5 清单实测后填写，不得凭空勾选。用户已改主意钉定 **5.5**；若 5.5 实机 First Build 出现阻塞性兼容问题，回退 5.4 须**新开 ADR**，不得直接改本清单或 `.uproject`。

---

## 0. 现状（已实测，非推测）

| 项 | 实测结果 |
|---|---|
| 工作区 | 已有 `design/`、`docs/` 文档与 `game/DayTen/` 工程骨架（见 `project-scaffold-notes.md`） |
| `D:\Epic Games\UE_5.0` | **残缺安装**：仅 `Engine\Binaries\Win64` 空目录；无 `UnrealEditor.exe`、无 `Engine\Build\Build.version`、无 `Engine\Source`、无 `Engine\Content` |
| Epic 启动器引擎目录 | 未发现 |
| UE 环境变量 | 未发现 |
| 结论 | 该 5.0 目录**不可用于编译或打开工程**，不能作为 `EngineAssociation` 的目标；本工程使用 `"5.5"` |

---

## 1. 安装前检查

1. **确认系统满足 UE 5.5 的 Windows 要求**：64 位 Windows 10/11，具备可用的 C++ 编译环境（见 §3）。具体最低版本与内存要求以 Epic 官方文档/安装器提示为准。
2. **确认磁盘空间充足**：UE 5.5 完整安装通常需数十 GB，建议预留 80 GB 以上；组件选得越多占用越大（以安装器显示的预计占用为准）。
3. **确认可访问 Epic 官方渠道**：Epic Games Launcher 官方下载页 `https://www.epicgames.com/`（以实际官网界面为准）；不要从第三方站点下载安装器。

## 2. 安装 Epic Games Launcher 与 UE 5.5

4. **下载并安装 Epic Games Launcher**：运行官方安装器，按默认路径安装；已有启动器则跳过此步。
5. **登录 Epic 账号**：启动启动器并登录；无账号需先在官网注册。
6. **进入引擎库**：在启动器左侧选择 **Library（库）→ Engine（引擎）**（菜单名称以实际版本界面为准）。
7. **添加引擎版本**：点击引擎栏的 **"+" / Install（安装）**，在版本列表中选择 **5.5 系列**（建议选 5.5 分支的最新补丁版本；本工程 `EngineAssociation` 写 `"5.5"`，可匹配任意 5.5.x）。若列表中看不到 5.5，检查启动器是否为最新版、账号区域设置，或等待版本列表刷新（以实际版本界面为准）。
8. **选择安装组件**：在组件页勾选 **Core（核心，必选）**；建议勾选 **Engine Source（引擎源码）** 以便查阅 `UWorldSubsystem` / Mass / StateTree 的真实 API 签名，非必需；模板与 Feature Packs 按需。**注意：MassEntity / StateTree / Niagara / GameplayAbilities / EnhancedInput 不属于此处的安装组件**——它们是引擎内置官方插件，在本工程 `.uproject` 的 `Plugins` 段启用（已配置好），启动器无需额外安装。组件名称以实际版本界面为准。
9. **选择安装路径并开始安装**：建议默认路径（形如 `C:\Program Files\Epic Games\UE_5.5`），**路径避免中文字符与特殊符号**；点击 Install 并等待完成。安装期间不要手动移动目录。

## 3. 安装 C++ 工具链（Visual Studio 2022）

10. **安装 Visual Studio 2022**：UE 5.5 在 Windows 上要求 VS 2022（17.x）。从微软官方下载 Visual Studio 2022 Community（或已授权的 Professional/Enterprise），运行安装器。
11. **勾选工作负载**：在安装器工作负载页勾选 **Desktop development with C++（使用 C++ 的桌面开发）**。该工作负载包含 MSVC v143 工具集与 C++ 构建基础（以实际安装器界面为准）。
12. **核对单个组件**：确认包含 **MSVC v143 - VS 2022 C++ x64/x86 build tools** 与 **Windows 11 SDK 10.0.22621.0 或更高**（**实测**：本机 UE 5.5.4 的 UBT 要求 Win64 SDK `MinRequired=10.0.19041.0 / AutoSdk=10.0.22621.0`，缺此 SDK 会报 `Platform Win64 is not a valid platform to build`、`Win64 - buildable: False`）；装 SDK 时勾选 **Windows SDK Signing Tools** 与 **C++ ATL**（VS 安装器可能提示）。安装完成后重启机器一次以确保环境变量生效。
    > 实测补充（2026-12-16）：UE 5.5 自带 .NET 8.0.300，系统 .NET 8 runtime 也已在，**无需另装 .NET**；First Build 的唯一硬阻塞是 **VS2022 C++ 工具链 + Windows SDK 10.0.22621.0**，本机当前二者皆缺（cl.exe 不在 PATH、无 Windows Kits 10、无 MSVC）。装齐这两项后按 §5 验证清单重跑即可。

## 4. 处理残留的 UE_5.0 残缺目录

13. **保留但不使用**：`D:\Epic Games\UE_5.0` 目录**保留原位，不要删除**（本操作清单不执行删除）。它不含可执行文件，不影响新安装的 5.5。
14. **不要关联工程到 5.0**：不要右键 `.uproject` 选择任何指向 5.0 的关联方式；本工程固定使用 `EngineAssociation = "5.5"`。
15. **如确需释放磁盘空间**：由 Mr.Wen 自行决定，通过 Epic 启动器 Library 中该版本的管理界面卸载（若启动器识别到），或在确认无用后手动删除。**任何删除动作须用户本人执行并确认**，本清单不代为决定。

## 5. 安装完成验证清单（逐项实测后勾选）

16. **引擎可执行文件存在**：
    - [ ] `<UE_5.5 安装目录>\Engine\Binaries\Win64\UnrealEditor.exe` 存在
    - [ ] `<UE_5.5 安装目录>\Engine\Build\Build.version` 可读，内容中 `MajorVersion = 5`、`MinorVersion = 5`
    - [ ] 启动器 Library 中 5.5 显示为已安装，无"更新"待处理项（以实际版本界面为准）

17. **生成工程文件**：
    - [ ] 在文件资源管理器中右键 `game\DayTen\DayTen.uproject` → **Generate Visual Studio project files**（生成 Visual Studio 项目文件；菜单名称以实际版本界面为准）
    - [ ] 生成成功后同目录出现 `DayTen.sln`
    - [ ] 若右键无该菜单项：确认 `.uproject` 的 `EngineAssociation` 为 `"5.5"`、启动器已注册该引擎；可在启动器"引擎版本 → 右键 → 生成工程文件"类入口重试（以实际版本界面为准）

18. **编译 First Build**：
    - [ ] 用 Visual Studio 2022 打开 `DayTen.sln`
    - [ ] 配置选 **Development Editor**，平台选 **Win64**
    - [ ] 生成解决方案（Build Solution，通常 `Ctrl+Shift+B`）
    - [ ] 输出窗口显示编译成功，无 `Missing Module` / `Unresolved external` / 生成头文件缺失错误
    - [ ] 如报 `EngineIncludeOrderVersion.Unreal5_5` 不存在：以 5.5 引擎头文件实际枚举为准修正两个 Target.cs，并在 `VERSION.md` 记录（不得自行改回 5.4）

19. **打开编辑器验证**：
    - [ ] 双击 `DayTen.uproject` 打开 Unreal Editor 5.5
    - [ ] Output Log 中无插件加载失败（MassEntity / StateTree / Niagara / GameplayAbilities / EnhancedInput）
    - [ ] 内容浏览器与 World Outliner 正常显示（即使为空关卡）

20. **登记验证结果**：
    - [ ] 将精确补丁版本、编译结果、插件加载情况、遇到的问题写入 `docs/engine-reference/ue5/VERSION.md`（目录需新建，文件由实测结果填写，**未在验证前不得生成"已通过"记录**）
    - [ ] 将本清单第 16–19 步的勾选结果截图或文字摘要发给技术总监，作为 Sprint 01 开工条件

---

## 6. 常见故障（不臆造菜单，仅列通用排查方向）

| 现象 | 通用排查方向 |
|---|---|
| 右键 `.uproject` 无生成工程文件菜单 | 引擎未正确注册到启动器 / `EngineAssociation` 与已装版本不匹配；以启动器实际界面为准 |
| 编译报找不到 `UnrealEditor.exe` 相关工具链 | VS 2022 C++ 工作负载或 Windows SDK 未装全；回到第 10–12 步 |
| 工程打开提示插件缺失 | 检查 `.uproject` 的 `Plugins` 段；不要手改插件名，参照 ADR-006 §知识诚实声明 |
| 5.5 安装器不显示 5.5 版本 | 启动器版本过旧 / 地区或账号限制；以实际版本界面为准 |
| 误开到残缺的 UE_5.0 | 不要用该目录打开工程；回到第 13–14 步 |
| 5.5 First Build 阻塞性失败 | 不要自行改版本；回报技术总监，由主理人裁定是否按 ADR-006 回退 5.4（须新开 ADR） |

---

*文档结束 · ue55-installation-guide.md v1.0 · Phase 5 P5-T0*
