#include "core/tf_result.h"

#include <stdarg.h>
#include <stdio.h>

#if defined(_MSC_VER)
static __declspec(thread) char g_tf_last_error[512];
#else
static _Thread_local char g_tf_last_error[512];
#endif

const char* tf_result_name(tf_result r) {
    switch (r) {
    case TF_OK:
        return "TF_OK";
    case TF_ERR_INVALID_ARG:
        return "TF_ERR_INVALID_ARG";
    case TF_ERR_OUT_OF_MEMORY:
        return "TF_ERR_OUT_OF_MEMORY";
    case TF_ERR_OVERFLOW:
        return "TF_ERR_OVERFLOW";
    case TF_ERR_IO:
        return "TF_ERR_IO";
    case TF_ERR_NOT_FOUND:
        return "TF_ERR_NOT_FOUND";
    case TF_ERR_PLATFORM:
        return "TF_ERR_PLATFORM";
    case TF_ERR_D3D12:
        return "TF_ERR_D3D12";
    case TF_ERR_DEVICE_LOST:
        return "TF_ERR_DEVICE_LOST";
    case TF_ERR_SHADER_REFLECT:
        return "TF_ERR_SHADER_REFLECT";
    case TF_ERR_BOUNDS:
        return "TF_ERR_BOUNDS";
    case TF_ERR_INTERNAL:
        return "TF_ERR_INTERNAL";
    default:
        return "TF_ERR_UNKNOWN";
    }
}

void tf_result_set_error(tf_result r, const char* file, int line, const char* fmt, ...) {
    char msg_buf[384];
    msg_buf[0] = '\0';

    if (fmt) {
        va_list args;
        va_start(args, fmt);
        (void)vsnprintf(msg_buf, sizeof(msg_buf), fmt, args);
        va_end(args);
    }

    (void)snprintf(g_tf_last_error, sizeof(g_tf_last_error), "[%s] %s (%s:%d)", tf_result_name(r),
                   msg_buf, file ? file : "?", line);
}

const char* tf_result_last_msg(void) { return g_tf_last_error; }

void tf_result_clear_error(void) { g_tf_last_error[0] = '\0'; }
