#include <catch2/catch_test_macros.hpp>

#include "core/Hash.hpp"
#include "core/Result.hpp"

TEST_CASE("Result<T> stores value or error cleanly", "[core]") {
    tf::core::Result<int> ok_res(42);
    REQUIRE(ok_res.ok());
    REQUIRE(ok_res.value() == 42);

    tf::core::Result<int> err_res(tf::core::make_error("bad input", 7));
    REQUIRE_FALSE(err_res.ok());
    REQUIRE(err_res.error().code == 7);
    REQUIRE(err_res.error().message == "bad input");

    auto void_ok = tf::core::Result<void>::success();
    REQUIRE(void_ok.ok());
}

TEST_CASE("Deterministic integer PCG hash produces well-distributed unorms", "[core]") {
    const float a = tf::core::hash_unorm(13u, 37u, 42u);
    const float b = tf::core::hash_unorm(14u, 37u, 42u);
    const float a_repeat = tf::core::hash_unorm(13u, 37u, 42u);

    REQUIRE(a >= 0.0f);
    REQUIRE(a < 1.0f);
    REQUIRE(b >= 0.0f);
    REQUIRE(b < 1.0f);
    REQUIRE(a == a_repeat);
    REQUIRE(a != b);
}
