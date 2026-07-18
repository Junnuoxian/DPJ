# Beginner Onboarding Package Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Create a beginner-friendly Chinese learning package under `D:\研单\26.7.19` that lets a new learner understand and run the Windows sensor-gateway Demo before reading the full developer documentation.

**Architecture:** The package is a curated learning layer, not a second source tree. It links to the stable project and GitHub branch as the source of truth, teaches one data path through four task-driven examples, and includes only redacted static output samples. A tracked manifest in the project records package scope and validation so future updates can be reconciled.

**Tech Stack:** Markdown, PowerShell 5.1 verification, JSON Lines, current C11/CMake Demo documentation.

## Global Constraints

- Deliver to `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料`.
- Use Chinese suitable for a learner with no embedded Linux, MQTT, CAN, CMake, JSONL, CRC, or SocketCAN background.
- Keep `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\OKMX8MM-Sensor-Gateway` and `Junnuoxian/DPJ:feature/sensor-gateway-demo` as the only source of truth; do not copy the source tree.
- Every runnable example must state purpose, prerequisites, exact command, expected output, artifact meaning, source files, common errors, boundary, and recovery.
- Static samples must be parseable, match current codecs, and contain no real password, token, account, endpoint, private IP, or device serial number.
- Do not start or modify VM, Linux, QEMU, the development board, a real broker, CAN hardware, sensors, or a TF card.
- Current verified Windows evidence is 12/12 CTest and a fresh 5-cycle result of samples=5, MQTT=5, CAN=10, with all three error counters at 0.

---

### Task 1: Establish the package entry point and project map

**Files:**
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\README.md`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\00-从这里开始.md`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\01-项目全景与数据流.md`

**Interfaces:**
- Consumes: current project README, developer guide, verified commit `c3bbec3`, and package design `f1c6250`.
- Produces: one obvious entry point, a 30-minute route, and the vocabulary-free data-flow model used by later documents.

- [ ] **Step 1: Verify the target boundary**

Run:

```powershell
$parent = [IO.Path]::GetFullPath('D:\研单\26.7.19')
$target = [IO.Path]::GetFullPath((Join-Path $parent 'OKMX8MM-Sensor-Gateway-新手资料'))
if (-not $target.StartsWith($parent + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) { throw 'Target escaped the requested directory.' }
if (Test-Path -LiteralPath $target) { throw 'Target already exists; inspect before writing.' }
```

Expected: target is a new child of the exact directory requested by the user.

- [ ] **Step 2: Write `README.md`**

Include these exact sections: `这是什么`, `先看哪几个文件`, `30 分钟路线`, `一条数据的结果`, `当前能证明什么`, `当前不能证明什么`, `正式项目入口`, `材料版本`. State verified code commit `c3bbec3` and link the local project plus GitHub branch.

- [ ] **Step 3: Write `00-从这里开始.md`**

Create a timed route: 0–5 minutes understand the task; 5–15 run Demo; 15–22 inspect three outputs; 22–27 trace one sample; 27–30 complete the self-check. Explain that no Linux or board action is needed.

- [ ] **Step 4: Write `01-项目全景与数据流.md`**

Include one Mermaid flow showing `ADC mock -> Storage -> MQTT pending log + CAN trace`, the persist-first rule, failure isolation, and a six-row table mapping each stage to its source file, output, and current real/mock status.

- [ ] **Step 5: Verify the entry documents**

Run a PowerShell content check requiring `12/12`, `5/5/10`, `c3bbec3`, `Windows`, `尚未实测`, `src/app_runtime.c`, and the Mermaid code fence.

Expected: every required concept is present and the files contain no `TBD`, `TODO`, or `FIXME`.

### Task 2: Build the source/document navigation layer

**Files:**
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\02-资料导航.md`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\03-新手术语表.md`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\04-导师要求与当前完成度.md`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\05-源码阅读顺序.md`

**Interfaces:**
- Consumes: current seven-document set, `reference-manifest.md`, local Forlinx material tree, the Yuque URL, and two read-only reference projects.
- Produces: a staged reading order and an honest completion matrix.

- [ ] **Step 1: Write `02-资料导航.md`**

Group links under `先看`, `遇到问题再看`, `上板前再看`, and `参考工程只读`. For every item give: purpose, when to read, what not to execute yet, and an absolute local link or HTTPS URL. Include all seven maintained documents, `reference-manifest.md`, the OKMX8MM-C Linux 6.1.36 folder, the provided Yuque entry, `China-STM32F407-ATK-EXPLORER`, and `data-collector-1`.

- [ ] **Step 2: Write `03-新手术语表.md`**

Define at least 25 terms in plain Chinese: development board, sensor, ADC, RS485, Modbus RTU, CRC16, TF/SD, JSON/JSONL, cursor, sequence, durable, MQTT, broker, topic, QoS 1, pending log, PUBACK, CAN, bitrate, CAN ID, DLC, big-endian, DBC, mock, sink, CMake, CTest, ARM64, SocketCAN, and systemd. Each definition must answer “在本项目里有什么用”.

- [ ] **Step 3: Write `04-导师要求与当前完成度.md`**

Create a table with four main goals: acquisition, TF/SD storage, cloud MQTT, mine-truck CAN. For each record current Windows implementation, available evidence, missing real input, board-phase acceptance, and status `Windows Demo 已完成 / 实机未验收`. Include retained disabled modules as a separate row.

- [ ] **Step 4: Write `05-源码阅读顺序.md`**

Give a beginner order: `sensor_sample.h`, `demo.ini`, `main.c/app_cli.c`, `app_runtime.c`, ADC, storage, MQTT, CAN, tests, then disabled templates. For every stop include “先看什么”, “暂时跳过什么”, and one question the learner should be able to answer.

- [ ] **Step 5: Verify all local navigation targets**

Use `Test-Path -LiteralPath` for every absolute local target listed in `02-资料导航.md`.

Expected: zero missing maintained project documents, reference projects, or board-material roots.

### Task 3: Create four task-driven examples

**Files:**
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\examples\01-第一次运行Demo.md`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\examples\02-跟踪一条传感器数据.md`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\examples\03-安全修改配置.md`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\examples\04-重启与恢复.md`

**Interfaces:**
- Consumes: current scripts, config, runtime behavior, protocol guide, and verified output shapes.
- Produces: four executable Windows learning exercises with rollback instructions.

- [ ] **Step 1: Write the first-run example**

Use exact commands to enter the stable project, set process-only execution policy, run `scripts\run-demo.ps1 -Cycles 5`, count output lines, and parse JSON. Expected values are 12/12 tests and 5/5/10 outputs. Explain the first-run tool download and common `PSSecurityException`/CMake cache cases.

- [ ] **Step 2: Write the one-sample trace example**

Use one sanitized sample to map `timestamp`, `sequence`, `validChannels`, `values`, and `quality` through sample JSON, MQTT envelope/topic, CAN `0x300`, and CAN `0x301`. Point to the exact codec/runtime source and tests.

- [ ] **Step 3: Write the safe-config example**

Require the learner to copy `config/demo.ini` to `test-output/beginner/demo-copy.ini`, modify only `model`, `serial_number`, `sample_interval_ms`, and `storage_root`, run 2 cycles with the copied config, and leave the official config untouched. Include cleanup limited to `test-output/beginner` after absolute-path verification.

- [ ] **Step 4: Write the restart/recovery example**

Use an isolated copied config and storage root. Run 2 cycles, rerun 3 cycles, then prove samples/outbox persist and sequences continue 0..4. Explain that the local cursor proves durable storage recovery, not MQTT Broker PUBACK.

- [ ] **Step 5: Verify example completeness**

For every example require the headings `学习目标`, `前置条件`, `操作步骤`, `预期结果`, `对应源码`, `常见错误`, `验证边界`, and `恢复/清理`.

Expected: four examples pass the structural check and never instruct modification of the official `config/demo.ini`.

### Task 4: Add redacted static outputs and learner checklists

**Files:**
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\examples\sample-output\samples.jsonl`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\examples\sample-output\mqtt-outbox.jsonl`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\examples\sample-output\can-trace.log`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\checklists\30分钟学习检查表.md`
- Create: `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料\checklists\向导师汇报前检查表.md`

**Interfaces:**
- Consumes: canonical codec examples and acceptance boundaries.
- Produces: safe offline examples and self-assessment gates.

- [ ] **Step 1: Write one canonical sample line**

Use sequence 0, `validChannels` 63, six bounded integer values, and quality 0. The line must parse with `ConvertFrom-Json`.

- [ ] **Step 2: Write the matching MQTT line**

Use QoS 1, topic `/system/device/QSYJC-B-06/<redacted-serial>/adc/post/bin`, and a payload byte-for-byte equivalent to the sample object.

- [ ] **Step 3: Write two matching CAN trace lines**

Include sequence 0, IDs `0x300` and `0x301`, DLC 8, and sixteen uppercase hexadecimal payload characters per frame.

- [ ] **Step 4: Write both checklists**

The 30-minute checklist asks the learner to explain the four-stage goal, 5/5/10, one sample, sequence, QoS 1, and mock-versus-real boundary. The tutor checklist separates verified Windows evidence from missing sensor register map, TF behavior, broker/TLS account, DBC/bitrate/hardware, Linux permission, and long-run evidence.

- [ ] **Step 5: Validate samples and sensitive-data hygiene**

Parse both JSONL files with `ConvertFrom-Json -ErrorAction Stop`; check two CAN lines and both IDs; scan the package for real-password/token/private-key patterns, old server names, fixed private IPs, and unredacted device identifiers.

Expected: JSON parse succeeds, CAN check succeeds, and sensitive-data scan returns zero actionable matches.

### Task 5: Validate the complete package and record provenance

**Files:**
- Create: `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\OKMX8MM-Sensor-Gateway\docs\beginner-package-manifest.md`
- Verify: all files under `D:\研单\26.7.19\OKMX8MM-Sensor-Gateway-新手资料`.

**Interfaces:**
- Consumes: Tasks 1–4 outputs and current Git metadata.
- Produces: a reproducible inventory with SHA-256 and an update rule.

- [ ] **Step 1: Check package structure and headings**

Require exactly the designed 16 files, non-empty UTF-8 Markdown, all example headings, and zero placeholder markers.

- [ ] **Step 2: Check local links and runnable commands**

Validate every absolute local path. Run only safe read/build commands needed to verify examples; do not execute Linux/board sections.

- [ ] **Step 3: Generate SHA-256 inventory**

Use `Get-FileHash -Algorithm SHA256` for each package file and record relative path, hash, source commit `c3bbec3`, package design commit `f1c6250`, target path, and update instructions in `docs/beginner-package-manifest.md`.

- [ ] **Step 4: Run project and Git hygiene gates**

Run `scripts\check-deliverables.ps1`, `git diff --check`, and `git status --short`; verify no package output was accidentally added below the source tree except the manifest.

- [ ] **Step 5: Commit and push the manifest**

```powershell
git add docs/beginner-package-manifest.md docs/superpowers/plans/2026-07-19-beginner-onboarding-package.md
git commit -m "docs: add beginner onboarding package manifest"
git push origin feature/sensor-gateway-demo
```

Expected: local and remote feature-branch HEAD match, the package remains at the requested `D:\研单\26.7.19` location, and the source worktree is clean.

---

## Self-Review Record

- Spec coverage: entry route, data flow, document map, glossary, completion matrix, source order, four examples, samples, two checklists, version/provenance, and all safety boundaries map to Tasks 1–5.
- Scope: one learning package references three source groups but does not modify their implementations.
- Placeholder scan: no incomplete implementation placeholders are present.
- Consistency: all tasks use the same target path, stable project path, verified code commit, 12/12 and 5/5/10 evidence, and Windows-only execution boundary.
