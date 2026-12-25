#include <doctest/doctest.h>

#include "core/pad.hpp"
#include "core/pad_select.hpp"

using namespace mt;
using namespace mt::button;

TEST_CASE("idle polls do not claim the filter; the pad that is used does") {
    PadSelect p;
    constexpr std::uintptr_t idle = 0x1000;
    constexpr std::uintptr_t xbox = 0x2000;
    CHECK_FALSE(p.observe(idle, false, 0));
    CHECK(p.owner() == 0);
    CHECK(p.observe(xbox, true, 10));  // Y or RT on the pad the player is using
    CHECK(p.owner() == xbox);
    CHECK_FALSE(p.observe(idle, false, 20));
    CHECK(p.observe(xbox, false, 30));  // idle read of the owner still filters
}

TEST_CASE("a second pad cannot steal the filter while the player pad is active") {
    PadSelect p;
    constexpr std::uintptr_t xbox = 0x2000;
    constexpr std::uintptr_t other = 0x3000;
    REQUIRE(p.observe(xbox, true, 0));
    CHECK_FALSE(p.observe(other, true, 100));
    CHECK(p.owner() == xbox);
    CHECK(p.observe(xbox, true, 200));
    CHECK_FALSE(p.observe(other, true, 250));
}

TEST_CASE("after the owner goes quiet, the pad that is used takes over") {
    PadSelect p;
    constexpr std::uintptr_t first = 0x2000;
    constexpr std::uintptr_t second = 0x3000;
    REQUIRE(p.observe(first, true, 0));
    CHECK(p.observe(first, false, 500));
    CHECK_FALSE(p.observe(second, true, PadSelect::kQuietMs));  // a button must not steal
    CHECK(p.owner() == first);
    CHECK(p.observe(second, true, PadSelect::kQuietMs + 10, true));  // RT may take over
    CHECK(p.owner() == second);
}

TEST_CASE("the other pad's Y is hidden while seated so it cannot exit the car") {
    CHECK(hide_other_pad_shift(true, false, kY, kY, kX));
    CHECK(hide_other_pad_shift(true, false, kX, kY, kX));
    CHECK_FALSE(hide_other_pad_shift(true, false, kA, kY, kX));
    CHECK_FALSE(hide_other_pad_shift(false, false, kY, kY, kX));
    CHECK_FALSE(hide_other_pad_shift(true, true, kY, kY, kX));
}

TEST_CASE("busy reader hides a tap and keeps a hold that already passed") {
    CHECK(busy_reader_buttons(kY | kRB, 0, kY, kX, true) == kRB);
    CHECK(busy_reader_buttons(kX, 0, kY, kX, true) == 0u);
    CHECK(busy_reader_buttons(kY | kRB, kY, kY, kX, true) == (kY | kRB));
    CHECK(busy_reader_buttons(kY, 0, kY, kX, false) == kY);
}
