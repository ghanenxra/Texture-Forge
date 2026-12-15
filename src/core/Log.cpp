#include "core/Log.hpp"

#include <spdlog/sinks/msvc_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <memory>
#include <vector>

namespace tf::core {

namespace {
std::shared_ptr<spdlog::logger> g_logger;
}

void init_logging(LogLevel min_level) {
    if (g_logger) {
        return;
    }
    std::vector<spdlog::sink_ptr> sinks;
    sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
#ifdef _WIN32
    sinks.push_back(std::make_shared<spdlog::sinks::msvc_sink_mt>());
#endif
    g_logger = std::make_shared<spdlog::logger>("TextureForge", sinks.begin(), sinks.end());
    g_logger->set_pattern("[%H:%M:%S.%e] [%^%l%$] %v");

    spdlog::level::level_enum lvl = spdlog::level::info;
    switch (min_level) {
    case LogLevel::Trace: lvl = spdlog::level::trace; break;
    case LogLevel::Info: lvl = spdlog::level::info; break;
    case LogLevel::Warn: lvl = spdlog::level::warn; break;
    case LogLevel::Error: lvl = spdlog::level::err; break;
    }
    g_logger->set_level(lvl);
    spdlog::set_default_logger(g_logger);
}

void log_msg(LogLevel level, std::string_view message) {
    if (!g_logger) {
        init_logging();
    }
    switch (level) {
    case LogLevel::Trace: g_logger->trace("{}", message); break;
    case LogLevel::Info: g_logger->info("{}", message); break;
    case LogLevel::Warn: g_logger->warn("{}", message); break;
    case LogLevel::Error: g_logger->error("{}", message); break;
    }
}

} // namespace tf::core
