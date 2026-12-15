#ifndef TF_CORE_LOG_H
#define TF_CORE_LOG_H

#include <stdbool.h>

typedef enum tf_log_level { TF_LOG_INFO = 0, TF_LOG_WARN = 1, TF_LOG_ERROR = 2 } tf_log_level;

void tf_log_init(bool enable_stderr);
void tf_log_write(tf_log_level level, const char* fmt, ...);

#define tf_log_info(...) tf_log_write(TF_LOG_INFO, __VA_ARGS__)
#define tf_log_warn(...) tf_log_write(TF_LOG_WARN, __VA_ARGS__)
#define tf_log_error(...) tf_log_write(TF_LOG_ERROR, __VA_ARGS__)

#endif /* TF_CORE_LOG_H */
