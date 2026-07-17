#include "app_cli.h"

#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "app_runtime.h"

typedef struct cli_options {
    const char *config_path;
    uint32_t cycles;
} cli_options_t;

static void print_usage(FILE *stream) {
    (void)fputs("Usage: okmx8mm-demo.exe --config <path> --cycles <1..100000>\n"
                "       okmx8mm-demo.exe --help\n",
                stream);
}

static int parse_cycles(const char *text, uint32_t *cycles) {
    char *end;
    unsigned long parsed;

    if (text == NULL || cycles == NULL || text[0] == '\0' || text[0] == '-') {
        return 0;
    }
    errno = 0;
    parsed = strtoul(text, &end, 10);
    if (errno == ERANGE || *end != '\0' || parsed < 1UL ||
        parsed > APP_RUNTIME_MAX_CYCLES) {
        return 0;
    }
    *cycles = (uint32_t)parsed;
    return 1;
}

static int parse_options(int argc, char *argv[], cli_options_t *options) {
    int have_cycles = 0;

    memset(options, 0, sizeof(*options));
    for (int index = 1; index < argc; ++index) {
        if (strcmp(argv[index], "--config") == 0) {
            if (options->config_path != NULL || index + 1 >= argc) return 0;
            options->config_path = argv[++index];
            if (options->config_path[0] == '\0') return 0;
        } else if (strcmp(argv[index], "--cycles") == 0) {
            if (have_cycles || index + 1 >= argc ||
                !parse_cycles(argv[++index], &options->cycles)) {
                return 0;
            }
            have_cycles = 1;
        } else {
            return 0;
        }
    }
    return options->config_path != NULL && have_cycles;
}

int app_cli_run(int argc, char *argv[], FILE *output, FILE *error_output) {
    cli_options_t options;
    app_config_t config;
    app_runtime_t runtime = APP_RUNTIME_INITIALIZER;
    char error[256] = {0};
    demo_status_t status;

    if (argv == NULL || output == NULL || error_output == NULL || argc < 1) {
        return 2;
    }
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_usage(output);
        return 0;
    }
    if (!parse_options(argc, argv, &options)) {
        print_usage(error_output);
        return 2;
    }

    status = app_config_load(options.config_path, &config, error, sizeof(error));
    if (status != DEMO_STATUS_OK) {
        (void)fprintf(error_output, "initialization failed: %s\n", error);
        return 3;
    }
    status = app_runtime_open(&runtime, &config);
    if (status != DEMO_STATUS_OK) {
        (void)fprintf(error_output, "initialization failed: status %d\n", (int)status);
        return 3;
    }
    status = app_runtime_run_cycles(&runtime, options.cycles, NULL, NULL);
    if (status != DEMO_STATUS_OK) {
        (void)fprintf(error_output, "runtime failed: status %d\n", (int)status);
        (void)app_runtime_close(&runtime);
        return 1;
    }
    status = app_runtime_close(&runtime);
    if (status != DEMO_STATUS_OK) {
        (void)fprintf(error_output, "runtime close failed: status %d\n", (int)status);
        return 1;
    }

    (void)fprintf(output,
                  "acquired=%" PRIu64 " stored=%" PRIu64
                  " mqtt_published=%" PRIu64 " can_frames_sent=%" PRIu64
                  " storage_errors=%" PRIu64 " mqtt_errors=%" PRIu64
                  " can_errors=%" PRIu64 "\n",
                  runtime.stats.acquired, runtime.stats.stored,
                  runtime.stats.mqtt_published, runtime.stats.can_frames_sent,
                  runtime.stats.storage_errors, runtime.stats.mqtt_errors,
                  runtime.stats.can_errors);
    return 0;
}
