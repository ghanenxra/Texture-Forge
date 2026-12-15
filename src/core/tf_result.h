#ifndef TF_CORE_RESULT_H
#define TF_CORE_RESULT_H

#if defined(__clang__) || defined(__GNUC__)
#define TF_NODISCARD __attribute__((warn_unused_result))
#elif defined(_MSC_VER)
#include <sal.h>
#define TF_NODISCARD _Check_return_
#else
#define TF_NODISCARD
#endif

#if defined(__clang__) || defined(__GNUC__)
#define TF_RESTRICT __restrict__
#elif defined(_MSC_VER)
#define TF_RESTRICT __restrict
#else
#define TF_RESTRICT
#endif

typedef enum tf_result {
    TF_OK = 0,
    TF_ERR_INVALID_ARG = 1,
    TF_ERR_OUT_OF_MEMORY = 2,
    TF_ERR_OVERFLOW = 3,
    TF_ERR_IO = 4,
    TF_ERR_NOT_FOUND = 5,
    TF_ERR_PLATFORM = 6,
    TF_ERR_D3D12 = 7,
    TF_ERR_DEVICE_LOST = 8,
    TF_ERR_SHADER_REFLECT = 9,
    TF_ERR_BOUNDS = 10,
    TF_ERR_INTERNAL = 11
} tf_result;

const char* tf_result_name(tf_result r);
void tf_result_set_error(tf_result r, const char* file, int line, const char* fmt, ...);
const char* tf_result_last_msg(void);
void tf_result_clear_error(void);

#define TF_FAIL(err, ...)                                                                          \
    do {                                                                                           \
        tf_result_set_error((err), __FILE__, __LINE__, __VA_ARGS__);                               \
        return (err);                                                                              \
    } while (0)

#define TF_SET_ERROR(var, err, ...)                                                                \
    do {                                                                                           \
        (var) = (err);                                                                             \
        tf_result_set_error((err), __FILE__, __LINE__, __VA_ARGS__);                               \
    } while (0)

#endif /* TF_CORE_RESULT_H */
