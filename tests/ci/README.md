# 合规门禁（Compliance Gate）

本目录存放《第十日》的内容合规门禁。核心是 `compliance_gate.sh`：把
"真实地名/地标、敏感区域、十进制经纬度、未批准的服务商域名、可用凭据"
这类红线固化为机器可判定的检查。任何命中都会让脚本以非零码退出。

## 两条命令

| 命令 | 用途 |
| --- | --- |
| `bash tests/ci/compliance_gate.sh --self-test` | 自检：跑 6 个 fixture，确认正例放行、反例被拦。用来验证门禁自身没坏。 |
| `bash tests/ci/compliance_gate.sh` | 全仓扫描：检查仓库真实内容，干净则输出 `COMPLIANCE GATE: PASS` 且退出 0，命中则逐条打印 `[FAIL]` 并退出 1。 |

脚本通过 `tests/ci/../..` 定位仓库根，因此需在 `tests/ci/` 布局下运行；
仅依赖 bash / awk / grep / find / mktemp / sed 等 POSIX 工具，无需额外安装。

## 门禁在防什么

1. 真实地名、地标与敏感区域引用（项目要求统一虚构化命名）。
2. 十进制经纬度对（仓库不得保存真实坐标）。
3. 未批准的服务商域名；白名单为腾讯、高德、百度、天地图，其余一律拦截。
4. 可用的 API 凭据（占位符不算）。

## 豁免机制

- **单行**：在命中行加入标记 `DT-COMPLIANCE-EXEMPT`，该行四类检查全部跳过。
- **整文件**：在 `compliance_allowlist.txt` 登记相对路径，格式为
  `<repo-relative-path> # <理由>`。**必须写明理由**，且仅限"以记录禁令本身为目的"
  的合规/设计文档，不得用于实际发布内容；新增条目需经评审。

## 在 GitHub Actions 之外接入

门禁语义只有一条：**跑同样两条命令，任一非零即失败**。因此可直接迁移：

- 本地 / pre-commit：依次执行两条命令，`set -e` 下非零即中断提交。
- GitLab CI：在 `.gitlab-ci.yml` 的 `script` 中写入同样两条命令，非零即 job 失败。
- Jenkins：在 pipeline 的 `sh` 步骤中写入同样两条命令，非零即 fail stage；
  需先 checkout 到含 `tests/ci/` 完整布局的工作区。

## 工作流位置

`.github/workflows/compliance.yml`：push 与 pull_request 触发，`ubuntu-latest`
runner，依次 checkout → 自检 → 全仓扫描，任一命令非零即 job 失败。在仓库分支
保护中把 "Compliance Gate" 设为必选 check，即可阻止带违例的 PR 合并。
