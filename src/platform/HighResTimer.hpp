#pragma once

#include <cstdint>

namespace tf::platform {

class HighResTimer {
public:
    HighResTimer();

    double tick();
    [[nodiscard]] double elapsed_seconds() const noexcept;

private:
    std::int64_t freq_ = 1;
    std::int64_t start_ = 0;
    std::int64_t prev_ = 0;
};

} // namespace tf::platform
