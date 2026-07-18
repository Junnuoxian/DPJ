#ifndef DEMO_TIME_UTILS_H
#define DEMO_TIME_UTILS_H

#include <stdint.h>

#include "demo_status.h"

int64_t demo_time_now_ms(void);
int64_t demo_time_monotonic_ms(void);
demo_status_t demo_time_utc_date(int64_t timestamp_ms, char output[9]);

#endif
