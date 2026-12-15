#pragma once

#include "core/Result.hpp"

#include <Windows.h>
#include <format>
#include <string_view>

namespace tf::rhi {

[[nodiscard]] inline core::Error hr_error(HRESULT hr, std::string_view context) {
    return core::make_error(
        std::format("{} failed (HRESULT=0x{:08X})", context, static_cast<unsigned long>(hr)),
        static_cast<long>(hr));
}

} // namespace tf::rhi

#define TF_D3D12_TRY(expr, context)                                                                \
    do {                                                                                           \
        const HRESULT _tf_hr = (expr);                                                             \
        if (FAILED(_tf_hr)) {                                                                      \
            return ::tf::rhi::hr_error(_tf_hr, (context));                                         \
        }                                                                                          \
    } while (false)
