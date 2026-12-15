#include "core/tf_log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <stdarg.h>
#include <stdio.h>

static SRWLOCK g_log_lock = SRWLOCK_INIT;
static bool g_log_stderr = false;

void tf_log_init(bool enable_stderr) {
    AcquireSRWLockExclusive(&g_log_lock);
    g_log_stderr = enable_stderr;
    ReleaseSRWLockExclusive(&g_log_lock);
}

static const char* level_tag(tf_log_level level) {
    switch (level) {
    case TF_LOG_INFO:
        return "INFO";
    case TF_LOG_WARN:
        return "WARN";
    case TF_LOG_ERROR:
        return "ERROR";
    default:
        return "LOG";
    }
}

void tf_log_write(tf_log_level level, const char* fmt, ...) {
    char msg[900];
    msg[0] = '\0';

    if (fmt) {
        va_list args;
        va_start(args, fmt);
        (void)vsnprintf(msg, sizeof(msg), fmt, args);
        va_end(args);
    }

    char line[1024];
    (void)snprintf(line, sizeof(line), "[TextureForge][%s] %s\n", level_tag(level), msg);

    AcquireSRWLockExclusive(&g_log_lock);
    OutputDebugStringA(line);
    if (g_log_stderr || level == TF_LOG_ERROR) {
        (void)fputs(line, stderr);
    }
    ReleaseSRWLockExclusive(&g_log_lock);
}
