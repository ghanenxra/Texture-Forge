#include "core/Hash.hpp"

// Header-only constexpr implementations anchored in compilation unit for tf_core target.
namespace tf::core {
static_assert(hash_u32(0u) != hash_u32(1u));
} // namespace tf::core
