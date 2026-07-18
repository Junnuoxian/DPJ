#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "storage.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "crc32.h"
#include "fs_io.h"
#include "fs_utils.h"
#include "sample_json.h"
#include "storage_internal.h"
#include "time_utils.h"

#define STORAGE_DERIVED_PATH_MAX (DEMO_PATH_MAX + 32U)
#define STORAGE_JSON_MAX 256U
#define STORAGE_LINE_MAX (STORAGE_JSON_MAX + 2U)
#define STORAGE_CURSOR_MAX 256U
#define STORAGE_MAX_DATE_DIRECTORIES 1024U
#define STORAGE_LONGEST_SUFFIX "/20250101/samples.jsonl"
#define STORAGE_CURSOR_FILE "storage.cursor"
#define STORAGE_CURSOR_TEMP "storage.cursor.tmp"
#define STORAGE_SAMPLE_FILE "samples.jsonl"

static size_t default_write_bytes(void *context, FILE *file,
                                  const void *data, size_t size) {
    (void)context;
    return fwrite(data, 1U, size, file);
}

static int default_flush_file(void *context, FILE *file) {
    (void)context;
    return demo_fs_flush_durable(file) == DEMO_STATUS_OK ? 0 : -1;
}

static demo_status_t default_free_bytes(void *context, const char *path,
                                        uint64_t *free_bytes) {
    (void)context;
    return demo_fs_free_bytes(path, free_bytes);
}

static void set_default_io(storage_context_t *context) {
    context->io_context = NULL;
    context->write_bytes = default_write_bytes;
    context->flush_file = default_flush_file;
    context->free_bytes = default_free_bytes;
}

static demo_status_t build_storage_path(const storage_context_t *context,
                                        const char *name,
                                        char *output, size_t capacity) {
    int result;

    if (context == NULL || context->root[0] == '\0' || name == NULL ||
        output == NULL || capacity == 0U) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    result = snprintf(output, capacity, "%s/%s", context->root, name);
    if (result < 0) return DEMO_STATUS_FORMAT_ERROR;
    return (size_t)result >= capacity ? DEMO_STATUS_CAPACITY_ERROR
                                      : DEMO_STATUS_OK;
}

static demo_status_t build_sample_path(const storage_context_t *context,
                                       const char date[9], char *output,
                                       size_t capacity) {
    int result;

    if (!demo_fs_is_date_directory_name(date)) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    result = snprintf(output, capacity, "%s/%s/%s", context->root, date,
                      STORAGE_SAMPLE_FILE);
    if (result < 0) return DEMO_STATUS_FORMAT_ERROR;
    return (size_t)result >= capacity ? DEMO_STATUS_CAPACITY_ERROR
                                      : DEMO_STATUS_OK;
}

static demo_status_t file_tell(FILE *file, uint64_t *offset) {
#ifdef _WIN32
    __int64 position = _ftelli64(file);
#else
    long position = ftell(file);
#endif

    if (position < 0) return DEMO_STATUS_IO_ERROR;
    *offset = (uint64_t)position;
    return DEMO_STATUS_OK;
}

static demo_status_t file_seek(FILE *file, uint64_t offset) {
#ifdef _WIN32
    if (offset > (uint64_t)INT64_MAX) return DEMO_STATUS_CAPACITY_ERROR;
    return _fseeki64(file, (__int64)offset, SEEK_SET) == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
#else
    if (offset > (uint64_t)LONG_MAX) return DEMO_STATUS_CAPACITY_ERROR;
    return fseek(file, (long)offset, SEEK_SET) == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
#endif
}

static demo_status_t truncate_open_file(FILE *file, uint64_t offset) {
    if (fflush(file) != 0 ||
        demo_fs_truncate_open_file(file, offset) != DEMO_STATUS_OK ||
        file_seek(file, offset) != DEMO_STATUS_OK ||
        demo_fs_flush_durable(file) != DEMO_STATUS_OK) {
        return DEMO_STATUS_IO_ERROR;
    }
    clearerr(file);
    return DEMO_STATUS_OK;
}

static demo_status_t cursor_preimage(const storage_cursor_t *cursor,
                                     char *output, size_t capacity,
                                     size_t *length) {
    int result = snprintf(output, capacity,
                          "date=%s\nfile=%s\nbyte_offset=%" PRIu64
                          "\nsequence=%" PRIu32
                          "\nline_crc32=%08" PRIX32 "\n",
                          cursor->date, cursor->file_name,
                          cursor->byte_offset, cursor->sequence,
                          cursor->line_crc32);

    if (result < 0) return DEMO_STATUS_FORMAT_ERROR;
    if ((size_t)result >= capacity) return DEMO_STATUS_CAPACITY_ERROR;
    *length = (size_t)result;
    return DEMO_STATUS_OK;
}

static demo_status_t write_cursor(const storage_context_t *context,
                                  const storage_cursor_t *cursor) {
    char preimage[STORAGE_CURSOR_MAX];
    char contents[STORAGE_CURSOR_MAX];
    char temporary[STORAGE_DERIVED_PATH_MAX];
    char final_path[STORAGE_DERIVED_PATH_MAX];
    size_t preimage_length;
    int content_length;
    FILE *file;
    demo_status_t status = cursor_preimage(cursor, preimage,
                                           sizeof(preimage),
                                           &preimage_length);

    if (status != DEMO_STATUS_OK) return status;
    content_length = snprintf(contents, sizeof(contents),
                              "%scursor_crc32=%08" PRIX32 "\n",
                              preimage, demo_crc32(preimage, preimage_length));
    if (content_length < 0 || (size_t)content_length >= sizeof(contents)) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    status = build_storage_path(context, STORAGE_CURSOR_TEMP, temporary,
                                sizeof(temporary));
    if (status == DEMO_STATUS_OK) {
        status = build_storage_path(context, STORAGE_CURSOR_FILE, final_path,
                                    sizeof(final_path));
    }
    if (status != DEMO_STATUS_OK) return status;
    file = demo_fs_fopen_utf8(temporary, "wb");
    if (file == NULL) return DEMO_STATUS_IO_ERROR;
    if (fwrite(contents, 1U, (size_t)content_length, file) !=
            (size_t)content_length ||
        demo_fs_flush_durable(file) != DEMO_STATUS_OK) {
        (void)fclose(file);
        (void)demo_fs_remove_file_utf8(temporary);
        return DEMO_STATUS_IO_ERROR;
    }
    if (fclose(file) != 0) {
        (void)demo_fs_remove_file_utf8(temporary);
        return DEMO_STATUS_IO_ERROR;
    }
    status = demo_fs_replace_file_utf8(temporary, final_path);
    if (status != DEMO_STATUS_OK) {
        (void)demo_fs_remove_file_utf8(temporary);
    }
    return status;
}

static int cursor_equal(const storage_cursor_t *left,
                        const storage_cursor_t *right) {
    return strcmp(left->date, right->date) == 0 &&
           strcmp(left->file_name, right->file_name) == 0 &&
           left->byte_offset == right->byte_offset &&
           left->sequence == right->sequence &&
           left->line_crc32 == right->line_crc32;
}

static demo_status_t parse_cursor(const char *contents, size_t count,
                                  storage_cursor_t *cursor) {
    static const char checksum_prefix[] = "cursor_crc32=";
    const char *checksum_line = strstr(contents, checksum_prefix);
    char date[9];
    char file_name[32];
    char line_crc_text[9];
    char stored_crc_text[9];
    char canonical[STORAGE_CURSOR_MAX];
    uint64_t byte_offset;
    uint32_t sequence;
    unsigned int line_crc;
    unsigned int stored_crc;
    int consumed = 0;
    size_t preimage_length;
    size_t canonical_length;

    if (count == 0U || count >= STORAGE_CURSOR_MAX ||
        checksum_line == NULL ||
        checksum_line + sizeof(checksum_prefix) - 1U + 8U + 1U !=
            contents + count ||
        checksum_line[sizeof(checksum_prefix) - 1U + 8U] != '\n') {
        return DEMO_STATUS_CRC_ERROR;
    }
    memcpy(stored_crc_text, checksum_line + sizeof(checksum_prefix) - 1U, 8U);
    stored_crc_text[8] = '\0';
    if (sscanf(stored_crc_text, "%8X%n", &stored_crc, &consumed) != 1 ||
        consumed != 8 ||
        demo_crc32(contents, (size_t)(checksum_line - contents)) !=
            (uint32_t)stored_crc) {
        return DEMO_STATUS_CRC_ERROR;
    }
    preimage_length = (size_t)(checksum_line - contents);
    consumed = 0;
    if (sscanf(contents,
               "date=%8[0-9]\nfile=%31[^\n]\nbyte_offset=%" SCNu64
               "\nsequence=%" SCNu32 "\nline_crc32=%8[0-9A-F]\n%n",
               date, file_name, &byte_offset, &sequence, line_crc_text,
               &consumed) != 5 || consumed < 0 ||
        (size_t)consumed != preimage_length ||
        sscanf(line_crc_text, "%8X%n", &line_crc, &consumed) != 1 ||
        consumed != 8 || !demo_fs_is_date_directory_name(date) ||
        strcmp(file_name, STORAGE_SAMPLE_FILE) != 0) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    memset(cursor, 0, sizeof(*cursor));
    memcpy(cursor->date, date, sizeof(cursor->date));
    memcpy(cursor->file_name, file_name, strlen(file_name) + 1U);
    cursor->byte_offset = byte_offset;
    cursor->sequence = sequence;
    cursor->line_crc32 = (uint32_t)line_crc;
    if (cursor_preimage(cursor, canonical, sizeof(canonical),
                        &canonical_length) != DEMO_STATUS_OK ||
        canonical_length != preimage_length ||
        memcmp(canonical, contents, preimage_length) != 0) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    return DEMO_STATUS_OK;
}

static demo_status_t verify_cursor_line(const storage_context_t *context,
                                        const storage_cursor_t *cursor) {
    char path[STORAGE_DERIVED_PATH_MAX];
    char line[STORAGE_LINE_MAX];
    FILE *file;
    demo_status_t status = build_sample_path(context, cursor->date, path,
                                             sizeof(path));

    if (status != DEMO_STATUS_OK) return status;
    file = demo_fs_fopen_utf8(path, "rb");
    if (file == NULL) return DEMO_STATUS_CRC_ERROR;
    while (fgets(line, sizeof(line), file) != NULL) {
        size_t length = strlen(line);
        uint64_t offset;

        if (length == 0U || line[length - 1U] != '\n' ||
            file_tell(file, &offset) != DEMO_STATUS_OK) {
            (void)fclose(file);
            return DEMO_STATUS_CRC_ERROR;
        }
        if (offset == cursor->byte_offset) {
            sensor_sample_t sample;

            length--;
            status = sample_json_decode(line, length, &sample);
            if (status != DEMO_STATUS_OK || sample.sequence != cursor->sequence ||
                demo_crc32(line, length) != cursor->line_crc32) {
                (void)fclose(file);
                return DEMO_STATUS_CRC_ERROR;
            }
            return fclose(file) == 0 ? DEMO_STATUS_OK
                                     : DEMO_STATUS_IO_ERROR;
        }
        if (offset > cursor->byte_offset) break;
    }
    (void)fclose(file);
    return DEMO_STATUS_CRC_ERROR;
}

demo_status_t storage_load_cursor(const storage_context_t *context,
                                  storage_cursor_t *cursor) {
    char path[STORAGE_DERIVED_PATH_MAX];
    char contents[STORAGE_CURSOR_MAX];
    storage_cursor_t parsed;
    FILE *file;
    size_t count;
    int read_error;
    int close_result;
    demo_status_t status;

    if (context == NULL || context->root[0] == '\0' || cursor == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (!context->has_samples) return DEMO_STATUS_DISABLED;
    status = build_storage_path(context, STORAGE_CURSOR_FILE, path,
                                sizeof(path));
    if (status != DEMO_STATUS_OK) return status;
    file = demo_fs_fopen_utf8(path, "rb");
    if (file == NULL) return DEMO_STATUS_IO_ERROR;
    count = fread(contents, 1U, sizeof(contents) - 1U, file);
    read_error = ferror(file);
    close_result = fclose(file);
    if (read_error != 0 || close_result != 0) return DEMO_STATUS_IO_ERROR;
    if (count == 0U || count >= sizeof(contents) - 1U) {
        return DEMO_STATUS_CRC_ERROR;
    }
    contents[count] = '\0';
    status = parse_cursor(contents, count, &parsed);
    if (status != DEMO_STATUS_OK) return status;
    if (!cursor_equal(&parsed, &context->last_cursor)) {
        return DEMO_STATUS_CRC_ERROR;
    }
    status = verify_cursor_line(context, &parsed);
    if (status != DEMO_STATUS_OK) return status;
    *cursor = parsed;
    return DEMO_STATUS_OK;
}

static demo_status_t scan_sample_file(storage_context_t *context,
                                      const char date[9], int recover_tail) {
    char path[STORAGE_DERIVED_PATH_MAX];
    char line[STORAGE_LINE_MAX];
    FILE *file;
    demo_status_t status = build_sample_path(context, date, path, sizeof(path));

    if (status != DEMO_STATUS_OK) return status;
    if (!demo_fs_path_exists_utf8(path)) return DEMO_STATUS_OK;
    file = demo_fs_fopen_utf8(path, "r+b");
    if (file == NULL) return DEMO_STATUS_IO_ERROR;
    for (;;) {
        uint64_t line_start;
        uint64_t line_end;
        size_t length;
        sensor_sample_t sample;

        status = file_tell(file, &line_start);
        if (status != DEMO_STATUS_OK) break;
        if (fgets(line, sizeof(line), file) == NULL) {
            status = ferror(file) != 0 ? DEMO_STATUS_IO_ERROR : DEMO_STATUS_OK;
            break;
        }
        length = strlen(line);
        if (length == 0U || line[length - 1U] != '\n') {
            status = recover_tail && feof(file)
                         ? truncate_open_file(file, line_start)
                         : DEMO_STATUS_FORMAT_ERROR;
            break;
        }
        status = sample_json_decode(line, length - 1U, &sample);
        if (status != DEMO_STATUS_OK) {
            int next = fgetc(file);
            int at_end = next == EOF && feof(file);

            if (next != EOF) (void)ungetc(next, file);
            status = recover_tail && at_end
                         ? truncate_open_file(file, line_start)
                         : DEMO_STATUS_FORMAT_ERROR;
            break;
        }
        if (context->has_samples &&
            (context->last_cursor.sequence == UINT32_MAX ||
             sample.sequence != context->last_cursor.sequence + 1U)) {
            status = DEMO_STATUS_FORMAT_ERROR;
            break;
        }
        status = file_tell(file, &line_end);
        if (status != DEMO_STATUS_OK) break;
        memset(&context->last_cursor, 0, sizeof(context->last_cursor));
        memcpy(context->last_cursor.date, date, 9U);
        memcpy(context->last_cursor.file_name, STORAGE_SAMPLE_FILE,
               sizeof(STORAGE_SAMPLE_FILE));
        context->last_cursor.byte_offset = line_end;
        context->last_cursor.sequence = sample.sequence;
        context->last_cursor.line_crc32 = demo_crc32(line, length - 1U);
        context->has_samples = 1;
        context->next_sequence = sample.sequence == UINT32_MAX
                                     ? UINT32_MAX : sample.sequence + 1U;
    }
    if (fclose(file) != 0 && status == DEMO_STATUS_OK) {
        status = DEMO_STATUS_IO_ERROR;
    }
    return status;
}

demo_status_t storage_open(storage_context_t *context, const char *root,
                           uint64_t min_free_bytes) {
    char dates[STORAGE_MAX_DATE_DIRECTORIES][9];
    size_t date_count = 0U;
    size_t last_file_index = SIZE_MAX;
    size_t length;
    demo_status_t status;

    if (context == NULL || root == NULL || root[0] == '\0') {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    length = strlen(root);
    if (length >= sizeof(context->root) ||
        length + sizeof(STORAGE_LONGEST_SUFFIX) > DEMO_PATH_MAX) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }
#ifdef _WIN32
    {
        wchar_t wide_root[32768];
        wchar_t expanded[32768];
        DWORD expanded_length;

        if (demo_fs_utf8_to_wide(root, wide_root,
                                 sizeof(wide_root) / sizeof(wide_root[0])) !=
            DEMO_STATUS_OK) {
            return DEMO_STATUS_FORMAT_ERROR;
        }
        expanded_length = GetFullPathNameW(
            wide_root, (DWORD)(sizeof(expanded) / sizeof(expanded[0])),
            expanded, NULL);
        if (expanded_length == 0U) return DEMO_STATUS_IO_ERROR;
        if (expanded_length >= sizeof(expanded) / sizeof(expanded[0]) ||
            (size_t)expanded_length + sizeof(STORAGE_LONGEST_SUFFIX) >
                DEMO_PATH_MAX) {
            return DEMO_STATUS_CAPACITY_ERROR;
        }
    }
#endif
    memset(context, 0, sizeof(*context));
    memcpy(context->root, root, length + 1U);
    context->min_free_bytes = min_free_bytes;
    set_default_io(context);
    status = demo_fs_create_directories(context->root);
    if (status != DEMO_STATUS_OK) goto fail;
    status = demo_fs_list_date_directories(context->root, dates,
                                           STORAGE_MAX_DATE_DIRECTORIES,
                                           &date_count);
    if (status != DEMO_STATUS_OK) goto fail;
    for (size_t index = 0U; index < date_count; ++index) {
        char path[STORAGE_DERIVED_PATH_MAX];

        status = build_sample_path(context, dates[index], path, sizeof(path));
        if (status != DEMO_STATUS_OK) goto fail;
        if (demo_fs_path_exists_utf8(path)) last_file_index = index;
    }
    for (size_t index = 0U; index < date_count; ++index) {
        status = scan_sample_file(context, dates[index],
                                  index == last_file_index);
        if (status != DEMO_STATUS_OK) goto fail;
    }
    {
        char cursor_path[STORAGE_DERIVED_PATH_MAX];
        int cursor_exists;

        status = build_storage_path(context, STORAGE_CURSOR_FILE, cursor_path,
                                    sizeof(cursor_path));
        if (status != DEMO_STATUS_OK) goto fail;
        cursor_exists = demo_fs_path_exists_utf8(cursor_path);
        if (context->has_samples) {
            storage_cursor_t cursor;

            if (!cursor_exists) {
                status = DEMO_STATUS_CRC_ERROR;
                goto fail;
            }
            status = storage_load_cursor(context, &cursor);
            if (status != DEMO_STATUS_OK) goto fail;
        } else if (cursor_exists) {
            status = DEMO_STATUS_CRC_ERROR;
            goto fail;
        }
    }
    return DEMO_STATUS_OK;

fail:
    (void)storage_close(context);
    memset(context, 0, sizeof(*context));
    return status;
}

static demo_status_t open_sample_date(storage_context_t *context,
                                      const char date[9]) {
    char directory[STORAGE_DERIVED_PATH_MAX];
    char path[STORAGE_DERIVED_PATH_MAX];
    demo_status_t status;

    if (context->sample_file != NULL) {
        int flush_result = context->flush_file(context->io_context,
                                               context->sample_file);
        int close_result = fclose(context->sample_file);

        context->sample_file = NULL;
        context->open_date[0] = '\0';
        if (flush_result != 0 || close_result != 0) {
            return DEMO_STATUS_IO_ERROR;
        }
    }
    status = build_storage_path(context, date, directory, sizeof(directory));
    if (status != DEMO_STATUS_OK) return status;
    status = demo_fs_create_directories(directory);
    if (status != DEMO_STATUS_OK) return status;
    status = build_sample_path(context, date, path, sizeof(path));
    if (status != DEMO_STATUS_OK) return status;
    context->sample_file = demo_fs_fopen_utf8(path, "ab");
    if (context->sample_file == NULL) return DEMO_STATUS_IO_ERROR;
    memcpy(context->open_date, date, sizeof(context->open_date));
    context->append_since_flush = 0U;
    return DEMO_STATUS_OK;
}

static demo_status_t find_oldest_excluding(const storage_context_t *context,
                                           const char *first_excluded,
                                           const char *second_excluded,
                                           char output[9]) {
    char dates[STORAGE_MAX_DATE_DIRECTORIES][9];
    size_t count;
    demo_status_t status = demo_fs_list_date_directories(
        context->root, dates, STORAGE_MAX_DATE_DIRECTORIES, &count);

    if (status != DEMO_STATUS_OK) return status;
    for (size_t index = 0U; index < count; ++index) {
        if ((first_excluded != NULL &&
             strcmp(dates[index], first_excluded) == 0) ||
            (second_excluded != NULL &&
             strcmp(dates[index], second_excluded) == 0)) {
            continue;
        }
        memcpy(output, dates[index], 9U);
        return DEMO_STATUS_OK;
    }
    return DEMO_STATUS_DISABLED;
}

static demo_status_t enforce_space_for_date(storage_context_t *context,
                                            const char *protected_date) {
    if (context->min_free_bytes == 0U) return DEMO_STATUS_OK;
    for (;;) {
        char oldest[9];
        uint64_t free_bytes;
        demo_status_t status = context->free_bytes(
            context->io_context, context->root, &free_bytes);

        if (status != DEMO_STATUS_OK) return status;
        if (free_bytes >= context->min_free_bytes) return DEMO_STATUS_OK;
        status = find_oldest_excluding(
            context,
            context->open_date[0] == '\0' ? NULL : context->open_date,
            protected_date, oldest);
        if (status == DEMO_STATUS_DISABLED) {
            return DEMO_STATUS_CAPACITY_ERROR;
        }
        if (status != DEMO_STATUS_OK) return status;
        status = demo_fs_remove_date_directory(context->root, oldest);
        if (status != DEMO_STATUS_OK) return status;
    }
}

demo_status_t storage_append(storage_context_t *context,
                             const sensor_sample_t *sample) {
    char date[9];
    char json[STORAGE_JSON_MAX];
    char line[STORAGE_LINE_MAX];
    size_t json_length;
    uint64_t start_offset;
    uint64_t end_offset;
    storage_cursor_t cursor;
    demo_status_t status;

    if (context == NULL || context->root[0] == '\0' || sample == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (context->has_samples && sample->sequence != context->next_sequence) {
        return DEMO_STATUS_FORMAT_ERROR;
    }
    status = demo_time_utc_date(sample->timestamp_ms, date);
    if (status != DEMO_STATUS_OK) return status;
    status = enforce_space_for_date(context, date);
    if (status != DEMO_STATUS_OK) return status;
    if (context->sample_file == NULL || strcmp(context->open_date, date) != 0) {
        status = open_sample_date(context, date);
        if (status != DEMO_STATUS_OK) return status;
    }
    status = sample_json_encode(sample, json, sizeof(json), &json_length);
    if (status != DEMO_STATUS_OK) return status;
    memcpy(line, json, json_length);
    line[json_length] = '\n';
    status = file_tell(context->sample_file, &start_offset);
    if (status != DEMO_STATUS_OK) return status;
    if (context->write_bytes(context->io_context, context->sample_file,
                             line, json_length + 1U) != json_length + 1U ||
        context->flush_file(context->io_context, context->sample_file) != 0) {
        clearerr(context->sample_file);
        (void)truncate_open_file(context->sample_file, start_offset);
        return DEMO_STATUS_IO_ERROR;
    }
    status = file_tell(context->sample_file, &end_offset);
    if (status != DEMO_STATUS_OK) {
        (void)truncate_open_file(context->sample_file, start_offset);
        return status;
    }
    memset(&cursor, 0, sizeof(cursor));
    memcpy(cursor.date, date, sizeof(cursor.date));
    memcpy(cursor.file_name, STORAGE_SAMPLE_FILE, sizeof(STORAGE_SAMPLE_FILE));
    cursor.byte_offset = end_offset;
    cursor.sequence = sample->sequence;
    cursor.line_crc32 = demo_crc32(json, json_length);
    status = write_cursor(context, &cursor);
    if (status != DEMO_STATUS_OK) {
        (void)truncate_open_file(context->sample_file, start_offset);
        return status;
    }
    context->last_cursor = cursor;
    context->has_samples = 1;
    context->next_sequence = sample->sequence == UINT32_MAX
                                 ? UINT32_MAX : sample->sequence + 1U;
    context->append_since_flush = 0U;
    return DEMO_STATUS_OK;
}

demo_status_t storage_next_sequence(const storage_context_t *context,
                                    uint32_t *next_sequence) {
    if (context == NULL || context->root[0] == '\0' ||
        next_sequence == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    if (!context->has_samples) {
        *next_sequence = 0U;
        return DEMO_STATUS_OK;
    }
    if (context->last_cursor.sequence == UINT32_MAX) {
        return DEMO_STATUS_CAPACITY_ERROR;
    }
    *next_sequence = context->last_cursor.sequence + 1U;
    return DEMO_STATUS_OK;
}

demo_status_t storage_set_io_ops(storage_context_t *context,
                                 const storage_io_ops_t *ops) {
    if (context == NULL || context->root[0] == '\0' || ops == NULL ||
        ops->write_bytes == NULL || ops->flush_file == NULL ||
        ops->free_bytes == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    context->io_context = ops->context;
    context->write_bytes = ops->write_bytes;
    context->flush_file = ops->flush_file;
    context->free_bytes = ops->free_bytes;
    return DEMO_STATUS_OK;
}

demo_status_t storage_find_oldest_date(const storage_context_t *context,
                                       char output[9]) {
    if (context == NULL || context->root[0] == '\0' || output == NULL) {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    return find_oldest_excluding(
        context, context->open_date[0] == '\0' ? NULL : context->open_date,
        NULL, output);
}

demo_status_t storage_enforce_space(storage_context_t *context) {
    if (context == NULL || context->root[0] == '\0') {
        return DEMO_STATUS_INVALID_ARGUMENT;
    }
    return enforce_space_for_date(context, NULL);
}

demo_status_t storage_close(storage_context_t *context) {
    int flush_result;
    int close_result;

    if (context == NULL) return DEMO_STATUS_INVALID_ARGUMENT;
    if (context->sample_file == NULL) return DEMO_STATUS_OK;
    flush_result = context->flush_file(context->io_context,
                                       context->sample_file);
    close_result = fclose(context->sample_file);
    context->sample_file = NULL;
    context->open_date[0] = '\0';
    context->append_since_flush = 0U;
    return flush_result == 0 && close_result == 0
               ? DEMO_STATUS_OK : DEMO_STATUS_IO_ERROR;
}
