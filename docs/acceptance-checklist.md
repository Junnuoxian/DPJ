# 验收清单

本清单有两组不可混用的证据：Windows 模拟只证明便携逻辑、文件 I/O 和字节编码；Linux/实板才能证明 RS485、TF、Broker 和 CAN 硬件。`[x]` 代表已有 Windows 自动证据，`[ ]` 代表尚未在目标环境执行。

## Windows 模拟验收

验证环境：Windows worktree，锁定工具 Zig 0.14.1、CMake 4.3.3、Ninja 1.12.1。如本机 execution policy 禁止脚本，先在当前 PowerShell 进程中使用 `Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force`；不修改机器/用户持久策略。

- [x] **Clean build**：`.\scripts\build-windows.ps1 -Clean` 从空的 `build/windows` 完成 configure 和 80 个 Ninja 构建步骤。
- [x] **12/12 tests**：`.\scripts\build-windows.ps1 -Test` 报告 `100% tests passed, 0 tests failed out of 12`，包含真实进程中文绝对配置路径回归。
- [x] **Focused codec**：`.\.tools\cmake\bin\ctest.exe --test-dir .\build\windows -R '^can_codec$' --output-on-failure` 报告 1/1 通过。
- [x] **5/5/10 主流程证据**：`.\scripts\run-demo.ps1 -Cycles 5` 报告 `acquired=5 stored=5 mqtt_published=5 can_frames_sent=10`，三个 error 计数为 0。
- [x] **字节 codec**：`test_can_codec` 锁定 `0x300/0x301`、DLC 8、signed int16 big-endian、负数补码、保留字节和未启用 `0x400` type `0..2`。
- [x] **Canonical JSON/MQTT**：`test_storage` 与 `test_mqtt_codec` 锁定 JSON 字段/顺序、Topic 安全、QoS 1 和重启持久追加的 pending-log 行；不声称 PUBACK。
- [x] **游标完整性与格式**：`test_storage` 验证原子替换和分层错误语义。截断、多行/包络结构破坏或 `cursor_crc32` 校验不匹配属于完整性失败，返回 `DEMO_STATUS_CRC_ERROR`；如果整体 checksum 正确，但字段是数字溢出（numeric overflow）或非 canonical 数值字段（noncanonical numeric field，例如超宽 hex 或尾随字符），返回 `DEMO_STATUS_FORMAT_ERROR`。两类失败都不篡改调用者输出。
- [x] **模块注册表**：`test_module_registry` 验证 9 个保留模块顺序固定，四个生命周期函数都返回 `DEMO_STATUS_DISABLED`。
- [x] **错误隔离**：`test_app_runtime` 验证 MQTT 失败不阻塞 CAN，CAN 失败不阻塞 storage/MQTT，storage 失败时不伪造外部输出。
- [x] **交付检查**：`.\scripts\check-deliverables.ps1` 检查 16 个模块目录、7 份非空文档和必需协议/接线文本，预期输出为 `Deliverable check passed: 16 modules, 7 documents.`

Windows 验收后应保存：精确 commit、上述命令的完整输出、`runtime-data/YYYYMMDD/samples.jsonl` 中本次 5 个序号、`mqtt-outbox.jsonl` 的 5 行和 `can-trace.log` 的 10 行。三类文件都持久追加；正式取证前先停止程序并备份或重命名整个 `runtime-data`，再从空目录运行，避免把旧记录当成本次证据。

## Linux/实板验收（尚未执行）

以下项目全部保持未勾选。本任务没有启动 VM、登录 Linux、操作开发板或得到这些输出。

- [ ] **板卡/系统基线**：记录 OKMX8MM-C 实际硬件版本、`uname -a`、`/etc/os-release`、AArch64 架构与 BSP/SDK 匹配证据。
- [ ] **传感器寄存器表**：获得完整型号、从站地址、功能码、寄存器、类型、字节序、缩放、单位和错误码；与供应商手册版本一起归档。
- [ ] **RS485/Modbus CRC 与 timing**：核对 `/dev/ttymxc0`、A/B、参考地/隔离/终端、波特率/校验；验证 CRC16、帧间隔、超时/重试和至少 30 分钟连续采集。
- [ ] **TF 挂载/移除/写满**：在 `/run/media` 下运行时发现 `/dev/mmcblk1` 的真实分区；验证拔卡、重插、重启续写、损坏尾行、写满/低空间和最旧日期清理。
- [ ] **Broker TLS/账号**：对方安全提供 Broker、端口、Client ID、用户或证书、CA 与 Topic/schema；验证 TLS、QoS 1 PUBACK、断网重连、去重和离线游标。证据必须隐去凭据。
- [ ] **CAN 适配器**：明确 MCP2515 SPI 或 USB-CAN 型号，驱动/设备树在目标 Linux 版本上产生真实 `can0`。Linux 6.1 手册当前没有验证原生 CAN，不可预先勾选。
- [ ] **CAN DBC/bitrate**：对方签字确认 bitrate、标准/扩展帧、ID、DLC、字节序、scale/offset、周期和 `0x400` 是否允许；用分析仪比对真实帧字节和错误计数。
- [ ] **ARM64 构建/依赖**：使用与 Linux 6.1.36 镜像匹配的飞凌 SDK environment 和已审核 toolchain file；保存 configure/build、架构和动态依赖证据。
- [ ] **失败恢复**：分别断开传感器、TF、网络和 CAN，确认本地数据不被外部输出失败覆盖，恢复后序号/游标无倒退或假确认。
- [ ] **重启/自启动**：先补齐可控长运行与信号退出，再安装已审核 systemd service；连续冷/热重启后正确自启，日志和失败重启不形成快速循环。
- [ ] **24 小时运行**：在最终传感器、TF、Broker 和 CAN 适配器上连续运行 24 小时，记录采样数、三路输出数、错误/重连、内存/磁盘、CPU 和时间同步。

### 实板签字所需附件

- 硬件和接线照片（隐去账号/网络敏感信息）。
- 系统/BSP/SDK 版本和完整基线命令输出。
- 传感器手册版本、寄存器表、云端 schema 和经签字 DBC/信号表。
- 终端/JSONL/Broker/CAN 分析仪四类证据的时间戳和序号对齐表。
- 拔卡、写满、断网、CAN 异常、重启和 24 小时结果。

任一附件缺失时，对应实板项仍保持 `[ ]`，不能用 Windows 模拟成功补签。
