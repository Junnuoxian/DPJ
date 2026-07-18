# OKMX8MM-C 监测终端 Demo 设计说明

日期：2026-07-17

> **最终评审实现注记：** 最终代码使用 12 个 CTest（包含 Windows 中文绝对配置路径真实进程回归）、绑定最后一条 durable JSONL 的强 `storage.cursor`、跨重启连续序号，以及持久追加的 MQTT pending log/CAN trace。`publish_interval_ms` 只为未来独立 broker-drain worker 保留；本地 storage cursor 不表示 Broker ACK。下文早期设计描述若与此冲突，以本注记和当前公开文档/代码为准。

## 1. 目标

在不启动虚拟机、不修改 Linux 镜像、不操作开发板系统的当前阶段，新建一个结构清晰、可在 Windows 上模拟验证、后续可切换到 OKMX8MM-C ARM64 Linux 的 C/CMake 工程。

首版必须覆盖四条核心链路：

1. 获取传感器采样数据。
2. 将数据保存到 SD/TF 对应的文件存储。
3. 将数据转换为 MQTT 上报消息。
4. 将数据转换为矿车 CAN 帧。

工程还必须保留原需求说明书中的模块模板。未进入首版主流程的模块仍提供目录、头文件、源文件、统一初始化接口和禁用状态，不以空文件或不可编译代码冒充完成实现。

## 2. 当前约束

- 目标硬件：飞凌 OKMX8MM-C V2.0，NXP i.MX8M Mini，最终运行环境为 ARM64 Linux。
- 当前只允许读取和编辑 Windows 文件；不启动 VMware，不进入 Linux，不烧写或修改开发板。
- 当前没有真实传感器寄存器表、云端账号和最终矿车 CAN 协议，因此 Windows 阶段使用可重复的模拟输入和本地输出验证。
- 真实硬件功能只有在后续获得 Linux/开发板操作许可并完成实板测试后，才能标记为已验证。

## 3. 参考工程的使用原则

### 3.1 直接迁移

以下代码平台依赖较少，允许复制到新工程后只修改命名、头文件和构建配置：

- `util/base64`
- `util/bytes`
- `util/crc32`
- `util/md5`
- `util/time`
- Linux collector 中的 CRC16 算法
- Linux collector 中与内核接口解耦的 Modbus 帧解析逻辑
- Linux collector 中的通用日志格式和部分队列思路

### 3.2 按行为迁移

以下模块保留原行为和协议，但必须去除 STM32 HAL、RT-Thread或旧 i.MX6UL 依赖：

- ADC 采样数据结构、平均值与发布周期逻辑
- ADC/SD 断点续传游标、日期滚动和空间清理逻辑
- MQTT 主题命名和 QoS 1 上报逻辑
- CAN 数据缩放、两个标准帧打包和远程锁车命令格式
- 设备配置、设备身份、心跳、远程重启和 OTA 的接口定义
- Linux collector 的 SocketCAN 处理框架

### 3.3 仅作模板参考

以下实现绑定原硬件，不直接进入 OKMX8MM-C 首版主流程：

- STM32 HAL ADC、DMA、CAN、GPIO、片内看门狗代码
- Air780EG、EC800M-CN 的 MCU AT 驱动
- USB CDC/RNDIS 适配层
- 原 collector 的 MySQL、OLED和固定 UDP 地址逻辑

原始工程保持不变。新工程记录每个迁移文件的来源，避免以后无法区分原代码和新增代码。

## 4. 工程结构

```text
okmx8mm-demo/
  CMakeLists.txt
  README.md
  config/
    demo.ini
  docs/
    developer-guide.md
    build-deploy-guide.md
    wiring-test-guide.md
    protocol-guide.md
    acceptance-checklist.md
    superpowers/specs/
  include/
    demo_status.h
    sensor_sample.h
  src/
    main.c
    app_config.c
    app_runtime.c
  modules/
    adc/
    can/
    daemon/
    device-info/
    device-register/
    device-settings/
    heart-beat/
    led/
    lte/
    mqtt/
    ota/
    rtc/
    uart/
    storage/
    modbus/
    util/
  tests/
    test_storage.c
    test_can_codec.c
    test_mqtt_payload.c
    test_config.c
  reference-manifest.md
```

模块目录名称尽量与《监测终端嵌入式软件功能详解》一致。新增 `storage` 和 `modbus` 用于把板卡上的 TF 文件系统与 RS485/Modbus 传感器职责明确分开。

## 5. 模块状态

### 5.1 首版启用

- `adc`：对外提供统一采集接口；当前调用模拟后端，后续可选择 Modbus 或其他采集后端。
- `storage`：Windows 阶段写入工程运行目录；Linux 阶段改为自动发现 `/run/media` 下的 TF 分区。
- `mqtt`：Windows 阶段生成并记录 MQTT Topic、QoS和负载；Linux 阶段连接真实 Broker。
- `can`：Windows 阶段编码并打印 CAN 帧；Linux 阶段通过 SocketCAN 的 `can0` 发送。
- `device-settings`：从 `demo.ini` 读取配置并校验。
- `device-info`：提供型号、序列号和软件版本。
- `util`：提供校验、字节序、时间和编码工具。

### 5.2 保留但默认禁用

- `daemon`
- `device-register`
- `heart-beat`
- `led`
- `lte`
- `ota`
- `rtc`
- `uart`

这些模块都提供 `initialize/start/stop/status` 中适用的接口。默认返回明确的 `DEMO_STATUS_DISABLED`，日志显示“模块已保留但未启用”。它们不会创建线程、访问硬件或影响四项核心功能。

## 6. 数据模型与默认协议

统一采样结构包含：

- 64位毫秒时间戳
- 32位递增序号
- 6个有符号测量值
- 有效通道位图
- 数据质量/错误码

Windows 模拟源使用固定种子生成六通道数据，保证每次测试可复现。默认采样周期20ms，默认汇总/发布周期10秒，与 STM32 参考工程保持一致，均可通过 `demo.ini` 修改。

默认 CAN 行为沿用 STM32 参考工程：

- 250 kbit/s
- 11位标准帧
- CAN ID `0x300`：通道1、2、3
- CAN ID `0x301`：通道4、5、6
- 每通道为大端有符号16位整数，物理值放大10倍
- 每帧 DLC 为8，未使用字节填0
- 锁车控制保留 CAN ID `0x400` 和类型0至2的模板，但默认不接入主流程

该默认映射用于复现现有需求，不代表最终矿车协议。后续若对方提供正式 CAN 信号表，只替换 CAN 编解码模块，不修改采集、存储和 MQTT 模块。

默认 MQTT 行为沿用参考工程的主题层级：

```text
/system/device/{model}/{sn}/adc/post/bin
```

Windows 阶段为了可读性同时生成 JSON 负载，字段为 `timestamp`、`sequence`、`validChannels`、`values` 和 `quality`。QoS 固定为1。真实 Broker 地址、账号和证书只从配置读取，不写入源代码。

## 7. 数据流

1. `adc` 模块按配置生成或读取一个采样。
2. 采样进入只读分发流程。
3. `storage` 先持久化采样并更新安全游标。
4. `mqtt` 将同一采样编码为云端负载；离线时保留待发送游标。
5. `can` 将同一采样编码为 `0x300` 和 `0x301` 两帧。
6. 任一输出失败只记录自身错误，不阻塞另外两个输出。

采用“先本地存储，再网络/总线输出”的顺序，确保断网或 CAN 异常时仍保留原始数据。

## 8. 存储设计

Windows 阶段将数据写入 `runtime-data/YYYYMMDD/samples.jsonl`，每行一个完整 canonical JSON 记录，并同步维护绑定最后持久行、带自身 CRC32 的 `storage.cursor`。

存储模块具备：

- 日期滚动
- 启动后继续追加
- 损坏尾行检测与隔离
- 定期刷新
- 最低可用空间阈值
- 超过阈值时删除最旧日期目录
- SD/目标目录不存在时降级到错误状态而不导致主程序退出

Linux 阶段存储根目录由挂载检测器提供，不硬编码具体的 `mmcblk1p1` 目录名。

## 9. 错误处理

- 配置缺失或越界：打印字段名并使用文档化默认值；身份和安全相关字段缺失时拒绝连接真实云端。
- 传感器超时/CRC错误：生成质量码，不伪造正常值。
- 存储失败：不推进 storage cursor，不生成对应外部 pending/CAN 记录，由上层决定重试策略。
- MQTT离线：指数退避；当前 Windows 阶段只记录待发布消息。
- CAN队列满或总线错误：丢弃最旧的待发副本并记录计数，不丢本地存储数据。
- 程序退出：停止采集，刷新存储，停止输出模块，再释放资源。

## 10. 当前阶段验证

不依赖虚拟机或 Linux 的验证内容：

- 配置读取与默认值测试
- 六通道模拟采集
- JSONL 文件生成、日期目录和重启续写
- CRC32 游标校验
- MQTT Topic和负载编码
- CAN `0x300/0x301` 字节级编码测试
- 禁用模板模块不会被误调用
- Windows 模拟程序连续运行和正常退出

不能在当前阶段宣称验证的内容：

- `/dev/ttymxc0` 真实 RS485采集
- `/run/media` 真实 TF 卡写入
- 真实 MQTT Broker连接
- MCP2515或USB-CAN生成的 `can0`
- ARM64交叉编译及开发板长时间运行

## 11. 后续 Linux/实板切换

获得操作许可后，仅替换或启用以下适配层：

- `adc` 的模拟后端切换为 `modbus` 后端
- `storage` 根目录切换为 TF 挂载检测结果
- `mqtt` 模拟发布器切换为真实 MQTT 客户端
- `can` 模拟发布器切换为 SocketCAN
- CMake使用飞凌 ARM64 SDK工具链文件
- 新增 systemd 服务和板端部署脚本

业务数据模型、CAN编码测试、MQTT负载测试和开发者文档保持不变。

## 12. 文档交付

- `README.md`：面向初次接触项目的人，说明用途和最快运行方式。
- `developer-guide.md`：模块职责、接口、线程/队列和扩展方法。
- `build-deploy-guide.md`：Windows模拟构建、未来 ARM64构建和部署步骤。
- `wiring-test-guide.md`：OKMX8MM-C V2.0 的 RS485、TF、网络、SPI/CAN接线和检查命令。
- `protocol-guide.md`：统一采样结构、MQTT Topic/JSON、CAN ID和字节序。
- `acceptance-checklist.md`：Windows模拟验收和未来实板验收分开记录。
- `reference-manifest.md`：列出直接迁移、行为迁移和仅作参考的源文件。

## 13. 完成标准

当前 Windows 阶段完成标准：工程结构和模板模块齐全；核心程序能使用模拟数据同时产出本地记录、MQTT待发布记录和CAN帧记录；自动测试覆盖配置、存储、MQTT编码和CAN编码；所有文档能让未接触过该工程的开发者理解如何运行、修改和后续接板。

最终实板阶段完成标准：在 OKMX8MM-C 上读取真实传感器、写入真实TF卡、连接指定云端、通过指定CAN硬件向矿车或CAN分析仪发送正确帧，并完成断网、重启和连续运行测试。

