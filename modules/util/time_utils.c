#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "time_utils.h"

int64_t demo_time_now_ms(void) {
    struct timespec now;

    if (timespec_get(&now, TIME_UTC) != TIME_UTC) return 0;
    return (int64_t)now.tv_sec * 1000LL + now.tv_nsec / 1000000L;
}

int64_t demo_time_monotonic_ms(void) {
#ifdef _WIN32
    return (int64_t)GetTickCount64();
#else
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return -1;
    return (int64_t)now.tv_sec * 1000LL + now.tv_nsec / 1000000L;
#endif
}

demo_status_t demo_time_utc_date(int64_t timestamp_ms, char output[9]) {
    time_t seconds;
    struct tm utc;

    if (output == NULL || timestamp_ms < 0) return DEMO_STATUS_INVALID_ARGUMENT;
    seconds = (time_t)(timestamp_ms / 1000LL);
    if ((int64_t)seconds != timestamp_ms / 1000LL) return DEMO_STATUS_FORMAT_ERROR;
#ifdef _WIN32
    if (gmtime_s(&utc, &seconds) != 0) return DEMO_STATUS_FORMAT_ERROR;
#else
    if (gmtime_r(&seconds, &utc) == NULL) return DEMO_STATUS_FORMAT_ERROR;
#endif
    if (snprintf(output, 9U, "%04d%02d%02d", utc.tm_year + 1900, utc.tm_mon + 1,
                 utc.tm_mday) != 8) return DEMO_STATUS_FORMAT_ERROR;
    return DEMO_STATUS_OK;
}
