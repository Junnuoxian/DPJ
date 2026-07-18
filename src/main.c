#include "app_cli.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <stdlib.h>

static char *wide_to_utf8(const wchar_t *value) {
    int required;
    char *converted;

    required = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1,
                                   NULL, 0, NULL, NULL);
    if (required <= 0) return NULL;
    converted = (char *)malloc((size_t)required);
    if (converted == NULL) return NULL;
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value, -1,
                            converted, required, NULL, NULL) != required) {
        free(converted);
        return NULL;
    }
    return converted;
}

int main(void) {
    int argc = 0;
    wchar_t **wide_argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    char **argv;
    int result;

    if (wide_argv == NULL || argc <= 0) return 2;
    argv = (char **)calloc((size_t)argc + 1U, sizeof(*argv));
    if (argv == NULL) {
        (void)LocalFree(wide_argv);
        return 2;
    }
    for (int index = 0; index < argc; ++index) {
        argv[index] = wide_to_utf8(wide_argv[index]);
        if (argv[index] == NULL) {
            while (index > 0) free(argv[--index]);
            free(argv);
            (void)LocalFree(wide_argv);
            return 2;
        }
    }
    result = app_cli_run(argc, argv, stdout, stderr);
    for (int index = 0; index < argc; ++index) free(argv[index]);
    free(argv);
    (void)LocalFree(wide_argv);
    return result;
}
#else
int main(int argc, char *argv[]) {
    return app_cli_run(argc, argv, stdout, stderr);
}
#endif
