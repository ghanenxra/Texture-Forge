#include "app/tf_app.h"

#include "core/tf_log.h"
#include "core/tf_mem.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <shellapi.h>

#include <string.h>

#define TF_MAX_CLI_ARGS 64
#define TF_CLI_ARENA_BYTES 4096u

int WINAPI wWinMain(_In_ HINSTANCE hInst, _In_opt_ HINSTANCE hPrev, _In_ PWSTR cmdLine,
                    _In_ int showCmd) {
    (void)hInst;
    (void)hPrev;
    (void)cmdLine;
    (void)showCmd;

    int argc = 0;
    LPWSTR* argv_w = CommandLineToArgvW(GetCommandLineW(), &argc);

    tf_arena cli_arena = {0};
    const char* utf8_args[TF_MAX_CLI_ARGS];
    int utf8_count = 0;

    if (argv_w && argc > 1 &&
        tf_arena_init(&cli_arena, tf_mem_default_allocator(), TF_CLI_ARENA_BYTES) == TF_OK) {
        for (int i = 1; i < argc && utf8_count < TF_MAX_CLI_ARGS; ++i) {
            const int needed = WideCharToMultiByte(CP_UTF8, 0u, argv_w[i], -1, NULL, 0, NULL, NULL);
            if (needed > 1) {
                char* dst = (char*)tf_arena_alloc(&cli_arena, (size_t)needed, 1u);
                if (dst) {
                    (void)WideCharToMultiByte(CP_UTF8, 0u, argv_w[i], -1, dst, needed, NULL, NULL);
                    utf8_args[utf8_count++] = dst;
                }
            }
        }
    }
    if (argv_w) {
        LocalFree(argv_w);
    }

    const tf_launch_options opts = tf_app_parse_launch_options(utf8_count, utf8_args);
    tf_arena_destroy(&cli_arena);

    const tf_result r = tf_app_run(&opts);
    if (r != TF_OK) {
        const char* err_msg = tf_result_last_msg();
        tf_log_error("Fatal startup/runtime failure: %s", err_msg);
        MessageBoxA(NULL, err_msg[0] ? err_msg : tf_result_name(r), "TextureForge Error",
                    MB_ICONERROR | MB_OK);
        return 1;
    }
    return 0;
}
