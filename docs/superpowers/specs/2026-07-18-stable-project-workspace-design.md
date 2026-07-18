# OKMX8MM Sensor Gateway 稳定项目目录设计

## 目标

将当前隐藏的 Git linked worktree：

`okmx8mm-demo/.worktrees/sensor-gateway-demo`

迁移为后续长期更新和扩展使用的正式项目目录：

`D:\BaiduNetdiskDownload\别人的\我的资源\项目一\OKMX8MM-Sensor-Gateway`

迁移必须保留 `feature/sensor-gateway-demo` 分支、全部历史提交、ignored 执行记录以及当前尚未提交的审查修复。它只改变工作目录位置，不复制第二套代码，也不改变导师要求的功能范围。

## 选择的方案

使用 `git worktree move` 移动现有 linked worktree，而不是文件复制或新建空仓库。

这样只有一个活动开发副本，Git 能继续跟踪原仓库对象和分支，当前未提交修改也随工作目录一起保留。原始 `okmx8mm-demo` 主工作区继续保留 `main` 基线，新的正式目录用于功能分支开发。

## 安全边界

- 操作前分别验证源目录、目标父目录和目标目录的绝对路径。
- 目标目录必须不存在；不得覆盖任何已有文件夹。
- 使用 Git 自身移动 worktree，不使用递归复制后删除的方式。
- 移动前后保存并比较分支名、HEAD、`git status --short` 和未跟踪文件清单。
- 不执行 `git reset --hard`、强制 checkout、force push 或递归删除。
- 不启动或修改 VM、Linux、QEMU、开发板、真实 broker、CAN 总线或传感器。

## Git 回滚与远端备份

本地回滚由提交历史负责：功能修复完成并验证后形成一个聚焦提交，再创建易识别的里程碑标签。日常更新继续使用小步提交，避免把生成目录、工具缓存、运行数据和凭据纳入版本库。

当前仓库尚未配置 Git remote，因此本次不能在不知道目标平台和仓库地址的情况下擅自上传。迁移完成后，用户提供 GitHub、Gitee 或其他 Git 服务的空仓库 URL，再添加 `origin` 并首次推送 `feature/sensor-gateway-demo` 和里程碑标签。首次推送不得使用 `--force`，认证信息不得写入代码或文档。

## 迁移后目录职责

- `src/`：应用入口、配置和主运行流程。
- `modules/`：采集、存储、MQTT、CAN、工具以及保留模板模块。
- `tests/`：Windows 可执行单元测试和集成测试。
- `config/`：无真实凭据的演示配置。
- `scripts/`：工具引导、构建、运行和交付检查。
- `docs/`：开发、协议、接线、部署、验收和验证报告。
- `reference-manifest.md`：参考项目来源与复用边界。

新增功能继续按模块放入 `modules/<name>/`，同步添加测试与开发者文档；真实 Linux/板端适配以后作为单独授权阶段加入，不覆盖 Windows mock/file 实现。

## 验证标准

迁移后应满足：

1. `git rev-parse --show-toplevel` 返回新的正式目录。
2. 分支仍为 `feature/sensor-gateway-demo`，HEAD 与迁移前一致。
3. 迁移前后的已修改和未跟踪文件集合一致。
4. 原隐藏 worktree 路径不再存在，`git worktree list` 只登记新的正式目录。
5. 完成当前审查修复后重新执行干净 Windows 构建、全部 CTest、5-cycle 演示和交付检查，再提交里程碑。
6. 配置远端后可在远端看到功能分支和标签，并能通过普通 Git checkout/revert 回到任意已提交状态。

## 完成边界

本次只建立稳定开发目录和 Git 回滚/上传流程，不代表真实传感器、TF/SD、云 broker、CAN 硬件、ARM64、Linux 或开发板验收完成。
