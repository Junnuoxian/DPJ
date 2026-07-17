#include "storage.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "crc32.h"
#include "fs_utils.h"
#include "sample_json.h"
#include "time_utils.h"

#define STORAGE_DERIVED_PATH_MAX (DEMO_PATH_MAX + 32U)
#define STORAGE_JSON_MAX 256U
#define STORAGE_CURSOR_MAX 160U

static demo_status_t build_storage_path(const storage_context_t *context,
                                        const char *name,
                                        char *output, size_t capacity) {
    int result;

    if (context == NULL || context->root[0] == '\0' || name == NULL ||
        output == NULL || capacity == 0U) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    result = snprintf(output, capacity, "%s/%s", context->root, name);
    if (result < 0) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    return (size_t)result >= capacity
               ? DEMO_STATUS_CAPACITY_ERROR : DEMO_STATUS_OK;
}

demo_status_t storage_open(storage_context_t *context, const char *root,
                           uint64_t min_free_bytes) {
    size_t length;
    demo_status_t status;

    if (context == NULL || root == NULL || root[0] == '\0') {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    length = strlen(root);
    if (length >= sizeof(context->root)) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    memset(context, 0, sizeof(*context));
    memcpy(context->root, root, length + 1U);
    context->min_free_bytes = min_free_bytes;
    status = demo_fs_create_directories(context->root);
    if (status != DEMO_STATUS_OK) {
        memset(context, 0, sizeof(*context));
    }
    return status;
}

static demo_status_t open_sample_date(storage_context_t *context,
                                      const char date[9]) {
    char directory[STORAGE_DERIVED_PATH_MAX];
    char path[STORAGE_DERIVED_PATH_MAX];
    demo_status_t status;

    if (context->sample_file != NULL) {
        int flush_result = fflush(context->sample_file);
        int close_result = fclose(context->sample_file);

        context->sample_file = NULL;
        context->open_date[0] = '\0';
        if (flush_result != 0 || close_result != 0) {
            return DEMO_STATUS_IO_ERROR;
        }
    }
    status = build_storage_path(context, date, directory, sizeof(directory));
    if (status != DEMO_STATUS_OK) {
        return status;
    }
    status = demo_fs_create_directories(directory);
    if (status != DEMO_STATUS_OK) {
        return status;
    }
    if (snprintf(path, sizeof(path), "%s/samples.jsonl", directory) < 0 ||
        strlen(directory) + sizeof("/samples.jsonl") > sizeof(path)) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    context->sample_file = fopen(path, "ab");
    if (context->sample_file == NULL) {
        return DEMO_STATUS_IO_ERROR;
    }
    memcpy(context->open_date, date, sizeof(context->open_date));
    context->append_since_flush = 0U;
    return DEMO_STATUS_OK;
}

demo_status_t storage_append(storage_context_t *context,
                             const sensor_sample_t *sample) {
    char date[9];
    char json[STORAGE_JSON_MAX];
    size_t written;
    demo_status_t status;

    if (context == NULL || context->root[0] == '\0' || sample == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    status = demo_time_utc_date(sample->timestamp_ms, date);
    if (status != DEMO_STATUS_OK) {
        return status;
    }
    if (context->sample_file == NULL || strcmp(context->open_date, date) != 0) {
        status = open_sample_date(context, date);
        if (status != DEMO_STATUS_OK) {
            return status;
        }
    }
    status = sample_json_encode(sample, json, sizeof(json), &written);
    if (status != DEMO_STATUS_OK) {
        return status;
    }
    if (fwrite(json, 1U, written, context->sample_file) != written ||
        fwrite("\n", 1U, 1U, context->sample_file) != 1U) {
        return DEMO_STATUS_IO_ERROR;
    }
    context->append_since_flush++;
    if (fflush(context->sample_file) != 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    context->append_since_flush = 0U;
    return DEMO_STATUS_OK;
}

static demo_status_t replace_cursor_file(const char *temporary,
                                         const char *final_path) {
#ifdef _WIN32
    return MoveFileExA(temporary, final_path,
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
#else
    return rename(temporary, final_path) == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
#endif
}

demo_status_t storage_mark_uploaded(storage_context_t *context,
                                    uint32_t sequence,
                                    uint32_t line_crc32) {
    char preimage[STORAGE_CURSOR_MAX];
    char contents[STORAGE_CURSOR_MAX];
    char temporary[STORAGE_DERIVED_PATH_MAX];
    char final_path[STORAGE_DERIVED_PATH_MAX];
    int preimage_length;
    int content_length;
    uint32_t cursor_crc32;
    FILE *file;
    demo_status_t status;

    if (context == NULL || context->root[0] == '\0') {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    preimage_length = snprintf(preimage, sizeof(preimage),
                               "sequence=%" PRIu32 "\nline_crc32=%08" PRIX32 "\n",
                               sequence, line_crc32);
    if (preimage_length < 0 || (size_t)preimage_length >= sizeof(preimage)) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    cursor_crc32 = demo_crc32(preimage, (size_t)preimage_length);
    content_length = snprintf(contents, sizeof(contents), "%scursor_crc32=%08" PRIX32 "\n",
                              preimage, cursor_crc32);
    if (content_length < 0 || (size_t)content_length >= sizeof(contents)) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    status = build_storage_path(context, "upload.cursor.tmp", temporary,
                                sizeof(temporary));
    if (status == DEMO_STATUS_OK) {
        status = build_storage_path(context, "upload.cursor", final_path,
                                    sizeof(final_path));
    }
    if (status != DEMO_STATUS_OK) {
        return status;
    }
    file = fopen(temporary, "wb");
    if (file == NULL) {
        return DEMO_STATUS_IO_ERROR;
    }
    if (fwrite(contents, 1U, (size_t)content_length, file) !=
            (size_t)content_length || fflush(file) != 0) {
        (void)fclose(file);
        (void)remove(temporary);
        return DEMO_STATUS_IO_ERROR;
    }
    if (fclose(file) != 0) {
        (void)remove(temporary);
        return DEMO_STATUS_IO_ERROR;
    }
    status = replace_cursor_file(temporary, final_path);
    if (status != DEMO_STATUS_OK) {
        (void)remove(temporary);
    }
    return status;
}

demo_status_t storage_load_cursor(const storage_context_t *context,
                                  storage_cursor_t *cursor) {
    char path[STORAGE_DERIVED_PATH_MAX];
    char contents[STORAGE_CURSOR_MAX];
    char *first_newline;
    char *second_newline;
    FILE *file;
    size_t count;
    uint32_t sequence;
    uint32_t line_crc32;
    uint32_t stored_crc32;
    uint32_t actual_crc32;
    int consumed = 0;
    demo_status_t status;

    if (context == NULL || context->root[0] == '\0' || cursor == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    status = build_storage_path(context, "upload.cursor", path, sizeof(path));
    if (status != DEMO_STATUS_OK) {
        return status;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return DEMO_STATUS_IO_ERROR;
    }
    count = fread(contents, 1U, sizeof(contents) - 1U, file);
    if (ferror(file) != 0 || fclose(file) != 0) {
        return DEMO_STATUS_IO_ERROR;
    }
    if (count == 0U || count >= sizeof(contents) - 1U) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    contents[count] = '\0';
    first_newline = strchr(contents, '\n');
    second_newline = first_newline == NULL ? NULL : strchr(first_newline + 1, '\n');
    if (second_newline == NULL) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    if (sscanf(second_newline + 1,
               "cursor_crc32=%" SCNx32 "\n%n",
               &stored_crc32, &consumed) != 1 ||
        consumed != (int)(count - (size_t)(second_newline + 1 - contents))) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    actual_crc32 = demo_crc32(contents,
                              (size_t)(second_newline + 1 - contents));
    if (stored_crc32 != actual_crc32) {
        return DEMO_STATUS_CRC_ERROR;
    }
    consumed = 0;
    if (sscanf(contents,
               "sequence=%" SCNu32 "\nline_crc32=%" SCNx32 "\n%n",
               &sequence, &line_crc32, &consumed) != 2 ||
        consumed != (int)(second_newline + 1 - contents)) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    cursor->sequence = sequence;
    cursor->line_crc32 = line_crc32;
    return DEMO_STATUS_OK;
}

demo_status_t storage_find_oldest_date(const storage_context_t *context,
                                       char output[9]) {
    if (context == NULL || context->root[0] == '\0' || output == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    return demo_fs_find_oldest_date(context->root,
                                    context->open_date[0] == '\0'
                                        ? NULL : context->open_date,
                                    output);
}

demo_status_t storage_enforce_space(storage_context_t *context) {
    if (context == NULL || context->root[0] == '\0') {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    for (;;) {
        char oldest[9];
        uint64_t free_bytes;
        demo_status_t status = demo_fs_free_bytes(context->root, &free_bytes);

        if (status != DEMO_STATUS_OK) {
            return status;
        }
        if (free_bytes >= context->min_free_bytes) {
            return DEMO_STATUS_OK;
        }
        status = storage_find_oldest_date(context, oldest);
        if (status == DEMO_STATUS_DISABLED) {
            return DEMO_STATUS_CAPACITY_ERROR;
        }
        if (status != DEMO_STATUS_OK) {
            return status;
        }
        status = demo_fs_remove_date_directory(context->root, oldest);
        if (status != DEMO_STATUS_OK) {
            return status;
        }
    }
}

demo_status_t storage_close(storage_context_t *context) {
    int flush_result;
    int close_result;

    if (context == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (context->sample_file == NULL) {
        return DEMO_STATUS_OK;
    }
    flush_result = fflush(context->sample_file);
    close_result = fclose(context->sample_file);
    context->sample_file = NULL;
    context->open_date[0] = '\0';
    context->append_since_flush = 0U;
    return flush_result == 0 && close_result == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}
