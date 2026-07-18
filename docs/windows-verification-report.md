# Windows 清洁验证报告

## 当前检查点复验（2026-07-19）

本节对应提交 `89c42ae3a5c8f37e40791ed0fea8a782d300f122`，分支为 `feature/sensor-gateway-demo`，正式工作目录为 `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\OKMX8MM-Sensor-Gateway`。验证时间为 2026-07-19T01:48:06+08:00，主机 `JUNNUO`，Windows PowerShell 5.1.26100.8457。

- 从不存在的 `build` 开始执行 `.\scripts\build-windows.ps1 -Test`：CMake 重新配置，Ninja 完成 100/100，CTest 报告 `100% tests passed, 0 tests failed out of 12`。
- 第 12 项 `cli_unicode` 使用真实 Windows 进程、中文绝对配置文件路径和中文存储目录，验证命令行入口的 UTF-16→UTF-8 边界。
- 从不存在的 `runtime-data` 开始执行 `.\scripts\run-demo.ps1 -Cycles 5`：摘要为 `acquired=5 stored=5 mqtt_published=5 can_frames_sent=10 storage_errors=0 mqtt_errors=0 can_errors=0`。
- 独立解析产物：samples=5、MQTT=5、CAN=10；两类 JSON sequence 均为 0,1,2,3,4；CAN `0x300` 和 `0x301` 各 5 条。
- `.\scripts\check-deliverables.ps1` 输出 `Deliverable check passed: 16 modules, 7 documents.`；Git 跟踪的 `.tools/build/runtime-data/test-output` 为 0，受控生产源码中的旧服务器和固定私网地址命中为 0。

本次复验仍只证明 Windows mock、可恢复文件存储、durable MQTT pending log 和 CAN trace 编码路径。真实传感器/RS485、TF/SD 卡、MQTT broker/TLS/PUBACK、CAN 控制器/SocketCAN/矿车总线、ARM64、Linux、VM/QEMU、开发板、systemd 和长时间运行均未执行，也不在本节作成功声明。

## 2026-07-17 历史验证记录

本报告记录 `feature/sensor-gateway-demo` 在 Windows 上的一次全新验证。被验证提交为 `7a960fbf1ac4b603602c96f52c78ae3c57ce7d26`。清洁构建和 9 项 CTest 通过；从空 `runtime-data` 开始的 5-cycle Windows mock demo 产生 5 条存储 JSONL、5 条 MQTT outbox JSONL 和 10 条 CAN trace，程序报告三类输出错误均为 0。

这些结果只证明 Windows 上的确定性传感器 mock、文件存储、离线 MQTT outbox 和 CAN trace 编码路径。它们不是实机、Linux、ARM64、真实 broker、TF 卡或 CAN 总线验收。本次没有启动或修改 VM、QEMU、Linux 或开发板。

## 验证环境

- 验证时间：2026-07-17T20:54:59.726+08:00（UTC 2026-07-17T12:54:59.731Z）
- 主机：`JUNNUO`
- 操作系统：Microsoft Windows 11 专业版 10.0.26200，build 26200，64 位
- Windows PowerShell：5.1.26100.8457 Desktop
- Git：2.52.0.windows.1
- Zig：0.14.1；`zig cc` 报告 Clang 19.1.7
- CMake / CTest：4.3.3
- Ninja：1.12.1

## 清洁前置

执行前先用 `Resolve-Path` 确认 `build`、`runtime-data` 和 `test-output` 均是当前 worktree 内的忽略生成目录。旧数据被移到 worktree 内忽略目录 `.superpowers/sdd/task-11-archive/20260717-205149/`，没有删除源码，也没有操作 worktree 外路径。执行 demo 前明确观察到 `runtime-data-before=False`。

本机的 Windows PowerShell 默认执行策略拒绝直接运行 `.ps1`；首次直接命令因 `PSSecurityException` 退出 1，尚未进入构建。按 README 和验收文档，验证命令只在当前 PowerShell 进程设置 `ExecutionPolicy Bypass`，没有修改机器或用户的持久策略。

## 命令与结果

### 1. 干净构建和测试

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
.\scripts\build-windows.ps1 -Clean -Test
```

退出码为 0。CMake 从空构建目录完成 configure/generate，Ninja 完成 80/80 个构建步骤，完整输出中未出现编译警告。CTest 结果：

```text
9/9 Test #9: app_runtime ......................   Passed
100% tests passed, 0 tests failed out of 9
```

### 2. 全新 5-cycle demo

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
.\scripts\run-demo.ps1 -Cycles 5
```

退出码为 0；该脚本内部再次运行了 9/9 CTest。程序统计为：

```text
acquired=5 stored=5 mqtt_published=5 can_frames_sent=10 storage_errors=0 mqtt_errors=0 can_errors=0
```

### 3. 产物计数和解析

验证命令递归定位且要求只有一个 `samples.jsonl`，对 samples 和 MQTT 的每一行执行 `ConvertFrom-Json -ErrorAction Stop`，并检查序列号与 CAN trace 行格式。命令退出 0：

```text
samples=5 mqtt=5 can=10
samples-json-parsed=5 mqtt-json-parsed=5
sample-sequences=0,1,2,3,4
mqtt-sequences=0,1,2,3,4
can-id-0x300=5 can-id-0x301=5
can-sequences=0,0,1,1,2,2,3,3,4,4
acceptance-evidence=PASS
```

一条 MQTT outbox 产物的脱敏示例（设备 SN 已替换，未包含认证密钥）：

```json
{"sequence":0,"qos":1,"topic":"/system/device/QSYJC-B-06/<redacted-serial>/adc/post/bin","payload":{"timestamp":1784292772712,"sequence":0,"validChannels":63,"values":[98,202,285,380,485,581],"quality":0}}
```

### 4. 交付物检查

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
.\scripts\check-deliverables.ps1
```

退出码为 0：

```text
Deliverable check passed: 16 modules, 7 documents.
```

### 5. Git 和源码卫生

- 验证前 `git status --short` 为空。
- `git ls-files | Select-String -Pattern '^(\.tools|build|runtime-data|test-output)/'` 返回 0 个跟踪路径。
- 旧凭据在本报告中仅记为 `root/<redacted-legacy-password>`，不保留完整字面量。精确的旧凭据模式已在受控源码、配置和脚本中扫描，生产命中为 0。
- 仅对 `git ls-files` 返回的受控文本源、配置和脚本执行精确复查；实施计划中保存的搜索命令属于历史自引用，不是生产配置遗留。
- 对 `config`、`src`、`modules`、`scripts` 及顶层构建/运行文件的脱敏硬编码用户名、密码、broker 扫描返回 0 项。`tests/test_config.c` 中存在合成配置覆盖 fixture，密码值为空；它不是生产凭据。

## 未执行项

下列项目未执行，本报告不对它们做成功声明：

- 真实六通道传感器、RS485 寄存器读取、CRC 与时序验收。
- TF/SD 卡写入、移除、满盘和挂载行为。
- 真实 MQTT broker 连接、TLS、账号权限、QoS 1 网络交付。
- 真实 CAN 控制器/适配器、`can0`、SocketCAN、位率和车辆总线验收。
- ARM64 交叉编译、Linux 运行、QEMU/VM、开发板部署、systemd 自启动。
- 24 小时或其他长时间稳定性运行。

## 后续实机验收所需输入

- 最终传感器寄存器表，包括地址、宽度、符号、单位、缩放、CRC 和时序。
- 云端 endpoint、认证方式、TLS 要求和可用测试账号。
- 矿卡 DBC/信号表、最终 CAN 位率、节点约束和验收帧样例。
- 选定的 CAN 硬件（板载控制器、MCP2515 或 USB-CAN）及其驱动/接线资料。
- 允许进入 Linux、启动 VM/QEMU 或操作开发板的明确授权和可用时段。
