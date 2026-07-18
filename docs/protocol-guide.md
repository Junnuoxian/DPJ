# 数据与协议指南

本文记录当前源码和自动测试的真实默认协议。它用于 Windows 模拟和后续交接，不代表对方已提供传感器寄存器表、云端 schema 或矿车 DBC。

## 统一采样 `sensor_sample_t`

| 字段 | C 宽度 | 单位/约定 | 说明 |
| --- | --- | --- | --- |
| `timestamp_ms` | signed 64-bit | Unix epoch milliseconds，UTC | 采样时间；日期目录也按 UTC 计算。 |
| `sequence` | unsigned 32-bit | 无单位 | 每个 source 从 0 递增；溢出语义尚未用真实长运行验证。 |
| `values[6]` | 6 x signed 16-bit | 当前为“协议缩放整数” | 尚无寄存器表，因此不虚构温度/压力等工程单位。CAN 默认约定是物理值 x10 后存成该整数。 |
| `valid_channels` | unsigned 8-bit | bit mask | bit 0..5 对应通道 1..6，1 代表有效；六通道全有效为 `SENSOR_ALL_CHANNELS_MASK=0x3F`，bit 6..7 保留为 0。 |
| `quality` | unsigned 16-bit | quality/error code | 当前 mock 正常样本为 0。真实传感器的 CRC/超时/越界编码尚未定义；未获得表前不猜值。 |

`can_encode_sensor_frames()` 当前要求 `valid_channels == 0x3F`。如果真实采集只有部分通道有效，应先与对方确认 CAN 无效信号表示，再改 codec 和测试；不得用 0 伪装有效测量。

## Canonical JSON

`sample_json_encode()` 和 `mqtt_build_payload()` 使用同一个 canonical 表示。字段名、顺序和空格都由字节级测试锁定。例如：

```json
{"timestamp":1735689600000,"sequence":42,"validChannels":63,"values":[123,-456,32767,-32768,0,42],"quality":0}
```

| JSON key | 来源 |
| --- | --- |
| `timestamp` | `timestamp_ms` |
| `sequence` | `sequence` |
| `validChannels` | `valid_channels` 的十进制表示，`63 == 0x3F` |
| `values` | 6 个有符号整数，不在 JSON 层添加未确认单位 |
| `quality` | `quality` |

Storage 把该对象直接写成每行一条的 `samples.jsonl`。MQTT outbox 会再包一层本地取证元数据：

```json
{"sequence":42,"qos":1,"topic":"/system/device/QSYJC-B-06/changeit/adc/post/bin","payload":{"timestamp":1735689600000,"sequence":42,"validChannels":63,"values":[123,-456,32767,-32768,0,42],"quality":0}}
```

这一整行是 Windows 文件 sink 的 trace schema；发往 Broker 的 MQTT payload 只是内层 canonical sample JSON。

## MQTT Topic 和 QoS

默认 Topic template 是：

```text
/system/device/{model}/{sn}/adc/post/bin
```

`{model}` 来自 `model`，`{sn}` 来自 `serial_number`。以当前样例配置为例：

```text
/system/device/QSYJC-B-06/changeit/adc/post/bin
```

Topic 规则：

- `model` 和 `serial_number` 不得为空。
- 身份片段不得包含 `/`、`+`、`#`、`"`、`\` 或 ASCII 控制字符，避免改变 Topic 层级/通配语义或破坏本地 JSONL。
- 编码使用显式 buffer capacity；放不下时返回 `DEMO_STATUS_CAPACITY_ERROR`，不截断 Topic。
- QoS 1 是当前唯一允许值。Windows outbox 记录 `qos=1` 不代表 Broker 已返回 PUBACK；真实 transport 必须等 PUBACK 后才推进独立的 broker-drain 确认游标。
- 当前 outbox 是 durable pending record log，重启只追加；broker drain、PUBACK 去重与独立网络确认游标均延后实现。`storage.cursor` 只绑定本地 sample 行，绝不代表网络 ACK。
- Broker、TLS、账号和证书尚未提供且未实板验证。不得写死在源码或提交到样例配置。

## CAN 默认帧

当前 codec 生成 11-bit 标准帧（`extended=0`），DLC 为 8。每个信号都是 signed int16 big-endian：高字节在前，低字节在后。默认约定为 `encoded = physical_value x 10`，因此解码物理值时为 `decoded_int16 / 10`。当前 mock 直接产生这些已缩放整数，未绑定工程单位。

### `0x300`

| Byte | 定义 | 类型/字节序 |
| --- | --- | --- |
| 0 | channel 1 high byte | signed int16 big-endian |
| 1 | channel 1 low byte | signed int16 big-endian |
| 2 | channel 2 high byte | signed int16 big-endian |
| 3 | channel 2 low byte | signed int16 big-endian |
| 4 | channel 3 high byte | signed int16 big-endian |
| 5 | channel 3 low byte | signed int16 big-endian |
| 6 | reserved | `0x00` |
| 7 | reserved | `0x00` |

### `0x301`

| Byte | 定义 | 类型/字节序 |
| --- | --- | --- |
| 0 | channel 4 high byte | signed int16 big-endian |
| 1 | channel 4 low byte | signed int16 big-endian |
| 2 | channel 5 high byte | signed int16 big-endian |
| 3 | channel 5 low byte | signed int16 big-endian |
| 4 | channel 6 high byte | signed int16 big-endian |
| 5 | channel 6 low byte | signed int16 big-endian |
| 6 | reserved | `0x00` |
| 7 | reserved | `0x00` |

例如 channel 1 的已缩放整数为 `123` 时，byte 0..1 为 `00 7B`；channel 2 为 `-456` 时，其 16-bit 二进制补码为 `FE 38`。精确字节由 `test_can_codec` 锁定。

### 未启用的 `0x400`

`can_encode_lockout(type, frame)` 保留一个 `0x400`、DLC 8 的标准帧模板：byte 0 为 type `0..2`，byte 1..7 为 0。该帧当前未接入 `app_runtime` 主流程，type 0..2 的最终业务含义也尚未由对方协议确认。不得在真实矿车总线上发送该模板。

## 最终 DBC/信号表的变更规则

当对方给出最终 bitrate、ID、标准/扩展、DLC、信号位置、字节序、signedness、scale/offset、单位和周期后：

1. 只修改 `modules/can/can_codec.c/.h` 与对应 codec tests；如帧数变化，同步调整 sink/runtime 对“一份 sample 几帧”的有界约定和测试。
2. 不修改 `sensor_sample_t`、storage canonical JSON 或 MQTT codec，除非协议评审明确证明统一数据模型也必须变。
3. 为正数、负数、边界值和保留位建立字节级 golden vectors。
4. 先在 Windows 跑 codec tests，再在已授权实板上通过 `can0`/分析仪比对；Windows trace 不代替真实总线验证。

这个边界保证传感器、存储、MQTT 和 CAN transport 不被最终信号表的局部变化拖入大规模重写。
