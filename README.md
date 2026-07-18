# OKMX8MM-C Sensor Gateway Demo

这是一个面向 OKMX8MM-C 监测终端的 C11/CMake Demo。如果你第一次打开工程，先把它理解为一条可在 Windows 上重现的数据管道：模拟传感器产生一份采样，程序先保存，再生成 MQTT 待发记录和 CAN 帧记录。

> 当前边界：Windows 模拟已可验证；Linux/ARM64 交叉编译、RS485、TF、真实 MQTT Broker 和 `can0` 尚未在开发板上执行。

## 四个项目目标

1. 获取六通道传感器采样；Windows 阶段使用固定 seed 的可重现模拟源。
2. 先将采样持久化到 SD/TF 对应的存储层；Windows 阶段写本地 `runtime-data` 目录。
3. 把同一份采样编码为 MQTT Topic 和 JSON；Windows 阶段仅写入 outbox，不连接云端。
4. 把同一份采样编码为两个 CAN 标准帧；Windows 阶段仅写 trace，不访问硬件。

## Windows 现在能证明什么

- C11 源码能用锁定版本的 Zig 0.14.1、CMake 4.3.3 和 Ninja 1.12.1 完成 clean build。
- 12 个 CTest 测试覆盖配置、模拟 ADC、存储/强游标与尾恢复、MQTT codec/outbox、CAN codec/trace、禁用模块注册表、主流程、工具归档完整性和 Windows 中文绝对路径 CLI。
- 5 个周期应产生 5 条本地采样、5 条 MQTT 待发记录和 10 条 CAN 帧记录。
- 数据流程是 `ADC -> Storage -> MQTT + CAN`；存储成功后，MQTT 与 CAN 的单个失败不会阻塞另一个输出。

这些证据只证明便携式业务逻辑和字节编码，不等于硬件已联调。

## 仍未验证的内容

- 飞凌 Linux 6.1.36 匹配 SDK 的 ARM64 交叉编译和 systemd 部署。
- `/dev/ttymxc0` 上的真实 RS485/Modbus 采集；传感器寄存器表尚未提供。
- `/run/media` 下真实 TF 分区的发现、写满和拔卡处理。
- 真实 Broker 的 TLS、账号、证书、重连和离线补传。
- MCP2515 SPI 或 USB-CAN 产生 `can0` 后的 SocketCAN 发送，以及最终 DBC/信号表。

## 五分钟构建与运行

前置条件：64 位 Windows、PowerShell 5.1 或更高版本、可访问脚本中锁定的官方下载地址。在工程根目录打开 PowerShell，运行：

```powershell
.\scripts\run-demo.ps1 -Cycles 5
```

首次运行会下载工具，然后配置、编译、运行 12 个测试，最后执行 5 个采样周期。正常摘要应为 `acquired=5 stored=5 mqtt_published=5 can_frames_sent=10`，三个 error 计数为 0。该摘要是 Windows 模拟的预期，不是开发板输出。

如果当前电脑提示 `running scripts is disabled`，先在同一个 PowerShell 窗口执行下面的临时设置，然后重试上述精确命令：

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
```

该设置只影响当前 PowerShell 进程，关闭窗口后失效；不应为方便而改动 `LocalMachine` 或 `CurrentUser` 持久策略。

更细的 clean build、单项测试与后续 ARM64 信息见 [`docs/build-deploy-guide.md`](docs/build-deploy-guide.md)。

## 配置键

[`config/demo.ini`](config/demo.ini) 是当前可运行样例。配置器先加载默认值，再用文件值覆盖；未知键和越界值会直接报错，不会静默忽略。

| 分组 | 键 | 当前样例/约束 |
| --- | --- | --- |
| `device` | `model`, `serial_number`, `software_version` | 型号和序列号不得为空；`changeit` 只是本地占位符 |
| `sampling` | `sample_interval_ms` | `1..60000`，样例为 `20` |
| `sampling` | `publish_interval_ms` | `1..3600000`；仅为未来真实 Broker pending-log drain 保留，当前采样/runtime 无节流效果，5-cycle 仍产生 5 条 MQTT 记录 |
| `sampling` | `mock_seed` | 非 0；相同 seed 产生可重现序列 |
| `storage` | `storage_root` | 非空；相对路径以当前工作目录为基准 |
| `storage` | `storage_min_free_bytes` | 每次 `storage_append()` 前实际执行的剩余空间门禁，样例为 8 GiB；只清理安全日期目录，绝不删除当前打开/本次目标文件，仍不足则拒绝追加 |
| `mqtt` | `mqtt_broker`, `mqtt_username`, `mqtt_password` | 当前文件 sink 不连网；不要提交真实凭据 |
| `mqtt` | `mqtt_qos` | 只接受 `1` |
| `can` | `can_bitrate` | 只接受 `250000` 或 `500000`；当前文件 sink 不配置总线 |
| `can` | `can_interface` | 样例为 `can0`；Windows 文件 sink 不访问该网络接口 |

## 输出路径

使用默认 `storage_root=runtime-data` 时：

- `runtime-data/YYYYMMDD/samples.jsonl`：每个采样一行 canonical JSON，按 UTC 日期分目录，重启后追加。
- `runtime-data/mqtt-outbox.jsonl`：durable pending record log；每行包含 `sequence`、`qos`、`topic` 和 `payload`，重启持久追加。它没有网络 PUBACK，也没有实现 broker drain/去重。
- `runtime-data/can-trace.log`：每个采样两行 CAN trace；重启持久追加。
- `runtime-data/storage.cursor`：绑定实际 `samples.jsonl` 行的 storage commit cursor，包含 date/file/byte offset/sequence/line CRC 和自身 CRC；它只用于恢复采样序号，不表示 Broker 已确认。
- `build/windows/`：Windows 构建产物，可执行文件为 `build/windows/okmx8mm-demo.exe`。

## 目录地图

```text
config/                 可提交的本地示例配置
include/                公共数据结构、状态和模块生命周期契约
src/                    CLI、配置、数据管道和模块注册表
modules/                16 个功能模块；首版启用 ADC/Storage/MQTT/CAN
tests/                  12 个 CTest/脚本测试的源码
scripts/                Windows 工具引导、构建、运行和交付检查脚本
docs/                   开发、构建、接线、协议和验收指南
runtime-data/            运行时生成数据，不是源码
reference-manifest.md   参考工程来源与迁移方式
```

## 常见失败

- **下载被中断**：首次引导依赖联网。确认 `.tools/downloads` 中对应 zip 是完整文件；删除不完整的归档后重试。不要从来路不明的镜像替换。
- **中文路径问题**：项目脚本已通过 PowerShell 参数传递完整路径。如果外部杀毒软件或旧终端仍误解码，将整个仓库放到纯 ASCII 的短路径再试，不要只移动单个脚本。
- **杀毒软件导致延迟**：首次解压 Zig/CMake/Ninja 或首次启动编译器可能很慢。先等待扫描完成；如需加白名单，只限于已核对下载来源的本工程。
- **看到旧运行数据**：`samples.jsonl` 设计为追加，不会在每次 Demo 前自动清理。需要一次干净取证时，先停止程序，再备份或重命名整个 `runtime-data` 目录。
- **Windows 没有 `can0`**：这不是 Windows 模拟失败。当前 `can_interface=can0` 仅为未来 SocketCAN 配置，Windows 只生成 `can-trace.log`。

## 继续阅读

- [开发者指南](docs/developer-guide.md)：模块责任、公开 API 和扩展方式。
- [构建与部署](docs/build-deploy-guide.md)：精确的 Windows 命令与未执行 ARM64 交接顺序。
- [接线与实板检查](docs/wiring-test-guide.md)：已知信息、安全边界与授权后命令。
- [数据与协议](docs/protocol-guide.md)：JSON、MQTT 和 CAN 字节定义。
- [验收清单](docs/acceptance-checklist.md)：Windows 证据和尚未执行的实板项分开记录。
