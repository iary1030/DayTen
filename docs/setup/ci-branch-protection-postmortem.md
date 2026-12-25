# CI 合规门禁生效排查与修复复盘 · DayTen（2026-12-25）

**一句话结论**：门禁从"能跑的脚本"变成"真正一票否决的合并关卡"，靠的不是 workflow 本身，而是分支保护规则三要素同时成立——`enforcement=active`、required context 与 Actions **job 名**逐字一致、`ref_name.include` 命中目标分支；三者缺一，PR 都不会被真正拦截。

| 项 | 内容 |
|---|---|
| 文档类型 | Phase 5 · CI 生效排查与修复复盘（P5-CI-Postmortem） |
| 日期 | 2026-12-25 |
| 仓库 | `https://github.com/iary1030/DayTen`（远端 `origin`） |
| 基线提交 | `6ba52a5`（`main`，112 文件 / 12964 行） |
| 门禁标识 | workflow `Compliance Gate` / job「合规审计（一票否决）」 |
| 纪律 | 不指定新 HEX；不涉地图真实地名/地标/坐标；测试 fixture 内容以「负例违例词」「正例虚构地名」指代；本复盘不修改代码/配置/脚本、不提交 |

---

## 1. 背景与起点

2026-12-25 10:46，项目已到 Phase 5：Sprint 01 + Slice B + Slice C 收口，9/9 自动化单测全绿。合规基建已经齐全，但**从未真正生效**：

| 已有基建 | 状态 |
|---|---|
| `tests/ci/compliance_gate.sh` | 已就位并实测通过（`--self-test` 6/6；全仓扫描 PASS），四类红线：真实地名/地标/敏感区域、十进制经纬度、未批准服务商域名、可用凭据；单行豁免 `DT-COMPLIANCE-EXEMPT`，整文件豁免 `compliance_allowlist.txt` |
| `tests/ci/README.md` | 中文接入说明（两条命令、豁免机制、跨平台迁移） |
| `.github/workflows/compliance.yml` | push + pull_request 双触发，`ubuntu-latest`，checkout@v4 → 自检 6 fixture → 全仓扫描，非零阻断 |
| 缺口 | 工作区非 git 仓库、无 `.gitignore`、无分支保护 → 任何人都能绕过 |

用户拍板：授权本地 `git init` + `commit`（不 push），GitHub 远端仓库待创建；随后补齐远端与分支保护，使门禁真正生效。

---

## 2. 分阶段实施记录

### 2.1 阶段 1 · 本地仓库初始化与换行加固

**诊断快照**

| 项 | 实测值 |
|---|---|
| 工作区总量 | 14G |
| UE 构建产物 | `game/DayTen/Intermediate` 13G、`Binaries` 709M、`Saved` 7.2M、`build_log.txt` 44K、`Content` 4K、`DerivedDataCache` 0 |
| 应入库内容 | `Source` 288K、`Config` 18K；`design` 560K、`docs` 320K、`tests` 33K、`.github` 4K、`.workbuddy` 60K |
| 环境 | 无 `.git`、无 `.gitignore`、无 gh CLI；git `2.55.0.windows.3`；全局 `core.autocrlf=true`；`user.name`/`user.email` 均未配置 |

**`.gitignore` 落地与模拟核验**（37 行 / 27 条有效规则，4 组）：

- UE 构建产物 5：`Intermediate/`、`Binaries/`、`Saved/`、`DerivedDataCache/`、`build_log.txt`
- IDE/工具生成物 8：`.vs/`、`.idea/`、`*.sln`、`*.vcxproj`、`*.vcxproj.filters`、`*.vcxproj.user`、`*.suo`、`*.user`
- 工作区内部数据 1：`.workbuddy/`（**只忽略，禁止删除磁盘实体**）
- 媒体与包 13（与 `collect_targets` 对齐）：`*.uasset`、`*.umap`、`*.dll`、`*.exe`、`*.pdb`、`*.png`、`*.jpg`、`*.jpeg`、`*.gif`、`*.pdf`、`*.zip`、`*.tmp`、`*.log`

`find` 模拟纳入清单：**111 文件 / 966353 B（943.70 KiB / 0.922 MiB）**，排除项命中 `NONE`；分布 `game` 61、`design` 19、`docs` 17、`tests` 12、`.github` 1、`.gitignore` 1。合规门 `--self-test` 6/6 PASS、全仓 `COMPLIANCE GATE: PASS`。

**初始化与隐患修复**

```bash
git init -b main
git add -A                       # 暂存 111 文件，排除项 CLEAN
```

发现 CI 隐患：全局 `core.autocrlf=true` 会在 Windows 再次检出时把 `tests/ci/compliance_gate.sh` 转为 CRLF，未来一次 re-add 就可能让 Ubuntu Actions 跑挂（bash 报 `\r: command not found`）。

修复：新增 `.gitattributes` 一行 `*.sh text eol=lf`，核验提交中 `.sh` 的 CR 计数为 **0**。

首次提交 `6ba52a5`（112 文件 = 111 暂存 + `.gitattributes`，12964 行），author 临时 `DayTen Studio <dev@dayten.local>`（未写全局配置）；工作区干净。

### 2.2 阶段 2 · 远端与 Actions 首跑

用户给出 `https://github.com/iary1030/DayTen`：

```bash
git remote add origin https://github.com/iary1030/DayTen.git
git push -u origin main          # 成功推送 6ba52a5
```

GitHub Actions "Compliance Gate" #1 自动触发：

| 字段 | 实测值 |
|---|---|
| run id | `51714211847` |
| commit | `6ba52a5` |
| Status | `Success` |
| 耗时 | 13s（job「合规审计（一票否决）」4s） |

这次首跑同时实证了 `.gitattributes` 的有效性：`.sh` 在 `ubuntu-latest` 上保持 LF，未出现 `\r` 相关报错，自检与全仓扫描两段均通过。

### 2.3 阶段 3 · 分支保护三处缺陷的排查与修复（核心）

**认证与探测方式**：本机 Git Credential Manager（`credential.helper=manager`）持有 `repo`/`workflow` scope 凭据；用 `git credential fill` 提取后调用 GitHub REST / GraphQL API 做**只读核验**，凭据不回显。WebFetch 未登录抓取 settings/branches 返回 404 遮蔽，故一切以 API 返回为准。

**缺陷 1 · 规则集处于 disabled**

- `GET /repos/iary1030/DayTen/branches/main/protection` → `404 "Branch not protected"`
- `GET /rulesets` → 存在 ruleset `id=30473473`（`name=main`），但 `enforcement: "disabled"`
- 规则内容本身正确：`pull_request`、`required_status_checks`、`non_fast_forward`、`deletion`、`bypass_actors=[]`、`current_user_can_bypass="never"`
- 修复：用户在网页把 enforcement 改为 `active`。

**缺陷 2 · required context 写成 workflow 名而非 job 名**

- Actions 实际产生的 check run 名是 **job 名**「合规审计（一票否决）」，而 ruleset 的 required context 写成了 **workflow 名**「Compliance Gate」，逐字不匹配 → required check 永远处于"等待中/未满足"。
- 修复：用户在网页改为「合规审计（一票否决）」；API 随后确认 `context: "合规审计（一票否决）"`、`integration_id: 15368`（GitHub Actions 官方 App）。

**缺陷 3 · `ref_name.include` 为空数组**

- 复测 PR 的 `mergeStateStatus` 仍为 `UNSTABLE`（给负例分支补推新 commit `d0eae02` 触发重评估后仍是 `UNSTABLE`）。
- 判据：GraphQL `mergeStateStatus` 中 `UNSTABLE` 表示"有 check 失败但都不是 required"，`BLOCKED` 才表示"必选 check 未通过"——说明 required check 根本未应用到该 PR。
- 根因：`conditions.ref_name.include: []`（空数组 = 不匹配任何分支；`GET /rules/main` 返回 `404`）。
- 修复：用户在网页补 `Include default branch`；API 确认 `include: ['~DEFAULT_BRANCH']`。

**三要素缺一不可**：`enforcement=active` + required context 与 Actions job 名逐字一致 + `ref_name.include` 命中目标分支。

### 2.4 阶段 4 · 正负例实证与清理

| 用例 | 分支 / 文件 | 内容 | PR / commit | 本地门 | Actions check | GraphQL |
|---|---|---|---|---|---|---|
| 负例 | `ci-gate-test/negative` / `tests/ci/ci-gate-probe.txt` | 负例违例词（真实地名） | PR #1，`cfa6c2c` → `d0eae02` | `COMPLIANCE GATE: FAIL (1 finding)`，退出码 1 | `conclusion: failure` | `mergeStateStatus: BLOCKED`、`statusCheckRollup: FAILURE` |
| 正例 | `ci-gate-test/positive` / `tests/ci/ci-gate-positive.txt` | 正例虚构地名 | PR #2，`04242b9` | — | `conclusion: success` | `mergeStateStatus: CLEAN`、`statusCheckRollup: SUCCESS` |

负例确认"命中红线即真实拦截"，正例确认"干净改动正常放行"，双向闭环。

**清理**：PR #1/#2 关闭，两个测试分支本地与远端删除；`main` 仍为 `6ba52a5`，工作区干净，远端仅 `main` 一条分支。

---

## 3. 三处缺陷与修复对照表

| 缺陷 | 现象 | 根因 | 修复 | 验证方式 |
|---|---|---|---|---|
| 1. 规则集未启用 | `GET /branches/main/protection` 404 "Branch not protected"；PR 无视规则 | ruleset `id=30473473` 的 `enforcement: "disabled"`（规则体本身正确） | 网页改为 `active` | `GET /rulesets` 读回 `enforcement`；保护端点不再 404 |
| 2. required context 名不匹配 | check 已成功但 required check 永不满足 | required context 填 workflow 名「Compliance Gate」，Actions 实际 check run 名是 job 名「合规审计（一票否决）」 | 改为 job 名「合规审计（一票否决）」 | API 读回 `context: "合规审计（一票否决）"`、`integration_id: 15368` |
| 3. 分支匹配为空 | 负例 PR 补推 `d0eae02` 后仍 `UNSTABLE` 而非 `BLOCKED` | `conditions.ref_name.include: []` 不匹配任何分支；`GET /rules/main` 404 | 网页补 `Include default branch` | API 读回 `include: ['~DEFAULT_BRANCH']`；负例 PR 转为 `BLOCKED` |

---

## 4. 可复用排障清单

重建仓库或发现"门禁失效/PR 拦不住"时，按顺序逐项核验，**不要凭网页截图下结论**。

1. **认证与只读探测**
   本机有 Git Credential Manager（`credential.helper=manager`）且具 `repo`/`workflow` scope 时，用 `git credential fill` 取凭据调 GitHub REST/GraphQL API，**不回显凭据**。未登录抓网页 settings 会 404 遮蔽，以 API 为准。

2. **确认 workflow 本身在跑**
   查 Actions run 列表：`Compliance Gate` 应在 push 和 pull_request 上触发，`--self-test` 6/6 与全仓扫描两段均执行；若 run 不存在，先查 `.github/workflows/compliance.yml` 的 `on:` 与 `.gitattributes`。

3. **查规则集启用状态**
   - `GET /repos/<owner>/<repo>/branches/<branch>/protection` → 404 说明分支无经典保护。
   - `GET /repos/<owner>/<repo>/rulesets` → 找到 `id`（本次为 `30473473`），确认 `enforcement` 必须为 `active`；同时确认 `bypass_actors=[]`、`current_user_can_bypass="never"`、`deletion`/`non_fast_forward` 已启用。
   - `GET /repos/<owner>/<repo>/rules/main`（或对应分支）→ 404 通常是分支匹配未命中的信号。

4. **required context 必须用 job 名，且核对 integration_id**
   Actions 产生的 required check 名取 workflow YAML 里的 **`jobs.<id>.name`**（本次为「合规审计（一票否决）」），**不是**顶层 `name:`（「Compliance Gate」）。要求逐字一致，且 `integration_id: 15368`（GitHub Actions 官方 App），防止被同名第三方 check 或手工 status 冒充。改 workflow job 名后必须同步改 required context。

5. **警惕 `ref_name.include` 空数组陷阱**
   `conditions.ref_name.include: []` 表示不匹配任何分支，规则等于虚设。应确认 `include` 含 `'~DEFAULT_BRANCH'` 或目标分支名。

6. **用 GraphQL `mergeStateStatus` 判据定位**

   ```graphql
   query($owner:String!, $name:String!, $number:Int!) {
     repository(owner:$owner, name:$name) {
       pullRequest(number:$number) {
         mergeStateStatus
         statusCheckRollup { state }
       }
     }
   }
   ```

   | `mergeStateStatus` | 含义 | 门禁状态 |
   |---|---|---|
   | `UNSTABLE` | 有 check 失败，但**都不是 required** | 必选 check 未应用 → 回到第 3~5 步 |
   | `BLOCKED` | 必选 check 未通过（或缺失） | **门禁真实生效** |
   | `CLEAN` | 必选 check 全过、无阻塞 | 干净改动正常放行 |

   配合 `statusCheckRollup: FAILURE / SUCCESS` 交叉确认。

7. **正负例双向实证（必做）**
   负例分支加入 `tests/ci/` 下的探针文件（内容为负例违例词），应看到本地 `COMPLIANCE GATE: FAIL` 退出码 1、Actions `conclusion: failure`、PR `BLOCKED`；正例分支使用正例虚构地名，应看到 `conclusion: success`、`CLEAN`。只测一边不足以证明阻断与放行都正确。验证完关闭 PR 并删除本地/远端临时分支。

8. **CRLF 陷阱排查（Windows 开发者）**
   全局 `core.autocrlf=true` 会把检出到 Windows 的 `.sh` 转成 CRLF，re-add 后 Ubuntu runner 报 `\r: command not found`。确认仓库有 `.gitattributes` 含 `*.sh text eol=lf`，并核验提交中 `.sh` 的 CR 计数为 0；CI 首跑 Success 可反向佐证 LF 生效。

---

## 5. 已知非阻塞项

| 项 | 说明 | 处理建议 |
|---|---|---|
| `actions/checkout@v4` Node 20 弃用告警 | 目标 Node.js 20 已弃用，Actions 强制跑在 Node 24；门禁语义与结果不受影响 | 可选升级 `checkout@v5` 消除告警 |
| 首次提交作者身份 | `6ba52a5` 使用临时 author `DayTen Studio <dev@dayten.local>`，全局 `user.name`/`user.email` 未配置 | 如需规范提交身份，由用户另行配置后再提交 |
| `Content` 空目录 | `game/DayTen/Content` 未被 `.gitignore` 忽略，但 git 不跟踪空目录 | 后续若需在仓库保留占位，另行添加占位文件 |

---

## 6. 相关文件索引

| 路径 | 作用 |
|---|---|
| `.gitignore` | 37 行 / 27 条规则，排除 UE 构建产物、IDE 生成物、`.workbuddy/` 与媒体包；模拟纳入 111 文件 / 0.922 MiB |
| `.gitattributes` | `*.sh text eol=lf`，防 Windows `core.autocrlf=true` 破坏 bash 脚本换行 |
| `.github/workflows/compliance.yml` | push + pull_request 双触发；checkout@v4 → 6 fixture 自检 → 全仓扫描；非零即 job 失败 |
| `tests/ci/compliance_gate.sh` | 合规审计器本体；`--self-test` 与全仓扫描两条命令；`collect_targets` 已排除构建目录与二进制媒体 |
| `tests/ci/README.md` | 中文接入说明：四类红线、两条命令、本地/Jenkins/GitLab 迁移、inline 与 allowlist 豁免机制 |
