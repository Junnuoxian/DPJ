# 构建与部署指南

本文把已在 Windows 验证的命令与尚未执行的 Linux/开发板步骤分开。在本项目当前阶段，没有启动 VM、没有运行 SDK、没有复制到板卡，也没有安装 systemd service。

## Windows 构建（已验证）

### 前置条件

- 64 位 Windows 与 PowerShell 5.1+。
- 首次执行时能访问下面的锁定 URL。
- 命令都在包含 `CMakeLists.txt` 的工程根目录执行。

若终端提示 `running scripts is disabled`，可先在当前 PowerShell 进程中执行一次：

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
```

这是临时进程级设置，关闭窗口后失效；不要为本 Demo 改动机器或用户级持久 execution policy。

`scripts/bootstrap-tools.ps1` 仅使用以下固定版本：

- Zig 0.14.1: <https://ziglang.org/download/0.14.1/zig-x86_64-windows-0.14.1.zip>
- CMake 4.3.3: <https://github.com/Kitware/CMake/releases/download/v4.3.3/cmake-4.3.3-windows-x86_64.zip>
- Ninja 1.12.1: <https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip>

归档 SHA-256 分别为：Zig `554F5378228923FFD558EAC35E21AF020C73789D87AFEABF4BFD16F2E6FEED2C`、CMake `935ADE9E5E8723583C07F44C5592CEA2A1C8F65C56CA7E07B34C025C880E0BD6`、Ninja `F550FEC705B6D6FF58F2DB3C374C2277A37691678D6ABA463ADCBB129108467A`。引导脚本在解压前校验归档哈希，在 `.tools/.staging` 完成解压和精确版本探测后才同卷重命名到 `.tools/zig`、`.tools/cmake` 和 `.tools/ninja`，并生成 `.tools/bin/zig-cc.cmd`。它不会查询 `latest` 哈希，也不需要把工具全局安装到 `PATH`。

### 精确命令

**Clean build（删除并重建 `build/windows`）：**

```powershell
.\scripts\build-windows.ps1 -Clean
```

**Focused test（例：只运行 CAN codec；先确保已构建）：**

```powershell
.\.tools\cmake\bin\ctest.exe --test-dir .\build\windows -R '^can_codec$' --output-on-failure
```

**Full test（配置、构建并运行全部 12 个 CTest）：**

```powershell
.\scripts\build-windows.ps1 -Test
```

**Demo（构建+全量测试通过后运行 5 周期）：**

```powershell
.\scripts\run-demo.ps1 -Cycles 5
```

**文档/交付结构检查：**

```powershell
.\scripts\check-deliverables.ps1
```

`build-windows.ps1 -Test` 对应的底层构建目录为 `build/windows`，可执行文件为 `build/windows/okmx8mm-demo.exe`。`run-demo.ps1` 会将完整的 `config/demo.ini` 路径和 `--cycles` 传给程序；不建议新手手写更长的直接命令。

### 如何读结果

- CTest 应报告 12 个测试且 0 失败：原 9 项加 `storage_recovery`、`bootstrap_script` 和 `cli_unicode`；最后一项使用真实进程验证 Windows 中文绝对配置路径。
- 5 周期 Demo 的标准输出摘要应包含 `acquired=5 stored=5 mqtt_published=5 can_frames_sent=10`。
- 运行产物位于配置的 `storage_root`，默认是 `runtime-data`；详见 README 的“输出路径”。

## Linux/ARM64 信息整理，不执行

目标是 OKMX8MM-C 的 AArch64/ARM64 Linux。板卡资料显示有 Linux 4.14.78 和 Linux 6.1.36 两套资料，不能仅凭文档猜测板上当前系统。本项目后续默认评估与板上 Linux 6.1.36 完全匹配的飞凌 SDK，但仓库中没有已核对的 SDK 文件名，因此本文不虚构下载包名、environment script 名称或工具链前缀。

官方资料入口（用于后续核对，本任务未在 VM/板卡中打开执行）：

- [OKMX8MM-C 在线资料目录](https://forlinx-book.yuque.com/okypkp/okmx8mm)
- [Linux 6.1.36 开发板介绍](https://forlinx-book.yuque.com/okypkp/okmx8mm/5ee696c611c48658facd5a2abffde936)
- [Linux 6.1.36 编译手册](https://forlinx-book.yuque.com/okypkp/okmx8mm/35a8f174239eb9dab85491ecd2d60f33)
- [Linux 6.1.36 系统设置与自启动](https://forlinx-book.yuque.com/okypkp/okmx8mm/3130e1d07faf7ccf400752d2a52a6357)

## Linux/ARM64 授权后执行（尚未执行）

下面是协议交接顺序，不是成功记录。必须先获得 Linux/VM/板卡操作授权，并把占位符替换为现场已核对值。

1. **确认板上系统**：保存 `uname -a` 和 `/etc/os-release` 输出，确认是否确为 Linux 6.1.36，再选择与该镜像/BSP 匹配的飞凌 SDK。
2. **在授权的 Linux shell 中加载 SDK environment**：

   ```sh
   source <Forlinx-SDK-environment-script>
   ```

   `<Forlinx-SDK-environment-script>` 是明确占位符，不是已确认文件名。加载后记录 compiler、sysroot 和 CMake 可见环境变量。
3. **配置 CMake toolchain file**：由已核对的 compiler/sysroot 生成 `<toolchain-file>`，先只配置和构建：

   ```sh
   cmake -S . -B build/arm64 -DCMAKE_TOOLCHAIN_FILE=<toolchain-file> -DCMAKE_BUILD_TYPE=Release
   cmake --build build/arm64
   ```

   交叉构建出的测试可执行文件是 AArch64，x86 Windows/Linux host 不能无条件直接运行。**Run host ctest only when CMAKE_CROSSCOMPILING_EMULATOR/QEMU is configured.** 仅当 toolchain/CMake 已显式配置并验证 `CMAKE_CROSSCOMPILING_EMULATOR` 所指向的 QEMU 时，才在 host 执行：

   ```sh
   ctest --test-dir build/arm64 --output-on-failure
   ```

   **Otherwise run applicable tests on the target board after authorization.** 如果没有已验证的 QEMU/emulator，则不在 x86 host 运行上述 `ctest`；应在获得授权后，把适用的 AArch64 测试复制到目标板执行并保存证据。先检查 `build/arm64/okmx8mm-demo` 的 AArch64 架构和动态依赖；当前两种路径均未执行，不声称已通过。
4. **复制 binary 和配置**：选择已授权的传输方式，把 `build/arm64/okmx8mm-demo` 和一份不含真实凭据的 `config/demo.ini` 样例复制到板上临时目录。板卡 host/user 尚未提供，所以本文不给出虚构 `scp` 凭据。
5. **先前台验证，后安装 systemd**：确认配置、TF 挂载点、设备权限和日志后，再根据现场实际安装目录生成 service。以下只是占位模板，尚未安装：

   ```ini
   [Unit]
   Description=OKMX8MM Sensor Gateway Demo
   After=network-online.target

   [Service]
   Type=simple
   ExecStart=<install-dir>/okmx8mm-demo --config <install-dir>/demo.ini --cycles <approved-cycle-count>
   WorkingDirectory=<install-dir>
   Restart=on-failure

   [Install]
   WantedBy=multi-user.target
   ```

   当前 CLI 是有界 `--cycles` 演示程序，最大 100000，不是无限 daemon。正式自启前应先设计可控的长运行/信号退出机制，不要用超范围数值伪装无限运行。
6. **安装与启用 service**：仅在 service 文件已审核、路径/账号/权限已确认、前台测试通过后，才可在授权的开发板上执行 `systemctl daemon-reload`、`systemctl enable` 和 `systemctl start`。本任务未执行任何一条。

## ARM64 交付证据要求

后续不应只记“编译成功”。至少保留 SDK/BSP 版本、environment script 真实路径、CMake configure/build 完整输出、binary 架构/依赖、前台运行日志、service 文件、重启后状态和 24 小时运行证据。
