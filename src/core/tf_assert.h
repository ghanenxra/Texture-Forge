#ifndef TF_CORE_ASSERT_H
#define TF_CORE_ASSERT_H

#include <stdnoreturn.h>

noreturn void tf_assert_fail(const char* expr, const char* file, int line, const char* msg);

#ifndef NDEBUG
#define TF_ASSERT(cond)                                                                            \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            tf_assert_fail(#cond, __FILE__, __LINE__, NULL);                                       \
        }                                                                                          \
    } while (0)

#define TF_ASSERT_MSG(cond, msg)                                                                   \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            tf_assert_fail(#cond, __FILE__, __LINE__, (msg));                                      \
        }                                                                                          \
    } while (0)
#else
#define TF_ASSERT(cond) ((void)sizeof(cond))
#define TF_ASSERT_MSG(cond, msg)                                                                   \
    do {                                                                                           \
        (void)sizeof(cond);                                                                        \
        (void)sizeof(msg);                                                                         \
    } while (0)
#endif

#endif /* TF_CORE_ASSERT_H */
