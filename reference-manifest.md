# Reference manifest

## 交接说明

本清单用于区分“直接迁移后修改”、“仅迁移行为/架构”和“全新便携实现”。开发者应以当前头文件和测试为 API 真值：MQTT 公开接口是 `mqtt_build_topic()`、`mqtt_build_payload()` 和 `mqtt_sink_*`，不得恢复参考工程中依赖 RT-Thread/uMQTT 全局状态的 raw MQTT API。CAN 同理以 `can_encode_*` 和 `can_sink_*` 为真值，不直接复制 HAL/SocketCAN 旧实现。

文档中的板卡信息来自只读整理文件 `OKMX8MM-C_资料与Demo实施整理.md` 与本工程设计说明。本任务没有执行 VM、Linux 或开发板命令；Linux 6.1.36 资料也未证明原生 CAN 可用。任何 RS485、TF、Broker、`can0`、ARM64 和 systemd 成功表述都必须在后续实板验收中有独立证据。

## 参考源树

The source trees below were used read-only and remain unchanged:

- `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\China-STM32F407-ATK-EXPLORER\China-STM32F407-ATK-EXPLORER`
- `D:\BaiduNetdiskDownload\别人的\我的资源\项目一\data-collector-1\data-collector-1`

## 文件级迁移清单

| New file | Source file | Method | Adaptation |
| --- | --- | --- | --- |
| `modules/util/crc32.c` | `China-STM32F407-ATK-EXPLORER/applications/util/crc32/crc32.c` | Copy then adapt | Renamed the public API to `demo_crc32`, accepts `const void *` and `size_t`, and handles a null non-empty input safely. |
| `modules/util/crc32.h` | `China-STM32F407-ATK-EXPLORER/applications/util/crc32/crc32.h` | Copy then adapt | Replaced the unnamespaced `crc32(const char *, int)` declaration with the bounded public contract. |
| `modules/util/bytes_utils.c` | `China-STM32F407-ATK-EXPLORER/applications/util/bytes/bytes-utils.c` | Copy then adapt | Retained signed int16 big-endian behavior as `demo_write_i16_be` and added the matching bounded read helper. |
| `modules/util/bytes_utils.h` | `China-STM32F407-ATK-EXPLORER/applications/util/bytes/bytes-utils.h` | Copy then adapt | Removed unbounded conversion helpers and exposes only the needed namespaced byte-order API. |
| `modules/util/base64.c` | `China-STM32F407-ATK-EXPLORER/applications/util/base64/base64.c` | Copy then adapt | Replaced unchecked index access with guarded reads; validates alphabet and padding and checks output capacities. |
| `modules/util/base64.h` | `China-STM32F407-ATK-EXPLORER/applications/util/base64/base64.h` | Copy then adapt | Replaced unbounded legacy functions with status-returning bounded encode/decode APIs. |
| `modules/util/md5.c` | `China-STM32F407-ATK-EXPLORER/applications/util/md5/md5.c` | Copy then adapt | Retained the MD5 implementation, made inputs const/lengths `size_t`, fixed the local include, and namespaced digest/verify exports. |
| `modules/util/md5.h` | `China-STM32F407-ATK-EXPLORER/applications/util/md5/md5.h` | Copy then adapt | Replaced the legacy mutable `uint32_t` API and exposed namespaced compatibility functions. |
| `modules/util/crc16.c` | `data-collector-1/collector/src/crc/crc-16.c` | Copy then adapt | Retained Modbus CRC16 behavior as `demo_crc16_modbus` while avoiding signed table-index access. |
| `modules/util/crc16.h` | `data-collector-1/collector/src/crc/crc-16.h` | Copy then adapt | Replaced `crc16_digest(const unsigned char *, unsigned int)` with the `size_t` namespaced API. |
| `modules/util/time_utils.c`, `modules/util/time_utils.h` | `China-STM32F407-ATK-EXPLORER/applications/util/time/time-utils.c`, `time-utils.h` | Behavior reference; not copied | The reference includes `rtthread.h`, `rtdbg.h`, and `board.h`; portable code uses `timespec_get` and `gmtime_s` on Windows or `gmtime_r` elsewhere. |
| `modules/util/log.c`, `modules/util/log.h` | New file | New portable helper | Checked `FILE *` logging with namespaced status reporting; no RT-Thread logging dependency. |
| `modules/can/can_codec.c`, `modules/can/can_codec.h` | `China-STM32F407-ATK-EXPLORER/applications/can/can.c` | Behavior migration; not copied | Retained the standard IDs and six signed-int16 big-endian packing in a pure portable codec; HAL operations are not copied. |
| `modules/can/can_sink_file.c`, `modules/can/can_sink.h` | `data-collector-1/collector/src/carriage-can/carriage-can.c` | Architecture reference; not copied | Retained the CAN transport separation while substituting a checked Windows-compatible file trace sink; SocketCAN operations are not copied. |
| `modules/storage/storage.c`, `modules/storage/storage.h` | `China-STM32F407-ATK-EXPLORER/applications/adc/adc-storage.c` | Behavior migration; not copied | Retained dated-file rollover, recoverable cursor, and oldest-data cleanup behavior while replacing RT-Thread filesystem calls with checked portable file operations and strict root-bounded eight-digit date deletion. |
| `modules/util/sample_json.c`, `modules/util/sample_json.h` | New portable helper | New implementation | Defines one bounded, canonical sample JSON representation shared by durable storage and later MQTT payload generation. |
| `modules/util/fs_utils.c`, `modules/util/fs_utils.h` | `China-STM32F407-ATK-EXPLORER/applications/adc/adc-storage.c` | Behavior migration; not copied | Replaces RT-Thread directory and free-space calls with component-wise directory creation, Windows disk-space queries, and guarded date-directory discovery/removal. |
| `modules/mqtt/mqtt_codec.c`, `modules/mqtt/mqtt_codec.h`, `modules/mqtt/mqtt_sink_file.c`, `modules/mqtt/mqtt_sink.h` | `China-STM32F407-ATK-EXPLORER/applications/mqtt/mqtt.c` | Topic/QoS behavior migration; not copied | Retains bounded cloud-topic generation and QoS 1 semantics while replacing uMQTT/RT-Thread transport with a checked, flushed portable JSONL outbox. Real broker verification is deferred to the board phase. |
| `include/demo_module.h`, `modules/daemon/daemon.*` | `China-STM32F407-ATK-EXPLORER/applications/daemon` | Interface/behavior reference; not copied | Retains a compile-safe lifecycle descriptor only; daemon work remains disabled. |
| `modules/device-register/device_register.*` | `China-STM32F407-ATK-EXPLORER/applications/device-register` | Interface/behavior reference; not copied | Retains a compile-safe lifecycle descriptor only; registration remains disabled. |
| `modules/heart-beat/heart_beat.*` | `China-STM32F407-ATK-EXPLORER/applications/heart-beat` | Interface/behavior reference; not copied | Retains a compile-safe lifecycle descriptor only; heartbeat timing remains disabled. |
| `modules/led/led.*` | `China-STM32F407-ATK-EXPLORER/applications/led` | Interface/behavior reference; not copied | Retains a compile-safe lifecycle descriptor only; LED access remains disabled. |
| `modules/lte/lte.*` | `China-STM32F407-ATK-EXPLORER/applications/lte` | Interface/behavior reference; not copied | Retains a compile-safe lifecycle descriptor only; modem access remains disabled. |
| `modules/ota/ota.*` | `China-STM32F407-ATK-EXPLORER/applications/ota` | Interface/behavior reference; not copied | Retains a compile-safe lifecycle descriptor only; OTA transport remains disabled. |
| `modules/rtc/rtc.*` | `China-STM32F407-ATK-EXPLORER/applications/rtc` | Interface/behavior reference; not copied | Retains a compile-safe lifecycle descriptor only; clock access remains disabled. |
| `modules/uart/uart.*` | `China-STM32F407-ATK-EXPLORER/applications/uart` | Interface/behavior reference; not copied | Retains a compile-safe lifecycle descriptor only; serial I/O remains disabled. |
| `modules/modbus/modbus.*` | `data-collector-1/collector/src/modbus-rtu`, `data-collector-1/collector/src/crc/crc-16.c` | Interface/behavior reference; not copied | Retains a compile-safe lifecycle descriptor and Modbus CRC16 provenance only; serial I/O remains disabled. |
