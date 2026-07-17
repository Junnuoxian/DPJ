#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "base64.h"
#include "bytes_utils.h"
#include "crc16.h"
#include "crc32.h"
#include "demo_status.h"
#include "log.h"
#include "md5.h"
#include "test_harness.h"
#include "time_utils.h"

static int test_crc32_vector(void) {
    static const char input[] = "123456789";
    static const uint8_t modbus_request[] = {0x01U, 0x03U, 0x00U, 0x00U, 0x00U, 0x0AU};
    uint8_t value[2];
    uint8_t crc_wire[2];
    uint16_t crc16;

    TEST_ASSERT_EQ_INT(0xCBF43926U, demo_crc32(input, sizeof(input) - 1U));
    crc16 = demo_crc16_modbus(modbus_request, sizeof(modbus_request));
    TEST_ASSERT_EQ_INT(0xCDC5U, crc16);
    crc_wire[0] = (uint8_t)crc16;
    crc_wire[1] = (uint8_t)(crc16 >> 8);
    TEST_ASSERT_EQ_INT(0xC5U, crc_wire[0]);
    TEST_ASSERT_EQ_INT(0xCDU, crc_wire[1]);
    demo_write_i16_be(value, -456);
    TEST_ASSERT_EQ_INT(0xFEU, value[0]);
    TEST_ASSERT_EQ_INT(0x38U, value[1]);
    TEST_ASSERT_EQ_INT(-456, demo_read_i16_be(value));
    value[0] = 0x80U;
    value[1] = 0x00U;
    TEST_ASSERT_EQ_INT(-32768, demo_read_i16_be(value));
    value[0] = 0xFFU;
    value[1] = 0xFFU;
    TEST_ASSERT_EQ_INT(-1, demo_read_i16_be(value));
    return 0;
}

static int test_base64_vectors_and_bounds(void) {
    struct base64_vector {
        const char *input;
        const char *encoded;
    };
    static const struct base64_vector vectors[] = {
        {"f", "Zg=="}, {"fo", "Zm8="}, {"foo", "Zm9v"}
    };
    char encoded[8];
    uint8_t decoded[4];
    size_t written = 0U;

    for (size_t index = 0U; index < sizeof(vectors) / sizeof(vectors[0]); ++index) {
        size_t input_length = strlen(vectors[index].input);
        TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                           demo_base64_encode((const uint8_t *)vectors[index].input,
                                              input_length, encoded, sizeof(encoded), &written));
        TEST_ASSERT_EQ_INT(strlen(vectors[index].encoded), written);
        TEST_ASSERT_EQ_STR(vectors[index].encoded, encoded);
        TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                           demo_base64_decode(encoded, decoded, sizeof(decoded), &written));
        TEST_ASSERT_EQ_INT(input_length, written);
        TEST_ASSERT_TRUE(memcmp(decoded, vectors[index].input, input_length) == 0);
    }
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       demo_base64_encode((const uint8_t *)"foo", 3U, encoded, 4U, &written));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_CAPACITY_ERROR,
                       demo_base64_decode("Zm9v", decoded, 2U, &written));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_FORMAT_ERROR,
                       demo_base64_decode("Zg=a", decoded, sizeof(decoded), &written));
    TEST_ASSERT_EQ_INT(DEMO_STATUS_FORMAT_ERROR,
                       demo_base64_decode("Zm8!", decoded, sizeof(decoded), &written));
    return 0;
}

static int test_md5_and_utc_date(void) {
    static const uint8_t expected_digest[] = {
        0x90U, 0x01U, 0x50U, 0x98U, 0x3CU, 0xD2U, 0x4FU, 0xB0U,
        0xD6U, 0x96U, 0x3FU, 0x7DU, 0x28U, 0xE1U, 0x7FU, 0x72U
    };
    uint8_t digest[16];
    char date[9];

    demo_md5_digest((const uint8_t *)"abc", 3U, digest);
    TEST_ASSERT_TRUE(memcmp(expected_digest, digest, sizeof(digest)) == 0);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK,
                       demo_time_utc_date(1735689600000LL, date));
    TEST_ASSERT_EQ_STR("20250101", date);
    TEST_ASSERT_TRUE(demo_time_now_ms() > 0);
    return 0;
}

static int test_log_line(void) {
    FILE *stream = tmpfile();
    char line[64];

    TEST_ASSERT_TRUE(stream != NULL);
    TEST_ASSERT_EQ_INT(DEMO_STATUS_OK, demo_log_line(stream, "INFO", "utility test"));
    TEST_ASSERT_EQ_INT(0, fseek(stream, 0L, SEEK_SET));
    TEST_ASSERT_TRUE(fgets(line, sizeof(line), stream) != NULL);
    TEST_ASSERT_EQ_STR("INFO: utility test\n", line);
    TEST_ASSERT_EQ_INT(0, fclose(stream));
    return 0;
}

int main(void) {
    TEST_RUN(test_crc32_vector);
    TEST_RUN(test_base64_vectors_and_bounds);
    TEST_RUN(test_md5_and_utc_date);
    TEST_RUN(test_log_line);
    return 0;
}
