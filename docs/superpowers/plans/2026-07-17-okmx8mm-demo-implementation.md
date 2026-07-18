# OKMX8MM-C Sensor Gateway Demo Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a Windows-verifiable C11 demo that acquires six-channel sensor samples, persists them in an SD/TF-compatible file layout, records MQTT QoS 1 cloud messages, encodes the same data into the required CAN frames, and retains all requested module templates for later OKMX8MM-C ARM64 Linux adaptation.

**Architecture:** The program uses one immutable `sensor_sample_t` as the boundary between acquisition and three independent outputs: storage, MQTT, and CAN. Windows uses deterministic mock adapters and local files; hardware-facing concerns stay behind interfaces so a later authorized Linux/board phase can replace adapters without changing the model, codecs, or tests.

**Tech Stack:** ISO C11, CMake 4.3.3, Ninja 1.12.1, Zig 0.14.1 as a project-local Windows C compiler, CTest, PowerShell 5.1+, JSON Lines, INI configuration.

> **Post-review implementation note (updated 2026-07-19):** The final implementation supersedes older step text below where it differs. It uses 12 CTest tests, including a real-process Windows Unicode absolute-path regression, a strong `storage.cursor` bound to the final durable JSONL line, persistent MQTT/CAN append logs, sequence recovery across runtime restarts, and an independent reserved `publish_interval_ms` for a future broker-drain worker. The local storage cursor never represents a broker ACK.

## Global Constraints

- Target hardware is Forlinx OKMX8MM-C V2.0 with NXP i.MX8M Mini; the eventual runtime is ARM64 Linux.
- Do not start or modify a virtual machine, enter Linux, flash the board, or modify the board filesystem in this plan.
- Preserve both reference projects unchanged; copy only listed portable files and record provenance in `reference-manifest.md`.
- Keep `adc`, `can`, `daemon`, `device-info`, `device-register`, `device-settings`, `heart-beat`, `led`, `lte`, `mqtt`, `ota`, `rtc`, `uart`, `storage`, `modbus`, and `util` directories.
- Disabled modules compile and return `DEMO_STATUS_DISABLED` without threads or hardware access.
- Windows uses a deterministic six-channel source; sampling defaults to 20 ms. The configured 10 s publish interval is reserved for a future broker-drain worker and does not throttle the current pending-record sink.
- Persist before MQTT/CAN; one output failure must not suppress the other output or delete stored data.
- CAN defaults: 250 kbit/s metadata, 11-bit frames, `0x300`/`0x301`, three signed big-endian int16 values, DLC 8, bytes 6–7 zero.
- Retain `0x400` lockout types 0–2 as an inactive codec template.
- MQTT defaults to `/system/device/{model}/{sn}/adc/post/bin` and QoS 1; no source-embedded credentials.
- Windows storage defaults to `runtime-data/YYYYMMDD/samples.jsonl` with a CRC32 cursor.
- Do not claim real RS485, TF, broker, SocketCAN, ARM64, or board verification.
- Every production change follows a focused red-green-refactor test cycle.

---

## File Map

- `CMakeLists.txt`, `cmake/warnings.cmake`, `scripts/bootstrap-tools.ps1`, `scripts/build-windows.ps1` — reproducible local build.
- `include/demo_status.h`, `include/sensor_sample.h`, `include/demo_module.h` — shared contracts.
- `src/app_config.*`, `src/app_runtime.*`, `src/module_registry.*`, `src/main.c` — application layer.
- `modules/adc/*`, `can/*`, `storage/*`, `mqtt/*`, `device-info/*`, `device-settings/*`, `util/*` — enabled Windows demo modules.
- `modules/daemon/*`, `device-register/*`, `heart-beat/*`, `led/*`, `lte/*`, `ota/*`, `rtc/*`, `uart/*`, `modbus/*` — retained disabled modules.
- `tests/*` — dependency-free C tests registered in CTest.
- `README.md`, `docs/*.md`, `reference-manifest.md` — novice developer and later board handoff.

---

### Task 1: Reproducible Windows C build and test skeleton

**Files:**
- Create: `.gitignore`
- Create: `CMakeLists.txt`
- Create: `cmake/warnings.cmake`
- Create: `scripts/bootstrap-tools.ps1`
- Create: `scripts/build-windows.ps1`
- Create at bootstrap: `.tools/bin/zig-cc.cmd`
- Create: `include/demo_status.h`
- Create: `include/sensor_sample.h`
- Create: `tests/test_harness.h`
- Create: `tests/test_smoke.c`
- Create: `src/main.c`

**Interfaces:**
- Consumes: Windows PowerShell and official Zig/Kitware/Ninja release endpoints.
- Produces: `scripts/build-windows.ps1 [-Clean] [-Test]`, `demo_status_t`, `sensor_sample_t`, and the common CMake/CTest base.

- [ ] **Step 1: Initialize only the new project**

```powershell
Set-Location 'D:\BaiduNetdiskDownload\别人的\我的资源\项目一\okmx8mm-demo'
git init --initial-branch=main
```

Expected: an empty repository only in `okmx8mm-demo`.

- [ ] **Step 2: Add the failing smoke contract**

Create `include/demo_status.h`:

```c
#ifndef DEMO_STATUS_H
#define DEMO_STATUS_H
typedef enum demo_status {
    DEMO_STATUS_OK = 0,
    DEMO_STATUS_DISABLED = 1,
    DEMO_STATUS_INVALID_ARGUMENT = -1,
    DEMO_STATUS_CONFIG_ERROR = -2,
    DEMO_STATUS_IO_ERROR = -3,
    DEMO_STATUS_FORMAT_ERROR = -4,
    DEMO_STATUS_CRC_ERROR = -5,
    DEMO_STATUS_CAPACITY_ERROR = -6
} demo_status_t;
#endif
```

Create `include/sensor_sample.h`:

```c
#ifndef SENSOR_SAMPLE_H
#define SENSOR_SAMPLE_H
#include <stdint.h>
#define SENSOR_CHANNEL_COUNT 6U
#define SENSOR_ALL_CHANNELS_MASK 0x3FU
typedef struct sensor_sample {
    int64_t timestamp_ms;
    uint32_t sequence;
    int16_t values[SENSOR_CHANNEL_COUNT];
    uint8_t valid_channels;
    uint16_t quality;
} sensor_sample_t;
#endif
```

Create `tests/test_harness.h`:

```c
#ifndef TEST_HARNESS_H
#define TEST_HARNESS_H
#include <stdio.h>
#include <string.h>
#define TEST_ASSERT_TRUE(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%d assertion failed: %s\n", __FILE__, __LINE__, #expr); \
        return 1; \
    } \
} while (0)
#define TEST_ASSERT_EQ_INT(expected, actual) \
    TEST_ASSERT_TRUE((long long)(expected) == (long long)(actual))
#define TEST_ASSERT_EQ_STR(expected, actual) \
    TEST_ASSERT_TRUE(strcmp((expected), (actual)) == 0)
#define TEST_RUN(fn) do { int result = (fn)(); if (result != 0) return result; } while (0)
#endif
```

Create `tests/test_smoke.c`:

```c
#include "demo_status.h"
#include "sensor_sample.h"
#include "test_harness.h"
static int test_public_contract(void) {
    sensor_sample_t sample = {0};
    TEST_ASSERT_EQ_INT(6, SENSOR_CHANNEL_COUNT);
    TEST_ASSERT_EQ_INT(0x3F, SENSOR_ALL_CHANNELS_MASK);
    TEST_ASSERT_EQ_INT(0, DEMO_STATUS_OK);
    TEST_ASSERT_EQ_INT(1, DEMO_STATUS_DISABLED);
    TEST_ASSERT_EQ_INT(0, sample.sequence);
    return 0;
}
int main(void) {
    TEST_RUN(test_public_contract);
    return 0;
}
```

- [ ] **Step 3: Verify the pre-build failure**

Run `powershell -ExecutionPolicy Bypass -File .\scripts\build-windows.ps1 -Test`.

Expected: FAIL because the build script does not exist.

- [ ] **Step 4: Add pinned project-local tooling**

Create `scripts/bootstrap-tools.ps1`:

```powershell
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tools = Join-Path $root '.tools'
$downloads = Join-Path $tools 'downloads'
New-Item -ItemType Directory -Force -Path $downloads | Out-Null
$items = @(
    @{ Name='zig'; File='zig.zip'; Url='https://ziglang.org/download/0.14.1/zig-x86_64-windows-0.14.1.zip'; Inner='zig-x86_64-windows-0.14.1' },
    @{ Name='cmake'; File='cmake.zip'; Url='https://github.com/Kitware/CMake/releases/download/v4.3.3/cmake-4.3.3-windows-x86_64.zip'; Inner='cmake-4.3.3-windows-x86_64' },
    @{ Name='ninja'; File='ninja.zip'; Url='https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip'; Inner='' }
)
foreach ($item in $items) {
    $target = Join-Path $tools $item.Name
    if (Test-Path $target) { continue }
    $archive = Join-Path $downloads $item.File
    $expanded = Join-Path $downloads ($item.Name + '-expanded')
    Invoke-WebRequest -UseBasicParsing -Uri $item.Url -OutFile $archive
    Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $expanded
    Expand-Archive -LiteralPath $archive -DestinationPath $expanded
    if ($item.Inner) {
        Move-Item -LiteralPath (Join-Path $expanded $item.Inner) -Destination $target
    } else {
        New-Item -ItemType Directory -Force -Path $target | Out-Null
        Move-Item -Path (Join-Path $expanded '*') -Destination $target
    }
}
$bin = Join-Path $tools 'bin'
New-Item -ItemType Directory -Force -Path $bin | Out-Null
$wrapper = '@echo off' + [Environment]::NewLine +
    '"%~dp0..\zig\zig.exe" cc %*' + [Environment]::NewLine
[IO.File]::WriteAllText((Join-Path $bin 'zig-cc.cmd'), $wrapper, [Text.Encoding]::ASCII)
& (Join-Path $tools 'zig\zig.exe') version
& (Join-Path $tools 'cmake\bin\cmake.exe') --version
& (Join-Path $tools 'ninja\ninja.exe') --version
```

This creates `.tools/zig`, `.tools/cmake`, `.tools/ninja`, and a two-line compiler wrapper. It skips expanded tools, stops on error, and prints all versions. Create `scripts/build-windows.ps1`:

```powershell
param([switch]$Clean, [switch]$Test)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'bootstrap-tools.ps1')
$build = Join-Path $root 'build\windows'
if ($Clean -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }
$cmake = Join-Path $root '.tools\cmake\bin\cmake.exe'
$args = @('-S', $root, '-B', $build, '-G', 'Ninja',
    "-DCMAKE_MAKE_PROGRAM=$root\.tools\ninja\ninja.exe",
    "-DCMAKE_C_COMPILER=$root\.tools\bin\zig-cc.cmd",
    '-DCMAKE_BUILD_TYPE=Debug')
& $cmake @args
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $cmake --build $build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($Test) {
    & (Join-Path $root '.tools\cmake\bin\ctest.exe') --test-dir $build --output-on-failure
    exit $LASTEXITCODE
}
```

Create `cmake/warnings.cmake`:

```cmake
function(demo_enable_warnings target)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
endfunction()
```

Create `src/main.c` with `puts("OKMX8MM-C demo skeleton");`. Create `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.25)
project(okmx8mm_demo VERSION 0.1.0 LANGUAGES C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
include(CTest)
include(cmake/warnings.cmake)
add_executable(okmx8mm-demo src/main.c)
target_include_directories(okmx8mm-demo PRIVATE include)
demo_enable_warnings(okmx8mm-demo)
add_executable(test_smoke tests/test_smoke.c)
target_include_directories(test_smoke PRIVATE include tests)
demo_enable_warnings(test_smoke)
add_test(NAME smoke COMMAND test_smoke)
```

`.gitignore` contains `.tools/`, `build/`, `runtime-data/`, `test-output/`, `.vs/`, `.vscode/`, and `*.user`.

- [ ] **Step 5: Build, test, and commit**

Run `.\scripts\build-windows.ps1 -Clean -Test`.

Expected: versions 0.14.1/4.3.3/1.12.1 and 1/1 test passing.

```powershell
git add .gitignore CMakeLists.txt cmake scripts include src tests docs
git commit -m "build: add portable Windows C toolchain"
```

---

### Task 2: Configuration, identity, and validation

**Files:**
- Create: `config/demo.ini`
- Create: `src/app_config.h` / `src/app_config.c`
- Create: `modules/device-info/device_info.h` / `device_info.c`
- Create: `modules/device-settings/device_settings.h` / `device_settings.c`
- Create: `tests/test_config.c`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: `demo_status_t`.
- Produces: `app_config_defaults(app_config_t *)`, `app_config_load(const char *, app_config_t *, char *, size_t)`, `app_config_validate(const app_config_t *, char *, size_t)`, identity accessors, and `device_settings_load`.

- [ ] **Step 1: Write the configuration tests**

Define:

```c
#define DEMO_PATH_MAX 260U
typedef struct app_config {
    char model[32];
    char serial_number[32];
    char software_version[16];
    uint32_t sample_interval_ms;
    uint32_t publish_interval_ms;
    char storage_root[DEMO_PATH_MAX];
    uint64_t storage_min_free_bytes;
    char mqtt_broker[128];
    char mqtt_username[64];
    char mqtt_password[64];
    uint8_t mqtt_qos;
    uint32_t can_bitrate;
    char can_interface[16];
    uint32_t mock_seed;
} app_config_t;
```

`tests/test_config.c` covers defaults `QSYJC-B-06`, `changeit`, `0.1.0`, 20, 10000, `runtime-data`, QoS 1, 250000, `can0`, and seed 20260717. It writes temporary INI files to verify overrides and rejects zero interval, QoS 2, unknown keys, numeric trailing text, overlong strings, and missing `=`. It accepts blank lines, `#`/`;` comments, and section headers.

- [ ] **Step 2: Observe failure**

Register `test_config` in CMake and run `.\scripts\build-windows.ps1 -Test`.

Expected: compile failure for missing `app_config.h` or unresolved `app_config_defaults`.

- [ ] **Step 3: Implement bounded parsing**

`app_config_load` calls defaults, uses `fgets`, trims ASCII whitespace, parses one `key=value` per line, parses numbers through `strtoul`/`strtoull` with end-pointer checks, capacity-checks every string, rejects unknown keys with `line N: unknown key '<key>'`, closes the file on every path, then validates:

```c
model[0] != '\0'
serial_number[0] != '\0'
sample_interval_ms >= 1 && sample_interval_ms <= 60000
1 <= publish_interval_ms && publish_interval_ms <= 3600000
storage_root[0] != '\0'
mqtt_qos == 1
can_bitrate == 250000 || can_bitrate == 500000
mock_seed != 0
```

Identity accessors return pointers into a validated config. `device_settings_load` delegates to `app_config_load`. Create:

```ini
[device]
model=QSYJC-B-06
serial_number=changeit
software_version=0.1.0
[sampling]
sample_interval_ms=20
publish_interval_ms=10000
mock_seed=20260717
[storage]
storage_root=runtime-data
storage_min_free_bytes=8589934592
[mqtt]
mqtt_broker=
mqtt_username=
mqtt_password=
mqtt_qos=1
[can]
can_bitrate=250000
can_interface=can0
```

- [ ] **Step 4: Test and commit**

Run `.\build\windows\test_config.exe` and `.\scripts\build-windows.ps1 -Test`.

Expected: 2/2 CTest cases pass.

```powershell
git add config src/app_config.* modules/device-info modules/device-settings tests/test_config.c CMakeLists.txt
git commit -m "feat: add validated demo configuration"
```

---

### Task 3: Portable utility migration with provenance and safety fixes

**Files:**
- Create by copy/adaptation: `modules/util/crc32.*`, `bytes_utils.*`, `base64.*`, `md5.*`, `crc16.*`
- Create: `modules/util/time_utils.*` / `log.*`
- Create: `tests/test_util.c`
- Create: `reference-manifest.md`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: exact reference files listed below.
- Produces: `demo_crc32`, `demo_crc16_modbus`, byte-order helpers, bounded Base64, MD5 compatibility, UTC time/date, and logging.

- [ ] **Step 1: Write utility vector tests**

Assert CRC32 `"123456789" = 0xCBF43926`; Modbus CRC16 `01 03 00 00 00 0A = 0xCDC5` with wire bytes `C5 CD`; `-456` big-endian is `FE 38`; Base64 vectors `f/fo/foo` are `Zg==/Zm8=/Zm9v`; MD5 `abc` is `900150983cd24fb0d6963f7d28e17f72`; UTC date for `1735689600000` is `20250101`.

- [ ] **Step 2: Observe failure**

Run `.\scripts\build-windows.ps1 -Test`.

Expected: compile or link failure for `demo_crc32`.

- [ ] **Step 3: Copy only allowed source files**

```powershell
$stm='..\China-STM32F407-ATK-EXPLORER\China-STM32F407-ATK-EXPLORER\applications\util'
$collector='..\data-collector-1\data-collector-1\collector\src'
New-Item -ItemType Directory -Force modules\util | Out-Null
Copy-Item "$stm\crc32\crc32.c" modules\util\crc32.c
Copy-Item "$stm\crc32\crc32.h" modules\util\crc32.h
Copy-Item "$stm\bytes\bytes-utils.c" modules\util\bytes_utils.c
Copy-Item "$stm\bytes\bytes-utils.h" modules\util\bytes_utils.h
Copy-Item "$stm\base64\base64.c" modules\util\base64.c
Copy-Item "$stm\base64\base64.h" modules\util\base64.h
Copy-Item "$stm\md5\md5.c" modules\util\md5.c
Copy-Item "$stm\md5\md5.h" modules\util\md5.h
Copy-Item "$collector\crc\crc-16.c" modules\util\crc16.c
Copy-Item "$collector\crc\crc-16.h" modules\util\crc16.h
```

- [ ] **Step 4: Adapt APIs and remove unsafe access**

Use:

```c
uint32_t demo_crc32(const void *data, size_t length);
uint16_t demo_crc16_modbus(const uint8_t *data, size_t length);
void demo_write_i16_be(uint8_t output[2], int16_t value);
int16_t demo_read_i16_be(const uint8_t input[2]);
demo_status_t demo_base64_encode(const uint8_t *, size_t, char *, size_t, size_t *);
demo_status_t demo_base64_decode(const char *, uint8_t *, size_t, size_t *);
int64_t demo_time_now_ms(void);
demo_status_t demo_time_utc_date(int64_t timestamp_ms, char output[9]);
```

Guard each Base64 input index:

```c
const uint32_t a = input_index < input_length ? input[input_index++] : 0U;
const uint32_t b = input_index < input_length ? input[input_index++] : 0U;
const uint32_t c = input_index < input_length ? input[input_index++] : 0U;
```

Reject invalid alphabet/padding and short output buffers. Replace RT-Thread time calls with `timespec_get` and `gmtime_s` on Windows / `gmtime_r` elsewhere. Namespace exported symbols `demo_*`.

- [ ] **Step 5: Record provenance, test, and commit**

`reference-manifest.md` has `New file`, `Source file`, `Method`, `Adaptation` columns. List ten copied files; mark RT-Thread `time-utils.c` as behavior reference because it includes `rtthread.h`, `rtdbg.h`, and `board.h`. State both source trees remain unchanged.

Run `.\build\windows\test_util.exe` and `.\scripts\build-windows.ps1 -Test`.

Expected: 3/3 tests pass with no warning.

```powershell
git add modules/util tests/test_util.c reference-manifest.md CMakeLists.txt
git commit -m "feat: migrate portable utility layer"
```

---

### Task 4: Deterministic six-channel acquisition adapter

**Files:**
- Create: `modules/adc/adc.h` / `adc_mock.c`
- Create: `tests/test_adc_mock.c`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: `sensor_sample_t`, `demo_status_t`.
- Produces: `adc_mock_initialize`, `adc_source_read`, and `adc_source_close`.

- [ ] **Step 1: Write deterministic tests**

Interface:

```c
typedef struct adc_source {
    uint32_t random_state;
    uint32_t next_sequence;
    int initialized;
} adc_source_t;
demo_status_t adc_mock_initialize(adc_source_t *, uint32_t seed);
demo_status_t adc_source_read(adc_source_t *, int64_t timestamp_ms, sensor_sample_t *);
void adc_source_close(adc_source_t *);
```

Tests reject null/seed 0; verify first sequence 0, supplied timestamp, mask `0x3F`, quality 0; verify identical seeds yield identical values; verify second read increments and differs; verify closed sources reject reads.

- [ ] **Step 2: Observe failure**

Run `.\scripts\build-windows.ps1 -Test`.

Expected: missing `adc.h`.

- [ ] **Step 3: Implement deterministic xorshift32 acquisition**

```c
static uint32_t next_random(uint32_t *state) {
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}
static const int16_t centers[6] = {100, 200, 300, 400, 500, 600};
for (size_t i = 0; i < SENSOR_CHANNEL_COUNT; ++i) {
    int32_t offset = (int32_t)(next_random(&source->random_state) % 41U) - 20;
    sample->values[i] = (int16_t)(centers[i] + offset);
}
```

Assign `sequence = next_sequence++`, caller timestamp, all-channel mask, quality 0.

- [ ] **Step 4: Test and commit**

Run `.\build\windows\test_adc_mock.exe` and the full build/test.

Expected: 4/4 pass.

```powershell
git add modules/adc tests/test_adc_mock.c CMakeLists.txt
git commit -m "feat: add deterministic sensor acquisition"
```

---

### Task 5: CAN protocol codec and Windows trace sink

**Files:**
- Create: `modules/can/can_codec.h` / `can_codec.c`
- Create: `modules/can/can_sink.h` / `can_sink_file.c`
- Create: `tests/test_can_codec.c`
- Modify: `CMakeLists.txt` and `reference-manifest.md`

**Interfaces:**
- Consumes: sample model and big-endian helpers.
- Produces: `can_frame_t`, `can_encode_sensor_frames`, `can_encode_lockout`, and file sink open/send/close.

- [ ] **Step 1: Write byte-exact tests**

```c
typedef struct can_frame {
    uint32_t id;
    uint8_t dlc;
    uint8_t data[8];
    int extended;
} can_frame_t;
```

For values `{123,-456,32767,-32768,0,42}` assert:

```text
0x300 DLC8: 00 7B FE 38 7F FF 00 00
0x301 DLC8: 80 00 00 00 00 2A 00 00
```

Reject incomplete valid masks. Verify `0x400` types 0/1/2 in byte 0 with other bytes zero and reject type 3.

- [ ] **Step 2: Observe failure**

Run full tests; expect missing `can_codec.h`.

- [ ] **Step 3: Implement codec and sink**

Zero both frames, set standard IDs/DLC, call `demo_write_i16_be` at offsets 0/2/4, and do not scale values a second time. The inactive lockout codec is:

```c
demo_status_t can_encode_lockout(uint8_t type, can_frame_t *frame) {
    if (frame == NULL || type > 2U) return DEMO_STATUS_INVALID_ARGUMENT;
    memset(frame, 0, sizeof *frame);
    frame->id = 0x400U;
    frame->dlc = 8U;
    frame->data[0] = type;
    return DEMO_STATUS_OK;
}
```

The file sink writes `sequence=7 id=0x300 dlc=8 data=007BFE387FFF0000` and flushes after each two-frame sample. Every write is checked.

- [ ] **Step 4: Record provenance, test, and commit**

Map STM32 `applications/can/can.c` as ID/packing behavior migration and collector `src/carriage-can/carriage-can.c` as SocketCAN architecture reference. HAL/socket operations are not copied.

Run focused CAN and full tests; expect 5/5 pass.

```powershell
git add modules/can tests/test_can_codec.c CMakeLists.txt reference-manifest.md
git commit -m "feat: encode and trace mine-truck CAN frames"
```

---

### Task 6: Durable JSONL storage and CRC-protected storage cursor

**Files:**
- Create: `modules/util/sample_json.h` / `sample_json.c`
- Create: `modules/util/fs_utils.h` / `fs_utils.c`
- Create: `modules/storage/storage.h` / `storage.c`
- Create: `tests/test_storage.c`
- Modify: `CMakeLists.txt` and `reference-manifest.md`

**Interfaces:**
- Consumes: `sensor_sample_t`, CRC32, UTC date, configured root/minimum free bytes.
- Produces: `sample_json_encode`, `storage_open`, `storage_append`, `storage_mark_uploaded`, `storage_load_cursor`, `storage_enforce_space`, `storage_find_oldest_date`, `storage_close`.

- [ ] **Step 1: Write storage tests**

Define:

```c
typedef struct storage_cursor {
    uint32_t sequence;
    uint32_t line_crc32;
} storage_cursor_t;
typedef struct storage_context {
    char root[DEMO_PATH_MAX];
    FILE *sample_file;
    char open_date[9];
    uint32_t append_since_flush;
    uint64_t min_free_bytes;
} storage_context_t;
```

Use `test-output/storage` and timestamp `1735689600000`. Assert creation of `20250101/samples.jsonl`, one valid JSON line, append after reopen, atomic cursor round trip, CRC failure after one-byte corruption, next-day file rollover, oldest valid eight-digit date selection, and nonfatal I/O error for an unwritable root.

- [ ] **Step 2: Observe failure**

Run full tests.

Expected: missing `storage.h`.

- [ ] **Step 3: Implement canonical sample JSON**

Signature:

```c
demo_status_t sample_json_encode(const sensor_sample_t *sample,
                                 char *output, size_t capacity,
                                 size_t *written);
```

Exact fixed-order output:

```json
{"timestamp":1735689600000,"sequence":42,"validChannels":63,"values":[123,-456,32767,-32768,0,42],"quality":0}
```

Use `snprintf` and reject truncation. Storage and MQTT both call this function.

- [ ] **Step 4: Implement durable append and cursor**

Create directories component-by-component; open `samples.jsonl` with `"ab"`; write JSON plus newline; check `fwrite`/`fflush`. Cursor preimage:

```text
sequence=42
line_crc32=CBF43926
```

Append `cursor_crc32=%08X\n` where CRC covers the preceding two lines. Write `upload.cursor.tmp`, flush/close, replace `upload.cursor` by rename, and verify CRC before exposing values.

`storage_enforce_space` uses `GetDiskFreeSpaceExA` on Windows and `statvfs` only under a non-Windows conditional. It deletes only eight-digit date directories beneath the configured root, never the open date; if the threshold stays unmet it returns `DEMO_STATUS_CAPACITY_ERROR`.

- [ ] **Step 5: Record provenance, test, and commit**

Map STM32 `applications/adc/adc-storage.c` as date/cursor/cleanup behavior migration; do not copy RT-Thread filesystem calls.

Run focused storage and full tests.

Expected: 6/6 pass and dated JSONL evidence exists.

```powershell
git add modules/storage modules/util/sample_json.* modules/util/fs_utils.* tests/test_storage.c CMakeLists.txt reference-manifest.md
git commit -m "feat: persist samples with recoverable cursor"
```

---

### Task 7: MQTT topic/payload codec and offline cloud outbox

**Files:**
- Create: `modules/mqtt/mqtt_codec.h` / `mqtt_codec.c`
- Create: `modules/mqtt/mqtt_sink.h` / `mqtt_sink_file.c`
- Create: `tests/test_mqtt_codec.c`
- Modify: `CMakeLists.txt` and `reference-manifest.md`

**Interfaces:**
- Consumes: identity, sample model, canonical sample JSON.
- Produces: `mqtt_build_topic`, `mqtt_build_payload`, `mqtt_sink_file_open`, `mqtt_sink_publish`, `mqtt_sink_close`.

- [ ] **Step 1: Write topic/payload tests**

Assert:

```text
model=QSYJC-B-06
serial=SN001
topic=/system/device/QSYJC-B-06/SN001/adc/post/bin
qos=1
```

Payload exactly equals Task 6 canonical JSON. Reject empty identity and `/`, `+`, `#`, control characters, short buffers, and any QoS other than 1.

- [ ] **Step 2: Observe failure**

Run full tests.

Expected: missing `mqtt_codec.h`.

- [ ] **Step 3: Implement codec and outbox**

```c
demo_status_t mqtt_build_topic(const char *model, const char *serial,
                               char *output, size_t capacity);
demo_status_t mqtt_build_payload(const sensor_sample_t *sample,
                                 char *output, size_t capacity, size_t *written);
typedef struct mqtt_sink { FILE *file; uint64_t published_messages; } mqtt_sink_t;
demo_status_t mqtt_sink_file_open(mqtt_sink_t *, const char *path);
demo_status_t mqtt_sink_publish(mqtt_sink_t *, const char *topic, uint8_t qos,
                                const char *payload, uint32_t sequence);
void mqtt_sink_close(mqtt_sink_t *);
```

Each outbox line is:

```json
{"sequence":42,"qos":1,"topic":"/system/device/QSYJC-B-06/SN001/adc/post/bin","payload":{"timestamp":1735689600000,"sequence":42,"validChannels":63,"values":[123,-456,32767,-32768,0,42],"quality":0}}
```

Check every write and flush each complete line.

- [ ] **Step 4: Record provenance, test, and commit**

Map STM32 `applications/mqtt/mqtt.c` as topic/QoS behavior migration. uMQTT/RT-Thread transport is not copied; real broker verification belongs to the later board phase.

Run focused MQTT and full tests.

Expected: 7/7 pass.

```powershell
git add modules/mqtt tests/test_mqtt_codec.c CMakeLists.txt reference-manifest.md
git commit -m "feat: generate MQTT QoS1 cloud outbox"
```

---

### Task 8: Compile-safe retained module templates

**Files:**
- Create: `include/demo_module.h`
- Create: `modules/util/disabled_module.h`
- Create: `modules/daemon/daemon.*`
- Create: `modules/device-register/device_register.*`
- Create: `modules/heart-beat/heart_beat.*`
- Create: `modules/led/led.*`
- Create: `modules/lte/lte.*`
- Create: `modules/ota/ota.*`
- Create: `modules/rtc/rtc.*`
- Create: `modules/uart/uart.*`
- Create: `modules/modbus/modbus.*`
- Create: `src/module_registry.h` / `module_registry.c`
- Create: `tests/test_module_registry.c`
- Modify: `CMakeLists.txt` and `reference-manifest.md`

**Interfaces:**
- Consumes: `demo_status_t`.
- Produces: stable lifecycle descriptors and a registry proving every retained module exists but performs no work.

- [ ] **Step 1: Write registry tests**

```c
typedef struct demo_module {
    const char *name;
    demo_status_t (*initialize)(void);
    demo_status_t (*start)(void);
    demo_status_t (*stop)(void);
    demo_status_t (*status)(void);
} demo_module_t;
const demo_module_t *const *module_registry_all(size_t *count);
```

Assert exactly nine disabled names in order: `daemon`, `device-register`, `heart-beat`, `led`, `lte`, `ota`, `rtc`, `uart`, `modbus`. All four lifecycle calls return `DEMO_STATUS_DISABLED`.

- [ ] **Step 2: Observe failure**

Run full tests.

Expected: missing `module_registry.h`.

- [ ] **Step 3: Implement shared disabled descriptors**

`modules/util/disabled_module.h`:

```c
#ifndef DISABLED_MODULE_H
#define DISABLED_MODULE_H
#include "demo_module.h"
#define DEMO_DEFINE_DISABLED_MODULE(symbol_name, display_name)              \
    static demo_status_t symbol_name##_disabled(void) {                     \
        return DEMO_STATUS_DISABLED;                                        \
    }                                                                       \
    const demo_module_t symbol_name = {                                     \
        display_name, symbol_name##_disabled, symbol_name##_disabled,       \
        symbol_name##_disabled, symbol_name##_disabled                      \
    }
#endif
```

Each module header declares its descriptor, e.g. `extern const demo_module_t daemon_module;`. Each source includes its header plus `disabled_module.h` and invokes `DEMO_DEFINE_DISABLED_MODULE(daemon_module, "daemon");`. Repeat with exact symbol/name pairs. No threads, files, sockets, serial calls, or timers.

- [ ] **Step 4: Register, document, test, and commit**

`module_registry_all` returns a static pointer array in the tested order and writes count 9 when count is non-null. Map each module to the matching STM32 `applications` directory as interface/behavior reference. Map Modbus to collector `src/modbus-rtu` and CRC16; serial I/O stays disabled.

Run focused registry and full tests.

Expected: 8/8 pass.

```powershell
git add include/demo_module.h modules src/module_registry.* tests/test_module_registry.c CMakeLists.txt reference-manifest.md
git commit -m "feat: retain disabled module templates"
```

---

### Task 9: Persist-first runtime and bounded CLI demo

**Files:**
- Create: `src/app_runtime.h` / `app_runtime.c`
- Replace: `src/main.c`
- Create: `tests/test_app_runtime.c`
- Create: `scripts/run-demo.ps1`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: config, ADC source, storage, MQTT sink, CAN codec/sink, time.
- Produces: `app_runtime_open`, `app_runtime_process_one`, `app_runtime_run_cycles`, `app_runtime_close`, stats, and `--config`/`--cycles`.

- [ ] **Step 1: Write integration/failure-isolation tests**

```c
typedef struct app_runtime_stats {
    uint64_t acquired;
    uint64_t stored;
    uint64_t mqtt_published;
    uint64_t can_frames_sent;
    uint64_t storage_errors;
    uint64_t mqtt_errors;
    uint64_t can_errors;
} app_runtime_stats_t;
```

Run five injected-clock cycles under `test-output/runtime`. Assert five sample lines, five MQTT lines, ten CAN lines, sequences 0–4 in all outputs, and per-sample call order `S M C C`. Force MQTT failure and retain storage/CAN; force CAN failure and retain storage/MQTT; force storage failure and skip MQTT/CAN for that sample. Verify exact counters and close behavior.

- [ ] **Step 2: Observe failure**

Run full tests.

Expected: missing `app_runtime.h`.

- [ ] **Step 3: Implement persist-first orchestration**

```c
demo_status_t app_runtime_process_one(app_runtime_t *runtime, int64_t now_ms) {
    sensor_sample_t sample;
    can_frame_t frames[2];
    demo_status_t status = adc_source_read(&runtime->adc, now_ms, &sample);
    if (status != DEMO_STATUS_OK) return status;
    runtime->stats.acquired++;
    status = storage_append(&runtime->storage, &sample);
    if (status != DEMO_STATUS_OK) {
        runtime->stats.storage_errors++;
        return status;
    }
    runtime->stats.stored++;
    if (mqtt_sink_publish_sample(&runtime->mqtt, runtime->topic, 1U, &sample)
        == DEMO_STATUS_OK) runtime->stats.mqtt_published++;
    else runtime->stats.mqtt_errors++;
    if (can_encode_sensor_frames(&sample, frames) == DEMO_STATUS_OK) {
        for (size_t i = 0; i < 2U; ++i) {
            if (can_sink_send(&runtime->can, sample.sequence, &frames[i])
                == DEMO_STATUS_OK) runtime->stats.can_frames_sent++;
            else runtime->stats.can_errors++;
        }
    } else {
        runtime->stats.can_errors++;
    }
    return DEMO_STATUS_OK;
}
```

`app_runtime_run_cycles` accepts count and clock callback for tests. Production uses `demo_time_now_ms` and the configured interval. Reject cycles outside 1–100000.

- [ ] **Step 4: Add CLI and run script**

Accepted:

```text
okmx8mm-demo.exe --config config/demo.ini --cycles 5
okmx8mm-demo.exe --help
```

Unknown/missing/invalid options exit 2; initialization failure exits 3; success prints all seven counters and exits 0.

Create `scripts/run-demo.ps1`:

```powershell
param([ValidateRange(1,100000)][int]$Cycles = 5)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'build-windows.ps1') -Test
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$exe = Join-Path $root 'build\windows\okmx8mm-demo.exe'
& $exe --config (Join-Path $root 'config\demo.ini') --cycles $Cycles
exit $LASTEXITCODE
```

- [ ] **Step 5: Verify output counts and commit**

```powershell
.\build\windows\test_app_runtime.exe
Remove-Item -Recurse -Force -ErrorAction SilentlyContinue runtime-data
.\scripts\run-demo.ps1 -Cycles 5
(Get-Content runtime-data\*\samples.jsonl).Count
(Get-Content runtime-data\mqtt-outbox.jsonl).Count
(Get-Content runtime-data\can-trace.log).Count
```

Expected: 5, 5, 10 and all 12/12 tests pass.

```powershell
git add src/app_runtime.* src/main.c tests/test_app_runtime.c scripts/run-demo.ps1 CMakeLists.txt
git commit -m "feat: integrate persist-first gateway runtime"
```

---

### Task 10: Novice developer documentation and protocol handoff

**Files:**
- Create: `README.md`
- Create: `docs/developer-guide.md`
- Create: `docs/build-deploy-guide.md`
- Create: `docs/wiring-test-guide.md`
- Create: `docs/protocol-guide.md`
- Create: `docs/acceptance-checklist.md`
- Create: `scripts/check-deliverables.ps1`
- Modify: `reference-manifest.md`

**Interfaces:**
- Consumes: verified commands/APIs/protocols.
- Produces: a handoff usable by someone who has not read either reference project.

- [ ] **Step 1: Add a failing deliverable checker**

`scripts/check-deliverables.ps1` checks all 16 module directories; seven non-empty documents; README run command `.\scripts\run-demo.ps1 -Cycles 5`; protocol terms `0x300`, `0x301`, `0x400`, `big-endian`, topic template, `QoS 1`; wiring terms `/dev/ttymxc0`, `/run/media`, `can0`, `RS485`, `TF`; and separate headings `Windows 模拟验收` / `Linux/实板验收（尚未执行）`. It prints every missing item then exits 1.

Run the checker.

Expected: FAIL listing missing documents.

- [ ] **Step 2: Write README and developer guide**

README sections: four project goals; what Windows proves; what remains unverified; directory map; five-minute build/run; config keys; output paths; common failures for interrupted downloads, Chinese paths, antivirus delay, old runtime data, and missing Windows `can0`.

`developer-guide.md` documents `ADC -> Storage -> MQTT + CAN`, all public structs/functions, status handling/stats, disabled lifecycle, adding sensor sources, replacing mock sinks, C11/bounded-buffer/checked-I/O/no-credential rules.

- [ ] **Step 3: Write build/deploy and wiring guides**

`build-deploy-guide.md` includes pinned URLs and exact clean/focused/full/demo commands. The ARM64 sequence is labeled unexecuted: use the Forlinx SDK matching Linux 6.1.36, source its environment, configure a toolchain file, build, copy binary/config, then install a systemd service. Do not invent an SDK filename, credentials, or successful output.

`wiring-test-guide.md` separates information from actions. Record expected RS485 `/dev/ttymxc0`, TF `/dev/mmcblk1` with mount discovery under `/run/media`, cloud prerequisites, and that Linux 6.1 docs do not currently verify native CAN. MCP2515 SPI or USB-CAN must produce `can0` before SocketCAN tests. Cover termination, common ground, A/B and H/L polarity, isolation, de-energized wiring, and later read-only checks only after authorization.

- [ ] **Step 4: Write protocol and acceptance guides**

`protocol-guide.md` includes sample field widths/units/mask/quality; canonical JSON; topic rules; CAN byte table with signed int16 big-endian and x10 convention; inactive `0x400`; and rule that a final DBC/signal table changes only codec/tests.

`acceptance-checklist.md` separates Windows clean build, 12/12 tests, 5/5/10 evidence, byte codec, cursor corruption, registry, doc check from unchecked board items: register map, RS485 CRC/timing, TF removal/full, broker TLS/account, CAN adapter/DBC/bitrate, restart/autostart, and 24-hour run.

- [ ] **Step 5: Run checker and commit**

Expected output: `Deliverable check passed: 16 modules, 7 documents.`

```powershell
.\scripts\check-deliverables.ps1
git add README.md docs scripts/check-deliverables.ps1 reference-manifest.md
git commit -m "docs: add developer and board handoff guides"
```

---

### Task 11: Clean verification and evidence snapshot

**Files:**
- Create: `docs/windows-verification-report.md`
- Modify only after a reproduced defect: smallest owning code/test/doc file.

**Interfaces:**
- Consumes: all prior deliverables.
- Produces: reproducible Windows evidence without board claims.

- [ ] **Step 1: Use `verification-before-completion` and clean generated folders**

```powershell
Set-Location 'D:\BaiduNetdiskDownload\别人的\我的资源\项目一\okmx8mm-demo'
Remove-Item -Recurse -Force -ErrorAction SilentlyContinue build, runtime-data, test-output
```

Expected: source/docs/config/references remain; no VM/Linux/board is touched.

- [ ] **Step 2: Clean build and test**

Run `.\scripts\build-windows.ps1 -Clean -Test`.

Expected: no warnings and `100% tests passed, 0 tests failed out of 9`.

- [ ] **Step 3: Generate acceptance evidence**

```powershell
.\scripts\run-demo.ps1 -Cycles 5
$samples = Get-Content runtime-data\*\samples.jsonl
$mqtt = Get-Content runtime-data\mqtt-outbox.jsonl
$can = Get-Content runtime-data\can-trace.log
"samples=$($samples.Count) mqtt=$($mqtt.Count) can=$($can.Count)"
$samples | ForEach-Object { $_ | ConvertFrom-Json | Out-Null }
$mqtt | ForEach-Object { $_ | ConvertFrom-Json | Out-Null }
.\scripts\check-deliverables.ps1
```

Expected: `samples=5 mqtt=5 can=10`, JSON parses silently, checker passes.

- [ ] **Step 4: Check hygiene**

```powershell
git status --short
git ls-files | Select-String -Pattern '^(\.tools|build|runtime-data|test-output)/'
rg -n "winch\.intcon-sys\.com|root/<redacted-legacy-password>|192\.168\." .
```

Expected: only the report is untracked and searches print no old server, database password, fixed private IP, or ignored output.

- [ ] **Step 5: Write report and commit**

Record actual timestamp/host, tool versions, current full CTest result, 5/5/10 counts, one redacted artifact example, hygiene result, and explicit unexecuted list: sensor, TF, broker, CAN hardware, ARM64, long run. List required inputs: sensor register map, cloud endpoint/auth/TLS, mine-truck DBC/signal table and bitrate, chosen CAN hardware, and permission for Linux/board use.

```powershell
git add docs/windows-verification-report.md
git commit -m "test: record Windows demo verification"
git status --short
```

Expected: clean status.

---

## Self-Review Record

- Spec coverage: Tasks 4/6/7/5 implement acquisition/storage/cloud/CAN; Task 9 integrates them; Task 8 retains modules; Task 10 supplies developer docs; Task 11 separates Windows evidence from board acceptance.
- Scope: the four paths share one model/runtime, so one integrated plan is appropriate; real Linux adapters remain a separately authorized board phase.
- Copy policy: Task 3 names copied files; Tasks 5–8 record behavior references; source trees stay unchanged.
- Type consistency: `sensor_sample_t`, `demo_status_t`, `app_config_t`, `can_frame_t`, storage/MQTT contexts, and runtime stats each have one owning task and stable signatures.
- Safety: downloads are project-local tools from official endpoints; no VM, Linux, board, cloud account, or physical bus action occurs.
- Completion boundary: success means a verified Windows demo and developer package, not real-board acceptance.
