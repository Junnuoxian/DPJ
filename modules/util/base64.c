#include <string.h>

#include "base64.h"

static const char alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int decode_value(unsigned char character) {
    if (character >= 'A' && character <= 'Z') return (int)(character - 'A');
    if (character >= 'a' && character <= 'z') return (int)(character - 'a') + 26;
    if (character >= '0' && character <= '9') return (int)(character - '0') + 52;
    if (character == '+') return 62;
    if (character == '/') return 63;
    return -1;
}

demo_status_t demo_base64_encode(const uint8_t *input, size_t input_length,
                                 char *output, size_t output_capacity,
                                 size_t *written) {
    size_t encoded_length;
    size_t input_index = 0U;
    size_t output_index = 0U;

    if (written == NULL || output == NULL || (input == NULL && input_length != 0U)) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    *written = 0U;
    if (input_length > (SIZE_MAX - 2U) / 3U) return DEMO_STATUS_CAPACITY_ERROR;
    encoded_length = ((input_length + 2U) / 3U) * 4U;
    if (output_capacity <= encoded_length) return DEMO_STATUS_CAPACITY_ERROR;
    while (input_index < input_length) {
        const size_t remaining = input_length - input_index;
        const uint32_t a = input_index < input_length ? input[input_index++] : 0U;
        const uint32_t b = input_index < input_length ? input[input_index++] : 0U;
        const uint32_t c = input_index < input_length ? input[input_index++] : 0U;

        output[output_index++] = alphabet[a >> 2];
        output[output_index++] = alphabet[((a & 0x03U) << 4) | (b >> 4)];
        output[output_index++] = remaining > 1U ? alphabet[((b & 0x0FU) << 2) | (c >> 6)] : '=';
        output[output_index++] = remaining > 2U ? alphabet[c & 0x3FU] : '=';
    }
    output[output_index] = '\0';
    *written = output_index;
    return DEMO_STATUS_OK;
}

demo_status_t demo_base64_decode(const char *input, uint8_t *output,
                                 size_t output_capacity, size_t *written) {
    size_t input_length;
    size_t padding = 0U;
    size_t decoded_length;
    size_t output_index = 0U;

    if (input == NULL || output == NULL || written == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    *written = 0U;
    input_length = strlen(input);
    if (input_length == 0U || input_length % 4U != 0U) return DEMO_STATUS_FORMAT_ERROR;
    if (input[input_length - 1U] == '=') ++padding;
    if (input[input_length - 2U] == '=') ++padding;
    if (padding > 2U) return DEMO_STATUS_FORMAT_ERROR;
    decoded_length = (input_length / 4U) * 3U - padding;
    if (output_capacity < decoded_length) return DEMO_STATUS_CAPACITY_ERROR;
    for (size_t input_index = 0U; input_index < input_length; input_index += 4U) {
        const int a = decode_value((unsigned char)input[input_index]);
        const int b = decode_value((unsigned char)input[input_index + 1U]);
        const char third = input[input_index + 2U];
        const char fourth = input[input_index + 3U];
        const int c = third == '=' ? 0 : decode_value((unsigned char)third);
        const int d = fourth == '=' ? 0 : decode_value((unsigned char)fourth);
        const int last_group = input_index + 4U == input_length;

        if (a < 0 || b < 0 || c < 0 || d < 0 || (!last_group && (third == '=' || fourth == '=')) ||
            (third == '=' && fourth != '=') || (third == '=' && (b & 0x0F) != 0) ||
            (fourth == '=' && third != '=' && (c & 0x03) != 0)) return DEMO_STATUS_FORMAT_ERROR;
        output[output_index++] = (uint8_t)((a << 2) | (b >> 4));
        if (third != '=') output[output_index++] = (uint8_t)((b << 4) | (c >> 2));
        if (fourth != '=') output[output_index++] = (uint8_t)((c << 6) | d);
    }
    *written = output_index;
    return DEMO_STATUS_OK;
}
