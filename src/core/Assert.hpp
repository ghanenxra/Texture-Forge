#pragma once

#include "core/Log.hpp"

#include <cstdlib>
#include <format>

#define TF_ASSERT(cond, msg)                                                                       \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            ::tf::core::log_error(                                                                 \
                std::format("Assertion failed ({}) at {}:{}: {}", #cond, __FILE__, __LINE__, msg)); \
            std::abort();                                                                          \
        }                                                                                          \
    } while (false)
