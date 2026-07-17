#ifndef DEMO_LOG_H
#define DEMO_LOG_H

#include <stdio.h>

#include "demo_status.h"

demo_status_t demo_log_line(FILE *stream, const char *level, const char *message);

#endif
