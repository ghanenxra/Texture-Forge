#pragma once

#include <string_view>

namespace tf::core {

enum class LogLevel { Trace, Info, Warn, Error };

void init_logging(LogLevel min_level = LogLevel::Info);
void log_msg(LogLevel level, std::string_view message);

inline void log_info(std::string_view msg) { log_msg(LogLevel::Info, msg); }
inline void log_warn(std::string_view msg) { log_msg(LogLevel::Warn, msg); }
inline void log_error(std::string_view msg) { log_msg(LogLevel::Error, msg); }

} // namespace tf::core
