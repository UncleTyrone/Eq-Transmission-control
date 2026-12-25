#include <doctest/doctest.h>

#include "core/shared_state.hpp"

using namespace mt;

TEST_CASE("in a vehicle means seated and not on foot; getting in or out is not") {
    CHECK(in_vehicle_from(true, false) == InVehicle::Yes);
    CHECK(in_vehicle_from(false, true) == InVehicle::No);
    CHECK(in_vehicle_from(false, false) == InVehicle::No);  // climbing in or out (S4)
    CHECK(in_vehicle_from(true, true) == InVehicle::No);
}

TEST_CASE("the gauge shows while driving, not over a loading screen or a fade-out") {
    CHECK(gauge_shown(true, false));
    CHECK_FALSE(gauge_shown(true, true));
    CHECK_FALSE(gauge_shown(false, false));
    CHECK_FALSE(gauge_shown(false, true));
}

TEST_CASE("driving needs a recent player gearbox and no 'on foot' from the game") {
    CHECK(is_driving(InVehicle::Yes, 0x1000, 1000, 1100));
    CHECK(is_driving(InVehicle::Unknown, 0x1000, 1000, 1100));  // no probe: throttle-only, as Manual-6
    CHECK_FALSE(is_driving(InVehicle::No, 0x1000, 1000, 1100));
    CHECK_FALSE(is_driving(InVehicle::Yes, 0, 1000, 1100));
    CHECK(is_driving(InVehicle::Yes, 0x1000, 1000, 1000 + kPlayerFreshMs));  // seated: a short gap still counts
    CHECK_FALSE(is_driving(InVehicle::Yes, 0x1000, 1000, 1000 + kPlayerSeatedFreshMs));
    CHECK(is_driving(InVehicle::Yes, 0x1000, 1000, 1000 + kPlayerSeatedFreshMs - 1));
    CHECK_FALSE(is_driving(InVehicle::Unknown, 0x1000, 1000, 1000 + kPlayerFreshMs));
    CHECK_FALSE(is_driving(InVehicle::Yes, 0x1000, 1200, 1100));  // seen "later" than now: not trusted
}

TEST_CASE("a brief probe miss stays seated") {
    CHECK(sticky_vehicle(InVehicle::Yes, 0, 1000) == InVehicle::Yes);
    CHECK(sticky_vehicle(InVehicle::No, 1000, 1000 + kSeatHoldMs - 1) == InVehicle::Yes);
    CHECK(sticky_vehicle(InVehicle::Unknown, 1000, 1100) == InVehicle::Yes);
    CHECK(sticky_vehicle(InVehicle::No, 1000, 1000 + kSeatHoldMs) == InVehicle::No);
    CHECK(sticky_vehicle(InVehicle::No, 0, 1000) == InVehicle::No);
}

TEST_CASE("seated but driving false still counts as in a car") {
    CHECK(is_in_car(InVehicle::Yes, false));
}

TEST_CASE("in a car for the clutch: the game's word, else driving") {
    CHECK(is_in_car(InVehicle::Yes, false));
    CHECK_FALSE(is_in_car(InVehicle::No, true));
    CHECK(is_in_car(InVehicle::Unknown, true));
    CHECK_FALSE(is_in_car(InVehicle::Unknown, false));
}

TEST_CASE("the clutch only replaces drive states the game uses") {
    for (int s = 0; s <= 4; ++s) CHECK(clutch_may_replace(s));
    CHECK_FALSE(clutch_may_replace(-1));
    CHECK_FALSE(clutch_may_replace(5));
}

TEST_CASE("the switch flips manual and forgets the held gear and pending shifts") {
    SharedState s;
    s.held = 3;
    s.pending = 2;
    s.restart_in_first = true;
    s.toggle();
    CHECK(s.manual);
    CHECK(s.held == -1);
    CHECK(s.pending == 0);
    CHECK_FALSE(s.restart_in_first);
    CHECK(s.toggles == 1u);
    s.toggle();
    CHECK_FALSE(s.manual);
}

TEST_CASE("a new player car starts in first, not the gear it was left in") {
    SharedState s;
    s.held = 4;
    s.pending = -1;
    s.new_player(0x2000);
    CHECK(s.player == 0x2000u);
    CHECK(s.held == -1);
    CHECK(s.pending == 0);
    CHECK(s.restart_in_first);
    CHECK(s.players_found == 1u);
}

TEST_CASE("shift input gives Y and X back soon after the gearbox stops") {
    SharedState s;
    s.in_vehicle = static_cast<std::int8_t>(InVehicle::Yes);
    s.player = 0x1000;
    s.player_seen_ms = 1000;
    CHECK(s.driving_for_input(1000 + kPlayerFreshMs - 1));
    CHECK_FALSE(s.driving_for_input(1000 + kPlayerFreshMs));
    CHECK(s.driving(1000 + kPlayerFreshMs));  // gauge keeps the longer seated window
}

TEST_CASE("leaving the car forgets fifth gear so the next entry can start in first") {
    SharedState s;
    s.player = 0x1000;
    s.held = 5;
    s.pending = 1;
    s.left_vehicle();
    CHECK(s.player == 0u);
    CHECK(s.held == -1);
    CHECK(s.pending == 0);
    CHECK(s.restart_in_first);
}

TEST_CASE("AtomicFloat round-trips") {
    AtomicFloat f;
    f.store(0.42f);
    CHECK(f.load() == 0.42f);
}

TEST_CASE("the gauge stays hidden while the player has switched it off") {
    CHECK_FALSE(gauge_shown(true, false, false));
    CHECK(gauge_shown(true, false, true));
}
