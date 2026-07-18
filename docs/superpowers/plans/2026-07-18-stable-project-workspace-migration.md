# Stable Project Workspace Migration Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Move the active sensor gateway linked worktree into a stable project folder while preserving Git history, branch state, current repairs, and a safe rollback point.

**Architecture:** Git remains owned by the existing `okmx8mm-demo` common repository. The linked worktree is moved with `git worktree move` from the hidden `.worktrees` location to `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\OKMX8MM-Sensor-Gateway`; no second source copy or new repository is created. A pre-move tag anchors committed history, while exact before/after manifests verify that uncommitted work survived unchanged.

**Tech Stack:** Git linked worktrees, PowerShell 5.1, CMake/CTest project scripts.

## Global Constraints

- Preserve branch `feature/sensor-gateway-demo`, committed history, ignored execution records, modified files, and untracked source files.
- Do not overwrite an existing target directory.
- Do not use recursive copy/delete, `git reset --hard`, forced checkout, force push, or destructive cleanup.
- Do not start or modify VM, Linux, QEMU, the development board, a real broker, CAN hardware, or sensors.
- Do not upload until the user supplies an explicit remote repository URL.

---

### Task 1: Capture pre-move identity and rollback anchor

**Files:**
- Consume: current Git worktree metadata and working tree.
- Create: ignored evidence under `.superpowers/sdd/` only if needed by the execution worker.

**Interfaces:**
- Consumes: source worktree `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\okmx8mm-demo\.worktrees\sensor-gateway-demo`.
- Produces: recorded `HEAD`, branch, tracked modifications, untracked files, and tag `workspace-migration-anchor-20260718`.

- [ ] **Step 1: Verify absolute paths and target absence**

Run:

```powershell
$source = [IO.Path]::GetFullPath('D:\BaiduNetdiskDownload\别人的\我的资源\项目一\okmx8mm-demo\.worktrees\sensor-gateway-demo')
$parent = [IO.Path]::GetFullPath('D:\BaiduNetdiskDownload\别人的\我的资源\项目一')
$target = [IO.Path]::GetFullPath((Join-Path $parent 'OKMX8MM-Sensor-Gateway'))
if (-not (Test-Path -LiteralPath $source -PathType Container)) { throw 'Source worktree is missing.' }
if (Test-Path -LiteralPath $target) { throw 'Target directory already exists.' }
if (-not $target.StartsWith($parent + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) { throw 'Target escaped the intended parent.' }
```

Expected: exit 0; source exists, target does not exist, and target stays below the intended project directory.

- [ ] **Step 2: Capture worktree state in memory and inspect it**

Run:

```powershell
$beforeHead = git -C $source rev-parse HEAD
$beforeBranch = git -C $source branch --show-current
$beforeStatus = @(git -C $source status --porcelain=v1 -uall)
$beforeHead
$beforeBranch
$beforeStatus
```

Expected: HEAD resolves, branch is `feature/sensor-gateway-demo`, and the status list contains the in-progress final-review repairs.

- [ ] **Step 3: Create a committed-history rollback tag**

Run:

```powershell
git -C $source show-ref --verify --quiet refs/tags/workspace-migration-anchor-20260718
if ($LASTEXITCODE -eq 1) {
    git -C $source tag -a workspace-migration-anchor-20260718 -m 'Before stable workspace migration' $beforeHead
} elseif ($LASTEXITCODE -ne 0) {
    throw 'Unable to inspect rollback tag.'
}
git -C $source rev-parse workspace-migration-anchor-20260718^{commit}
```

Expected: the tag resolves to `$beforeHead`. Do not replace an existing tag.

### Task 2: Move the linked worktree

**Files:**
- Move: the complete linked worktree directory.
- Modify: Git worktree administrative metadata through Git itself.

**Interfaces:**
- Consumes: verified source/target paths and the existing linked worktree registration.
- Produces: stable project directory `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\OKMX8MM-Sensor-Gateway`.

- [ ] **Step 1: Move through the common repository**

Run from `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\okmx8mm-demo`:

```powershell
git worktree move -- $source $target
```

Expected: exit 0. Do not fall back to copy/delete if Git reports an error; preserve the error and diagnose it.

- [ ] **Step 2: Verify Git registered the new location**

Run:

```powershell
git worktree list --porcelain
git -C $target rev-parse --show-toplevel
```

Expected: the feature branch is registered at the new target; the old hidden path is absent from the worktree list.

### Task 3: Prove the move preserved all development state

**Files:**
- Read: Git metadata and project files at the new target.

**Interfaces:**
- Consumes: `$beforeHead`, `$beforeBranch`, and `$beforeStatus`.
- Produces: exact before/after equality evidence.

- [ ] **Step 1: Compare identity and status**

Run:

```powershell
$afterHead = git -C $target rev-parse HEAD
$afterBranch = git -C $target branch --show-current
$afterStatus = @(git -C $target status --porcelain=v1 -uall)
if ($afterHead -ne $beforeHead) { throw 'HEAD changed during migration.' }
if ($afterBranch -ne $beforeBranch) { throw 'Branch changed during migration.' }
if (Compare-Object $beforeStatus $afterStatus) { throw 'Working tree contents changed during migration.' }
if (Test-Path -LiteralPath $source) { throw 'Old worktree directory still exists.' }
```

Expected: exit 0 with exact HEAD, branch, and status equality; old path absent.

- [ ] **Step 2: Verify rollback tag and remote state**

Run:

```powershell
git -C $target rev-parse workspace-migration-anchor-20260718^{commit}
git -C $target remote -v
```

Expected: tag resolves to the migration HEAD; remote list is empty until the user supplies a repository URL.

- [ ] **Step 3: Run the current Windows test gate without claiming unfinished fixes complete**

Run:

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
& (Join-Path $target 'scripts\build-windows.ps1') -Test
```

Expected: record the actual build/CTest result. If tests fail, preserve the migrated worktree and report the failures; do not reset or discard the in-progress changes.

### Task 4: Configure remote backup after receiving the URL

**Files:**
- Modify: local Git remote configuration only after explicit user input.

**Interfaces:**
- Consumes: an explicit GitHub, Gitee, or other Git remote URL supplied by the user.
- Produces: remote `origin`, uploaded feature branch, and uploaded rollback tag.

- [ ] **Step 1: Add and verify the remote**

Run only after the user supplies `$remoteUrl`:

```powershell
git -C $target remote add origin $remoteUrl
git -C $target remote get-url origin
```

Expected: the printed URL exactly matches the user-supplied repository. Do not place credentials in the URL.

- [ ] **Step 2: Push without rewriting history**

Run:

```powershell
git -C $target push -u origin feature/sensor-gateway-demo
git -C $target push origin workspace-migration-anchor-20260718
```

Expected: both pushes succeed without `--force`. If authentication or repository permissions fail, report the exact Git error and leave local history unchanged.

---

## Self-Review Record

- Spec coverage: stable path, one active copy, Git history, dirty-state preservation, rollback, remote upload boundary, and hardware exclusions each map to a task.
- Scope: migration and remote backup are one workflow; no source behavior changes are included.
- Placeholder scan: no incomplete implementation placeholders are present.
- Command consistency: `$source`, `$parent`, `$target`, `$beforeHead`, `$beforeBranch`, and `$beforeStatus` are defined before use.
