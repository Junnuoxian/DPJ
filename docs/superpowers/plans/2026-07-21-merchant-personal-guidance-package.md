# 商家个人指导版资料包实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 在保留旧版文件夹和 RAR 不变的前提下，新建一套由商家个人以第一人称面向研一学生讲解的 18 文件资料包，并生成可发送的 ZIP 与 Git 哈希清单。

**Architecture:** 先冻结旧版哈希，再把 15 个事实/练习附件复制到新个人版；三份主线文档分别承担交付入口、资料阅读记录和连续开发指导。最终验证新旧版本、208 份资料覆盖、链接、样例、ZIP 和 Git 远端状态。

**Tech Stack:** Markdown、Windows PowerShell、SHA-256、ZIP、Git、现有 Windows CTest。

## Global Constraints

- 写作者身份是商家个人、项目交付方或技术支持人员；读者是研一学生。
- 不使用“AI 技术指导者”身份，不声称资料由学生本人完成，不虚构学生实验或心得。
- 旧版文件夹 `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导` 和旧版 `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导.rar` 不修改、不覆盖、不删除。
- 新建 `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版` 和同名 `.zip`。
- 个人版保留 208 份资料登记、代表性片段和来源文件名。
- 15 个专题附件逐字节复制；只重写 README、资料总结和主教程。
- 不修改 C 源码、测试、协议编码或模块行为。
- 不操作 VM、Linux、QEMU、开发板、真实 Broker、传感器或 CAN 总线。
- 不写入真实凭据、证书、token、设备号或客户隐私。
- Git 提交推送到 `feature/sensor-gateway-demo`，不合并到 `main`。

## File Structure

- Create: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版\README.md` — 商家个人交付说明与阅读路线。
- Create: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版\00-全部资料摘录与总结.md` — 208 份资料的个人阅读记录与归纳。
- Create: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版\给研一同学的项目理解与开发指导.md` — 个人第一人称连续教程。
- Copy unchanged: 旧版其余 15 个专题文件。
- Create: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版.zip` — 可发送压缩包。
- Create: `docs/customer-personal-package-manifest.md` — Git 追溯清单。
- Temporary: `D:\Codex\okmx8mm-old-package-baseline-20260721.tsv` — 旧版文件哈希基线。

---

### Task 1: 冻结旧版并建立个人版目录

**Files:**
- Read only: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导\**`
- Read only: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导.rar`
- Create: `D:\Codex\okmx8mm-old-package-baseline-20260721.tsv`
- Create directory: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版`

**Interfaces:**
- Consumes: 旧版 18 文件资料包。
- Produces: 不可变哈希基线和空的个人版目录。

- [ ] **Step 1: 检查目标不存在并统计旧版**

```powershell
$old = 'D:\研单\26.7.19\OKMX8MM传感器网关开发者指导'
$oldArchive = 'D:\研单\26.7.19\OKMX8MM传感器网关开发者指导.rar'
$personal = 'D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版'
$personalZip = 'D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版.zip'
if (!(Test-Path -LiteralPath $old) -or !(Test-Path -LiteralPath $oldArchive)) { throw '旧版资料不完整。' }
if ((Test-Path -LiteralPath $personal) -or (Test-Path -LiteralPath $personalZip)) { throw '个人版目标已存在。' }
$oldFiles = @(Get-ChildItem -LiteralPath $old -Recurse -File)
if ($oldFiles.Count -ne 18) { throw "旧版文件数=$($oldFiles.Count)" }
```

Expected: 旧版文件数为 18，个人版目录和 ZIP 尚不存在。

- [ ] **Step 2: 保存旧版文件与 RAR 哈希**

```powershell
$rows = foreach ($file in $oldFiles) {
    [PSCustomObject]@{
        Kind = 'file'
        RelativePath = $file.FullName.Substring($old.Length).TrimStart('\')
        Sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    }
}
$rows += [PSCustomObject]@{
    Kind = 'archive'
    RelativePath = 'OKMX8MM传感器网关开发者指导.rar'
    Sha256 = (Get-FileHash -LiteralPath $oldArchive -Algorithm SHA256).Hash.ToLowerInvariant()
}
$rows | Export-Csv -LiteralPath 'D:\Codex\okmx8mm-old-package-baseline-20260721.tsv' -Delimiter "`t" -NoTypeInformation -Encoding UTF8
```

Expected: 基线 19 行，所有哈希为 64 个十六进制字符。

- [ ] **Step 3: 新建空个人版目录**

```powershell
New-Item -ItemType Directory -Path 'D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版' | Out-Null
```

Expected: 目录存在且初始文件数为 0。

### Task 2: 原样复制 15 个专题附件

**Files:**
- Copy unchanged: `00-从这里开始.md`、`01-项目全景与数据流.md`、`02-资料导航.md`、`03-新手术语表.md`、`04-导师要求与当前完成度.md`、`05-源码阅读顺序.md`
- Copy unchanged: `checklists\**`
- Copy unchanged: `examples\**`

**Interfaces:**
- Consumes: 旧版 15 个非主线文件。
- Produces: 个人版 15 个逐字节相同的附件。

- [ ] **Step 1: 按明确排除规则复制**

```powershell
$old = 'D:\研单\26.7.19\OKMX8MM传感器网关开发者指导'
$personal = 'D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版'
$excluded = @('README.md','00-全部资料摘录与总结.md','新手上路-技术指导完整教程.md')
$files = @(Get-ChildItem -LiteralPath $old -Recurse -File | Where-Object {
    $relative = $_.FullName.Substring($old.Length).TrimStart('\')
    $relative -notin $excluded
})
if ($files.Count -ne 15) { throw "附件数=$($files.Count)" }
foreach ($file in $files) {
    $relative = $file.FullName.Substring($old.Length).TrimStart('\')
    $target = Join-Path $personal $relative
    $parent = Split-Path -Parent $target
    if (!(Test-Path -LiteralPath $parent)) { New-Item -ItemType Directory -Path $parent -Force | Out-Null }
    Copy-Item -LiteralPath $file.FullName -Destination $target
}
```

Expected: 个人版已有 15 个文件。

- [ ] **Step 2: 比较 15 个 SHA-256**

逐文件以相对路径找到旧版和个人版，计算 SHA-256 并要求完全一致。

Expected: `ATTACHMENTS=15 HASHES=PASS`。

### Task 3: 重写 README 和资料阅读记录

**Files:**
- Create: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版\README.md`
- Create: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版\00-全部资料摘录与总结.md`

**Interfaces:**
- Consumes: 旧版 README、旧版 208 条总结和 `D:\Codex\okmx8mm-analysis-work-20260721\core-review.tsv`、`reference-review.tsv`。
- Produces: 商家个人交付入口和保留 208 份覆盖的个人阅读记录。

- [ ] **Step 1: 编写 README**

使用第一人称说明：我整理资料的目的、适合研一学生的使用方法、先资料后 Demo 的路线、已核对证据、实板边界和 18 文件用途。不得出现“AI 技术指导身份”。

- [ ] **Step 2: 重组 67 份核心资料**

按需求、正式项目、板卡软件、板卡硬件和历史方案分组。每条保留原文片段和来源文件名，改用“我读完后的理解”和“我建议你关注”的自然表达。

- [ ] **Step 3: 压缩 141 份参考资料的重复表达**

先写 CAN、存储、MQTT/网络、RT-Thread/STM32、前端监控和可跳过通用资料六个主题判断，再保留逐份索引：资料编号、文件名、短片段、主题、建议级别。不得删除任何编号。

- [ ] **Step 4: 验证总结覆盖和身份**

Expected:

- `DOC-001` 至 `DOC-208` 均出现且唯一。
- `来源文件：` 共 208 条。
- 至少出现 10 次自然的“我建议/我认为/我核对”表达。
- 不出现“作为技术指导，我”“AI 技术指导”“学生本人整理”。

### Task 4: 编写个人第一人称开发指导

**Files:**
- Create: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版\给研一同学的项目理解与开发指导.md`

**Interfaces:**
- Consumes: Task 3 的 README、资料阅读记录和 15 个附件。
- Produces: 连续的商家个人指导教程，并替代旧教程文件名。

- [ ] **Step 1: 编写交付方开场和总体理解**

说明我为何先让学生熟悉资料、我对四条主线的理解，以及当前 Windows 证据与实板缺口。

- [ ] **Step 2: 编写学习与运行部分**

用自然段和少量列表解释 sample、persist first、JSONL、MQTT、CAN、12/12、5/5/10；引用现有练习，不重复每章固定模板。

- [ ] **Step 3: 编写源码和后续开发部分**

说明我建议的源码阅读顺序、配置/恢复练习、实板替换顺序、需要导师提供的协议和汇报方式。

- [ ] **Step 4: 验证教程口吻和技术事实**

Expected:

- 文件名为 `给研一同学的项目理解与开发指导.md`。
- 旧名称在个人版中不存在。
- 包含 `12/12`、`5/5/10`、`0x300`、`0x301`、PUBACK、DBC、SocketCAN。
- 至少出现 15 次第一人称自然指导表达。
- 不虚构学生已经运行或理解。

### Task 5: 验证个人版并生成 ZIP

**Files:**
- Verify: 个人版 18 个文件
- Create: `D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版.zip`

**Interfaces:**
- Consumes: Tasks 2–4 的个人版目录。
- Produces: 验证通过、可正常展开的客户压缩包。

- [ ] **Step 1: 验证 UTF-8、相对链接和敏感信息**

检查 15 篇 Markdown 非空且为有效 UTF-8；遍历所有相对链接并确认目标存在；扫描真实密码、token、证书和未脱敏设备号。

- [ ] **Step 2: 验证 JSON 和 CAN 样例**

解析 `samples.jsonl` 和 `mqtt-outbox.jsonl`，确认 payload 一致；检查 CAN 两行分别为 `0x300`、`0x301`、DLC 8、16 位十六进制 data。

- [ ] **Step 3: 验证旧版未变化**

重新计算旧版 18 文件和旧 RAR 哈希，与 `D:\Codex\okmx8mm-old-package-baseline-20260721.tsv` 逐行比较。

Expected: `OLD_PACKAGE_UNCHANGED=PASS`。

- [ ] **Step 4: 创建并检查 ZIP**

```powershell
Compress-Archive -LiteralPath 'D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版' -DestinationPath 'D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版.zip' -CompressionLevel Optimal
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead('D:\研单\26.7.19\OKMX8MM传感器网关开发者指导-个人版.zip')
$entries = @($zip.Entries | Where-Object { $_.Name })
$zip.Dispose()
if ($entries.Count -ne 18) { throw "ZIP 文件数=$($entries.Count)" }
```

Expected: ZIP 中正好 18 个文件且包含顶层个人版目录。

### Task 6: Git 追溯、最终验证与推送

**Files:**
- Create: `docs/customer-personal-package-manifest.md`
- Track: `docs/superpowers/plans/2026-07-21-merchant-personal-guidance-package.md`

**Interfaces:**
- Consumes: 最终个人版和 ZIP。
- Produces: Git 可核验清单与远端提交。

- [ ] **Step 1: 写入 18 个文件与 ZIP 哈希**

manifest 包含身份、重写范围、旧版未变证明、18 个相对文件名及 SHA-256、ZIP SHA-256、208/208、链接、JSON/CAN 和敏感信息结果。

- [ ] **Step 2: 运行项目检查和 Windows 测试**

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
.\scripts\check-deliverables.ps1
.\scripts\build-windows.ps1 -Test
git diff --check
```

Expected: 交付检查通过；CTest 12/12，0 失败；`git diff --check` 无输出。

- [ ] **Step 3: 提交**

```powershell
git add docs/customer-personal-package-manifest.md docs/superpowers/plans/2026-07-21-merchant-personal-guidance-package.md
git diff --cached --check
git commit -m "docs: add personal merchant guidance package manifest"
```

- [ ] **Step 4: 推送并核对远端**

```powershell
git push origin feature/sensor-gateway-demo
git ls-remote origin refs/heads/feature/sensor-gateway-demo
```

Expected: 本地 HEAD 与远端 SHA 一致，工作树干净。
