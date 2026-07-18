# 开发者指南

本文面向未读过两个参考工程的 C 开发者。当前的真实入口是 `app_runtime_*`、`mqtt_build_*` 和各 sink API，不是参考工程中已被平台绑定的 raw MQTT/HAL API。

## 先理解主流程

```text
adc_source_read()
        |
        v
sensor_sample_t
        |
        v
storage_append() ---- 失败：本周期结束，不伪造外部输出
        |
        +----> mqtt_sink_publish_sample()  失败只计 mqtt_errors
        |
        +----> can_encode_sensor_frames()
                    |
                    +----> can_sink_send() x 2  失败只计 can_errors
```

即 `ADC -> Storage -> MQTT + CAN`。`app_runtime_process_one()` 保证先存储；存储失败时返回错误，不发 MQTT/CAN。存储成功后，MQTT 失败不阻塞 CAN，CAN 失败也不回滚已存储数据。当前是单线程有界循环，没有启动后台队列或线程。

## 模块职责

- `adc`：通用采样源契约；当前只编译固定 seed 的 mock backend。
- `storage`：日期目录、canonical JSONL 追加、绑定最后持久行的强 CRC32 storage cursor、安全的最旧日期目录清理。
- `mqtt`：生成受限 Topic/canonical JSON，当前 sink 是 durable flush 的本地 pending-record outbox。
- `can`：纯函数 codec 产生标准帧，当前 sink 是本地 trace。
- `device-settings`/`device-info`：配置外观层与设备身份只读访问。
- `util`：有界 Base64、CRC16/CRC32、MD5 兼容函数、大端字节、文件系统、JSON、UTC 日期和日志工具。
- `daemon`、`device-register`、`heart-beat`、`led`、`lte`、`ota`、`rtc`、`uart`、`modbus`：已注册但默认禁用的模板。

## 公共数据结构

| 类型 | 作用与生命周期 |
| --- | --- |
| `demo_status_t` | 所有可恢复模块的统一状态。`OK=0`、`DISABLED=1`；负值依次表示 argument/config/I/O/format/CRC/capacity 错误。 |
| `sensor_sample_t` | `int64_t timestamp_ms`、`uint32_t sequence`、6 个 `int16_t values`、`uint8_t valid_channels`、`uint16_t quality`。 |
| `demo_module_t` | 禁用/后续模块的 `name` 与 `initialize/start/stop/status` 函数指针。 |
| `app_config_t` | 设备、采样、存储、MQTT 和 CAN 配置的定长容器；最长路径为 `DEMO_PATH_MAX=260`。 |
| `app_runtime_stats_t` | `acquired/stored/mqtt_published/can_frames_sent` 成功计数，以及 `storage_errors/mqtt_errors/can_errors`。 |
| `app_runtime_t` | 公开 runtime 句柄；用 `APP_RUNTIME_INITIALIZER` 初始化，不要解析 `private_state`。 |
| `app_runtime_ops_t` | 仅在 `app_runtime_internal.h` 的测试/适配层注入表；包含 storage/MQTT/CAN/clock/sleep 操作。 |
| `adc_source_t` | mock 的随机状态、下一序号和 initialized 标志。 |
| `storage_cursor_t` | 绑定最后持久 JSONL 行的 date/file/byte offset/sequence/line CRC；游标文件另有自身 CRC。 |
| `storage_context_t` | 存储根、当前文件/UTC 日期、flush 计数和最小剩余字节。 |
| `mqtt_sink_t` | 文件 sink 句柄和已发布计数；必须使用 `MQTT_SINK_INITIALIZER`。 |
| `can_frame_t` | `uint32_t id`、`uint8_t dlc`、8 字节 `data`、`extended` 标志。 |
| `can_sink_t` | trace 文件、当前采样序号和已写帧数；必须先 `can_sink_initialize()`。 |

## 公开函数索引

### CLI、配置与 runtime

- `app_cli_run(argc, argv, output, error_output)`：库可测的 CLI 入口；只接受 `--help` 或完整的 `--config <path> --cycles <1..100000>`。
- `app_config_defaults(config)`：写入文档化默认值；`NULL` 时什么也不做。
- `app_config_load(path, config, error, capacity)`：读取 `key=value` INI，禁止未知键和越界值。
- `app_config_validate(config, error, capacity)`：校验必填项和数值范围。
- `device_settings_load(...)`：调用 `app_config_load()` 的模块外观。
- `device_info_model(config)`、`device_info_serial_number(config)`、`device_info_software_version(config)`：返回配置中的只读字符串；`config == NULL` 时返回 `NULL`。
- `app_runtime_open(runtime, config)`：校验配置，动态分配 C11 pimpl，先验证 storage cursor 并恢复 next sequence，再初始化 mock ADC、持久 outbox 和 trace；失败路径释放全部已开资源。
- `app_runtime_process_one(runtime, now_ms)`：处理一个指定时间戳的采样。
- `app_runtime_run_cycles(runtime, cycles)`：以 `sample_interval_ms` 运行 `1..100000` 个周期，并检查时间戳溢出。
- `app_runtime_close(runtime)`：依次关闭 CAN、MQTT、storage 和 ADC；重复 close 安全。
- `app_runtime_set_ops(runtime, ops)`：打开 runtime 后替换测试或平台操作表；任一函数为空则拒绝。
- `module_registry_all(count)`：返回 9 个按固定顺序排列的禁用模块描述符。

### ADC 与存储

- `adc_mock_initialize(source, seed)`、`adc_source_read(source, timestamp_ms, sample)`、`adc_source_close(source)`：mock 源生命周期；seed 必须非 0，close 后 read 返回 `DEMO_STATUS_DISABLED`。
- `storage_open(context, root, min_free_bytes)`、`storage_append(context, sample)`、`storage_close(context)`：存储生命周期。
- `storage_load_cursor(context, cursor)`、`storage_next_sequence(context, next)`：验证与真实 JSONL 行绑定的 date/file/offset/sequence/line CRC，并恢复连续序号；这是 storage commit cursor，不是上传确认。
- `storage_enforce_space(context)`：低于阈值时只删除存储根下最旧的安全 8 位日期目录；`storage_append()` 已在每次写前自动执行该门禁并保护当前/目标日期。
- `storage_find_oldest_date(context, output)`：查找可安全清理的最旧日期目录。

### MQTT 与 CAN

- `mqtt_build_topic(model, serial, output, capacity)`：生成有界 Topic；身份中禁止 `/ + # " \\` 和控制字符。
- `mqtt_build_payload(sample, output, capacity, written)`：调用 canonical `sample_json_encode()`。
- `mqtt_sink_file_open(sink, path)`、`mqtt_sink_publish_sample(sink, topic, qos, sample)`、`mqtt_sink_close(sink)`：durable pending record log 生命周期；只接受 QoS 1，持久追加、整行写入并 durable flush，close 返回 I/O 状态。
- `can_encode_sensor_frames(sample, frames)`：只接受六通道全部有效的 sample，生成 `0x300/0x301`。
- `can_encode_lockout(type, frame)`：生成未接入主流程的 `0x400`；只接受未定义业务语义的 type `0..2`。
- `can_sink_initialize(sink)`、`can_sink_open(sink, path)`、`can_sink_send(sink, sequence, frame)`、`can_sink_close(sink)`：CAN trace 生命周期；两帧或序号切换时 flush。

### 通用函数

- `demo_base64_encode()` / `demo_base64_decode()`：显式输出容量和 `written` 的有界编解码。
- `demo_write_i16_be()` / `demo_read_i16_be()`：有符号 16 位 big-endian 写/读。
- `demo_crc16_modbus()` / `demo_crc32()`：Modbus CRC16 和通用 CRC32。
- `demo_md5_digest()` / `demo_md5_verify()`：仅为参考兼容性保留，不是凭据安全方案。
- `demo_fs_create_directories()`、`demo_fs_is_date_directory_name()`、`demo_fs_find_oldest_date()`、`demo_fs_remove_date_directory()`、`demo_fs_free_bytes()`：受限的文件系统操作。
- `sample_json_encode()`：唯一 canonical sample JSON 序列化器。
- `demo_time_now_ms()` / `demo_time_utc_date()`：毫秒时间和 `YYYYMMDD` UTC 日期。
- `demo_log_line()`：对给定 `FILE *` 执行受检查的单行日志写入。

## 状态、统计与禁用生命周期

不要把所有非 0 值都当成同一种错误。`DEMO_STATUS_DISABLED` 是可预期状态，用于未打开 sink、已关闭 ADC 和保留模块；负值才是需要处理的错误。对 runtime，优先查看 `stats` 的成功/错误计数，再定位单个 sink。

默认禁用模块都使用 `DEMO_DEFINE_DISABLED_MODULE`，`initialize/start/stop/status` 全部返回 `DEMO_STATUS_DISABLED`，不创建线程、不访问硬件。启用某模块时，必须用真实实现替换宏，并为四个生命周期阶段添加测试；不要只改返回值来冒充完成。

## 添加真实传感器源

1. 先获得传感器型号、寄存器表、从站地址、串口参数、CRC、字节序、缩放和超时规则；缺失时不猜。
2. 为 `adc` 定义与 `adc_source_read()` 同样产生 `sensor_sample_t` 的 backend，或将 source 扩展为 ops/context 接口。
3. 把 CRC/超时/无效通道表达在 `valid_channels` 和 `quality`，不得用看似正常的假值覆盖错误。
4. 用已知 Modbus 帧添加纯解码测试，再接 `/dev/ttymxc0`。真实 I/O 必须等授权且在实板记录证据。
5. 保留 mock backend，使 Windows 回归不依赖传感器。

## 替换 mock sinks

- **MQTT**：当前 outbox 只是 durable pending record log，没有 PUBACK/drain。未来 transport 使用配置 Broker/TLS/凭据并在真实 QoS 1 PUBACK 后维护独立的 broker-drain checkpoint；不得把 `storage.cursor` 当成网络确认，也不要恢复旧参考项目的 raw MQTT 全局 API。

`publish_interval_ms` 仅为这个未来 broker-drain worker 保留；当前 runtime 每个成功持久化的 sample 都立即追加一条 pending record，不按该字段节流。
- **CAN**：保留 `can_encode_sensor_frames()` 的纯 codec，新建 SocketCAN sink；只有 MCP2515/USB-CAN 已产生 `can0` 且 bitrate/DBC 被确认后才发送。
- **Storage**：Linux 适配层先发现 `/run/media` 下的真实 TF 挂载点，再把结果传给 `storage_open()`；不硬编码分区目录名。

替换 transport 时，保持 codec 与 I/O 分离，这样 Windows 仍可做字节级验证。

## 代码规则

- **C11**：`CMAKE_C_STANDARD=11`、禁用 compiler extensions；Windows 和后续 ARM64 共用业务源码。
- **bounded buffer**：函数同时接收 pointer/capacity，用 `snprintf`、长度检查和 `written` 报告结果；不得引入 `strcpy/sprintf`。
- **checked I/O**：检查 `fopen/fputs/fprintf/fflush/fclose`、磁盘空间和重命名结果；失败转换为具体 `demo_status_t`。
- **no credential**：源码、示例配置、测试、文档和日志不得包含真实密码、token 或私钥；`changeit` 只是明确占位符。
- **可测性**：协议转换保持纯函数，文件/网络/总线通过 sink 隔离；任何新失败路径都先写自动测试。
