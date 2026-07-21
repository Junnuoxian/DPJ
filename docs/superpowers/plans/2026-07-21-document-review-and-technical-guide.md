# 全部资料熟悉与技术指导教程实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 在任何项目操作之前，完整登记并阅读 `项目一` 下全部文档类文件，生成带原文片段、来源文件名和技术指导归纳的资料总结，再生成一份 60～90 分钟可完成首轮学习的技术指导主教程。

**Architecture:** 工作分为“清点—提取—归纳—教程—验收”五段。原始资料保持只读，混合格式只转换到临时工作区；最终学习包只新增两份 Markdown，并更新 README。直接相关资料详细归纳，第三方随附资料逐份登记但简要说明。

**Tech Stack:** Windows PowerShell、`rg`、Microsoft MarkItDown、Defuddle、Markdown、Git、SHA-256。

## Global Constraints

- 原始资料根目录为 `D:\BaiduNetdiskDownload\别人的\我的资源\项目一`，所有原始文件只读，不修改、不移动。
- 最终学习包位于 `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料`。
- 面向新手的 Markdown 正文不得显示 `D:\研单\26.7.19\` 前缀；内部导航使用文件名或相对链接。
- 每份本地文档都必须有一条记录，记录只写来源文件名，不写完整绝对来源路径。
- 同名文件由“资料组”标题和用途说明区分。
- 原文片段保持原意并控制在理解所需的最短范围；归纳与引用分开。
- 无法可靠提取正文的文件标记为“已登记，正文提取受限”，不得编造摘要。
- 不启动 VM、Linux、QEMU、开发板、真实 Broker、真实传感器或 CAN 总线。
- 不修改 C 源码、协议编码或模块行为。
- 最终提交推送到 `feature/sensor-gateway-demo`。

## File Structure

- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\00-全部资料摘录与总结.md` — 全量资料登记、代表性片段和技术指导归纳。
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\新手上路-技术指导完整教程.md` — 连续的新手带练教程。
- Modify: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\README.md` — 将资料熟悉阶段列为第一入口。
- Modify: `docs/beginner-package-manifest.md` — 记录最终文件列表、哈希和验证结果。
- Temporary: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\.analysis-work\` — 转换缓存和清单；验收后安全删除。

---

### Task 1: 冻结全量文档清单并分类

**Files:**
- Create temporary: `.analysis-work\inventory.tsv`
- Create temporary: `.analysis-work\inventory-summary.txt`

**Interfaces:**
- Consumes: `项目一` 下当前文件树。
- Produces: 每个文档的绝对读取路径、扩展名、资料组、大小和 SHA-256；后续所有任务以此清单为完成基准。

- [ ] **Step 1: 创建临时工作区并验证边界**

```powershell
$package = (Resolve-Path -LiteralPath 'D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料').Path
$work = Join-Path $package '.analysis-work'
$fullWork = [IO.Path]::GetFullPath($work)
if (-not $fullWork.StartsWith($package + '\', [StringComparison]::OrdinalIgnoreCase)) {
    throw '临时工作区不在学习包内。'
}
New-Item -ItemType Directory -Path $fullWork -Force | Out-Null
```

Expected: `.analysis-work` 位于学习包内部。

- [ ] **Step 2: 枚举全部支持格式**

```powershell
$source = 'D:\BaiduNetdiskDownload\别人的\我的资源\项目一'
$pattern = '(?i)\.(md|txt|pdf|doc|docx|xls|xlsx|ppt|pptx|html|htm|csv|json|ini|yaml|yml)$'
$files = @(rg --files $source | Where-Object { $_ -match $pattern } | Sort-Object -Unique)
if ($files.Count -eq 0) { throw '没有找到文档。' }
```

Expected: 数量不小于设计阶段发现的 207；若数量变化，以实际清单为准并在总结中说明日期。

- [ ] **Step 3: 生成包含分类与哈希的临时清单**

资料组按路径特征映射为：正式项目、OKMX8MM-C 软件资料、OKMX8MM-C 硬件资料、监测终端需求、STM32/RT-Thread 参考工程、数据采集参考工程、旧 Demo 设计资料、其他。

```powershell
$rows = foreach ($path in $files) {
    $group = switch -Regex ($path) {
        'OKMX8MM-Sensor-Gateway' { '正式项目'; break }
        'OKMX8MM-C_Linux6\.1\.36' { 'OKMX8MM-C 软件资料'; break }
        '硬件资料-|产品资料发布记录' { 'OKMX8MM-C 硬件资料'; break }
        '监测终端嵌入式软件功能详解' { '监测终端需求'; break }
        'China-STM32F407' { 'STM32/RT-Thread 参考工程'; break }
        'data-collector-1' { '数据采集参考工程'; break }
        '\\okmx8mm-demo\\' { '旧 Demo 设计资料'; break }
        default { '其他' }
    }
    [PSCustomObject]@{
        Group = $group
        Name = [IO.Path]::GetFileName($path)
        Extension = [IO.Path]::GetExtension($path).ToLowerInvariant()
        Bytes = (Get-Item -LiteralPath $path).Length
        Sha256 = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
        ReadPath = $path
    }
}
$rows | Export-Csv -LiteralPath (Join-Path $work 'inventory.tsv') -Delimiter "`t" -NoTypeInformation -Encoding UTF8
```

Expected: `inventory.tsv` 行数等于 `$files.Count`，且每行 SHA-256 为 64 个十六进制字符。

- [ ] **Step 4: 验证清单没有漏项或重复项**

```powershell
$inventory = @(Import-Csv -LiteralPath (Join-Path $work 'inventory.tsv') -Delimiter "`t")
if ($inventory.Count -ne $files.Count) { throw '清单数量不一致。' }
if (@($inventory.ReadPath | Group-Object | Where-Object Count -gt 1).Count -ne 0) { throw '清单存在重复路径。' }
$inventory | Group-Object Group | Sort-Object Name | ForEach-Object { "{0}: {1}" -f $_.Name,$_.Count } |
    Set-Content -LiteralPath (Join-Path $work 'inventory-summary.txt') -Encoding UTF8
```

Expected: 没有漏项、重复项或空资料组。

### Task 2: 提取直接相关的核心资料

**Files:**
- Create temporary: `.analysis-work\extracts\core\*.md`
- Create temporary: `.analysis-work\core-review.tsv`

**Interfaces:**
- Consumes: Task 1 的 `inventory.tsv`。
- Produces: 正式项目、监测终端需求、板卡手册、产品记录、引脚表和原理图的可读文本与人工归纳要点。

- [ ] **Step 1: 筛选核心资料**

筛选资料组：正式项目、OKMX8MM-C 软件资料、OKMX8MM-C 硬件资料、监测终端需求、旧 Demo 设计资料；同时包含项目根目录的 `OKMX8MM-C_资料与Demo实施整理.md`。

Expected: 每份筛选结果都能在 `inventory.tsv` 中找到，且没有把芯片数据手册误当作必读主线。

- [ ] **Step 2: 直接读取纯文本格式**

对 `.md`、`.txt`、`.json`、`.ini`、`.yml`、`.yaml`、`.csv` 使用严格 UTF-8 优先读取；失败时记录实际编码问题，不覆盖原件。

Expected: 每份文件得到标题/首个有效片段、关键主题和读取状态。

- [ ] **Step 3: 用 MarkItDown 转换 PDF、DOCX 和 XLSX**

```powershell
$converter = 'C:\Users\Administrator\.codex\skills\markitdown\scripts\convert.py'
$package = 'D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料'
$work = Join-Path $package '.analysis-work'
$inventory = @(Import-Csv -LiteralPath (Join-Path $work 'inventory.tsv') -Delimiter "`t")
$coreGroups = @('正式项目','OKMX8MM-C 软件资料','OKMX8MM-C 硬件资料','监测终端需求','旧 Demo 设计资料')
$coreRows = @($inventory | Where-Object {
    $_.Group -in $coreGroups -or $_.Name -eq 'OKMX8MM-C_资料与Demo实施整理.md'
})
$outDir = Join-Path $work 'extracts\core'
New-Item -ItemType Directory -Path $outDir -Force | Out-Null
foreach ($row in $coreRows | Where-Object Extension -in @('.pdf','.doc','.docx','.xls','.xlsx','.ppt','.pptx','.html','.htm')) {
    $output = Join-Path $outDir ($row.Sha256.Substring(0,16) + '.md')
    python $converter $row.ReadPath -o $output
    if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $output) -or (Get-Item -LiteralPath $output).Length -eq 0) {
        "extract_limited`t$($row.Name)" | Add-Content -LiteralPath (Join-Path $work 'core-extract-errors.tsv') -Encoding UTF8
    }
}
```

对每个混合格式文件逐一执行，并检查生成 Markdown 不是空文件。复杂表格和扫描 PDF 只把转换文本作为工作表示，关键接口、版本号和引脚含义需对照原文件标题与表头。

Expected: 成功文件有非空摘录；失败文件在 `core-review.tsv` 中标记 `extract_limited` 和具体原因。

- [ ] **Step 4: 形成核心资料四项归纳**

每份资料记录：主要内容、与本项目的关系、新手需要掌握的重点、暂时可以跳过的部分；禁止把“手册支持某接口”推断为“当前项目已完成该接口”。

Expected: 所有核心资料都有四项归纳或明确的提取受限说明。

### Task 3: 提取参考工程与第三方随附资料

**Files:**
- Create temporary: `.analysis-work\extracts\reference\*.md`
- Create temporary: `.analysis-work\reference-review.tsv`

**Interfaces:**
- Consumes: Task 1 中尚未处理的文档。
- Produces: 每个参考/第三方文档的一条代表性片段、简要用途和相关性等级。

- [ ] **Step 1: 处理 STM32/RT-Thread 参考工程文档**

按 CAN、文件系统/FatFs、MQTT/网络、USB、RT-Thread 内核、构建日志和第三方包分组。每份文件至少登记一个真实标题或代表性片段，并标注 `直接参考`、`背景参考` 或 `当前可跳过`。

Expected: 包含重复名称的 README 时，由上层资料组和主题小节区分，不写绝对路径。

- [ ] **Step 2: 处理 data-collector-1 文档和配置**

重点识别采集、监控、图表、客户端与配置用途；JSON/HTML 只截取能说明组件身份的标题、描述或配置字段，不复制构建产物全文。

Expected: 不把前端 manifest、robots.txt 或 package lock 当作当前嵌入式实现证据。

- [ ] **Step 3: 处理芯片数据手册和板级原理图**

每份数据手册至少登记器件名称/文档标题和它在板卡中的可能角色。除非原理图或产品手册明确建立关系，否则使用“可能相关/需对照原理图确认”，不下确定结论。

Expected: 31 份 PDF 和 5 份 XLSX 均有成功摘录或 `正文提取受限` 记录。

- [ ] **Step 4: 验证覆盖率**

将 `core-review.tsv` 与 `reference-review.tsv` 的 `ReadPath` 合并，与 `inventory.tsv` 做集合差异。

Expected: 未覆盖数量为 0；多覆盖数量为 0。

### Task 4: 整理语雀在线资料入口

**Files:**
- Create temporary: `.analysis-work\yuque-review.md`

**Interfaces:**
- Consumes: `https://forlinx-book.yuque.com/okypkp/okmx8mm`。
- Produces: 可公开访问的页面标题、目录主题和访问限制说明；只作为本地资料的补充。

- [ ] **Step 1: 使用 Defuddle 提取公开页面**

```powershell
$work = 'D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\.analysis-work'
$yuqueOut = Join-Path $work 'yuque-review.md'
defuddle parse 'https://forlinx-book.yuque.com/okypkp/okmx8mm' --md -o $yuqueOut
if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $yuqueOut) -or (Get-Item -LiteralPath $yuqueOut).Length -eq 0) {
    '在线正文访问受限' | Set-Content -LiteralPath $yuqueOut -Encoding UTF8
}
```

Expected: 成功时得到非空 Markdown；如登录或反爬限制导致失败，记录“在线正文访问受限”，改用本地正式资料，不绕过权限。

- [ ] **Step 2: 限制在线原文引用**

单个网页只保留很短的代表性摘录，来源使用页面标题，不写本地绝对路径；归纳中明确在线内容的获取日期和访问状态。

Expected: 不复制整页在线文档，不包含登录信息或 cookie。

### Task 5: 生成《全部资料摘录与总结》

**Files:**
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\00-全部资料摘录与总结.md`

**Interfaces:**
- Consumes: Tasks 1–4 的清单、摘录和归纳。
- Produces: 后续主教程的事实基础和学习入口。

- [ ] **Step 1: 写入技术指导导读与统计**

包含整理日期、实际文件总数、格式分布、资料组分布、阅读顺序、状态标签说明和“先熟悉后操作”边界。

- [ ] **Step 2: 按资料组写入逐份记录**

每条必须使用：文档名称、代表性原文片段、`来源文件：`、技术指导归纳四项。正文只出现文件名；不得出现 `D:\研单\26.7.19\`。

- [ ] **Step 3: 写入跨资料归纳**

汇总：课题目标、板卡能力、现有工程主链路、可复用参考、当前完成度、缺失协议、实机阶段风险和建议阅读优先级。

- [ ] **Step 4: 验证逐份覆盖**

建立文档内的来源文件计数，并结合资料组处理同名文件，验证记录数等于 `inventory.tsv` 行数；抽查每个资料组至少两条记录与原文相符。

Expected: 覆盖率 100%，提取受限项有明确说明，正文无绝对来源路径。

### Task 6: 生成《新手上路—技术指导完整教程》

**Files:**
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\新手上路-技术指导完整教程.md`

**Interfaces:**
- Consumes: Task 5 总结、现有学习包、正式项目源码与测试证据。
- Produces: 12 章、60～90 分钟首轮可读的连续教程。

- [ ] **Step 1: 编写第 1～3 章**

技术指导开场、一句话理解课题、开发板和资料体系；明确先完成资料熟悉，不运行硬件。

- [ ] **Step 2: 编写第 4～6 章**

完整数据流、基础概念和项目结构；加入 Mermaid、目录树、sample 字段表与完成检查。

- [ ] **Step 3: 编写第 7～10 章**

Windows Demo、安全归档、`12/12`、`5/5/10`、一条数据追踪、配置副本和重启恢复；命令复用已验证练习，不操作 Linux 或开发板。

- [ ] **Step 4: 编写第 11～12 章**

Windows Demo 到开发板的替换边界、所需协议、建议联调顺序、验收证据、导师汇报模板和下一阶段清单。

- [ ] **Step 5: 验证教学组件**

操作章节必须包含技术指导讲解、核心结论、操作、预期结果、误区和完成标准；概念章节必须包含讲解、核心结论、设计原因、误区和完成标准。

Expected: 12 章齐全，状态始终区分 Windows 已验证、模板未实测、等待正式输入。

### Task 7: 更新入口和 Git 追溯清单

**Files:**
- Modify: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\README.md`
- Modify: `docs/beginner-package-manifest.md`

**Interfaces:**
- Consumes: Tasks 5–6 的最终文档。
- Produces: 新手第一入口和可复核 SHA-256 清单。

- [ ] **Step 1: 更新 README 阅读顺序**

将 `00-全部资料摘录与总结.md` 设为第一阶段，将 `新手上路-技术指导完整教程.md` 设为第二阶段，原专题资料作为深入链接。

- [ ] **Step 2: 重新计算学习包全文件哈希**

```powershell
$package = 'D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料'
Get-ChildItem -LiteralPath $package -Recurse -File |
    Where-Object { $_.FullName -notmatch '\\.analysis-work\\' } |
    Sort-Object FullName |
    ForEach-Object { Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256 }
```

Expected: 最终文件数量为原 16 个加 2 个新文档，即 18；README 是修改而不是新增。

- [ ] **Step 3: 更新 manifest**

写入 18 个相对文件名和 SHA-256、实际遍历文档数量、覆盖率、提取受限数量、链接验证、JSON/CAN 和脱敏结果。

### Task 8: 完整验收、清理、提交和推送

**Files:**
- Verify: 学习包 18 个最终文件
- Remove temporary: `.analysis-work\`
- Commit: `docs/beginner-package-manifest.md` 和本实施计划

**Interfaces:**
- Consumes: 所有最终交付物。
- Produces: 可复核、远端已推送的完成状态。

- [ ] **Step 1: 验证 Markdown 和内容边界**

检查 UTF-8、非空、相对链接、12 章、逐份资料覆盖、无占位符、无 `D:\研单\26.7.19\` 前缀、无真实凭据。

- [ ] **Step 2: 验证静态样例不变**

解析 Storage 与 MQTT JSON，确认 payload 一致；检查 CAN 仍为 `0x300`、`0x301`、DLC 8、16 位十六进制 data。

- [ ] **Step 3: 运行正式项目文档检查**

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
.\scripts\check-deliverables.ps1
git diff --check
```

Expected: `Deliverable check passed`；`git diff --check` 无输出。

- [ ] **Step 4: 安全删除临时工作区**

解析 `.analysis-work` 绝对路径，确认它严格位于学习包根目录下且目录名准确，再用 PowerShell `Remove-Item -LiteralPath $resolved -Recurse -Force` 删除。删除后重新确认最终文件数为 18。

- [ ] **Step 5: 提交追溯清单**

```powershell
git add docs/beginner-package-manifest.md docs/superpowers/plans/2026-07-21-document-review-and-technical-guide.md
git diff --cached --check
git commit -m "docs: add document review and beginner guide manifest"
```

- [ ] **Step 6: 推送并核对远端**

```powershell
git push origin feature/sensor-gateway-demo
git ls-remote origin refs/heads/feature/sensor-gateway-demo
```

Expected: 本地 `git rev-parse HEAD` 与远端分支 SHA 完全一致，工作树干净。
