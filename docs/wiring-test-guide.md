# 接线与实板检查指南

> 安全和授权边界：本文只整理已有资料和后续步骤。当前没有上电、接线、登录 Linux、修改设备树、配置网络或执行开发板命令。

## 信息整理，不执行

### 板卡与接口已知信息

- 照片中的开发板为 OKMX8MM-C V2.0，SoC 为 NXP i.MX8M Mini，目标架构是 AArch64/ARM64。最新硬件手册主要面向 V3.1+，所以插座和引脚必须以手上 V2.0 原理图/丝印与实测为准。
- 底板 UART1 复用为板载隔离 RS485，Linux 设备通常预期为 `/dev/ttymxc0`。`/dev/ttymxc1` 是 A53 调试串口，不应当作业务传感器口。
- Linux 6.1.36 资料中 TF 设备预期为 `/dev/mmcblk1`，自动挂载根为 `/run/media`。真实分区目录名必须运行时发现，不得硬编码。
- 板卡资料不支持“新系统上已有可用原生 CAN”这个结论。Linux 4.14.78 旧资料有 MCP2515 SPI 转 CAN 示例；Linux 6.1.36 新手册当前没有验证该 CAN 流程。
- 必须由已匹配驱动/设备树的 MCP2515 SPI 模块，或 Linux 支持的 USB-CAN，先产生可见的 `can0`，才能进入 SocketCAN 测试。

### 开工前必须补齐的资料

- 传感器：型号、供电、接线图、物理接口、Modbus 地址/波特率/校验/功能码/寄存器/缩放/字节序/超时。
- 云端：Broker 域名/IP、端口、Client ID、TLS 要求、账号或证书、Topic/JSON 要求、QoS。不在仓库、聊天截图或日志中暴露真实凭据。
- CAN：适配器型号/驱动支持、波特率、标准/扩展帧、ID、DLC、信号表或 DBC、字节序、缩放、周期。
- 验收：是使用上位机/CAN 分析仪、远程视频，还是连接真实矿车。

### 接线安全原则

1. **断电接线**：开发板、传感器、CAN 适配器和矿车端全部断电后才插拔线束；上电前二次核对供电电压与极性。
2. **共地与隔离**：不能因为接口名叫“隔离 RS485”就忽略产品手册对信号参考地/屏蔽的要求。对非隔离 CAN/USB-CAN，确认两端共地方式与地电位差；工业现场优先使用隔离收发器。
3. **极性**：RS485 的 A/B 标记在不同厂家间可能反向，必须对照两端手册，不靠颜色猜测。CAN 必须 H 对 H、L 对 L。
4. **终端电阻**：RS485 和 CAN 都是总线。终端匹配应位于线缆两个物理端点，不是每个节点都加。CAN 常用两端各 120Ω；断电后在 H/L 间测到约 60Ω 只能作为两个 120Ω 并联的初步证据，仍要核对线束。
5. **分步上电**：先在不连矿车的情况下验证开发板与适配器，再用分析仪/模拟负载，最后才按现场授权连真实设备。
6. **TF 拔卡**：写入中不直接拔卡；授权后实验拔卡时也应使用专门测试卡/数据，并先制定可接受损坏的方案。

## 授权后执行：只读基线检查（尚未执行）

下列命令仅收集信息，不会主动配置 CAN 或挂载文件系统。仍必须先获得 Linux/开发板操作授权，并保存完整输出：

```sh
uname -a
cat /etc/os-release 2>/dev/null || cat /etc/issue
cat /proc/device-tree/model; echo

ls -l /dev/ttymxc* 2>/dev/null
ls -l /dev/spidev* 2>/dev/null
ls -l /dev/mmcblk* 2>/dev/null
mount | grep -E 'mmcblk1|/run/media'

ip -details link show
lsmod | grep -E 'mcp251|can|spi'
dmesg | grep -Ei 'mcp251|can0|spi|mmcblk1|ttymxc'

which sqlite3
which candump
which cansend
```

读取结果时要避免以下误判：

- 出现 `/dev/mmcblk1` 不等于已挂载；以 `mount` 中 `/run/media/...` 的真实分区为准。
- 出现 CAN 内核模块不等于有 `can0`；以 `ip -details link show` 实际接口为准。
- 出现 `can0` 也不等于 bitrate、终端和 DBC 已匹配。
- 只凭 `/dev/ttymxc0` 存在不能猜测传感器寄存器和串口参数。

## 授权后执行：功能测试（尚未执行）

以下顺序需要硬件、协议和风险都已确认，并由现场负责人授权：

1. **RS485**：核对 A/B、参考地/屏蔽、终端和供电；用已知正确寄存器发送单次 Modbus RTU 请求，对照 CRC、超时、帧间隔和物理仪表。
2. **TF**：通过 `/run/media` 发现真实挂载点；用测试数据验证写入、`fsync`、重启续写、拔卡/恢复和容量用尽。不在未备份的卡上做破坏性测试。
3. **网络/MQTT**：先确认 DNS/时钟/CA，再通过安全注入提供 Broker、TLS 和账号；验证 QoS 1 PUBACK、断网重连和游标不超前。
4. **CAN**：先让 MCP2515 SPI 或 USB-CAN 得到真实 `can0`，再根据对方协议设置 bitrate。先用 `candump`/分析仪被动观察，最后才允许发帧。Linux 6.1 下如缺驱动/设备树，将其记为独立阻塞，不声称原生 CAN 可用。

只有在 bitrate 经确认、总线未连真实矿车或现场已特别授权时，才能评审以下“会改变接口状态”的命令。这里只作协议模板，本任务未执行：

```sh
ip link set can0 down
ip link set can0 type can bitrate <confirmed-bitrate>
ip link set can0 up
ip -details -statistics link show can0
```

`<confirmed-bitrate>` 必须来自最终 CAN 协议，不是从旧手册示例或当前 Windows 默认值猜测。

## 实板证据记录格式

每一步都记录：日期/操作人、板卡版本、Linux/BSP 版本、硬件型号与接线照片、完整命令/输出、配置摘要（隐去凭据）、预期/实际结果和遗留问题。没有证据的项目保持“尚未执行”，不由 Windows trace 替代。
