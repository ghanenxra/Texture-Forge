#pragma once

#include "core/Result.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tf::app {

struct LaunchOptions {
    bool warp = false;
    std::optional<std::uint32_t> adapter_index;
    std::string adapter_name;
    bool debug_layer = false;
    bool gpu_validation = false;
    std::uint64_t smoke_frames = 0; // 0 = interactive run until window closed
};

[[nodiscard]] LaunchOptions parse_launch_options(const std::vector<std::string>& args);

class Application {
public:
    [[nodiscard]] static core::Result<int> run(const LaunchOptions& opts);
};

} // namespace tf::app
