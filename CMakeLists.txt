cmake_minimum_required(VERSION 3.25)
project(okmx8mm_demo VERSION 0.1.0 LANGUAGES C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
include(CTest)
include(cmake/warnings.cmake)
add_executable(okmx8mm-demo
    src/main.c
    src/app_cli.c
    src/app_runtime.c
    src/app_config.c
    modules/adc/adc_mock.c
    modules/storage/storage.c
    modules/mqtt/mqtt_codec.c
    modules/mqtt/mqtt_sink_file.c
    modules/can/can_codec.c
    modules/can/can_sink_file.c
    modules/util/bytes_utils.c
    modules/util/crc32.c
    modules/util/fs_utils.c
    modules/util/fs_io.c
    modules/util/sample_json.c
    modules/util/time_utils.c)
target_include_directories(okmx8mm-demo PRIVATE
    include src modules/adc modules/storage modules/mqtt modules/can
    modules/util)
demo_enable_warnings(okmx8mm-demo)
if(WIN32)
    target_link_libraries(okmx8mm-demo PRIVATE shell32)
endif()
add_executable(test_smoke tests/test_smoke.c)
target_include_directories(test_smoke PRIVATE include tests)
demo_enable_warnings(test_smoke)
add_test(NAME smoke COMMAND test_smoke)
add_executable(test_config
    tests/test_config.c
    src/app_config.c
    modules/util/fs_io.c
    modules/util/fs_utils.c
    modules/device-info/device_info.c
    modules/device-settings/device_settings.c)
target_include_directories(test_config PRIVATE include src modules/device-info modules/device-settings modules/util tests)
demo_enable_warnings(test_config)
add_test(NAME config COMMAND test_config)
add_executable(test_util
    tests/test_util.c
    modules/util/crc32.c
    modules/util/crc16.c
    modules/util/bytes_utils.c
    modules/util/base64.c
    modules/util/md5.c
    modules/util/time_utils.c
    modules/util/log.c)
target_include_directories(test_util PRIVATE include modules/util tests)
demo_enable_warnings(test_util)
add_test(NAME util COMMAND test_util)

add_executable(test_adc_mock
    tests/test_adc_mock.c
    modules/adc/adc_mock.c)
target_include_directories(test_adc_mock PRIVATE include modules/adc tests)
demo_enable_warnings(test_adc_mock)
add_test(NAME adc_mock COMMAND test_adc_mock)

add_executable(test_can_codec
    tests/test_can_codec.c
    modules/can/can_codec.c
    modules/can/can_sink_file.c
    modules/util/fs_io.c
    modules/util/fs_utils.c
    modules/util/bytes_utils.c)
target_include_directories(test_can_codec PRIVATE include src modules/can modules/util tests)
demo_enable_warnings(test_can_codec)
add_test(NAME can_codec COMMAND test_can_codec)

add_executable(test_storage
    tests/test_storage.c
    tests/test_support.c
    modules/storage/storage.c
    modules/util/sample_json.c
    modules/util/fs_utils.c
    modules/util/fs_io.c
    modules/util/crc32.c
    modules/util/time_utils.c)
target_include_directories(test_storage PRIVATE
    include src modules/storage modules/util tests)
demo_enable_warnings(test_storage)
add_test(NAME storage COMMAND test_storage)

add_executable(test_storage_recovery
    tests/test_storage_recovery.c
    tests/test_support.c
    modules/storage/storage.c
    modules/util/sample_json.c
    modules/util/fs_utils.c
    modules/util/fs_io.c
    modules/util/crc32.c
    modules/util/time_utils.c)
target_include_directories(test_storage_recovery PRIVATE
    include src modules/storage modules/util tests)
demo_enable_warnings(test_storage_recovery)
add_test(NAME storage_recovery COMMAND test_storage_recovery)

add_executable(test_mqtt_codec
    tests/test_mqtt_codec.c
    modules/mqtt/mqtt_codec.c
    modules/mqtt/mqtt_sink_file.c
    modules/util/fs_io.c
    modules/util/fs_utils.c
    modules/util/sample_json.c)
target_include_directories(test_mqtt_codec PRIVATE include src modules/mqtt modules/util tests)
demo_enable_warnings(test_mqtt_codec)
add_test(NAME mqtt_codec COMMAND test_mqtt_codec)

add_executable(test_module_registry
    tests/test_module_registry.c
    src/module_registry.c
    modules/daemon/daemon.c
    modules/device-register/device_register.c
    modules/heart-beat/heart_beat.c
    modules/led/led.c
    modules/lte/lte.c
    modules/ota/ota.c
    modules/rtc/rtc.c
    modules/uart/uart.c
    modules/modbus/modbus.c)
target_include_directories(test_module_registry PRIVATE
    include src modules/util modules/daemon modules/device-register
    modules/heart-beat modules/led modules/lte modules/ota modules/rtc
    modules/uart modules/modbus tests)
demo_enable_warnings(test_module_registry)
add_test(NAME module_registry COMMAND test_module_registry)

add_executable(test_app_runtime
    tests/test_app_runtime.c
    tests/test_support.c
    src/app_cli.c
    src/app_runtime.c
    src/app_config.c
    modules/adc/adc_mock.c
    modules/storage/storage.c
    modules/mqtt/mqtt_codec.c
    modules/mqtt/mqtt_sink_file.c
    modules/can/can_codec.c
    modules/can/can_sink_file.c
    modules/util/bytes_utils.c
    modules/util/crc32.c
    modules/util/fs_utils.c
    modules/util/fs_io.c
    modules/util/sample_json.c
    modules/util/time_utils.c)
target_include_directories(test_app_runtime PRIVATE
    include src modules/adc modules/storage modules/mqtt modules/can
    modules/util tests)
demo_enable_warnings(test_app_runtime)
add_test(NAME app_runtime COMMAND test_app_runtime)
add_test(NAME bootstrap_script
    COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass
            -File ${CMAKE_SOURCE_DIR}/scripts/test-bootstrap-tools.ps1)
if(WIN32)
    add_test(NAME cli_unicode
        COMMAND powershell.exe -NoProfile -ExecutionPolicy Bypass
                -File ${CMAKE_SOURCE_DIR}/scripts/test-cli-unicode.ps1
                -Exe $<TARGET_FILE:okmx8mm-demo>
                -SourceRoot ${CMAKE_SOURCE_DIR})
endif()
