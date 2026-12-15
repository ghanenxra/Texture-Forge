#include "core/tf_assert.h"

#include "core/tf_log.h"

#include <stdlib.h>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

_Noreturn void tf_assert_fail(const char* expr, const char* file, int line, const char* msg) {
    tf_log_write(TF_LOG_ERROR, "ASSERTION FAILED: %s (%s:%d) %s", expr ? expr : "?",
                 file ? file : "?", line, msg ? msg : "");
#if defined(_MSC_VER)
    __debugbreak();
#endif
    abort();
}
